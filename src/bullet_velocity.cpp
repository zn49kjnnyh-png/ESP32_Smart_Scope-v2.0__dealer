#include "bullet_velocity.h"
#include "ui_anim.h"
#include <Adafruit_SSD1306.h>
#include "button_handler.h"
#include "cjk_text.h"
#include "menu_system.h"
#include "eeprom_manager.h"
#include "preset_manager.h"
#include "config.h"


BulletVelocityState bulletVelocityState = {BULLET_VELOCITY_DEFAULT, 0}; 

void initBulletVelocity() {
  
  
  bulletVelocityState.velocity = BULLET_VELOCITY_DEFAULT;
  bulletVelocityState.selectedField = BULLET_VELOCITY_FIELD_VALUE; 
  
  
  if (bulletVelocityState.velocity < BULLET_VELOCITY_MIN || bulletVelocityState.velocity > BULLET_VELOCITY_MAX) {
    bulletVelocityState.velocity = BULLET_VELOCITY_DEFAULT;
  }
}

void drawBulletVelocityScreen() {
  if (!g_display) return;
  
  
  if (currentMode != MODE_BULLET_VELOCITY) {
    return;
  }
  
  Adafruit_SSD1306* display = static_cast<Adafruit_SSD1306*>(g_display);
  display->clearDisplay();
  
  
  uiHeader(display);
  display->setTextSize(1);
  display->setTextColor(WHITE);
  drawCN(display, 5, 0, "弹速设置");
  
  
  display->setTextSize(1);
  int y = 16;
  
  
  if (bulletVelocityState.selectedField == BULLET_VELOCITY_FIELD_VALUE) {
    uiSelectTarget(y);
    (display)->setTextColor(WHITE);
  } else {
    display->setTextColor(WHITE);
  }
  
  drawCN(display, 6, y, "初速:");
  
  char velocityStr[16];
  itoa(bulletVelocityState.velocity, velocityStr, 10);
  strcat(velocityStr, "m/s");
  const int vx = 6 + textWidthCN("初速:") + 4;
  drawCN(display, vx, y, velocityStr);
  if (bulletVelocityState.selectedField == BULLET_VELOCITY_FIELD_VALUE) uiSelectWidth(vx + textWidthCN(velocityStr) + 8);
  
  
  int saveY = 48;
  if (bulletVelocityState.selectedField == BULLET_VELOCITY_FIELD_SAVE) {
    uiSelectTarget(saveY);
    (display)->setTextColor(WHITE);
  } else {
    display->setTextColor(WHITE);
  }
  drawCN(display, 6, saveY, "保存退出");
  if (bulletVelocityState.selectedField == BULLET_VELOCITY_FIELD_SAVE) uiSelectWidth(6 + textWidthCN("保存退出") + 8);
  
  uiDisplay(display);
}

void handleBulletVelocityInput() {
  if (!g_display) return;
  
  bool needRedraw = false;
  
  
  if (isButtonRepeat(BTN_INDEX_UP)) {
    if (bulletVelocityState.selectedField == BULLET_VELOCITY_FIELD_SAVE) {
      bulletVelocityState.selectedField = BULLET_VELOCITY_FIELD_VALUE;
      needRedraw = true;
    }
  }
  
  
  if (isButtonRepeat(BTN_INDEX_DOWN)) {
    if (bulletVelocityState.selectedField == BULLET_VELOCITY_FIELD_VALUE) {
      bulletVelocityState.selectedField = BULLET_VELOCITY_FIELD_SAVE;
      needRedraw = true;
    }
  }
  
  
  if (bulletVelocityState.selectedField == BULLET_VELOCITY_FIELD_VALUE) {
    
    if (isButtonRepeat(BTN_INDEX_LEFT)) {
      if (bulletVelocityState.velocity > 1) {
        bulletVelocityState.velocity -= 5;
        if (bulletVelocityState.velocity < 1) bulletVelocityState.velocity = 1;
        needRedraw = true;
      }
    }
    
    if (isButtonRepeat(BTN_INDEX_RIGHT)) {
      if (bulletVelocityState.velocity < 500) {
        bulletVelocityState.velocity += 5;
        if (bulletVelocityState.velocity > 500) bulletVelocityState.velocity = 500;
        needRedraw = true;
      }
    }
  }
  
  
  if (uiConfirmClicked()) {
    if (bulletVelocityState.selectedField == BULLET_VELOCITY_FIELD_SAVE) {
      
      PresetData preset;
      loadPresetData(presetManagerState.selectedPreset, preset);
      preset.bulletVelocity = static_cast<float>(bulletVelocityState.velocity);
      savePresetData(presetManagerState.selectedPreset, preset);
      
      leaveSettingsPage();
      return;
    }
  }
  
  if (needRedraw) {
    drawBulletVelocityScreen();
  }
}