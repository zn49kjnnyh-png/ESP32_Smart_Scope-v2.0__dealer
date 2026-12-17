#include "ui_roll.h"

#include <math.h>
#include <string.h>

#include "cjk_text.h"
#include "config.h"

#define UI_ROLL_SPEED   0.16f   // 每帧推进（约 7 帧，120ms）
#define UI_ROLL_STAGGER 0.05f   // 相邻字符的启动错位，形成“逐字符”感
#define UI_ROLL_BACK    1.25f   // 落位回弹强度（>1 会过冲再回落）
#define UI_ROLL_FADE_W  4       // 字段两端渐隐宽度（像素）

namespace {

struct RollSlot {
  char prev[24];
  char cur[24];
  float p[24];      // 每个字符（从右往左编号）的进度
  bool used;
};

RollSlot sSlots[UI_ROLL_SLOT_MAX];

// 页式帧缓存快照：128 列 × 8 页 = 1024 字节（地址 = (y>>3)*128 + x，位 = 1<<(y&7)）
uint8_t sClipSave[SCREEN_WIDTH * (SCREEN_HEIGHT / 8)];

inline bool isAscii(char c) { return (uint8_t)c < 0x80; }

int takeChar(const char* s, char* out) {
  if (!s || !*s) { out[0] = 0; return 0; }
  const uint8_t c = (uint8_t)s[0];
  int n = 1;
  if ((c & 0xE0) == 0xC0) n = 2;
  else if ((c & 0xF0) == 0xE0) n = 3;
  else if ((c & 0xF8) == 0xF0) n = 4;
  for (int i = 0; i < n; i++) out[i] = s[i];
  out[n] = 0;
  return n;
}

int charWidth(const char* ch) { return isAscii(ch[0]) ? 6 : 16; }

int textTotalWidth(const char* s) {
  int w = 0;
  const char* p = s;
  char ch[5];
  while (*p) { int n = takeChar(p, ch); if (!n) break; w += charWidth(ch); p += n; }
  return w;
}

// 取出第 idx 个字符（从右往左，0 = 最右）；越界返回空串
int charFromRight(const char* s, int idx, char* out) {
  char all[24][5];
  int n = 0;
  const char* p = s;
  while (*p && n < 24) {
    int len = takeChar(p, all[n]);
    if (!len) break;
    p += len;
    n++;
  }
  if (idx < 0 || idx >= n) { out[0] = 0; return 0; }
  strcpy(out, all[n - 1 - idx]);
  return charWidth(out);
}

// 从右往左第 idx 个字符的左边界 x
int xOfCharFromRight(const char* s, int idx) {
  int w = 0;
  char ch[5];
  for (int i = 0; i < idx; i++) {
    if (!charFromRight(s, i, ch)) break;
    w += charWidth(ch);
  }
  return w;
}

void clipSave(Adafruit_SSD1306* d) {
  uint8_t* buf = d->getBuffer();
  if (buf) memcpy(sClipSave, buf, sizeof(sClipSave));
}

void clipRestoreOutside(Adafruit_SSD1306* d, int y0, int y1) {
  uint8_t* buf = d->getBuffer();
  if (!buf) return;
  const int stride = SCREEN_WIDTH;   // 页式：每页 128 字节
  const int p0 = y0 / 8;
  const int p1 = (y1 - 1) / 8;
  for (int p = 0; p < SCREEN_HEIGHT / 8; p++) {
    if (p >= p0 && p <= p1) continue;
    memcpy(buf + p * stride, sClipSave + p * stride, stride);
  }
}

// 把 [y0,y1) 行内、水平 [x0,x1) 之外的像素恢复成绘制前（=裁掉溢出字段的部分）
void restoreOutsideX(Adafruit_SSD1306* d, int y0, int y1, int x0, int x1) {
  uint8_t* buf = d->getBuffer();
  if (!buf) return;
  for (int py = y0; py < y1; py++) {
    if (py < 0 || py >= SCREEN_HEIGHT) continue;
    const uint8_t bit = (uint8_t)(1u << (py & 7));
    uint8_t* row = buf + (py >> 3) * SCREEN_WIDTH;
    const uint8_t* save = sClipSave + (py >> 3) * SCREEN_WIDTH;
    for (int px = 0; px < SCREEN_WIDTH; px++) {
      if (px >= x0 && px < x1) continue;
      if (save[px] & bit) row[px] |= bit;
      else row[px] &= (uint8_t)~bit;
    }
  }
}

// 两端渐隐：用 4×4 Bayer 抖动按距离擦除像素
void fadeEdges(Adafruit_SSD1306* d, int x0, int y0, int w, int h) {
  static const uint8_t bayer[4][4] = {
      {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  uint8_t* buf = d->getBuffer();
  if (!buf || w <= 0 || h <= 0) return;
  const int fade = UI_ROLL_FADE_W;

  for (int i = 0; i < w; i++) {
    int dist = i;
    if (w - 1 - i < dist) dist = w - 1 - i;
    if (dist >= fade) continue;
    const int keep = dist * 16 / fade;   // 0..15，越小越透
    for (int j = 0; j < h; j++) {
      const int px = x0 + i;
      const int py = y0 + j;
      if (px < 0 || px >= SCREEN_WIDTH || py < 0 || py >= SCREEN_HEIGHT) continue;
      if (bayer[px & 3][py & 3] >= keep) {
        buf[(py >> 3) * SCREEN_WIDTH + px] &= (uint8_t)~(1u << (py & 7));
      }
    }
  }
}

// 回弹缓动：p 略过 1 再落回
float easeOutBack(float p) {
  if (p <= 0.0f) return 0.0f;
  if (p >= 1.0f) return 1.0f;
  const float c = UI_ROLL_BACK;
  const float t = p - 1.0f;
  return 1.0f + (c + 1.0f) * t * t * t + c * t * t;
}

}  // namespace

void uiRollReset() {
  for (int i = 0; i < UI_ROLL_SLOT_MAX; i++) {
    sSlots[i].used = false;
    sSlots[i].prev[0] = 0;
    sSlots[i].cur[0] = 0;
    for (int k = 0; k < 24; k++) sSlots[i].p[k] = 1.0f;
  }
}

void uiRollText(Adafruit_SSD1306* d, int slot, int x, int y, const char* text, bool rightAligned) {
  (void)slot;
  if (!d || !text) return;
  const int px = rightAligned ? (x - textWidthCN(text)) : x;
  drawCN(d, px, y, text);
}
