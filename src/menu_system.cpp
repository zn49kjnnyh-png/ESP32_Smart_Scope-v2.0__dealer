#include "menu_system.h"
#include "ui_anim.h"
#include "ui_wipe.h"
#include <Adafruit_SSD1306.h>
#include "button_handler.h"
#include "cjk_text.h"


#include "crosshair_settings.h"
#include "arc_points_settings.h"
#include "sensor_calibration.h"
#include "ammo_count.h"
#include "preset_manager.h"
#include "range_finder.h"
#include "eeprom_manager.h"
#include "main_display.h"
#include "mount_angle_offset.h"
#include "ammo_type_settings.h"
#include "display_settings.h"
#include "self_test.h"

void* g_display = nullptr;

MenuState menuStack[MAX_SUBMENU_DEPTH];
int stackDepth = 0;
SystemMode currentMode = MODE_MAIN_DISPLAY;

MenuItem exitConfirmItems[] = {
  {"否", returnToMainMenu, NULL, 0},
  {"是", exitToMainDisplay, NULL, 0}
};

// 设置页统一退出：回到主菜单列表（沿用原版行为）
void leaveSettingsPage() {
  currentMode = MODE_MENU;
  drawMenu();
}

MenuItem mainMenuItems[] = {
  {"准星设置", crosshairSettings, NULL, 0},
  {"弹道点设置", arcPointsSettings, NULL, 0},
  {"传感器校准", sensorCalibration, NULL, 0},
  {"弹药计数", ammoCount, NULL, 0},
  {"预设管理", presetManager, NULL, 0},
  {"测距仪", rangeFinder, NULL, 0},
  {"弹道校准", ballisticCalibration, NULL, 0},
  {"弹种设置", ammoTypeSettings, NULL, 0},
  {"显示设置", displaySettings, NULL, 0},
  {"安装角度", mountAngleOffset, NULL, 0},
  {"电子罗盘", compassSettings, NULL, 0},
  
  
  {"系统自检", selfTest, NULL, 0},
  {"退出", NULL, exitConfirmItems, 2}
};

void initMenuSystem() {
  stackDepth = 0;
  currentMode = MODE_MAIN_DISPLAY;
}

void checkStartupMode() {
  bool enterPressed = (digitalRead(BTN_ENTER) == LOW);
  Adafruit_SSD1306* d = static_cast<Adafruit_SSD1306*>(g_display);

  if (enterPressed) {
    currentMode = MODE_MENU;
    Serial.println("Enter key pressed at startup - Entering Menu Mode");

    // 进入主菜单：logo 盖板转场（自检页 → 菜单）
    static uint8_t frameFrom[SCREEN_WIDTH / 8 * SCREEN_HEIGHT];
    static uint8_t frameMode[SCREEN_WIDTH / 8 * SCREEN_HEIGHT];
    const bool canWipe = (d && d->getBuffer());
    if (canWipe) memcpy(frameFrom, d->getBuffer(), sizeof(frameFrom));

    if (canWipe) uiWipeSuppress(true);
    showMainMenu();
    if (canWipe) uiWipeSuppress(false);

    if (canWipe) {
      memcpy(frameMode, d->getBuffer(), sizeof(frameMode));
      uiWipeBegin(frameFrom, frameMode);
      uiWipeRunBlocking(d);
    }
  } else {
    currentMode = MODE_MAIN_DISPLAY;
    Serial.println("Enter key not pressed at startup - Entering Main Display Mode");
    drawMainDisplay();   // 进入主显示：直接切，不做 logo 转场
  }

  delay(300);
}

void initMenu(MenuItem* menu, int count) {
  if (stackDepth < MAX_SUBMENU_DEPTH) {
    menuStack[stackDepth].currentMenu = menu;
    menuStack[stackDepth].itemCount = count;
    menuStack[stackDepth].selectedIndex = 0;
    menuStack[stackDepth].scrollOffset = 0;
    stackDepth++;
  }
}

void showMainMenu() {
  stackDepth = 0;
  initMenu(mainMenuItems, (int)(sizeof(mainMenuItems) / sizeof(mainMenuItems[0])));
  drawMenu();
}

void showExitConfirmMenu() {
  initMenu(exitConfirmItems, 2);
  drawMenu();
}

void drawMenu() {
  if (!g_display) return;
  
  if (currentMode != MODE_MENU) {
    return;
  }
  
  Adafruit_SSD1306* display = static_cast<Adafruit_SSD1306*>(g_display);
  display->clearDisplay();
  
  MenuState& current = menuStack[stackDepth - 1];
  
  int startIdx = current.scrollOffset;
  int endIdx = min(startIdx + ITEMS_PER_PAGE, current.itemCount);
  
  display->setTextColor(WHITE);
  display->setTextSize(1);
  
  for (int i = startIdx; i < endIdx; i++) {
    int y = 16 + (i - startIdx) * 16 + uiListOffset();
    if (y < 16) continue;   // 越界上移的行整行隐藏，避免被页头切出半截字
    
    if (i == current.selectedIndex) {
      uiSelectTarget(y);
      uiSelectWidth(8 + textWidthCN(current.currentMenu[i].text) + 8);  // 反白条贴合文字宽度
    }
    display->setTextColor(WHITE);
    
    // 文字统一左端顶格（选中行不再右移），选中态靠反白条 + 反色标识
    drawCN(display, 8, y, current.currentMenu[i].text);
    
    if (current.currentMenu[i].submenu != NULL) {
      drawCN(display, SCREEN_WIDTH - 24, y, ">>");
    }
  }
  
  // 页头最后画：越界滚动的行先画，再整条擦掉，等于把列表裁在 y=16 以下
  display->fillRect(0, 0, SCREEN_WIDTH, 16, BLACK);
  uiHeader(display);
  display->setTextSize(1);
  display->setTextColor(WHITE);
  if (stackDepth == 1) {
    drawCN(display, 5, 0, "主菜单");
  } else if (stackDepth == 2 && current.currentMenu == exitConfirmItems) {
    drawCN(display, 5, 0, "确认退出");
  }
  
  if (current.itemCount > ITEMS_PER_PAGE) {
    if (startIdx > 0) {
      drawCN(display, SCREEN_WIDTH - 6, 0, "^");
    }
    if (endIdx < current.itemCount) {
      drawCN(display, SCREEN_WIDTH - 6, 48, "v");
    }
    // 上下箭头之间：滚动进度条
    uiScrollbar(display, SCREEN_WIDTH - 4, 17, 30, startIdx, ITEMS_PER_PAGE, current.itemCount);
  }
  
  uiDisplay(display);
}

void handleMenuNavigation() {
  MenuState& current = menuStack[stackDepth - 1];
  bool needRedraw = false;
  
  if (isButtonRepeat(BTN_INDEX_UP)) {
    if (current.selectedIndex == 0) uiListBoundary(-1); else uiListBoundary(0);
    if (current.selectedIndex > 0) {
      current.selectedIndex--;
      if (current.selectedIndex < current.scrollOffset) {
        current.scrollOffset = current.selectedIndex;
      }
      needRedraw = true;
    }
  }
  
  if (isButtonRepeat(BTN_INDEX_DOWN)) {
    if (current.selectedIndex >= current.itemCount - 1) uiListBoundary(1); else uiListBoundary(0);
    if (current.selectedIndex < current.itemCount - 1) {
      current.selectedIndex++;
      if (current.selectedIndex >= current.scrollOffset + ITEMS_PER_PAGE) {
        current.scrollOffset = current.selectedIndex - ITEMS_PER_PAGE + 1;
      }
      needRedraw = true;
    }
  }
  
  // 左键不再作为“返回上级/退出”使用（页面退出统一走各页的「退出/保存退出」项）
  
  // Press 只做视觉反馈，Release 才执行（lilt 风格）
  if (uiConfirmClicked()) {
    MenuItem& item = current.currentMenu[current.selectedIndex];
    if (item.submenu != NULL) {
      enterSubmenu(&item);
    } else if (item.callback != NULL) {
      executeCallback(&item);   // 回调通常已切换模式并重绘
    }
    return;
  }
  
  // 松开方向键后回弹归零
  if (!isButtonDown(BTN_INDEX_UP) && !isButtonDown(BTN_INDEX_DOWN)) {
    uiListBoundary(0);
  }

  if (needRedraw) {
    drawMenu();
  }
}

void enterSubmenu(MenuItem* item) {
  initMenu(item->submenu, item->itemCount);
  drawMenu();
}

void goBack() {
  if (stackDepth > 1) {
    stackDepth--;
    drawMenu();
  }
}

void executeCallback(MenuItem* item) {
  if (item->callback != NULL) {
    item->callback();
  }
}

void crosshairSettings() {
  currentMode = MODE_CROSSHAIR_SETTINGS;
  
  PresetData preset;
  loadPresetData(presetManagerState.selectedPreset, preset);
  crosshairState.selectedType = static_cast<CrosshairType>(preset.crosshairType);
  
  if (crosshairState.selectedType < CROSSHAIR_SIMPLE || crosshairState.selectedType > CROSSHAIR_RING_DOT) {
    crosshairState.selectedType = CROSSHAIR_SIMPLE;
  }
  
  
  crosshairState.selectedField = 0; 
  
  drawCrosshairSettingsScreen();
}

/*

void windCompensation() {
  Serial.println("Wind Compensation selected");
  currentMode = MODE_WIND_COMP;
  
  PresetData preset;
  loadPresetData(presetManagerState.selectedPreset, preset);
  windState.speed = preset.windSpeed;
  windState.direction = preset.windDirection;
  
  windState.selectedField = WIND_FIELD_SPEED;
  drawWindCompensationScreen();
}
*/

/*

void bulletVelocity() {
  Serial.println("Bullet Velocity selected");
  currentMode = MODE_BULLET_VELOCITY;
  
  PresetData preset;
  loadPresetData(presetManagerState.selectedPreset, preset);
  bulletVelocityState.velocity = static_cast<int>(preset.bulletVelocity);
  
  bulletVelocityState.selectedField = BULLET_VELOCITY_FIELD_VALUE;
  drawBulletVelocityScreen();
}
*/

void selfTest() {
  Serial.println("Self test selected");
  currentMode = MODE_SELF_TEST;
  runSelfTest();
  drawSelfTestScreen();
}

void displaySettings() {
  Serial.println("Display settings selected");
  currentMode = MODE_DISPLAY_SETTINGS;
  initDisplaySettingsPage();
  drawDisplaySettingsScreen();
}

void ammoTypeSettings() {
  Serial.println("Ammo type settings selected");
  currentMode = MODE_AMMO_TYPE;
  initAmmoTypeSettings();
  drawAmmoTypeSettingsScreen();
}

void arcPointsSettings() {
  currentMode = MODE_ARC_POINTS_SETTINGS;
  
  
  initArcPointsSettings();
  
  drawArcPointsSettingsScreen();
}

void sensorCalibration() {
  Serial.println("Sensor Calibration selected");
  currentMode = MODE_SENSOR_CALIBRATION;
  initSensorCalibration();
  drawSensorCalibrationScreen();
}

void ammoCount() {
  currentMode = MODE_AMMO_COUNT;
  
  PresetData preset;
  loadPresetData(presetManagerState.selectedPreset, preset);
  ammoCountState.capacity = preset.ammoCount;
  
  ammoCountState.selectedField = AMMO_FIELD_CAPACITY;
  drawAmmoCountScreen();
}

void presetManager() {
  currentMode = MODE_PRESET_MANAGER;
  presetManagerState.selectedField = PRESET_FIELD_PRESET1;
  drawPresetManagerScreen();
}

void rangeFinder() {
  Serial.println("Range Finder selected");
  currentMode = MODE_RANGE_FINDER;
  
  PresetData preset;
  loadPresetData(presetManagerState.selectedPreset, preset);
  rangeFinderState.selectedMode = static_cast<RangeFinderMode>(preset.rangeMode);
  
  if (rangeFinderState.selectedMode < RANGE_MODE_SINGLE || rangeFinderState.selectedMode > RANGE_MODE_CONTINUOUS) {
    rangeFinderState.selectedMode = RANGE_MODE_SINGLE;
  }
  
  rangeFinderState.selectedField = static_cast<int>(rangeFinderState.selectedMode);
  if (rangeFinderState.selectedField < 0 || rangeFinderState.selectedField >= 2) {
    rangeFinderState.selectedField = 0;
  }
  
  drawRangeFinderScreen();
}

void ballisticCalibration() {
  Serial.println("Ballistic Calibration selected");
  currentMode = MODE_BALLISTIC_CALIBRATION;
  initBallisticCalibration();
  drawBallisticCalibrationScreen();
}

void mountAngleSettings() {
  currentMode = MODE_MOUNT_ANGLE;
  
  PresetData preset;
  loadPresetData(presetManagerState.selectedPreset, preset);

}

void exitToMainDisplay() {
  currentMode = MODE_MAIN_DISPLAY;
  drawMainDisplay();
}

void returnToMainMenu() {
  if (stackDepth > 1) {
    stackDepth--;
  }
  currentMode = MODE_MENU;
  drawMenu();
}
