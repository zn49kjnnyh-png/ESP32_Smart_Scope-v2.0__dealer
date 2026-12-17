#include "ballistic_calibration.h"
#include "ui_anim.h"
#include <Adafruit_SSD1306.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include "button_handler.h"
#include "menu_system.h"
#include "eeprom_manager.h"
#include "preset_manager.h"
#include <cmath>
#include "cjk_text.h"
#include "ammo_type.h"
#include "quick_zero.h"
#include "range_finder.h"


extern PresetManagerState presetManagerState;
extern Adafruit_MPU6050 mpu;
extern MPU6050CalibrationData cachedMPUCalibrationData;
extern void* g_display;
extern SystemMode currentMode;

BallisticCalibrationState ballisticState;

void initBallisticCalibration() {
  ballisticState.selectedField = BALLISTIC_FIELD_CALIBRATION;
  ballisticState.currentPoint = CALIB_POINT_5M;
  ballisticState.calibrationMode = CALIB_MODE_MENU;
  
  
  for (int i = 0; i < 3; i++) {
    ballisticState.pointRecorded[i] = false;
    ballisticState.tempPixelOffsets[i] = 0;
  }
  
  
  PresetData currentPreset;
  loadPresetData(presetManagerState.selectedPreset, currentPreset);
  
  
  ballisticState.result = currentPreset.ballisticCalib;
  
  if (isFoamMode()) {
    const FoamCalibData& fc = getFoamCalib(presetManagerState.selectedPreset);
    ballisticState.result.pixelOffset5m = fc.px5;
    ballisticState.result.pixelOffset10m = fc.px10;
    ballisticState.result.pixelOffset15m = fc.px15;
    ballisticState.result.calibratedPoints = fc.points;
    ballisticState.result.isCalibrated = fc.isCalibrated;
  }
  
  
  if (!ballisticState.result.isCalibrated) {
    ballisticState.result.pixelOffset5m = 0;
    ballisticState.result.pixelOffset10m = 0;
    ballisticState.result.pixelOffset15m = 0;
    ballisticState.result.calibratedPoints = 0;
    ballisticState.result.checksum = 0;
  }
  
  ballisticState.calibrationComplete = false;
  
  
  ballisticState.centerX = SCREEN_WIDTH / 2;
  ballisticState.centerY = SCREEN_HEIGHT / 2;
  ballisticState.impactX = ballisticState.centerX;
  ballisticState.impactY = ballisticState.centerY;
}



float pixelToDropHeight(int pixelY, float distance) {
  
  int centerY = SCREEN_HEIGHT / 2;
  int deltaY = pixelY - centerY;
  
  
  float angleRadians = (float)deltaY / DROP_POINT_PX_PER_RADIAN;
  float dropHeight = distance * tan(angleRadians);
  
  return dropHeight;
}


bool calculateBallisticCoefficients() {
  
  return true;
}


void drawCalibrationAdjustScreen() {
  if (!g_display) return;
  
  Adafruit_SSD1306* display = static_cast<Adafruit_SSD1306*>(g_display);
  display->clearDisplay();
  
  
  float distances[] = {5.0f, 10.0f, 15.0f};
  float currentDistance = distances[ballisticState.currentPoint];
  
  
  display->setTextSize(1);
  display->setTextColor(WHITE);
  char title[28];
  snprintf(title, sizeof(title), "%s校准 %dm", isFoamMode() ? "软弹" : "水弹", (int)currentDistance);
  drawCN(display, 5, 0, title);
  
  
  int centerX = ballisticState.centerX;
  int centerY = ballisticState.centerY;
  
  
  display->drawLine(centerX - 5, centerY, centerX + 5, centerY, WHITE);
  display->drawLine(centerX, centerY - 5, centerX, centerY + 5, WHITE);
  
  
  int impactX = ballisticState.impactX;
  int impactY = ballisticState.impactY;
  display->fillRect(impactX - 1, impactY - 1, 3, 3, WHITE);
  
  
  int deltaX = impactX - centerX;
  int deltaY = impactY - centerY;
  char offsetInfo[30];
  snprintf(offsetInfo, sizeof(offsetInfo), "X:%d Y:%d", deltaX, deltaY);
  drawCN(display, 5, SCREEN_HEIGHT - 16, offsetInfo);
  
  uiSelectSuppress(true);   // 调整子屏无菜单列表，抑制选框
  uiDisplay(display);
}


void handleCalibrationAdjustInput() {
  bool needRedraw = false;
  
  
  if (isButtonPressed(BTN_INDEX_UP)) {
    if (ballisticState.impactY > 0) {
      ballisticState.impactY--;
      needRedraw = true;
    }
  }
  if (isButtonPressed(BTN_INDEX_DOWN)) {
    if (ballisticState.impactY < SCREEN_HEIGHT - 1) {
      ballisticState.impactY++;
      needRedraw = true;
    }
  }
  
  
  if (isButtonPressed(BTN_INDEX_ENTER)) {
    
    ballisticState.tempPixelOffsets[ballisticState.currentPoint] = ballisticState.impactY - ballisticState.centerY;
    ballisticState.pointRecorded[ballisticState.currentPoint] = true;
    
    
    if (ballisticState.currentPoint < CALIB_POINT_COUNT - 1) {
      ballisticState.currentPoint++;
      
      ballisticState.impactX = ballisticState.centerX;
      ballisticState.impactY = ballisticState.centerY;
      needRedraw = true;
    } else {
      
      ballisticState.result.pixelOffset5m = ballisticState.tempPixelOffsets[0];
      ballisticState.result.pixelOffset10m = ballisticState.tempPixelOffsets[1];
      ballisticState.result.pixelOffset15m = ballisticState.tempPixelOffsets[2];
      ballisticState.result.isCalibrated = true;
      ballisticState.result.calibratedPoints = 3;
      
      
      uint32_t sum = 0;
      sum += ballisticState.result.pixelOffset5m;
      sum += ballisticState.result.pixelOffset10m;
      sum += ballisticState.result.pixelOffset15m;
      ballisticState.result.checksum = (uint16_t)(sum & 0xFFFF);
      
      
      if (isFoamMode()) {
        FoamCalibData fc;
        fc.px5 = (int16_t)ballisticState.result.pixelOffset5m;
        fc.px10 = (int16_t)ballisticState.result.pixelOffset10m;
        fc.px15 = (int16_t)ballisticState.result.pixelOffset15m;
        fc.points = 3;
        fc.isCalibrated = true;
        setFoamCalib(presetManagerState.selectedPreset, fc);
      } else {
        PresetData currentPreset;
        loadPresetData(presetManagerState.selectedPreset, currentPreset);
        currentPreset.ballisticCalib = ballisticState.result;
        savePresetData(presetManagerState.selectedPreset, currentPreset);
      }
      
      ballisticState.calibrationComplete = true;
      ballisticState.calibrationMode = CALIB_MODE_MENU;
      
      currentMode = MODE_BALLISTIC_CALIBRATION;
      drawBallisticCalibrationScreen();
      return;
    }
  }
  
  if (needRedraw) {
    drawCalibrationAdjustScreen();
  }
}


static const int kCalibFieldOrder[3] = {
    BALLISTIC_FIELD_CALIBRATION,
    BALLISTIC_FIELD_QUICK_ZERO,
    BALLISTIC_FIELD_EXIT,
};

static float quickZeroRefDistance = 0.0f;

static int calibOrderIndex(int field) {
  for (int i = 0; i < 3; i++) {
    if (kCalibFieldOrder[i] == field) return i;
  }
  return 0;
}

void drawBallisticCalibrationScreen() {
  if (!g_display) return;

  if (ballisticState.calibrationMode == CALIB_MODE_ADJUSTING) {
    drawCalibrationAdjustScreen();
    return;
  }

  if (currentMode != MODE_BALLISTIC_CALIBRATION) {
    return;
  }

  Adafruit_SSD1306* display = static_cast<Adafruit_SSD1306*>(g_display);
  display->clearDisplay();

  uiHeader(display);
  display->setTextSize(1);
  display->setTextColor(WHITE);
  drawCN(display, 5, 0, "弹道校准");
  drawCN(display, SCREEN_WIDTH - 22, 0, isFoamMode() ? "软" : "水");

  const QuickZeroData& qz = getQuickZero(presetManagerState.selectedPreset);

  if (ballisticState.calibrationComplete) {
    display->setTextColor(WHITE);
    drawCN(display, 8, 16, "校准完成");
    drawCN(display, 8, 32, "退出");
    uiSelectReset(32);       // 状态刚切换：选框瞬时落在「退出」行，不走跨行弹簧拉伸
    uiDisplay(display);
    return;
  }

  for (int i = 0; i < 3; i++) {
    int field = kCalibFieldOrder[i];
    int y = 16 + i * 16;

    if (ballisticState.selectedField == field) {
      uiSelectTarget(y);
      (display)->setTextColor(WHITE);
    } else {
      display->setTextColor(WHITE);
    }

    if (field == BALLISTIC_FIELD_CALIBRATION) {
      drawCN(display, 8, y, "校准");
      if (ballisticState.selectedField == field) uiSelectWidth(8 + textWidthCN("校准") + 8);
    } else if (field == BALLISTIC_FIELD_QUICK_ZERO) {
      drawCN(display, 8, y, "快速归零");
      drawCN(display, SCREEN_WIDTH - 24, y, qz.enabled ? "开" : "关");
      if (ballisticState.selectedField == field) uiSelectWidth(8 + textWidthCN("快速归零") + 8);
    } else {
      drawCN(display, 8, y, "退出");
      if (ballisticState.selectedField == field) uiSelectWidth(8 + textWidthCN("退出") + 8);
    }
  }

  uiDisplay(display);
}

static void drawQuickZeroAdjustScreen() {
  if (!g_display) return;

  Adafruit_SSD1306* display = static_cast<Adafruit_SSD1306*>(g_display);
  display->clearDisplay();

  char title[26];
  snprintf(title, sizeof(title), "快速归零 %.1fm", quickZeroRefDistance);
  drawCN(display, 5, 0, title);

  int centerX = ballisticState.centerX;
  int centerY = ballisticState.centerY;

  display->drawLine(centerX - 5, centerY, centerX + 5, centerY, WHITE);
  display->drawLine(centerX, centerY - 5, centerX, centerY + 5, WHITE);

  display->fillRect(ballisticState.impactX - 1, ballisticState.impactY - 1, 3, 3, WHITE);

  char offsetInfo[30];
  snprintf(offsetInfo, sizeof(offsetInfo), "X:%d Y:%d",
           ballisticState.impactX - centerX, ballisticState.impactY - centerY);
  drawCN(display, 5, SCREEN_HEIGHT - 16, offsetInfo);

  uiSelectSuppress(true);   // 快速归零调整子屏无菜单列表，抑制选框
  uiDisplay(display);
}

static void startQuickZero(bool prefillMeasured) {
  quickZeroRefDistance = rangeFinderState.distance;
  ballisticState.calibrationMode = CALIB_MODE_QUICK_ZERO;
  ballisticState.centerX = SCREEN_WIDTH / 2;
  ballisticState.centerY = SCREEN_HEIGHT / 2;
  ballisticState.impactX = ballisticState.centerX;
  ballisticState.impactY = ballisticState.centerY;

  // 已有记录时先摆到上次的位置，便于微调
  const QuickZeroData& qz = getQuickZero(presetManagerState.selectedPreset);
  if (!prefillMeasured && (qz.pxY != 0 || qz.pxX != 0)) {
    ballisticState.impactX = ballisticState.centerX + qz.pxX;
    ballisticState.impactY = ballisticState.centerY + qz.pxY;
  }
  drawQuickZeroAdjustScreen();
}

static void handleQuickZeroAdjustInput() {
  bool needRedraw = false;

  if (isButtonPressed(BTN_INDEX_UP) && ballisticState.impactY > 0) {
    ballisticState.impactY--;
    needRedraw = true;
  }
  if (isButtonPressed(BTN_INDEX_DOWN) && ballisticState.impactY < SCREEN_HEIGHT - 1) {
    ballisticState.impactY++;
    needRedraw = true;
  }
  if (isButtonPressed(BTN_INDEX_LEFT) && ballisticState.impactX > 0) {
    ballisticState.impactX--;
    needRedraw = true;
  }
  if (isButtonPressed(BTN_INDEX_RIGHT) && ballisticState.impactX < SCREEN_WIDTH - 1) {
    ballisticState.impactX++;
    needRedraw = true;
  }

  if (isButtonPressed(BTN_INDEX_ENTER)) {
    QuickZeroData qz;
    qz.enabled = true;
    qz.pxY = (int16_t)(ballisticState.impactY - ballisticState.centerY);
    qz.pxX = (int16_t)(ballisticState.impactX - ballisticState.centerX);
    qz.refDistance = quickZeroRefDistance;
    setQuickZero(presetManagerState.selectedPreset, qz);

    Serial.printf("QuickZero saved: X=%d Y=%d @%.1fm\n", qz.pxX, qz.pxY, qz.refDistance);

    ballisticState.calibrationMode = CALIB_MODE_MENU;
    ballisticState.selectedField = BALLISTIC_FIELD_QUICK_ZERO;
    drawBallisticCalibrationScreen();
    return;
  }

  if (needRedraw) {
    drawQuickZeroAdjustScreen();
  }
}

void handleBallisticCalibrationInput() {
  if (!g_display) return;

  if (ballisticState.calibrationMode == CALIB_MODE_ADJUSTING) {
    handleCalibrationAdjustInput();
    return;
  }
  if (ballisticState.calibrationMode == CALIB_MODE_QUICK_ZERO) {
    handleQuickZeroAdjustInput();
    return;
  }

  bool needRedraw = false;

  if (ballisticState.calibrationComplete) {
    if (isButtonPressed(BTN_INDEX_ENTER) ||
        isButtonPressed(BTN_INDEX_RIGHT) || isButtonPressed(BTN_INDEX_UP) ||
        isButtonPressed(BTN_INDEX_DOWN)) {
      ballisticState.calibrationComplete = false;
      leaveSettingsPage();
    }
    return;
  }

  int orderIdx = calibOrderIndex(ballisticState.selectedField);

  if (isButtonPressed(BTN_INDEX_UP) && orderIdx > 0) {
    ballisticState.selectedField = kCalibFieldOrder[orderIdx - 1];
    needRedraw = true;
  }
  if (isButtonPressed(BTN_INDEX_DOWN) && orderIdx < 2) {
    ballisticState.selectedField = kCalibFieldOrder[orderIdx + 1];
    needRedraw = true;
  }

  // 快速归零开关：左右键即时切换并落盘
  if (ballisticState.selectedField == BALLISTIC_FIELD_QUICK_ZERO &&
      (isButtonPressed(BTN_INDEX_LEFT) || isButtonPressed(BTN_INDEX_RIGHT))) {
    QuickZeroData qz = getQuickZero(presetManagerState.selectedPreset);
    qz.enabled = !qz.enabled;
    setQuickZero(presetManagerState.selectedPreset, qz);
    Serial.printf("QuickZero %s\n", qz.enabled ? "enabled" : "disabled");
    needRedraw = true;
  }

  if (isButtonPressed(BTN_INDEX_ENTER)) {
    if (ballisticState.selectedField == BALLISTIC_FIELD_CALIBRATION) {
      ballisticState.calibrationMode = CALIB_MODE_ADJUSTING;
      ballisticState.currentPoint = CALIB_POINT_5M;
      ballisticState.impactX = ballisticState.centerX;
      ballisticState.impactY = ballisticState.centerY;
      drawCalibrationAdjustScreen();
      return;
    }
    if (ballisticState.selectedField == BALLISTIC_FIELD_QUICK_ZERO) {
      if (rangeFinderState.distance <= 0.5f) {
        // 没有有效测距：先用「测距仪」量一下再来
        Serial.println("QuickZero: no valid distance");
        currentMode = MODE_BALLISTIC_CALIBRATION;
        drawBallisticCalibrationScreen();
        return;
      }
      startQuickZero(false);
      return;
    }
    if (ballisticState.selectedField == BALLISTIC_FIELD_EXIT) {
      leaveSettingsPage();
      return;
    }
  }

  if (needRedraw) {
    drawBallisticCalibrationScreen();
  }
}
