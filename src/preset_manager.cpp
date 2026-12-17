#include "preset_manager.h"
#include "ui_anim.h"
#include <Adafruit_SSD1306.h>
#include "button_handler.h"
#include "menu_system.h"
#include "eeprom_manager.h"
#include "cjk_text.h"


PresetManagerState presetManagerState = {-1, 0}; 


const char* presetNames[] = {
  "预设1",
  "预设2", 
  "预设3"
};


#define PRESET_MANAGER_TOTAL_ITEMS 4

#define PRESET_MANAGER_ITEMS_PER_PAGE 3

void initPresetManager() {
  
  presetManagerState.selectedPreset = loadActivePreset();
  
  presetManagerState.selectedField = PRESET_FIELD_PRESET1;
}

void drawPresetManagerScreen() {
  if (!g_display) return;
  
  
  if (currentMode != MODE_PRESET_MANAGER) {
    return;
  }
  
  Adafruit_SSD1306* display = static_cast<Adafruit_SSD1306*>(g_display);
  display->clearDisplay();
  
  
  uiHeader(display);
  display->setTextSize(1);
  display->setTextColor(WHITE);
  drawCN(display, 5, 0, "预设管理");
  
  
  int scrollOffset = 0;
  if (presetManagerState.selectedField >= PRESET_MANAGER_ITEMS_PER_PAGE) {
    
    scrollOffset = presetManagerState.selectedField - PRESET_MANAGER_ITEMS_PER_PAGE + 1;
    
    if (scrollOffset > PRESET_MANAGER_TOTAL_ITEMS - PRESET_MANAGER_ITEMS_PER_PAGE) {
      scrollOffset = PRESET_MANAGER_TOTAL_ITEMS - PRESET_MANAGER_ITEMS_PER_PAGE;
    }
  }
  
  
  int startIdx = scrollOffset;
  int endIdx = min(startIdx + PRESET_MANAGER_ITEMS_PER_PAGE, PRESET_MANAGER_TOTAL_ITEMS);
  
  
  display->setTextSize(1);
  
  
  int startY = 16;
  int lineHeight = 16;
  
  for (int i = startIdx; i < endIdx; i++) {
    int y = startY + (i - startIdx) * lineHeight;
    
    
    if (i == presetManagerState.selectedField) {
      uiSelectTarget(y);
      (display)->setTextColor(WHITE);
    } else {
      display->setTextColor(WHITE);
    }
    
    if (i < 3) {
      
      
      if (i == presetManagerState.selectedPreset) {
        drawCN(display, 6, y, "*");  
      } else {
        drawCN(display, 6, y, " ");  
      }
      
      drawCN(display, 16, y, presetNames[i]);
      if (i == presetManagerState.selectedField) uiSelectWidth(16 + textWidthCN(presetNames[i]) + 8);
    } else {
      
      
      
      
      
      
      
      
      
      
      drawCN(display, 10, y, "保存退出");
      if (i == presetManagerState.selectedField) uiSelectWidth(10 + textWidthCN("保存退出") + 8);
    }
  }
  
  
  if (PRESET_MANAGER_TOTAL_ITEMS > PRESET_MANAGER_ITEMS_PER_PAGE) {
    display->setTextColor(WHITE);
    if (startIdx > 0) {
      display->setTextColor(BLACK);
      drawCN(display, SCREEN_WIDTH - 8, 0, "^");
      display->setTextColor(WHITE);
    }
    if (endIdx < PRESET_MANAGER_TOTAL_ITEMS) {
      drawCN(display, SCREEN_WIDTH - 8, 48, "v");
    }
  }
  
  uiDisplay(display);
}

void handlePresetManagerInput() {
  if (!g_display) return;
  
  bool needRedraw = false;
  
  
  if (isButtonRepeat(BTN_INDEX_UP)) {
    if (presetManagerState.selectedField > 0) {
      presetManagerState.selectedField--;
      needRedraw = true;
    }
  }
  
  
  if (isButtonRepeat(BTN_INDEX_DOWN)) {
    if (presetManagerState.selectedField < PRESET_MANAGER_TOTAL_ITEMS - 1) {
      presetManagerState.selectedField++;
      needRedraw = true;
    }
  }
  
  
  if (uiConfirmClicked()) {
    if (presetManagerState.selectedField < PRESET_FIELD_SAVE) {
      
      presetManagerState.selectedPreset = presetManagerState.selectedField;
      needRedraw = true;
    } else if (presetManagerState.selectedField == PRESET_FIELD_SAVE) {
      
      saveActivePreset(presetManagerState.selectedPreset);
      
      leaveSettingsPage();
      return;
    }
  }
  
  if (needRedraw) {
    drawPresetManagerScreen();
  }
}