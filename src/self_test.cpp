#include "self_test.h"
#include "ui_anim.h"
#include "ui_wipe.h"

#include <Adafruit_SSD1306.h>
#include <EEPROM.h>
#include <Wire.h>

#include "button_handler.h"
#include "cjk_text.h"
#include "eeprom_manager.h"
#include "menu_system.h"
#include "range_finder.h"

extern Adafruit_SSD1306 display;
extern void* g_display;

#define I2C_ADDR_OLED 0x3C
#define I2C_ADDR_MPU 0x68
#define I2C_ADDR_HMC 0x1E
#define TOF_SAMPLE_WINDOW_MS 120

static SelfTestResult sResult = {0, false, false};

static bool probeI2C(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}

const SelfTestResult& runSelfTest() {
  sResult.i2cCount = 0;
  if (probeI2C(I2C_ADDR_OLED)) sResult.i2cCount++;
  if (probeI2C(I2C_ADDR_MPU)) sResult.i2cCount++;
  if (probeI2C(I2C_ADDR_HMC)) sResult.i2cCount++;

  // TOF：看 120ms 内是否有数据进来（模块默认连续输出）
  unsigned long start = millis();
  int seen = 0;
  while (millis() - start < TOF_SAMPLE_WINDOW_MS) {
    seen += tofAvailableBytes();
    if (seen > 0) break;
    delay(10);
  }
  sResult.tofOk = seen > 0;

  int active = EEPROM.read(EEPROM_ACTIVE_PRESET_ADDR);
  sResult.eepromOk = (active >= 0 && active < PRESET_COUNT);

  return sResult;
}

bool selfTestAllPass() {
  return sResult.i2cCount == 3 && sResult.tofOk && sResult.eepromOk;
}

void drawSelfTestScreen() {
  if (!g_display) return;

  Adafruit_SSD1306* d = static_cast<Adafruit_SSD1306*>(g_display);
  d->clearDisplay();

  uiHeader(d);
  d->setTextSize(1);
  d->setTextColor(WHITE);
  drawCN(d, 5, 0, "系统自检");

  d->setTextColor(WHITE);
  for (int row = 0; row < 3; row++) {
    int y = 16 + row * 16;
    if (row == 0) {
      drawCN(d, 6, y, "设备:");
      char buf[8];
      snprintf(buf, sizeof(buf), "%d/3", sResult.i2cCount);
      drawCN(d, SCREEN_WIDTH - 8 - textWidthCN(buf), y, buf);
    } else if (row == 1) {
      drawCN(d, 6, y, "测距:");
      drawCN(d, SCREEN_WIDTH - 34, y, sResult.tofOk ? "[OK]" : "[NG]");
    } else {
      drawCN(d, 6, y, "存储:");
      drawCN(d, SCREEN_WIDTH - 34, y, sResult.eepromOk ? "[OK]" : "[NG]");
    }
  }

  uiDisplay(d);
}

void handleSelfTestInput() {
  if (isButtonPressed(BTN_INDEX_ENTER) ||
      isButtonPressed(BTN_INDEX_RIGHT) || isButtonPressed(BTN_INDEX_UP) ||
      isButtonPressed(BTN_INDEX_DOWN)) {
    leaveSettingsPage();
  }
}

// UTF-8 字符字节长度
static int utf8Len(unsigned char c) {
  if ((c & 0xE0) == 0xC0) return 2;
  if ((c & 0xF0) == 0xE0) return 3;
  if ((c & 0xF8) == 0xF0) return 4;
  return 1;
}

// 取 s 的前 k 个字符（UTF-8 安全）写入 out
static void utf8Prefix(const char* s, int k, char* out, int outSize) {
  int i = 0, o = 0;
  while (s[i] && k > 0 && o < outSize - 1) {
    int len = utf8Len((unsigned char)s[i]);
    for (int j = 0; j < len && o < outSize - 1; j++) out[o++] = s[i++];
    k--;
  }
  out[o] = 0;
}

static int utf8Count(const char* s) {
  int n = 0, i = 0;
  while (s[i]) { i += utf8Len((unsigned char)s[i]); n++; }
  return n;
}

// 打字机：只显示自检页的前 n 个字符（顺序：标题→设备→测距→存储，每行标签先、值后）
static void drawSelfTestTyped(Adafruit_SSD1306* d, int n) {
  if (!d) return;
  d->clearDisplay();
  uiHeader(d);
  d->setTextSize(1);
  d->setTextColor(WHITE);

  char devBuf[8];
  snprintf(devBuf, sizeof(devBuf), "%d/3", sResult.i2cCount);

  struct Part { int y; int x; const char* s; bool right; };
  const Part parts[] = {
      {0,  5,                        "系统自检", false},
      {16, 6,                        "设备:", false}, {16, SCREEN_WIDTH - 8,  devBuf, true},
      {32, 6,                        "测距:", false}, {32, SCREEN_WIDTH - 34, sResult.tofOk ? "[OK]" : "[NG]", true},
      {48, 6,                        "存储:", false}, {48, SCREEN_WIDTH - 34, sResult.eepromOk ? "[OK]" : "[NG]", true},
  };

  int budget = n;
  char buf[24];
  for (const Part& p : parts) {
    if (budget <= 0) break;
    const int total = utf8Count(p.s);
    const int showN = (total < budget) ? total : budget;
    utf8Prefix(p.s, showN, buf, sizeof(buf));
    const int x = p.right ? (p.x - textWidthCN(p.s)) : p.x;
    drawCN(d, x, p.y, buf);
    budget -= total;
  }
}

static int selfTestTotalChars() {
  char devBuf[8];
  snprintf(devBuf, sizeof(devBuf), "%d/3", sResult.i2cCount);
  return utf8Count("系统自检")
       + utf8Count("设备:") + utf8Count(devBuf)
       + utf8Count("测距:") + utf8Count(sResult.tofOk ? "[OK]" : "[NG]")
       + utf8Count("存储:") + utf8Count(sResult.eepromOk ? "[OK]" : "[NG]");
}

void showSelfTestAtBoot() {
  runSelfTest();

  // 打字机式转场：自检页逐字打出（不用 logo 盖板）
  Adafruit_SSD1306* d = &::display;
  const int total = selfTestTotalChars();
  for (int n = 0; n <= total; n++) {
    drawSelfTestTyped(d, n);
    d->display();
    delay(38);
  }

  const bool pass = selfTestAllPass();
  unsigned long start = millis();
  const unsigned long holdMs = pass ? 2000 : 4000;
  while (millis() - start < holdMs) {
    delay(20);
    updateButtons();
    if (isButtonPressed(BTN_INDEX_ENTER)) {
      break;  // 按住确认 = 快速跳过（不影响随后进菜单）
    }
  }

  Serial.printf("[SELFTEST] i2c=%d/3 tof=%d eeprom=%d\n",
                sResult.i2cCount, sResult.tofOk, sResult.eepromOk);
}
