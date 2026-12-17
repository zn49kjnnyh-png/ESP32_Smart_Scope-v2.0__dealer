#include "sensor_calibration.h"
#include "ui_anim.h"
#include <Adafruit_SSD1306.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include "button_handler.h"
#include "cjk_text.h"
#include "attitude.h"
#include "menu_system.h"
#include "eeprom_manager.h"
#include "config.h"


const int CALIBRATION_SAMPLES = MPU6050_CALIBRATION_SAMPLES;  
const int CALIBRATION_DELAY = MPU6050_CALIBRATION_DELAY;     


extern Adafruit_MPU6050 mpu;


SensorCalibrationState sensorCalibState = {SENSOR_FIELD_GYROSCOPE, false, 0};

void initSensorCalibration() {
  sensorCalibState.selectedField = SENSOR_FIELD_GYROSCOPE;
  sensorCalibState.isCalibrating = false;
  sensorCalibState.calibrationProgress = 0;
}

void drawSensorCalibrationScreen() {
  if (!g_display) return;
  
  
  if (currentMode != MODE_SENSOR_CALIBRATION) {
    return;
  }
  
  Adafruit_SSD1306* display = static_cast<Adafruit_SSD1306*>(g_display);
  display->clearDisplay();
  
  
  uiHeader(display);
  display->setTextSize(1);
  display->setTextColor(WHITE);
  drawCN(display, 5, 0, "传感器校准");
  
  
  int y = 16;
  
  
  bool isGyroSelected = (sensorCalibState.selectedField == SENSOR_FIELD_GYROSCOPE);
  if (isGyroSelected) {
    uiSelectTarget(y);
    (display)->setTextColor(WHITE);
  } else {
    display->setTextColor(WHITE);
  }
  
  drawCN(display, 6, y, "陀螺仪");
  
  
  if (cachedMPUCalibrationData.isCalibrated && !sensorCalibState.isCalibrating) {
    if (isGyroSelected) {
      display->setTextColor(BLACK);  
    } else {
      display->setTextColor(WHITE);  
    }
    drawCN(display, SCREEN_WIDTH - 34, y, "[OK]");
    if (isGyroSelected) uiSelectWidth((SCREEN_WIDTH - 34) + textWidthCN("[OK]") + 8);
  } else if (isGyroSelected) {
    uiSelectWidth(6 + textWidthCN("陀螺仪") + 8);
  }
  
  
  y = 32;
  display->setTextColor(WHITE);
  if (sensorCalibState.isCalibrating) {
    char progressStr[24];
    snprintf(progressStr, sizeof(progressStr), "校准中 %d%%", sensorCalibState.calibrationProgress);
    drawCN(display, 6, y, progressStr);
    
    int progressWidth = (SCREEN_WIDTH - 12) * sensorCalibState.calibrationProgress / 100;
    if (progressWidth > 0) {
      display->fillRect(6, y + 15, progressWidth, 1, WHITE);
    }
  } else if (cachedMPUCalibrationData.isCalibrated) {
    drawCN(display, 6, y, "校准完成");
  } else {
    drawCN(display, 6, y, "请保持静止!");
  }
  
  
  int saveY = 48;
  if (sensorCalibState.selectedField == SENSOR_FIELD_SAVE) {
    uiSelectTarget(saveY);
    (display)->setTextColor(WHITE);
  } else {
    display->setTextColor(WHITE);
  }
  drawCN(display, 6, saveY, "保存退出");
  if (sensorCalibState.selectedField == SENSOR_FIELD_SAVE) uiSelectWidth(6 + textWidthCN("保存退出") + 8);
  
  uiDisplay(display);
}


void performGyroCalibration() {
  Serial.println("Starting real Gyroscope and Accelerometer Calibration...");
  
  
  float gyroSumX = 0.0f, gyroSumY = 0.0f, gyroSumZ = 0.0f;
  float accelSumX = 0.0f, accelSumY = 0.0f, accelSumZ = 0.0f;
  
  
  for (int i = 0; i < CALIBRATION_SAMPLES; i++) {
    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);
    
    
    gyroSumX += g.gyro.x;
    gyroSumY += g.gyro.y;
    gyroSumZ += g.gyro.z;
    
    
    accelSumX += a.acceleration.x;
    accelSumY += a.acceleration.y;
    accelSumZ += a.acceleration.z;
    
    
    sensorCalibState.calibrationProgress = (i + 1) * 100 / CALIBRATION_SAMPLES;
    drawSensorCalibrationScreen();
    
    delay(CALIBRATION_DELAY);
  }
  
  
  float gyroOffsetX = gyroSumX / CALIBRATION_SAMPLES;
  float gyroOffsetY = gyroSumY / CALIBRATION_SAMPLES;
  float gyroOffsetZ = gyroSumZ / CALIBRATION_SAMPLES;
  
  float accelOffsetX = accelSumX / CALIBRATION_SAMPLES;
  float accelOffsetY = accelSumY / CALIBRATION_SAMPLES;
  float accelOffsetZ = accelSumZ / CALIBRATION_SAMPLES;
  
  
  
  
  
  
  
  
  
  
  
  
  
  accelOffsetZ -= 9.81f;
  
  
  
  sensors_event_t currentA, currentG, currentTemp;
  mpu.getEvent(&currentA, &currentG, &currentTemp);
  
  
  if (!isnan(currentA.acceleration.y) && !isnan(currentA.acceleration.z) &&
      !(fabs(currentA.acceleration.y) < 0.01f && fabs(currentA.acceleration.z) < 0.01f)) {
    
    
    float currentAccelY = -currentA.acceleration.y;
    float currentAccelZ = -currentA.acceleration.z;
    if (fabs(currentAccelZ) < 0.01f) {
      currentAccelZ = (currentAccelZ >= 0) ? 0.01f : -0.01f;
    }
    float currentPitch = atan2(currentAccelY, currentAccelZ);
    
    
    float pitchAngleOffset = currentPitch;
    
    
    cachedMPUCalibrationData.isCalibrated = true;
    cachedMPUCalibrationData.gyroOffsetX = gyroOffsetX;
    cachedMPUCalibrationData.gyroOffsetY = gyroOffsetY;
    cachedMPUCalibrationData.gyroOffsetZ = gyroOffsetZ;
    cachedMPUCalibrationData.accelOffsetX = accelOffsetX;
    cachedMPUCalibrationData.accelOffsetY = accelOffsetY;
    cachedMPUCalibrationData.accelOffsetZ = accelOffsetZ;
    cachedMPUCalibrationData.pitchAngleOffset = pitchAngleOffset;
  } else {
    
    cachedMPUCalibrationData.isCalibrated = true;
    cachedMPUCalibrationData.gyroOffsetX = gyroOffsetX;
    cachedMPUCalibrationData.gyroOffsetY = gyroOffsetY;
    cachedMPUCalibrationData.gyroOffsetZ = gyroOffsetZ;
    cachedMPUCalibrationData.accelOffsetX = accelOffsetX;
    cachedMPUCalibrationData.accelOffsetY = accelOffsetY;
    cachedMPUCalibrationData.accelOffsetZ = accelOffsetZ;
    cachedMPUCalibrationData.pitchAngleOffset = 0.0f;
  }
  
  
  saveMPU6050Calibration(cachedMPUCalibrationData);
  attitudeReset();
  
  Serial.println("Gyroscope and Accelerometer Calibration Completed!");
  Serial.print("Gyro Offsets: X="); Serial.print(gyroOffsetX);
  Serial.print(", Y="); Serial.print(gyroOffsetY);
  Serial.print(", Z="); Serial.println(gyroOffsetZ);
  Serial.print("Accel Offsets: X="); Serial.print(accelOffsetX);
  Serial.print(", Y="); Serial.print(accelOffsetY);
  Serial.print(", Z="); Serial.println(accelOffsetZ);
  Serial.print("Pitch Angle Offset (rad): "); Serial.println(cachedMPUCalibrationData.pitchAngleOffset);
  
  sensorCalibState.isCalibrating = false;
  sensorCalibState.calibrationProgress = 100;
}

void handleSensorCalibrationInput() {
  if (!g_display) return;
  
  bool needRedraw = false;
  
  
  if (isButtonRepeat(BTN_INDEX_UP)) {
    if (sensorCalibState.selectedField > 0) {
      sensorCalibState.selectedField--;
      needRedraw = true;
    }
  }
  
  
  if (isButtonRepeat(BTN_INDEX_DOWN)) {
    if (sensorCalibState.selectedField < SENSOR_FIELD_COUNT - 1) {
      sensorCalibState.selectedField++;
      needRedraw = true;
    }
  }
  
  
  if (uiConfirmClicked()) {
    if (sensorCalibState.selectedField == SENSOR_FIELD_GYROSCOPE) {
      
      sensorCalibState.isCalibrating = true;
      sensorCalibState.calibrationProgress = 0;
      Serial.println("Starting Gyroscope Calibration...");
      needRedraw = true;
      
      
      performGyroCalibration();
      
    } else if (sensorCalibState.selectedField == SENSOR_FIELD_SAVE) {
      
      Serial.println("Sensor Calibration Settings Saved");
      leaveSettingsPage();
      return;
    }
  }
  
  if (needRedraw) {
    drawSensorCalibrationScreen();
  }
}