#include "mount_angle_offset.h"
#include "ui_anim.h"
#include <Adafruit_SSD1306.h>
#include "button_handler.h"
#include "cjk_text.h"
#include "menu_system.h"
#include "eeprom_manager.h"
#include "preset_manager.h"


MountAngleOffsetState mountAngleOffsetState = {0, 0, MOUNT_ANGLE_OFFSET_FIELD_CROSSHAIR, false};


extern int g_activePresetIndex;

void initMountAngleOffset() {
  
  PresetData currentPreset;
  loadPresetData(g_activePresetIndex, currentPreset);
  mountAngleOffsetState.mountAngleOffsetY = currentPreset.mountAngleOffset;
  mountAngleOffsetState.mountAngleOffsetX = currentPreset.mountAngleOffsetX;
  mountAngleOffsetState.selectedField = MOUNT_ANGLE_OFFSET_FIELD_CROSSHAIR;
  mountAngleOffsetState.adjustingCrosshair = false;
}

void drawMountAngleOffsetScreen() {
  if (!g_display) return;
  
  Adafruit_SSD1306* display = static_cast<Adafruit_SSD1306*>(g_display);
  display->clearDisplay();
  
  
  uiHeader(display);
  display->setTextSize(1);
  display->setTextColor(WHITE);
  drawCN(display, 5, 0, "安装角度");
  
  
  if (mountAngleOffsetState.adjustingCrosshair) {
    
    int centerX = SCREEN_WIDTH / 2 + mountAngleOffsetState.mountAngleOffsetX;
    int centerY = SCREEN_HEIGHT / 2 + mountAngleOffsetState.mountAngleOffsetY;
    
    
    centerX = constrain(centerX, 0, SCREEN_WIDTH - 1);
    centerY = constrain(centerY, 0, SCREEN_HEIGHT - 1);
    
    
    int size = 10;
    display->drawLine(centerX - size, centerY, centerX + size, centerY, WHITE); 
    display->drawLine(centerX, centerY - size, centerX, centerY + size, WHITE); 
    
    
    display->setTextSize(1);
    display->setTextColor(WHITE);
    char offsetBuf[24];
    snprintf(offsetBuf, sizeof(offsetBuf), "X:%d Y:%d", mountAngleOffsetState.mountAngleOffsetX, mountAngleOffsetState.mountAngleOffsetY);
    drawCN(display, 5, SCREEN_HEIGHT - 16, offsetBuf);
    uiSelectSuppress(true);   // 调整准星子屏无菜单列表，抑制选框
  } else {
    
    display->setTextSize(1);
    
    int startY = 16;
    int lineHeight = 16;
    
    
    if (mountAngleOffsetState.selectedField == MOUNT_ANGLE_OFFSET_FIELD_CROSSHAIR) {
      uiSelectTarget(startY);
      uiSelectWidth(6 + textWidthCN("调整准星") + 8);
      (display)->setTextColor(WHITE);
    } else {
      display->setTextColor(WHITE);
    }
    drawCN(display, 6, startY, "调整准星");
    
    
    if (mountAngleOffsetState.selectedField == MOUNT_ANGLE_OFFSET_FIELD_SAVE) {
      uiSelectTarget(startY + lineHeight);
      uiSelectWidth(6 + textWidthCN("保存退出") + 8);
      (display)->setTextColor(WHITE);
    } else {
      display->setTextColor(WHITE);
    }
    drawCN(display, 6, startY + lineHeight, "保存退出");
  }
  
  uiDisplay(display);
}

void handleMountAngleOffsetInput() {
  bool needRedraw = false;
  
  if (mountAngleOffsetState.adjustingCrosshair) {
    
    if (isButtonRepeat(BTN_INDEX_UP)) {
      mountAngleOffsetState.mountAngleOffsetY--;
      needRedraw = true;
    }
    
    if (isButtonRepeat(BTN_INDEX_DOWN)) {
      mountAngleOffsetState.mountAngleOffsetY++;
      needRedraw = true;
    }
    
    if (isButtonRepeat(BTN_INDEX_LEFT)) {
      mountAngleOffsetState.mountAngleOffsetX--;
      needRedraw = true;
    }
    
    if (isButtonRepeat(BTN_INDEX_RIGHT)) {
      mountAngleOffsetState.mountAngleOffsetX++;
      needRedraw = true;
    }
    
    if (uiConfirmClicked()) {
      
      mountAngleOffsetState.adjustingCrosshair = false;
      mountAngleOffsetState.selectedField = MOUNT_ANGLE_OFFSET_FIELD_CROSSHAIR;
      needRedraw = true;
    }
  } else {
    
    if (isButtonRepeat(BTN_INDEX_UP)) {
      if (mountAngleOffsetState.selectedField > 0) {
        mountAngleOffsetState.selectedField--;
        needRedraw = true;
      }
    }
    
    if (isButtonRepeat(BTN_INDEX_DOWN)) {
      if (mountAngleOffsetState.selectedField < MOUNT_ANGLE_OFFSET_FIELD_COUNT - 1) {
        mountAngleOffsetState.selectedField++;
        needRedraw = true;
      }
    }
    
    if (uiConfirmClicked()) {
      if (mountAngleOffsetState.selectedField == MOUNT_ANGLE_OFFSET_FIELD_CROSSHAIR) {
        
        mountAngleOffsetState.adjustingCrosshair = true;
        needRedraw = true;
      } else if (mountAngleOffsetState.selectedField == MOUNT_ANGLE_OFFSET_FIELD_SAVE) {
        
        PresetData currentPreset;
        loadPresetData(g_activePresetIndex, currentPreset);
        currentPreset.mountAngleOffset = mountAngleOffsetState.mountAngleOffsetY;
        currentPreset.mountAngleOffsetX = mountAngleOffsetState.mountAngleOffsetX;
        savePresetData(g_activePresetIndex, currentPreset);
        
        
        leaveSettingsPage();
        return;
      }
    }
  }
  
  if (needRedraw) {
    drawMountAngleOffsetScreen();
  }
}


void mountAngleOffset() {
  currentMode = MODE_MOUNT_ANGLE;
  initMountAngleOffset();
  drawMountAngleOffsetScreen();
}