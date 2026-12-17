#include "wind_compensation.h"
#include "ui_anim.h"
#include <Adafruit_SSD1306.h>
#include "button_handler.h"
#include "cjk_text.h"
#include "menu_system.h"
#include "eeprom_manager.h"
#include "preset_manager.h"
#include "config.h"


WindCompensationState windState = {DEFAULT_WIND_SPEED, DEFAULT_WIND_DIRECTION, 0}; 

void initWindCompensation() {
  
  
  windState.speed = DEFAULT_WIND_SPEED;
  windState.direction = DEFAULT_WIND_DIRECTION;
  
  
  if (isnan(windState.speed)) {
    windState.speed = 0.0f;
  }
  if (isnan(windState.direction)) {
    windState.direction = 0.0f;
  }
  
  windState.selectedField = WIND_FIELD_SPEED; 
}

void drawWindCompensationScreen() {
  if (!g_display) return;
  
  
  if (currentMode != MODE_WIND_COMP) {
    return;
  }
  
  Adafruit_SSD1306* display = static_cast<Adafruit_SSD1306*>(g_display);
  display->clearDisplay();
  
  
  uiHeader(display);
  display->setTextSize(1);
  display->setTextColor(WHITE);
  drawCN(display, 5, 0, "风偏补偿");
  
  
  display->setTextColor(WHITE);
  display->setTextSize(1);
  drawCN(display, 6, 16, "风速:");
  
  
  if (windState.selectedField == WIND_FIELD_SPEED) {
    uiSelectTarget(16);
    display->setTextColor(WHITE);
  }
  char speedStr[16];
  dtostrf(windState.speed, 4, 1, speedStr);
  strcat(speedStr, "m/s");
  const int spVx = 6 + textWidthCN("风速:") + 4;
  drawCN(display, spVx, 16, speedStr);
  if (windState.selectedField == WIND_FIELD_SPEED) uiSelectWidth(spVx + textWidthCN(speedStr) + 8);
  
  
  display->setTextColor(WHITE);
  drawCN(display, 6, 32, "风向:");
  
  
  if (windState.selectedField == WIND_FIELD_DIRECTION) {
    uiSelectTarget(32);
    display->setTextColor(WHITE);
  }
  char dirStr[16];
  dtostrf(windState.direction, 4, 0, dirStr);
  strcat(dirStr, "\xF7");
  const int dirVx = 6 + textWidthCN("风向:") + 4;
  drawCN(display, dirVx, 32, dirStr);
  if (windState.selectedField == WIND_FIELD_DIRECTION) uiSelectWidth(dirVx + textWidthCN(dirStr) + 8);
  
  
  int saveY = 48;
  if (windState.selectedField == WIND_FIELD_SAVE) {
    uiSelectTarget(saveY);
    (display)->setTextColor(WHITE);
  } else {
    display->setTextColor(WHITE);
  }
  drawCN(display, 6, saveY, "保存退出");
  if (windState.selectedField == WIND_FIELD_SAVE) uiSelectWidth(6 + textWidthCN("保存退出") + 8);
  
  
  
  uiDisplay(display);
}

void handleWindCompensationInput() {
  if (!g_display) return;
  
  bool needRedraw = false;
  
  
  if (isButtonRepeat(BTN_INDEX_UP)) {
    if (windState.selectedField > 0) {
      windState.selectedField--;
      needRedraw = true;
    }
  }
  
  
  if (isButtonRepeat(BTN_INDEX_DOWN)) {
    if (windState.selectedField < WIND_FIELD_COUNT - 1) {
      windState.selectedField++;
      needRedraw = true;
    }
  }
  
  
  if (windState.selectedField == WIND_FIELD_SPEED || windState.selectedField == WIND_FIELD_DIRECTION) {
    
    if (isButtonRepeat(BTN_INDEX_LEFT)) {
      if (windState.selectedField == WIND_FIELD_SPEED) {
        windState.speed -= 0.5;
        if (windState.speed < 0.0) windState.speed = 0.0;
      } else {
        windState.direction -= 5.0;
        if (windState.direction < 0.0) windState.direction = 0.0;
      }
      needRedraw = true;
    }
    
    
    if (isButtonRepeat(BTN_INDEX_RIGHT)) {
      if (windState.selectedField == WIND_FIELD_SPEED) {
        windState.speed += 0.5;
        if (windState.speed > 20.0) windState.speed = 20.0;
      } else {
        windState.direction += 5.0;
        if (windState.direction > 360.0) windState.direction = 360.0;
      }
      needRedraw = true;
    }
  }
  
  
  if (uiConfirmClicked()) {
    if (windState.selectedField == WIND_FIELD_SAVE) {
      Serial.print("Wind Compensation Saved - Speed: ");
      Serial.print(windState.speed);
      Serial.print(" m/s, Direction: ");
      Serial.print(windState.direction);
      Serial.println((char)247);
      
      
      PresetData preset;
      loadPresetData(presetManagerState.selectedPreset, preset);
      preset.windSpeed = windState.speed;
      preset.windDirection = windState.direction;
      savePresetData(presetManagerState.selectedPreset, preset);
      Serial.print("Updated wind data in active Preset ");
      Serial.println(presetManagerState.selectedPreset + 1);
      
      leaveSettingsPage();
      return;
    }
  }
  
  
  
  
  if (needRedraw) {
    drawWindCompensationScreen();
  }
}

bool isWindCompensationMode() {
  
  
  return false;
}