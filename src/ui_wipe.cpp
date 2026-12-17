#include "ui_wipe.h"

#include <string.h>

#include "config.h"
#include "logo_assets.h"

#define WIPE_COVER_MS 320
#define WIPE_HOLD_MS 900   // 总转场时间 0.9s（DSD 平移+缩小+渐隐）
#define WIPE_DRAIN_MS 320

// DSD 动画子阶段（相对 hold 起点）
#define DSD_SHOW_MS 200    // 前 0.2s 居中显示
#define DSD_MOVE_MS 400    // 0.2~0.6s 平移至左上角并缩小到 0.5 倍
#define DSD_FADE_MS 300    // 0.6~0.9s 渐隐

namespace {

enum WipePhase { WIPE_IDLE = 0, WIPE_COVER, WIPE_HOLD, WIPE_DRAIN };

uint8_t sFrom[SCREEN_WIDTH / 8 * SCREEN_HEIGHT];
uint8_t sTo[SCREEN_WIDTH / 8 * SCREEN_HEIGHT];

WipePhase sPhase = WIPE_IDLE;
unsigned long sStart = 0;
bool sSuppress = false;

const uint8_t kBay[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

inline float diagCoord(int x, int y) {
  const float u = (float)(SCREEN_WIDTH - 1 - x) / (SCREEN_WIDTH - 1);  // 右上=0
  const float v = (float)y / (SCREEN_HEIGHT - 1);                      // 左下=1
  return 0.5f * (u + v);
}

// 先快后慢（easeOutCubic）
inline float easeOut(float u) {
  if (u <= 0.0f) return 0.0f;
  if (u >= 1.0f) return 1.0f;
  const float k = 1.0f - u;
  return 1.0f - k * k * k;
}

// 先慢后快后慢（easeInOutCubic）
inline float easeInOut(float u) {
  if (u <= 0.0f) return 0.0f;
  if (u >= 1.0f) return 1.0f;
  if (u < 0.5f) return 4.0f * u * u * u;
  const float k = -2.0f * u + 2.0f;
  return 1.0f - k * k * k / 2.0f;
}

// 位图缩放绘制（最近邻），并做反色（白底变黑字、黑底变白字，任何背景都可见）。
// alpha：0~1，用 4x4 Bayer 抖动实现渐隐（单色屏无透明度，靠丢弃像素逼近）
void drawLogo(Adafruit_SSD1306* d, int x0, int y0, const uint8_t* src, int w, int h, float scale, float alpha) {
  if (scale <= 0.05f || alpha <= 0.0f) return;
  const int stride = (w + 7) / 8;
  const int nw = (int)(w * scale);
  const int nh = (int)(h * scale);
  uint8_t* buf = d->getBuffer();
  if (!buf) return;

  for (int y = 0; y < nh; y++) {
    const int sy = (int)(y / scale);
    if (sy >= h) continue;
    for (int x = 0; x < nw; x++) {
      const int sx = (int)(x / scale);
      if (sx >= w) continue;
      if (!(pgm_read_byte(&src[sy * stride + (sx >> 3)]) & (0x80 >> (sx & 7)))) continue;
      if (alpha < 1.0f && (kBay[x & 3][y & 3] / 16.0f) >= alpha) continue;  // 渐隐
      const int px = x0 + x;
      const int py = y0 + y;
      if (px < 0 || px >= SCREEN_WIDTH || py < 0 || py >= SCREEN_HEIGHT) continue;
      buf[(py >> 3) * SCREEN_WIDTH + px] ^= (uint8_t)(1u << (py & 7));
    }
  }
}

// 叠加层：DSD 居中 0.2s → 平移至左上角并同步缩小到 0.5 倍（先慢后快后慢）→ 0.6s 起渐隐；
// Dealer 居中停留 0.7s（0.2~0.9s）
void drawLogoOverlay(Adafruit_SSD1306* d, unsigned long el) {
  if (el < WIPE_COVER_MS) return;
  // 收尾前 40ms 停止叠加，避免在已经露出的菜单上留残影
  if (el + 40 >= (unsigned long)(WIPE_COVER_MS + WIPE_HOLD_MS + WIPE_DRAIN_MS)) return;

  const unsigned long holdEl = el - WIPE_COVER_MS;
  const int x0 = (SCREEN_WIDTH - DSD_LOGO_W) / 2;
  const int y0 = (SCREEN_HEIGHT - DSD_LOGO_H) / 2;

  // Dealer：0.2s 起居中显示，直到转场结束（0.9s，共停留 0.7s）
  if (holdEl >= DSD_SHOW_MS && holdEl < WIPE_HOLD_MS) {
    const int ex = (SCREEN_WIDTH - DEALER_LOGO_W) / 2;
    const int ey = (SCREEN_HEIGHT - DEALER_LOGO_H) / 2;
    drawLogo(d, ex, ey, DEALER_LOGO, DEALER_LOGO_W, DEALER_LOGO_H, 1.0f, 1.0f);
  }

  float scale = 1.0f;
  int dx = x0, dy = y0;
  float alpha = 1.0f;

  if (holdEl < DSD_SHOW_MS) {
    // 前 0.2s：DSD 居中，原尺寸
  } else if (holdEl < DSD_SHOW_MS + DSD_MOVE_MS) {
    // 0.2~0.6s：平移至左上角，同时 1.0→0.5 缩小（先慢后快后慢）
    const float u = (float)(holdEl - DSD_SHOW_MS) / DSD_MOVE_MS;
    const float e = easeInOut(u);
    dx = x0 + (int)((2 - x0) * e);
    dy = y0 + (int)((1 - y0) * e);
    scale = 1.0f - 0.5f * e;
  } else {
    // 0.6~0.9s：停在左上角 0.5 倍，用 Bayer 抖动渐隐
    dx = 2;
    dy = 1;
    scale = 0.5f;
    const float u = (float)(holdEl - DSD_SHOW_MS - DSD_MOVE_MS) / DSD_FADE_MS;
    alpha = 1.0f - easeOut(u);
  }

  drawLogo(d, dx, dy, DSD_LOGO, DSD_LOGO_W, DSD_LOGO_H, scale, alpha);
}

}  // namespace

bool uiWipeSuppressDisplay() { return sSuppress; }

void uiWipeSuppress(bool on) { sSuppress = on; }

void uiWipeBegin(const uint8_t* from, const uint8_t* to) {
  if (!from || !to) return;
  memcpy(sFrom, from, sizeof(sFrom));
  memcpy(sTo, to, sizeof(sTo));
  sPhase = WIPE_COVER;
  sStart = millis();
}

bool uiWipeActive() { return sPhase != WIPE_IDLE; }

void uiWipeRunBlocking(Adafruit_SSD1306* d) {
  if (!d) return;
  const unsigned long guard = millis();
  while (uiWipeActive() && (millis() - guard) < 6000) {
    uiWipeUpdate(d);
    delay(5);
  }
}

void uiWipeUpdate(Adafruit_SSD1306* d) {
  if (!d || sPhase == WIPE_IDLE) return;

  uint8_t* buf = d->getBuffer();
  if (!buf) return;

  const unsigned long el = millis() - sStart;

  // 单一时间轴：按总时长推导阶段，避免相位机因丢帧卡住
  if (el >= (unsigned long)(WIPE_COVER_MS + WIPE_HOLD_MS + WIPE_DRAIN_MS)) {
    sPhase = WIPE_IDLE;
    memcpy(buf, sTo, sizeof(sTo));
    d->display();
    return;
  }

  WipePhase phase;
  float t;
  if (el < WIPE_COVER_MS) {
    phase = WIPE_COVER;
    t = easeOut((float)el / WIPE_COVER_MS);
  } else if (el < WIPE_COVER_MS + WIPE_HOLD_MS) {
    phase = WIPE_HOLD;
    t = 1.0f;
  } else {
    phase = WIPE_DRAIN;
    t = easeOut((float)(el - WIPE_COVER_MS - WIPE_HOLD_MS) / WIPE_DRAIN_MS);
  }

  for (int y = 0; y < SCREEN_HEIGHT; y++) {
    const uint8_t bit = (uint8_t)(1u << (y & 7));
    uint8_t* row = buf + (y >> 3) * SCREEN_WIDTH;
    const uint8_t* fromRow = sFrom + (y >> 3) * SCREEN_WIDTH;
    const uint8_t* toRow = sTo + (y >> 3) * SCREEN_WIDTH;
    for (int x = 0; x < SCREEN_WIDTH; x++) {
      const float c = diagCoord(x, y) + (kBay[x & 3][y & 3] / 16.0f) * 0.06f;

      bool lid;   // 盖板（白）
      if (phase == WIPE_COVER) {
        lid = (c <= t);
      } else if (phase == WIPE_HOLD) {
        lid = true;
      } else {
        lid = (c >= t);            // 白色残余向左下角收缩
      }

      if (lid) {
        row[x] |= bit;             // 盖板为白色
      } else {
        const uint8_t* src = (phase == WIPE_COVER) ? fromRow : toRow;
        if (src[x] & bit) row[x] |= bit;
        else row[x] &= (uint8_t)~bit;
      }
    }
  }

  drawLogoOverlay(d, el);

  d->display();
}
