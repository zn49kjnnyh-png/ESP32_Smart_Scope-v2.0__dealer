#include "ui_anim.h"

#include "button_handler.h"
#include "menu_system.h"
#include "ui_roll.h"
#include "ui_wipe.h"
#include "oled_partial.h"
#include "config.h"
#include <math.h>
#include <string.h>

namespace {

// 阻尼弹簧（SwiftUI 的 response / damping 写法）
struct Spring {
  float value;
  float target;
  float velocity;
  float response;
  float damping;
};

Spring sPress = {0.0f, 0.0f, 0.0f, 0.24f, 0.98f};   // 按下反馈：柔和、不过冲
Spring sSlide = {0.0f, 0.0f, 0.0f, 0.45f, 0.92f};   // 转场：放慢到约 0.6s，滑入更明显
Spring sSelect = {0.0f, 0.0f, 0.0f, 0.30f, 1.00f};  // 选框：放慢到 0.3s，临界阻尼，不弹
Spring sOver = {0.0f, 0.0f, 0.0f, 0.34f, 0.55f};    // 越界回弹：软、带回弹

bool sSelectInit = false;
int sSelectTarget = 0;     // 目标行中心
int sSelectDir = 0;        // 最近一次移动方向（+1 向下）
float sSelectLead = 0.0f;  // 方向预拉伸像素（趋势）
bool sSelectSuppress = false;  // 抑制选框绘制（调整子屏无列表）

// 反白条宽度：用 easeInOut 时间缓动（先慢后快再慢），到位顿停；长按快速滚动时缩短时长
bool sSelectHasWidth = false;    // 是否已上报过宽度（未上报则退化为整行宽）
int sSelectWidthTarget = 0;      // 目标反白条宽度（像素，含左右留白）
float sSelectWidthCur = 0.0f;    // 当前渲染宽度
float sSelectWidthFrom = 0.0f;   // 本次伸缩起点宽度
unsigned long sSelectWidthStart = 0;  // 本次伸缩起始毫秒
unsigned long sSelectWidthDur = 180;  // 本次伸缩时长 ms（长按加速时缩短）

int sSlideDir = 0;          // +1 从右滑入，-1 从左滑入，0 空闲
bool sTransitionActive = false;
unsigned long sLastTick = 0;

// 先慢后快后慢（easeInOutCubic）
inline float easeInOutCubic(float u) {
  if (u <= 0.0f) return 0.0f;
  if (u >= 1.0f) return 1.0f;
  if (u < 0.5f) return 4.0f * u * u * u;
  const float k = -2.0f * u + 2.0f;
  return 1.0f - k * k * k / 2.0f;
}

void springStep(Spring& s, float dt) {
  const float w = 2.0f * PI / s.response;
  const float k = w * w;
  const float c = 2.0f * s.damping * w;
  const float a = -k * (s.value - s.target) - c * s.velocity;
  s.velocity += a * dt;
  s.value += s.velocity * dt;
}

// 整帧水平位移。Adafruit 帧缓存是页式布局（每页 128 字节 = 128 列，每字节是该列的 8 个垂直像素），
// 因此水平位移等价于每页内按字节整体平移，不需要位偏移。
void shiftFrame(Adafruit_SSD1306* d, int dx) {
  uint8_t* buf = d->getBuffer();
  if (!buf || dx == 0) return;

  const int W = SCREEN_WIDTH;
  const int pages = SCREEN_HEIGHT / 8;
  if (dx > W) dx = W;
  if (dx < -W) dx = -W;

  for (int p = 0; p < pages; p++) {
    uint8_t* page = buf + p * W;
    if (dx > 0) {
      memmove(page + dx, page, (size_t)(W - dx));
      memset(page, 0, (size_t)dx);
    } else {
      const int s = -dx;
      memmove(page, page + s, (size_t)(W - s));
      memset(page + W - s, 0, (size_t)s);
    }
  }
}

}  // namespace

void uiAnimInit() {
  sPress.value = 0.0f;
  sPress.target = 0.0f;
  sPress.velocity = 0.0f;
  sSlide.value = 1.0f;
  sSlide.velocity = 0.0f;
  sSlideDir = 0;
  sTransitionActive = false;
  sLastTick = millis();
}

void uiAnimTick() {
  unsigned long now = millis();
  float dt = (now - sLastTick) / 1000.0f;
  // 显式积分步长必须钳位：response=0.24s 的按下弹簧在 dt>=40ms 时会发散（迭代一次就上万），
  // 慢帧（整屏刷新 + delay(10) 可达 40ms+）会因此永远 busy、无限重绘并拖垮界面。
  if (dt <= 0.0f) dt = 0.01f;
  else if (dt > 0.015f) dt = 0.015f;
  sLastTick = now;

  sPress.target = uiConfirmHeld() ? 1.0f : 0.0f;
  springStep(sPress, dt);
  if (sPress.value < 0.0f) sPress.value = 0.0f;
  if (sPress.value > 1.2f) sPress.value = 1.2f;

  // 选框弹簧：目标不变时收敛，变化时带方向预拉伸
  sSelect.target = (float)sSelectTarget;
  springStep(sSelect, dt);
  sSelectLead *= 0.90f;
  if (sSelectLead < 0.05f) sSelectLead = 0.05f;

  // 宽度缓动：easeInOut（先慢后快再慢），长按快速滚动时缩短时长
  if (sSelectHasWidth) {
    const unsigned long upHold = buttonHoldMs(BTN_INDEX_UP);
    const unsigned long downHold = buttonHoldMs(BTN_INDEX_DOWN);
    const unsigned long hold = (upHold > downHold) ? upHold : downHold;
    // 按住越久，时长越短（180 → 40ms），让反白条跟得上高速滚动
    const unsigned long dur = (hold >= 400) ? 40 : (hold >= 200 ? 90 : 180);
    sSelectWidthDur = dur;

    unsigned long el = now - sSelectWidthStart;
    if (el >= sSelectWidthDur) {
      sSelectWidthCur = (float)sSelectWidthTarget;
    } else {
      const float u = (float)el / (float)sSelectWidthDur;
      sSelectWidthCur = sSelectWidthFrom + (sSelectWidthTarget - sSelectWidthFrom) * easeInOutCubic(u);
    }
  }

  springStep(sOver, dt);

  if (sTransitionActive) {
    springStep(sSlide, dt);
    if (sSlide.value >= 1.0f && fabs(sSlide.velocity) < 0.5f) {
      sSlide.value = 1.0f;
      sSlide.velocity = 0.0f;
      sTransitionActive = false;
      sSlideDir = 0;
    }
  }
}

bool uiConfirmClicked() {
  return isButtonReleased(BTN_INDEX_ENTER) || isButtonReleased(BTN_INDEX_RIGHT);
}

bool uiConfirmHeld() {
  return isButtonDown(BTN_INDEX_ENTER) || isButtonDown(BTN_INDEX_RIGHT);
}

int uiPressInset() {
  int inset = (int)(sPress.value * 2.0f + 0.5f);
  return inset > 2 ? 2 : inset;
}

int uiPressOffsetY() {
  return sPress.value > 0.55f ? 1 : 0;
}

#define UI_RADIUS_ROW 4
#define UI_RADIUS_HEADER 5

void uiHighlight(Adafruit_SSD1306* d, int x, int y, int w, int h) {
  if (!d) return;
  const int inset = uiPressInset();
  d->fillRoundRect(x + inset, y + uiPressOffsetY(), w - inset * 2, h, UI_RADIUS_ROW, WHITE);
}

void uiListBoundary(int dir) {
  // 按向下键 = 内容整体向上滚（负位移），到底后仍向上多走 1/3 屏
  sOver.target = (dir > 0) ? -(SCREEN_HEIGHT / 3.0f) : (dir < 0 ? (SCREEN_HEIGHT / 3.0f) : 0.0f);
}

int uiListOffset() {
  return (int)lroundf(sOver.value);
}

void uiScrollbar(Adafruit_SSD1306* d, int x, int y0, int h, int offset, int visible, int total) {
  if (!d || total <= visible || h <= 4) return;

  // 轨道：1px 虚线，弱于内容
  for (int i = 0; i < h; i += 3) {
    d->drawPixel(x + 1, y0 + i, WHITE);
  }

  int thumbH = h * visible / total;
  if (thumbH < 6) thumbH = 6;
  if (thumbH > h) thumbH = h;

  const int range = total - visible;
  const int maxTop = h - thumbH;
  int top = y0;
  if (range > 0) {
    top = y0 + (maxTop * offset) / range;
  }

  d->fillRect(x, top, 3, thumbH, WHITE);
}

int uiAdjustStep() {
  unsigned long hold = buttonHoldMs(BTN_INDEX_LEFT);
  const unsigned long r = buttonHoldMs(BTN_INDEX_RIGHT);
  if (r > hold) hold = r;
  if (hold >= 1600) return 3;
  if (hold >= 600) return 2;
  return 1;
}

bool uiAnimBusy() {
  const bool over = fabs(sOver.value - sOver.target) > 0.5f || fabs(sOver.velocity) > 4.0f;
  // 选框位移/预探/宽度缓动也要驱动重绘，否则菜单按键后反白条会停在拉伸中间态
  const bool selMove = fabs(sSelect.value - (float)sSelectTarget) > 0.5f ||
                       fabs(sSelect.velocity) > 1.0f ||
                       sSelectLead > 0.06f;
  const bool selWidth = sSelectHasWidth &&
                        fabs(sSelectWidthCur - (float)sSelectWidthTarget) > 0.5f;
  // 确认键按下的收缩/下沉反馈
  const bool pressAnim = fabs(sPress.value - sPress.target) > 0.02f ||
                         fabs(sPress.velocity) > 0.05f;
  return over || sTransitionActive || selMove || selWidth || pressAnim;
}

void uiSelectTarget(int rowY) {
  sSelectSuppress = false;        // 有列表页主动上报目标，说明需要显示选框
  const int center = rowY + 8;
  if (!sSelectInit) {
    sSelectInit = true;
    sSelect.value = (float)center;
    sSelect.velocity = 0.0f;
    sSelectTarget = center;
    sSelectLead = 0.0f;
    if (sSelectHasWidth) {
      sSelectWidthCur = (float)sSelectWidthTarget;
      sSelectWidthFrom = (float)sSelectWidthTarget;
    }
    return;
  }
  if (center != sSelectTarget) {
    sSelectDir = (center > sSelectTarget) ? 1 : -1;
    sSelectLead = 1.5f;          // 只向前探 1.5px，轻轻一带（趋势），不夸张
    sSelectTarget = center;
  }
}

void uiSelectReset(int rowY) {
  sSelectSuppress = false;
  const int center = rowY + 8;
  sSelectInit = true;
  sSelect.value = (float)center;
  sSelect.velocity = 0.0f;
  sSelectTarget = center;
  sSelectDir = 0;
  sSelectLead = 0.0f;
  if (sSelectHasWidth) {
    sSelectWidthCur = (float)sSelectWidthTarget;
    sSelectWidthFrom = (float)sSelectWidthTarget;
  }
}

void uiSelectSuppress(bool on) {
  sSelectSuppress = on;
}

void uiSelectWidth(int px) {
  sSelectHasWidth = true;
  if (!sSelectInit || sSelectWidthCur <= 0.0f) {
    // 尚未定位过/首次：直接落地宽度，不做动画
    sSelectWidthTarget = px;
    sSelectWidthCur = (float)px;
    sSelectWidthFrom = (float)px;
    return;
  }
  if (px != sSelectWidthTarget) {
    // 记录伸缩起点与终点，启动 easeInOut 缓动（先慢后快再慢）
    sSelectWidthFrom = sSelectWidthCur;
    sSelectWidthTarget = px;
    sSelectWidthStart = millis();
  }
}

// 异或填充：白底黑字 ⇄ 黑底白字，无需页面参与配色
static void xorRoundRect(Adafruit_SSD1306* d, int x, int y, int w, int h, int r) {
  uint8_t* buf = d->getBuffer();
  if (!buf || w <= 0 || h <= 0) return;
  const int rr = r > 0 ? r : 0;

  for (int j = 0; j < h; j++) {
    const int py = y + j;
    if (py < 0 || py >= SCREEN_HEIGHT) continue;
    const uint8_t bit = (uint8_t)(1u << (py & 7));
    uint8_t* row = buf + (py >> 3) * SCREEN_WIDTH;
    for (int i = 0; i < w; i++) {
      const int px = x + i;
      if (px < 0 || px >= SCREEN_WIDTH) continue;
      if (rr > 0) {
        const int dx = (i < rr) ? (rr - i) : (i >= w - rr ? i - (w - rr - 1) : 0);
        const int dy = (j < rr) ? (rr - j) : (j >= h - rr ? j - (h - rr - 1) : 0);
        if (dx * dx + dy * dy > rr * rr) continue;
      }
      row[px] ^= bit;
    }
  }
}

static void drawSelectionBox(Adafruit_SSD1306* d) {
  if (!d || !sSelectInit || sSelectSuppress) return;

  float a = sSelect.value;
  float b = (float)sSelectTarget;
  if (a > b) { float t = a; a = b; b = t; }

  float top = a - 8.0f;
  float bottom = b + 8.0f;
  if (sSelectDir > 0) bottom += sSelectLead;
  else if (sSelectDir < 0) top -= sSelectLead;

  int y = (int)top + uiPressOffsetY();
  int h = (int)(bottom - top);
  if (h < 16) h = 16;
  if (y < 16) { h -= (16 - y); y = 16; }   // 不侵入页头
  if (y < 0) { h += y; y = 0; }
  if (y + h > SCREEN_HEIGHT) h = SCREEN_HEIGHT - y;

  // 宽度自适应：已上报宽度则贴合文字（+左右 8px 留白），否则退化为整行宽
  const int fullW = SCREEN_WIDTH - uiPressInset() * 2 - 11;
  int w;
  if (sSelectHasWidth) {
    w = (int)sSelectWidthCur;
    if (w < 16) w = 16;
    const int maxW = fullW;
    if (w > maxW) w = maxW;
  } else {
    w = fullW;
  }

  // 右侧留出边槽，反白条不会碰到进度条
  xorRoundRect(d, uiPressInset() + 1, y, w, h, UI_RADIUS_ROW);
}

void uiHeader(Adafruit_SSD1306* d) {
  if (!d) return;
  // 黑底白字：整条不填充，只把文字色设为白（清屏后底色即黑）
  // 16px 字库正好占满 16px 行高，加边框会切到笔画，故不描边
  d->setTextColor(WHITE);
}

void uiModeChanged(bool toMenu) {
  // 稳定性优先：关闭整帧滑入转场（瞬间切页）。原有的整屏位移需要每帧发送 1KB 并重画，
  // 在真机上既慢（数帧才滑完）又容易与刷新协议叠加出叠影；选框/按下动画仍保留。
  (void)toMenu;
  sSelectInit = false;
  sSelectLead = 0.0f;
  sSelectSuppress = false;
  sSelectHasWidth = false;
  uiRollReset();
  sSlideDir = 0;
  sSlide.value = 1.0f;
  sSlide.velocity = 0.0f;
  sSlide.target = 1.0f;
  sTransitionActive = false;
}

bool uiTransitionActive() {
  return sTransitionActive;
}

// 渐隐转场接管屏幕前调用：结束滑入/回弹，避免转场结束后残留位移再次作用到新页面
void uiAnimCancel() {
  sSlide.value = 1.0f;
  sSlide.velocity = 0.0f;
  sSlide.target = 1.0f;
  sSlideDir = 0;
  sTransitionActive = false;
  sOver.value = 0.0f;
  sOver.velocity = 0.0f;
  sOver.target = 0.0f;
}

void uiDisplay(Adafruit_SSD1306* d) {
  if (!d) return;
  if (uiWipeSuppressDisplay()) return;   // 转场期间由 ui_wipe 接管输出

  // 模式切换在“本帧绘制完成后”才被感知：直接把这一帧就位移出去，避免闪一下完整画面
  static int lastMode = -1;
  const int now = (int)currentMode;
  if (now != lastMode) {
    if (now == (int)MODE_MAIN_DISPLAY) {
      sSelectInit = false;   // 回主显示时丢弃选框状态
      sSelectSuppress = false;
      sSelectHasWidth = false;
      sOver.target = 0.0f;
      sOver.value = 0.0f;
      sOver.velocity = 0.0f;
    } else if (lastMode != -1 && lastMode != (int)MODE_MAIN_DISPLAY) {
      uiModeChanged(now == (int)MODE_MENU);
    }
    lastMode = now;
  }
  // 选框只在菜单/设置页绘制：主显示 HUD 不受影响
  if ((int)currentMode != (int)MODE_MAIN_DISPLAY) {
    drawSelectionBox(d);
  }

  if (sTransitionActive || sSlideDir != 0) {
    float p = sSlide.value;
    if (p < 0.0f) p = 0.0f;
    if (p > 1.0f) p = 1.0f;
    int dx = (int)((1.0f - p) * SCREEN_WIDTH * sSlideDir + (sSlideDir > 0 ? 0.5f : -0.5f));
    shiftFrame(d, dx);
    // 统一用页寻址模式整屏发送（不混用 Adafruit display() 的水平寻址命令）
    oledPartialInvalidate();
    oledPartialFlush(d);
  } else {
    oledPartialFlush(d);        // 页寻址模式整屏输出
  }
}
