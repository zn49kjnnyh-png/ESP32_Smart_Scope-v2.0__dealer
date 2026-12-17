#include "ammo_type_settings.h"
#include "ui_anim.h"
#include "ui_roll.h"

#include <Adafruit_SSD1306.h>

#include "ammo_type.h"
#include "button_handler.h"
#include "cjk_text.h"
#include "eeprom_manager.h"
#include "menu_system.h"
#include "preset_manager.h"

AmmoTypeState ammoTypeState = {AMMO_TYPE_FIELD_TYPE, AMMO_TYPE_DEFAULT, BULLET_VELOCITY_DEFAULT,
                               FOAM_DART_MASS_DEFAULT_G};

static int ammoScrollOffset = 0;

static const char* ammoTypeNames[] = {"水弹", "软弹"};

void initAmmoTypeSettings() {
  ammoTypeState.selectedField = AMMO_TYPE_FIELD_TYPE;
  ammoTypeState.type = getAmmoType();
  ammoTypeState.massG = getFoamMassG();
  ammoScrollOffset = 0;

  PresetData preset;
  loadPresetData(presetManagerState.selectedPreset, preset);
  ammoTypeState.velocity = static_cast<int>(preset.bulletVelocity);
  if (ammoTypeState.velocity < BULLET_VELOCITY_MIN || ammoTypeState.velocity > BULLET_VELOCITY_MAX) {
    ammoTypeState.velocity = BULLET_VELOCITY_DEFAULT;
  }
}

void drawAmmoTypeSettingsScreen() {
  if (!g_display) return;

  Adafruit_SSD1306* display = static_cast<Adafruit_SSD1306*>(g_display);
  display->clearDisplay();

  uiHeader(display);
  display->setTextSize(1);
  display->setTextColor(WHITE);
  drawCN(display, 5, 0, "弹种设置");

  if (ammoTypeState.selectedField >= ammoScrollOffset + AMMO_TYPE_ITEMS_PER_PAGE) {
    ammoScrollOffset = ammoTypeState.selectedField - AMMO_TYPE_ITEMS_PER_PAGE + 1;
  } else if (ammoTypeState.selectedField < ammoScrollOffset) {
    ammoScrollOffset = ammoTypeState.selectedField;
  }

  int startIdx = ammoScrollOffset;
  int endIdx = min(startIdx + AMMO_TYPE_ITEMS_PER_PAGE, (int)AMMO_TYPE_TOTAL_ITEMS);

  for (int i = startIdx; i < endIdx; i++) {
    int y = 16 + (i - startIdx) * 16;

    if (i == ammoTypeState.selectedField) {
      uiSelectTarget(y);
      (display)->setTextColor(WHITE);
    } else {
      display->setTextColor(WHITE);
    }

    if (i == AMMO_TYPE_FIELD_TYPE) {
      drawCN(display, 6, y, "弹种:");
      const char* typeName = ammoTypeNames[ammoTypeState.type];
      const int vx = 6 + textWidthCN("弹种:") + 4;
      uiRollText(display, 1, vx, y, typeName, false);
      if (i == ammoTypeState.selectedField) uiSelectWidth(vx + textWidthCN(typeName) + 8);
    } else if (i == AMMO_TYPE_FIELD_VELOCITY) {
      drawCN(display, 6, y, "初速:");
      char velocityStr[16];
      snprintf(velocityStr, sizeof(velocityStr), "%dm/s", ammoTypeState.velocity);
      const int vx = 6 + textWidthCN("初速:") + 4;
      uiRollText(display, 2, vx, y, velocityStr, false);
      if (i == ammoTypeState.selectedField) uiSelectWidth(vx + textWidthCN(velocityStr) + 8);
    } else if (i == AMMO_TYPE_FIELD_MASS) {
      drawCN(display, 6, y, "弹重:");
      char massStr[16];
      snprintf(massStr, sizeof(massStr), "%.1fg", ammoTypeState.massG);
      const int vx = 6 + textWidthCN("弹重:") + 4;
      uiRollText(display, 3, vx, y, massStr, false);
      if (i == ammoTypeState.selectedField) uiSelectWidth(vx + textWidthCN(massStr) + 8);
    } else {
      drawCN(display, 6, y, "保存退出");
      if (i == ammoTypeState.selectedField) uiSelectWidth(6 + textWidthCN("保存退出") + 8);
    }
  }

  if (AMMO_TYPE_TOTAL_ITEMS > AMMO_TYPE_ITEMS_PER_PAGE) {
    if (startIdx > 0) {
      display->setTextColor(BLACK);
      drawCN(display, SCREEN_WIDTH - 6, 0, "^");
    }
    display->setTextColor(WHITE);
    if (endIdx < AMMO_TYPE_TOTAL_ITEMS) {
      drawCN(display, SCREEN_WIDTH - 6, 48, "v");
    }
  }

  uiDisplay(display);
}

void handleAmmoTypeSettingsInput() {
  if (!g_display) return;

  bool needRedraw = false;

  if (isButtonRepeat(BTN_INDEX_UP)) {
    if (ammoTypeState.selectedField > 0) {
      ammoTypeState.selectedField--;
      needRedraw = true;
    }
  }

  if (isButtonRepeat(BTN_INDEX_DOWN)) {
    if (ammoTypeState.selectedField < AMMO_TYPE_TOTAL_ITEMS - 1) {
      ammoTypeState.selectedField++;
      needRedraw = true;
    }
  }

  if (isButtonRepeat(BTN_INDEX_LEFT) || isButtonRepeat(BTN_INDEX_RIGHT)) {
    int delta = isButtonRepeat(BTN_INDEX_RIGHT) ? 1 : -1;

    const int step = uiAdjustStep();

    if (ammoTypeState.selectedField == AMMO_TYPE_FIELD_TYPE) {
      ammoTypeState.type = (ammoTypeState.type == AMMO_TYPE_WATER) ? AMMO_TYPE_FOAM : AMMO_TYPE_WATER;
      needRedraw = true;
    } else if (ammoTypeState.selectedField == AMMO_TYPE_FIELD_VELOCITY) {
      ammoTypeState.velocity += delta * 5 * step;
      if (ammoTypeState.velocity < BULLET_VELOCITY_MIN) ammoTypeState.velocity = BULLET_VELOCITY_MIN;
      if (ammoTypeState.velocity > BULLET_VELOCITY_MAX) ammoTypeState.velocity = BULLET_VELOCITY_MAX;
      needRedraw = true;
    } else if (ammoTypeState.selectedField == AMMO_TYPE_FIELD_MASS) {
      ammoTypeState.massG += delta * FOAM_DART_MASS_STEP_G * step;
      if (ammoTypeState.massG < FOAM_DART_MASS_MIN_G) ammoTypeState.massG = FOAM_DART_MASS_MIN_G;
      if (ammoTypeState.massG > FOAM_DART_MASS_MAX_G) ammoTypeState.massG = FOAM_DART_MASS_MAX_G;
      needRedraw = true;
    }
  }

  if (uiConfirmClicked()) {
    if (ammoTypeState.selectedField == AMMO_TYPE_FIELD_SAVE) {
      setAmmoType(ammoTypeState.type);
      setFoamMassG(ammoTypeState.massG);
      saveAmmoConfig();

      PresetData preset;
      loadPresetData(presetManagerState.selectedPreset, preset);
      preset.bulletVelocity = static_cast<float>(ammoTypeState.velocity);
      savePresetData(presetManagerState.selectedPreset, preset);

      leaveSettingsPage();
      return;
    }
  }

  if (needRedraw) {
    drawAmmoTypeSettingsScreen();
  }
}
