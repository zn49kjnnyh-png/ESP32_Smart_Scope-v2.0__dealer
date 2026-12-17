#include "arc_points_settings.h"
#include "ui_anim.h"
#include "ui_roll.h"
#include <Adafruit_SSD1306.h>
#include "button_handler.h"
#include "menu_system.h"
#include "eeprom_manager.h"
#include "preset_manager.h"
#include "cjk_text.h"


ArcPointsSettingsState arcPointsState;


const char* displayModeNames[] = {
  "实心",
  "闪烁", 
  "关闭"
};


#define ARC_POINTS_TOTAL_ITEMS 3 
#define ARC_POINTS_ITEMS_PER_PAGE 4

void initArcPointsSettings() {
  
  PresetData preset;
  loadPresetData(presetManagerState.selectedPreset, preset);

  
  int modeVal = preset.arcPointState;
  if (modeVal < 0 || modeVal > 2) {
    modeVal = 0; 
  }
  arcPointsState.selectedMode = static_cast<ArcPointsMode>(modeVal);

  
  arcPointsState.tiltModeEnabled = preset.tiltModeEnabled ? true : false;
  arcPointsState.selectedField = 0;

  Serial.println("Arc Points Settings initialized safely.");
}

void drawArcPointsSettingsScreen() {
  if (!g_display) return;
  
  
  if (currentMode != MODE_ARC_POINTS_SETTINGS) {
    return;
  }
  
  Adafruit_SSD1306* display = static_cast<Adafruit_SSD1306*>(g_display);
  display->clearDisplay();
  
  
  uiHeader(display);
  display->setTextSize(1);
  display->setTextColor(WHITE);
  drawCN(display, 5, 0, "弹道点");
  
  
  
  int scrollOffset = 0;
  if (ARC_POINTS_TOTAL_ITEMS > ARC_POINTS_ITEMS_PER_PAGE) {
    if (arcPointsState.selectedField >= ARC_POINTS_ITEMS_PER_PAGE) {
      scrollOffset = arcPointsState.selectedField - ARC_POINTS_ITEMS_PER_PAGE + 1;
      if (scrollOffset > ARC_POINTS_TOTAL_ITEMS - ARC_POINTS_ITEMS_PER_PAGE) {
        scrollOffset = ARC_POINTS_TOTAL_ITEMS - ARC_POINTS_ITEMS_PER_PAGE;
      }
    }
  }
  
  
  int startIdx = scrollOffset;
  int endIdx = min(startIdx + ARC_POINTS_ITEMS_PER_PAGE, ARC_POINTS_TOTAL_ITEMS);
  
  
  display->setTextSize(1);
  
  
  int startY = 16;
  int lineHeight = 16;
  
  for (int i = startIdx; i < endIdx; i++) {
    int y = startY + (i - startIdx) * lineHeight;
    
    
    if (i == arcPointsState.selectedField) {
      uiSelectTarget(y);
      (display)->setTextColor(WHITE);
    } else {
      display->setTextColor(WHITE);
    }
    
    if (i == 0) {
      
      drawCN(display, 8, y, "显示模式:");
      
      
      int modeIdx = static_cast<int>(arcPointsState.selectedMode);
      if (modeIdx < 0 || modeIdx > 2) modeIdx = 0;
      
      // 值紧跟标签左对齐，反白条贴合「标签 + 值」总宽
      const char* modeName = displayModeNames[modeIdx];
      const int vx = 8 + textWidthCN("显示模式:") + 4;
      uiRollText(display, 7, vx, y, modeName, false);
      if (i == arcPointsState.selectedField) uiSelectWidth(vx + textWidthCN(modeName) + 8);
      
    } else if (i == 1) {
      
      drawCN(display, 8, y, "倾斜模式:");
      
      
      const char* tiltName = arcPointsState.tiltModeEnabled ? "开" : "关";
      const int vx = 8 + textWidthCN("倾斜模式:") + 4;
      uiRollText(display, 8, vx, y, tiltName, false);
      if (i == arcPointsState.selectedField) uiSelectWidth(vx + textWidthCN(tiltName) + 8);
      
    } else if (i == 2) {
      
      drawCN(display, 8, y, "保存退出");
      if (i == arcPointsState.selectedField) uiSelectWidth(8 + textWidthCN("保存退出") + 8);
    }
  }
  
  uiDisplay(display);
}

void handleArcPointsSettingsInput() {
  if (!g_display) return;
  
  
  
  bool btnUp    = isButtonRepeat(BTN_INDEX_UP);
  bool btnDown  = isButtonRepeat(BTN_INDEX_DOWN);
  bool btnLeft  = isButtonRepeat(BTN_INDEX_LEFT);
  bool btnRight = isButtonRepeat(BTN_INDEX_RIGHT);
  bool btnEnter = uiConfirmClicked();
  
  bool needRedraw = false;
  
  
  if (btnUp) {
    if (arcPointsState.selectedField > 0) {
      arcPointsState.selectedField--;
      needRedraw = true;
    }
  }
  
  if (btnDown) {
    if (arcPointsState.selectedField < ARC_POINTS_TOTAL_ITEMS - 1) {
      arcPointsState.selectedField++;
      needRedraw = true;
    }
  }
  
  
  if (btnLeft) {
    if (arcPointsState.selectedField == 0) {
      if (arcPointsState.selectedMode > ARC_POINTS_SOLID) {
        arcPointsState.selectedMode = static_cast<ArcPointsMode>(arcPointsState.selectedMode - 1);
        needRedraw = true;
      }
    } 
    
    else if (arcPointsState.selectedField == 1) {
      if (arcPointsState.tiltModeEnabled == true) {
        arcPointsState.tiltModeEnabled = false;
        needRedraw = true;
      }
    }
  }
  
  
  if (btnRight) {
    if (arcPointsState.selectedField == 0) {
      if (arcPointsState.selectedMode < ARC_POINTS_OFF) {
        arcPointsState.selectedMode = static_cast<ArcPointsMode>(arcPointsState.selectedMode + 1);
        needRedraw = true;
      }
    } 
    
    else if (arcPointsState.selectedField == 1) {
      if (arcPointsState.tiltModeEnabled == false) {
        arcPointsState.tiltModeEnabled = true;
        needRedraw = true;
      }
    }
  }
  
  
  if (btnEnter) {
    if (arcPointsState.selectedField == 2) {
      PresetData preset;
      loadPresetData(presetManagerState.selectedPreset, preset);
      preset.arcPointState = arcPointsState.selectedMode;
      preset.tiltModeEnabled = arcPointsState.tiltModeEnabled;
      savePresetData(presetManagerState.selectedPreset, preset);
      
      leaveSettingsPage();
      return;
    }
  }
  
  if (needRedraw) {
    drawArcPointsSettingsScreen();
  }
}
