#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>

#include "system_init.h"
#include "button_handler.h"
#include "menu_system.h"
#include "wind_compensation.h"
#include "bullet_velocity.h"
#include "crosshair_settings.h"
#include "arc_points_settings.h"
#include "sensor_calibration.h"
#include "ammo_count.h"
#include "preset_manager.h"
#include "range_finder.h"
#include "ballistic_calc.h"
#include "eeprom_manager.h"
#include "main_display.h"
#include "ballistic_calibration.h"
#include "mount_angle_offset.h"
#include "compass_settings.h"
#include "power_management.h"
#include "ammo_type_settings.h"
#include "display_settings.h"
#include "self_test.h"
#include "ui_anim.h"
#include "ui_wipe.h"




void setup() {
  initSystem();
  uiAnimInit();          // 初始化动画时钟与弹簧状态（避免首帧 dt 巨大）
  initPowerManagement();
}

// 主显示双击确认：进入主菜单列表（沿用原版操作）
static void startMenuWipe() {
  currentMode = MODE_MENU;
  showMainMenu();
}

// 按当前模式重绘整页（供渐隐转场/ toast 刷新使用；uiDisplay 在转场期间静默）
void uiRedrawCurrent() {
  switch (currentMode) {
    case MODE_MAIN_DISPLAY:        drawMainDisplay(); break;
    case MODE_MENU:                drawMenu(); break;
    case MODE_CROSSHAIR_SETTINGS:  drawCrosshairSettingsScreen(); break;
    case MODE_ARC_POINTS_SETTINGS: drawArcPointsSettingsScreen(); break;
    case MODE_SENSOR_CALIBRATION:  drawSensorCalibrationScreen(); break;
    case MODE_AMMO_COUNT:          drawAmmoCountScreen(); break;
    case MODE_PRESET_MANAGER:      drawPresetManagerScreen(); break;
    case MODE_RANGE_FINDER:        drawRangeFinderScreen(); break;
    case MODE_BALLISTIC_CALIBRATION:
      if (ballisticState.calibrationMode == CALIB_MODE_ADJUSTING) drawCalibrationAdjustScreen();
      else drawBallisticCalibrationScreen();
      break;
    case MODE_MOUNT_ANGLE:         drawMountAngleOffsetScreen(); break;
    case MODE_COMPASS:             drawCompassMenu(); break;
    case MODE_AMMO_TYPE:           drawAmmoTypeSettingsScreen(); break;
    case MODE_DISPLAY_SETTINGS:    drawDisplaySettingsScreen(); break;
    case MODE_SELF_TEST:           drawSelfTestScreen(); break;
    case MODE_WIND_COMP:           drawWindCompensationScreen(); break;
    case MODE_BULLET_VELOCITY:     drawBulletVelocityScreen(); break;
    default: break;
  }
}

void loop() {
  static bool wasWiping = false;
  if (uiWipeActive()) {
    wasWiping = true;
    uiWipeUpdate(static_cast<Adafruit_SSD1306*>(g_display));
    delay(10);
    return;
  }
  if (wasWiping) {
    wasWiping = false;
    // 先采样一次再丢弃：把转场期间按下/松开的物理边沿同步掉，避免转场后第一帧误触发
    updateButtons();
    clearButtonEvents();
  }

  if (currentMode == MODE_MAIN_DISPLAY) {  
    if (!updatePowerManagement()) {
      
      delay(100);
      return;
    }
  }
  
  updateButtons();
  uiAnimTick();
  
  if (!g_display) {
    currentMode = MODE_MAIN_DISPLAY;
    delay(10);
    return;
  }
  
  if (currentMode == MODE_MENU) {
    handleMenuNavigation();
  } else if (currentMode == MODE_WIND_COMP) {
    handleWindCompensationInput();
  } else if (currentMode == MODE_BULLET_VELOCITY) {
    handleBulletVelocityInput();
  } else if (currentMode == MODE_CROSSHAIR_SETTINGS) {
    handleCrosshairSettingsInput();
  } else if (currentMode == MODE_ARC_POINTS_SETTINGS) {
    handleArcPointsSettingsInput();
  } else if (currentMode == MODE_SENSOR_CALIBRATION) {
    handleSensorCalibrationInput();
  } else if (currentMode == MODE_AMMO_COUNT) {
    handleAmmoCountInput();
  } else if (currentMode == MODE_PRESET_MANAGER) {
    handlePresetManagerInput();
  } else if (currentMode == MODE_RANGE_FINDER) {
    handleRangeFinderInput();
  } else if (currentMode == MODE_BALLISTIC_CALIBRATION) {
    handleBallisticCalibrationInput();
  } else if (currentMode == MODE_MOUNT_ANGLE) {
    handleMountAngleOffsetInput();
  } else if (currentMode == MODE_COMPASS) {
    handleCompassNavigation();
  } else if (currentMode == MODE_AMMO_TYPE) {
    handleAmmoTypeSettingsInput();
  } else if (currentMode == MODE_DISPLAY_SETTINGS) {
    handleDisplaySettingsInput();
  } else if (currentMode == MODE_SELF_TEST) {
    handleSelfTestInput();
  } else if (currentMode == MODE_MAIN_DISPLAY) {
    // 双击确认键：带「盖子」转场进入菜单
    static unsigned long lastEnterMs = 0;
    if (isButtonPressed(BTN_INDEX_ENTER)) {
      const unsigned long now = millis();
      if (lastEnterMs != 0 && now - lastEnterMs < 350) {
        lastEnterMs = 0;
        startMenuWipe();
        return;
      }
      lastEnterMs = now;
    }

    handleMainDisplayInput();
    drawMainDisplay();
  }
  
  // 页面动画（选框移动/按下/越界回弹）未收敛时持续重绘当前页
  if (uiAnimBusy()) {
    if (currentMode == MODE_MENU) {
      drawMenu();
    } else if (currentMode != MODE_MAIN_DISPLAY) {
      uiRedrawCurrent();
    }
  }
  
  delay(10);
}