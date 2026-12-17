#include "display_settings.h"
#include "ui_anim.h"
#include "ui_roll.h"

#include <Adafruit_SSD1306.h>
#include <EEPROM.h>

#include "button_handler.h"
#include "cjk_text.h"
#include "eeprom_manager.h"
#include "menu_system.h"

extern Adafruit_SSD1306 display;
extern void* g_display;

#define DISPLAY_CFG_MAGIC 0xC3

// 档位对应的 SSD1306 对比度寄存器值；索引 2 = 0x7F 与芯片复位默认一致
static const uint8_t CONTRAST_VALUES[DISPLAY_CONTRAST_LEVEL_COUNT] = {0x2F, 0x5F, 0x7F, 0xAF, 0xDF};

namespace {

int sContrastIndex = DISPLAY_CONTRAST_DEFAULT_INDEX;

}  // namespace

uint8_t getContrastValue(int index) {
  if (index < 0 || index >= DISPLAY_CONTRAST_LEVEL_COUNT) {
    index = DISPLAY_CONTRAST_DEFAULT_INDEX;
  }
  return CONTRAST_VALUES[index];
}

void loadDisplaySettings() {
  const int addr = EEPROM_DISPLAY_CFG_ADDR;
  if (EEPROM.read(addr) != DISPLAY_CFG_MAGIC) {
    sContrastIndex = DISPLAY_CONTRAST_DEFAULT_INDEX;
    return;
  }
  int idx = EEPROM.read(addr + 1);
  if (idx < 0 || idx >= DISPLAY_CONTRAST_LEVEL_COUNT) {
    idx = DISPLAY_CONTRAST_DEFAULT_INDEX;
  }
  sContrastIndex = idx;
}

void saveDisplaySettings() {
  const int addr = EEPROM_DISPLAY_CFG_ADDR;
  EEPROM.write(addr, DISPLAY_CFG_MAGIC);
  EEPROM.write(addr + 1, (uint8_t)sContrastIndex);
  EEPROM.commit();
}

void applyDisplayContrast() {
  display.ssd1306_command(0x81);
  display.ssd1306_command(getContrastValue(sContrastIndex));
}

int getContrastIndex() {
  return sContrastIndex;
}

void setContrastIndex(int index) {
  if (index < 0) index = 0;
  if (index >= DISPLAY_CONTRAST_LEVEL_COUNT) index = DISPLAY_CONTRAST_LEVEL_COUNT - 1;
  sContrastIndex = index;
}

/* ============================ 设置页 ============================ */

#define DISPLAY_FIELD_CONTRAST 0
#define DISPLAY_FIELD_SAVE 1
#define DISPLAY_TOTAL_ITEMS 2

static int displaySelectedField = DISPLAY_FIELD_CONTRAST;

void initDisplaySettingsPage() {
  displaySelectedField = DISPLAY_FIELD_CONTRAST;
}

void drawDisplaySettingsScreen() {
  if (!g_display) return;

  Adafruit_SSD1306* d = static_cast<Adafruit_SSD1306*>(g_display);
  d->clearDisplay();

  uiHeader(d);
  d->setTextSize(1);
  d->setTextColor(WHITE);
  drawCN(d, 5, 0, "显示设置");

  for (int i = 0; i < DISPLAY_TOTAL_ITEMS; i++) {
    int y = 16 + i * 16;
    if (i == displaySelectedField) {
      uiSelectTarget(y);
      d->setTextColor(WHITE);
    } else {
      d->setTextColor(WHITE);
    }

    if (i == DISPLAY_FIELD_CONTRAST) {
      drawCN(d, 6, y, "对比度:");
      char valueStr[8];
      snprintf(valueStr, sizeof(valueStr), "%d/%d", sContrastIndex + 1, DISPLAY_CONTRAST_LEVEL_COUNT);
      const int vx = 6 + textWidthCN("对比度:") + 4;
      uiRollText(d, 4, vx, y, valueStr, false);
      if (i == displaySelectedField) uiSelectWidth(vx + textWidthCN(valueStr) + 8);
    } else {
      drawCN(d, 6, y, "保存退出");
      if (i == displaySelectedField) uiSelectWidth(6 + textWidthCN("保存退出") + 8);
    }
  }

  uiDisplay(d);
}

void handleDisplaySettingsInput() {
  if (!g_display) return;

  bool needRedraw = false;

  if (isButtonRepeat(BTN_INDEX_UP) && displaySelectedField > 0) {
    displaySelectedField--;
    needRedraw = true;
  }
  if (isButtonRepeat(BTN_INDEX_DOWN) && displaySelectedField < DISPLAY_TOTAL_ITEMS - 1) {
    displaySelectedField++;
    needRedraw = true;
  }

  if (displaySelectedField == DISPLAY_FIELD_CONTRAST) {
    const int step = uiAdjustStep();
    if (isButtonRepeat(BTN_INDEX_RIGHT)) {
      setContrastIndex(sContrastIndex + step);
      applyDisplayContrast();  // 边调边看
      needRedraw = true;
    }
    if (isButtonRepeat(BTN_INDEX_LEFT)) {
      setContrastIndex(sContrastIndex - step);
      applyDisplayContrast();
      needRedraw = true;
    }
  }

  if (uiConfirmClicked() && displaySelectedField == DISPLAY_FIELD_SAVE) {
    saveDisplaySettings();
    Serial.printf("Display contrast saved: level %d (%d/5)\n", sContrastIndex + 1, DISPLAY_CONTRAST_LEVEL_COUNT);
    leaveSettingsPage();
    return;
  }

  if (needRedraw) {
    drawDisplaySettingsScreen();
  }
}
