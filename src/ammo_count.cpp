#include "ammo_count.h"
#include "ui_anim.h"
#include "ui_roll.h"
#include "config.h"
#include <Adafruit_SSD1306.h>
#include "button_handler.h"
#include "menu_system.h"
#include "eeprom_manager.h"
#include "preset_manager.h"
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include "system_init.h"
#include "cjk_text.h"


extern Adafruit_MPU6050 mpu;
extern bool mpu6050Working;


AmmoCountState ammoCountState = {30, 0, SHOT_IDLE, 0, 0, SHOT_DETECTION_THRESHOLD}; 

void initAmmoCount() {
  
  PresetData preset;
  loadPresetData(presetManagerState.selectedPreset, preset);
  ammoCountState.capacity = preset.ammoCount;
  ammoCountState.selectedField = AMMO_FIELD_CAPACITY; 
  ammoCountState.shotState = SHOT_IDLE;
  ammoCountState.vibrationThreshold = preset.shotVibrationThreshold;
  
  
  ammoCountState.maxVibrationDetected = 0.0f;
  ammoCountState.lastSamplingTime = 0;
  ammoCountState.currentSamplingMax = 0.0f;
  ammoCountState.hasValidDetection = false;
}


float calculateAccelerationMagnitude(sensors_event_t& accelEvent) {
  float ax = accelEvent.acceleration.x;
  float ay = accelEvent.acceleration.y;
  float az = accelEvent.acceleration.z;
  return sqrt(ax * ax + ay * ay + az * az);
}



float sampleVibrationInWindow() {
  if (!mpu6050Working) {
    return 0.0f;
  }
  
  unsigned long startTime = millis();
  float maxVibration = 0.0f;
  int sampleCount = 0;
  
  
  while (millis() - startTime < SHOT_SAMPLING_WINDOW) {
    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);
    
    if (!isnan(a.acceleration.x) && !isnan(a.acceleration.y) && !isnan(a.acceleration.z)) {
      
      if (fabs(a.acceleration.x) > 0.01f || fabs(a.acceleration.y) > 0.01f || fabs(a.acceleration.z) > 0.01f) {
        float accelMagnitude = calculateAccelerationMagnitude(a);
        float vibrationLevel = fabs(accelMagnitude - 9.81f);
        
        if (vibrationLevel > maxVibration) {
          maxVibration = vibrationLevel;
        }
        sampleCount++;
      }
    }
    
    
    delay(2);
  }
  
  return maxVibration;
}

void drawAmmoCountScreen() {
  if (!g_display) return;
  
  
  if (currentMode != MODE_AMMO_COUNT) {
    return;
  }
  
  Adafruit_SSD1306* display = static_cast<Adafruit_SSD1306*>(g_display);
  display->clearDisplay();
  
  
  uiHeader(display);
  display->setTextSize(1);
  display->setTextColor(WHITE);
  drawCN(display, 5, 0, "弹药计数");
  
  display->setTextSize(1);
  
  
  int y = 16;
  if (ammoCountState.selectedField == AMMO_FIELD_CAPACITY) {
    uiSelectTarget(y);
    (display)->setTextColor(WHITE);
  } else {
    display->setTextColor(WHITE);
  }
  drawCN(display, 6, y, "容量:");
  char capacityStr[10];
  itoa(ammoCountState.capacity, capacityStr, 10);
  const int capVx = 6 + textWidthCN("容量:") + 4;
  uiRollText(display, 5, capVx, y, capacityStr, false);
  if (ammoCountState.selectedField == AMMO_FIELD_CAPACITY) uiSelectWidth(capVx + textWidthCN(capacityStr) + 8);
  
  
  y = 32;
  if (ammoCountState.selectedField == AMMO_FIELD_SHOT_DETECTION) {
    uiSelectTarget(y);
    (display)->setTextColor(WHITE);
  } else {
    display->setTextColor(WHITE);
  }
  drawCN(display, 6, y, "检测:");
  
  
  char statusStr[20];
  switch (ammoCountState.shotState) {
    case SHOT_IDLE:
      if (ammoCountState.hasValidDetection) {
        strcpy(statusStr, "正常");
      } else {
        strcpy(statusStr, "待机");
      }
      break;
    case SHOT_DETECTING:
      strcpy(statusStr, "检测中");
      break;
    case SHOT_DETECTED:
      strcpy(statusStr, "正常");
      break;
    default:
      strcpy(statusStr, "未知");
      break;
  }
  const int detVx = 6 + textWidthCN("检测:") + 4;
  uiRollText(display, 6, detVx, y, statusStr, false);
  if (ammoCountState.selectedField == AMMO_FIELD_SHOT_DETECTION) uiSelectWidth(detVx + textWidthCN(statusStr) + 8);
  
  
  y = 48;
  if (ammoCountState.selectedField == AMMO_FIELD_SAVE) {
    uiSelectTarget(y);
    (display)->setTextColor(WHITE);
  } else {
    display->setTextColor(WHITE);
  }
  drawCN(display, 6, y, "保存退出");
  if (ammoCountState.selectedField == AMMO_FIELD_SAVE) uiSelectWidth(6 + textWidthCN("保存退出") + 8);
  
  uiDisplay(display);
}

void handleAmmoCountInput() {
  if (!g_display) return;
  
  bool needRedraw = false;
  unsigned long currentTime = millis();
  
  
  if (ammoCountState.shotState == SHOT_DETECTING) {
    
    if (currentTime - ammoCountState.detectionStartTime > SHOT_DETECTION_WINDOW) {
      
      ammoCountState.shotState = SHOT_DETECTED;
      ammoCountState.hasValidDetection = (ammoCountState.maxVibrationDetected > 0.0f);
      needRedraw = true;
    } else {
      
      if (currentTime - ammoCountState.lastSamplingTime >= SHOT_SAMPLING_WINDOW) {
        
        ammoCountState.lastSamplingTime = currentTime;
        
        
        if (ammoCountState.currentSamplingMax > ammoCountState.maxVibrationDetected) {
          ammoCountState.maxVibrationDetected = ammoCountState.currentSamplingMax;
        }
        
        
        ammoCountState.currentSamplingMax = 0.0f;
      }
      
      
      if (mpu6050Working) {
        sensors_event_t a, g, temp;
        mpu.getEvent(&a, &g, &temp);
        
        if (!isnan(a.acceleration.x) && !isnan(a.acceleration.y) && !isnan(a.acceleration.z)) {
          float accelMagnitude = calculateAccelerationMagnitude(a);
          float vibrationLevel = fabs(accelMagnitude - 9.81f);
          
          
          if (vibrationLevel > ammoCountState.currentSamplingMax) {
            ammoCountState.currentSamplingMax = vibrationLevel;
          }
        }
      }
    }
  }
  
  
  if (isButtonRepeat(BTN_INDEX_UP)) {
    if (ammoCountState.selectedField > 0) {
      ammoCountState.selectedField--;
      needRedraw = true;
    }
  }
  
  
  if (isButtonRepeat(BTN_INDEX_DOWN)) {
    if (ammoCountState.selectedField < AMMO_FIELD_COUNT - 1) {
      ammoCountState.selectedField++;
      needRedraw = true;
    }
  }
  
  
  if (ammoCountState.selectedField == AMMO_FIELD_CAPACITY) {
    
    const int step = uiAdjustStep();
    if (isButtonRepeat(BTN_INDEX_LEFT)) {
      if (ammoCountState.capacity > 1) {
        ammoCountState.capacity -= step;
        if (ammoCountState.capacity < 1) ammoCountState.capacity = 1;
        needRedraw = true;
      }
    }
    
    if (isButtonRepeat(BTN_INDEX_RIGHT)) {
      if (ammoCountState.capacity < 999) {
        ammoCountState.capacity += step;
        if (ammoCountState.capacity > 999) ammoCountState.capacity = 999;
        needRedraw = true;
      }
    }
  }
  
  
  if (uiConfirmClicked()) {
    if (ammoCountState.selectedField == AMMO_FIELD_SHOT_DETECTION) {
      
      if (ammoCountState.shotState == SHOT_IDLE || ammoCountState.shotState == SHOT_DETECTED) {
        
        ammoCountState.shotState = SHOT_DETECTING;
        ammoCountState.detectionStartTime = currentTime;
        ammoCountState.maxVibrationDetected = 0.0f;
        ammoCountState.lastSamplingTime = currentTime;
        ammoCountState.currentSamplingMax = 0.0f;
        ammoCountState.hasValidDetection = false;
        needRedraw = true;
        
      }
    } else if (ammoCountState.selectedField == AMMO_FIELD_SAVE) {
      
      PresetData preset;
      loadPresetData(presetManagerState.selectedPreset, preset);
      preset.ammoCount = ammoCountState.capacity;
      
      
      if (ammoCountState.shotState == SHOT_DETECTED && ammoCountState.hasValidDetection) {
        preset.shotDetectionEnabled = true;
        preset.shotVibrationThreshold = ammoCountState.maxVibrationDetected;
        preset.shotDetectionTime = ammoCountState.detectionStartTime;
      }
      
      savePresetData(presetManagerState.selectedPreset, preset);
      
      leaveSettingsPage();
      return;
    }
  }
  
  
  if (ammoCountState.shotState == SHOT_DETECTED) {
    if (currentTime - ammoCountState.detectionStartTime > SHOT_DETECTION_COOLDOWN) {
      ammoCountState.shotState = SHOT_IDLE;
      needRedraw = true;
    }
  }
  
  if (needRedraw) {
    drawAmmoCountScreen();
  }
}