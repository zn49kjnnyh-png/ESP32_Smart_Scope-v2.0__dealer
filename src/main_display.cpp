#include "main_display.h"
#include "ui_anim.h"
#include <Adafruit_SSD1306.h>
#include "menu_system.h"
#include "crosshair_settings.h"
#include "wind_compensation.h"
#include "range_finder.h"
#include "config.h"
#include "ballistic_calc.h"
#include "eeprom_manager.h"
#include "preset_manager.h"
#include "arc_points_settings.h"  
#include "ballistic_calibration.h"  
#include "compass_settings.h"  
#include <HardwareSerial.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include "system_init.h"  
#include <math.h>         
#include <stdlib.h>       
#include "ammo_type.h"
#include "ballistic_foam.h"
#include "quick_zero.h"
#include "attitude.h"


float getMedianPitch(float newPitch);
float getDeadzonePitch(float rawPitch);
float getMedianRoll(float newRoll);
float getDeadzoneRoll(float rawRoll);


extern Adafruit_MPU6050 mpu;
extern bool mpu6050Working;


extern MPU6050CalibrationData cachedMPUCalibrationData;


PresetData currentActivePreset;


extern HardwareSerial tofSerial;


unsigned long lastMeasurementTime = 0;


unsigned long lastBlinkTime = 0;
bool dropPointVisible = true;


float getIMUPitchForBallistics();


static float mainDisplayFilteredIMUPitch = 0.0f;


static float filteredDistance = 0.0f;
static float smoothDropPointX = 64.0f;  
static float smoothDropPointY = 32.0f;  



static unsigned long lastShotDetectionTime = 0;
static int consecutiveShotDetections = 0;
static unsigned long shotDetectionStartTime = 0;


float cachedIMUPitchForBallistics = 0.0f;


float cachedIMURollForBallistics = 0.0f;


static int currentStability = 0.0f;


#define STABILITY_WINDOW_SIZE 8
static float gyroXBuffer[STABILITY_WINDOW_SIZE] = {0.0f};
static float gyroYBuffer[STABILITY_WINDOW_SIZE] = {0.0f};
static float gyroZBuffer[STABILITY_WINDOW_SIZE] = {0.0f};
static float accelXBuffer[STABILITY_WINDOW_SIZE] = {0.0f};
static float accelYBuffer[STABILITY_WINDOW_SIZE] = {0.0f};
static float accelZBuffer[STABILITY_WINDOW_SIZE] = {0.0f};
static int stabilityBufferIndex = 0;
static unsigned long lastStabilityUpdateTime = 0;



int getCrosshairCenterX() {
    return SCREEN_WIDTH / 2 + currentActivePreset.mountAngleOffsetX;
}

int getCrosshairCenterY() {
    return SCREEN_HEIGHT / 2 + currentActivePreset.mountAngleOffset;
}


float calculateStandardDeviation(float* buffer, int size) {
    if (size <= 1) return 0.0f;
    
    
    float sum = 0.0f;
    for (int i = 0; i < size; i++) {
        sum += buffer[i];
    }
    float mean = sum / size;
    
    
    float varianceSum = 0.0f;
    for (int i = 0; i < size; i++) {
        float diff = buffer[i] - mean;
        varianceSum += diff * diff;
    }
    float variance = varianceSum / (size - 1); 
    
    return sqrt(variance);
}


void updateStabilityCalculation() {
    static unsigned long lastUpdate = 0;
    unsigned long currentTime = millis();
    
    
    if (currentTime - lastUpdate >= STABILITY_UPDATE_INTERVAL) {
        if (mpu6050Working) {
            sensors_event_t a, g, temp;
            mpu.getEvent(&a, &g, &temp);
            
            
            if (!isnan(a.acceleration.x) && !isnan(a.acceleration.y) && !isnan(a.acceleration.z) &&
                !isnan(g.gyro.x) && !isnan(g.gyro.y) && !isnan(g.gyro.z)) {
                
                
                int idx = stabilityBufferIndex % STABILITY_WINDOW_SIZE;
                gyroXBuffer[idx] = g.gyro.x;
                gyroYBuffer[idx] = g.gyro.y;
                gyroZBuffer[idx] = g.gyro.z;
                accelXBuffer[idx] = a.acceleration.x;
                accelYBuffer[idx] = a.acceleration.y;
                accelZBuffer[idx] = a.acceleration.z;
                stabilityBufferIndex++;
                
                
                if (stabilityBufferIndex >= STABILITY_WINDOW_SIZE) {
                    
                    float gyroStdX = calculateStandardDeviation(gyroXBuffer, STABILITY_WINDOW_SIZE);
                    float gyroStdY = calculateStandardDeviation(gyroYBuffer, STABILITY_WINDOW_SIZE);
                    float gyroStdZ = calculateStandardDeviation(gyroZBuffer, STABILITY_WINDOW_SIZE);
                    float accelStdX = calculateStandardDeviation(accelXBuffer, STABILITY_WINDOW_SIZE);
                    float accelStdY = calculateStandardDeviation(accelYBuffer, STABILITY_WINDOW_SIZE);
                    float accelStdZ = calculateStandardDeviation(accelZBuffer, STABILITY_WINDOW_SIZE);
                    
                    
                    
                    float maxGyroStd = fmax(fmax(gyroStdX, gyroStdY), gyroStdZ);
                    float maxAccelStd = fmax(fmax(accelStdX, accelStdY), accelStdZ);
                    
                    
                    currentStability = 0.7f * maxGyroStd + 0.3f * maxAccelStd;
                }
            }
        }
        lastUpdate = currentTime;
    }
}


float calculateMainDisplayAccelMagnitude(sensors_event_t& accelEvent) {
  float ax = accelEvent.acceleration.x;
  float ay = accelEvent.acceleration.y;
  float az = accelEvent.acceleration.z;
  return sqrt(ax * ax + ay * ay + az * az);
}


void updateIMUCache() {
  static unsigned long lastUpdateTime = 0;
  
  unsigned long currentTime = millis();
  if (currentTime - lastUpdateTime >= MAIN_DISPLAY_UPDATE_INTERVAL) {
    if (mpu6050Working) {
      sensors_event_t a, g, temp;
      mpu.getEvent(&a, &g, &temp);
      
      
      if (!isnan(a.acceleration.x) && !isnan(a.acceleration.y) && !isnan(a.acceleration.z) &&
          !(fabs(a.acceleration.x) < 0.01f && fabs(a.acceleration.y) < 0.01f && fabs(a.acceleration.z) < 0.01f)) {
        

        float accelY = a.acceleration.y;  
        float accelZ = a.acceleration.z;   
        if (fabs(accelZ) < 0.01f) {
          accelZ = (accelZ >= 0) ? 0.01f : -0.01f;
        }
        float rawPitch = atan2(accelY, accelZ);
        
        
        if (cachedMPUCalibrationData.isCalibrated && 
            !(fabs(a.acceleration.y) < 0.01f && fabs(a.acceleration.z) < 0.01f)) {
          
          float correctedAccelY = a.acceleration.y - cachedMPUCalibrationData.accelOffsetY;
          float correctedAccelZ = a.acceleration.z - cachedMPUCalibrationData.accelOffsetZ;
          
          if (!isnan(correctedAccelY) && !isnan(correctedAccelZ) && 
              fabs(correctedAccelZ) >= 0.01f) {
            rawPitch = atan2(correctedAccelY, correctedAccelZ);
          }
        }
        
        
        
        if (cachedMPUCalibrationData.isCalibrated) {
          rawPitch -= cachedMPUCalibrationData.pitchAngleOffset;
        }
        
        
        
        // pitch 的平滑改由 attitude 互补滤波完成（保留 rawPitch 作为加速度参考）
        
        
        
        
        float accelX = a.acceleration.x;
        float accelMagnitudeYZ = sqrt(accelY * accelY + accelZ * accelZ);
        if (accelMagnitudeYZ < 0.01f) {
          accelMagnitudeYZ = 0.01f;  
        }
        float rawRoll = atan2(-accelX, accelMagnitudeYZ);
        
        
        if (cachedMPUCalibrationData.isCalibrated && 
            !(fabs(a.acceleration.x) < 0.01f && fabs(a.acceleration.y) < 0.01f && fabs(a.acceleration.z) < 0.01f)) {
          float correctedAccelX = a.acceleration.x - cachedMPUCalibrationData.accelOffsetX;
          float correctedAccelY = a.acceleration.y - cachedMPUCalibrationData.accelOffsetY;
          float correctedAccelZ = a.acceleration.z - cachedMPUCalibrationData.accelOffsetZ;
          float correctedMagnitudeYZ = sqrt(correctedAccelY * correctedAccelY + correctedAccelZ * correctedAccelZ);
          
          if (!isnan(correctedAccelX) && !isnan(correctedMagnitudeYZ) && 
              correctedMagnitudeYZ >= 0.01f) {
            rawRoll = atan2(-correctedAccelX, correctedMagnitudeYZ);
          }
        }
        
        
        
        
        
        
        // 互补滤波：陀螺提供短期动态，加速度提供长期基准
        float gyroX = g.gyro.x;
        float gyroY = g.gyro.y;
        if (cachedMPUCalibrationData.isCalibrated) {
          gyroX -= cachedMPUCalibrationData.gyroOffsetX;
          gyroY -= cachedMPUCalibrationData.gyroOffsetY;
        }
        attitudeUpdate(rawPitch, rawRoll, gyroX, gyroY,
                       MAIN_DISPLAY_UPDATE_INTERVAL / 1000.0f);
        cachedIMUPitchForBallistics = getDeadzonePitch(attitudePitchRad());
        cachedIMURollForBallistics = getDeadzoneRoll(attitudeRollRad());

      }
    }
    lastUpdateTime = currentTime;
  }
}


bool detectShotAndDecrementAmmo() {
  
  unsigned long currentTime = millis();
  if (currentTime - lastShotDetectionTime < SHOT_DETECTION_COOLDOWN) {
    return false;
  }
  
  
  if (!mpu6050Working) {
    return false;
  }
  
  
  if (!currentActivePreset.shotDetectionEnabled) {
    return false; 
  }
  
  
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);
  
  
  if (isnan(a.acceleration.x) || isnan(a.acceleration.y) || isnan(a.acceleration.z)) {
    return false;
  }
  
  
  if (fabs(a.acceleration.x) < 0.01f && fabs(a.acceleration.y) < 0.01f && fabs(a.acceleration.z) < 0.01f) {
    return false;
  }
  
  
  float accelMagnitude = calculateMainDisplayAccelMagnitude(a);
  float vibrationLevel = fabs(accelMagnitude - 9.81f); 
  
  
  bool isVibrationDetected = vibrationLevel > currentActivePreset.shotVibrationThreshold;
  
  if (isVibrationDetected) {
    
    if (consecutiveShotDetections == 0) {
      shotDetectionStartTime = currentTime;
    }
    
    consecutiveShotDetections++;
    
    
    if (currentTime - shotDetectionStartTime > SHOT_DETECTION_WINDOW) {
      
      consecutiveShotDetections = 0;
      return false;
    }
    
    
    if (consecutiveShotDetections >= CONSECUTIVE_DETECTIONS_REQUIRED) {
      
      if (currentAmmoCount > 0) {
        currentAmmoCount--;
        lastShotDetectionTime = currentTime;
        consecutiveShotDetections = 0;
        
        return true;
      } else {
        
        consecutiveShotDetections = 0;
        return false;
      }
    }
  } else {
    
    if (currentTime - shotDetectionStartTime <= SHOT_DETECTION_WINDOW) {
      
      consecutiveShotDetections = 0;
    } else {
      
      consecutiveShotDetections = 0;
    }
  }
  
  return false;
}



void drawDropPoint(Adafruit_SSD1306* display, float distance) {
  if (distance <= 0.0f) {
    return; 
  }
  
  
  int crosshairCenterX = SCREEN_WIDTH / 2 + currentActivePreset.mountAngleOffsetX;
  int crosshairCenterY = SCREEN_HEIGHT / 2 + currentActivePreset.mountAngleOffset;
  
  
  int pixelOffsetY = 0;
  float pixelOffsetX = 0.0f;
  
  if (isFoamMode()) {
    
    FoamSolution foam = solveFoamBallistics(
      distance,
      currentActivePreset.bulletVelocity,
      getFoamMassG(),
      windState.speed,
      windState.direction
    );
    if (foam.isValid) {
      float modelPx = foam.pitchRad * FOAM_DROP_PX_PER_RADIAN;
      
      const FoamCalibData& fc = getFoamCalib(presetManagerState.selectedPreset);
      if (fc.isCalibrated) {
        const int16_t measured[3] = {fc.px5, fc.px10, fc.px15};
        modelPx = calibrateFoamPixels(distance, modelPx,
                                      currentActivePreset.bulletVelocity, getFoamMassG(),
                                      FOAM_DROP_PX_PER_RADIAN, measured);
      }
      pixelOffsetY = (int)lroundf(modelPx);
      pixelOffsetX = foam.yawRad * FOAM_DROP_PX_PER_RADIAN;
    } else {
      
      pixelOffsetY = calculateDropPointPixelOffset((int)distance, currentActivePreset.ballisticCalib);
      if (windState.speed > 0.5f && currentActivePreset.bulletVelocity > 0.0f) {
        BallisticResult result = calculateBallisticCorrection(
          distance,
          currentActivePreset.bulletVelocity,
          windState.speed,
          windState.direction,
          currentActivePreset.ballisticCalib
        );
        if (result.isValid) {
          pixelOffsetX = result.correctionYaw * DROP_POINT_PX_PER_RADIAN;
        }
      }
    }
  } else {
    
    pixelOffsetY = calculateDropPointPixelOffset((int)distance, currentActivePreset.ballisticCalib);
    if (windState.speed > 0.5f && currentActivePreset.bulletVelocity > 0.0f) {
      BallisticResult result = calculateBallisticCorrection(
        distance,
        currentActivePreset.bulletVelocity,
        windState.speed,
        windState.direction,
        currentActivePreset.ballisticCalib
      );
      if (result.isValid) {
        pixelOffsetX = result.correctionYaw * DROP_POINT_PX_PER_RADIAN;
      }
    }
  }
  
  
  if (currentActivePreset.tiltModeEnabled) {
    float currentIMURoll = cachedIMURollForBallistics;
    if (isnan(currentIMURoll)) {
      currentIMURoll = 0.0f;
    }
    if (TOF_ACTIVE == 50){
      currentIMURoll = - currentIMURoll;
    }
    float tiltCorrectionAngle = currentIMURoll * TILT_CORRECTION_SCALE;  
    float tiltPixelOffsetX = tiltCorrectionAngle * DROP_POINT_PX_PER_RADIAN;
    pixelOffsetX += tiltPixelOffsetX;
  }
  
  // 单点快速归零：整体零点平移（参考距离处对齐准星）
  const QuickZeroData& quickZero = getQuickZero(presetManagerState.selectedPreset);
  if (quickZero.enabled) {
    pixelOffsetY += quickZero.pxY;
    pixelOffsetX += quickZero.pxX;
  }
  
  if (isnan(pixelOffsetX)) {
    pixelOffsetX = 0.0f;
  }
  
  
  float maxYOffset = SCREEN_HEIGHT / 2.0f - 2;
  float maxXOffset = SCREEN_WIDTH / 2.0f - 2;
  
  if (pixelOffsetY < -maxYOffset) pixelOffsetY = -maxYOffset;
  if (pixelOffsetY > maxYOffset) pixelOffsetY = maxYOffset;
  if (pixelOffsetX < -maxXOffset) pixelOffsetX = -maxXOffset;
  if (pixelOffsetX > maxXOffset) pixelOffsetX = maxXOffset;
  
  
  float rawDropPointX = crosshairCenterX + pixelOffsetX;
  float rawDropPointY = crosshairCenterY + pixelOffsetY;  
  
  int dropPointX = (int)round(rawDropPointX);
  int dropPointY = (int)round(rawDropPointY);
  
  
  if (dropPointX < 0) dropPointX = 0;
  if (dropPointX >= SCREEN_WIDTH) dropPointX = SCREEN_WIDTH - 1;
  if (dropPointY < 0) dropPointY = 0;
  if (dropPointY >= SCREEN_HEIGHT) dropPointY = SCREEN_HEIGHT - 1;
  
  
  ArcPointsMode arcMode = static_cast<ArcPointsMode>(currentActivePreset.arcPointState);
  bool shouldBlink = (arcMode == ARC_POINTS_BLINKING);
  
  unsigned long currentTime = millis();
  if (shouldBlink) {
    if (currentTime - lastBlinkTime >= DROP_POINT_BLINK_INTERVAL) {
      dropPointVisible = !dropPointVisible;
      lastBlinkTime = currentTime;
    }
  } else {
    dropPointVisible = true;
    lastBlinkTime = currentTime;
  }
  
  if (dropPointVisible) {
    int size = 3;
    int startX = dropPointX - size / 2;
    int startY = dropPointY - size / 2;
    
    if (startX < 0) startX = 0;
    if (startY < 0) startY = 0;
    if (startX + size > SCREEN_WIDTH) startX = SCREEN_WIDTH - size;
    if (startY + size > SCREEN_HEIGHT) startY = SCREEN_HEIGHT - size;
    
    display->fillRect(startX, startY, size, size, WHITE);
  }
  
  
  if (pixelOffsetY < -8.0f) {
    int arrowX = SCREEN_WIDTH - 10;
    int arrowY = 10;
    display->drawLine(arrowX, arrowY + 3, arrowX, arrowY - 3, WHITE);
    display->drawLine(arrowX, arrowY - 3, arrowX - 2, arrowY - 1, WHITE);
    display->drawLine(arrowX, arrowY - 3, arrowX + 2, arrowY - 1, WHITE);
  } else if (pixelOffsetY > 8.0f) {
    int arrowX = SCREEN_WIDTH - 10;
    int arrowY = 10;
    display->drawLine(arrowX, arrowY - 3, arrowX, arrowY + 3, WHITE);
    display->drawLine(arrowX, arrowY + 3, arrowX - 2, arrowY + 1, WHITE);
    display->drawLine(arrowX, arrowY + 3, arrowX + 2, arrowY + 1, WHITE);
  }
}



int currentAmmoCount = 0;
int totalAmmoCapacity = 30;


void drawAmmoInfo(Adafruit_SSD1306* display) {
  display->setTextSize(1);
  display->setTextColor(WHITE);
  
  char ammoStr[10];
  sprintf(ammoStr, "%d/%d", currentAmmoCount, totalAmmoCapacity);
  
  
  int x = 2; 
  int y = SCREEN_HEIGHT - 10; 
  
  display->setCursor(x, y);
  display->print(ammoStr);
}


void drawStabilityWaveform(Adafruit_SSD1306* display) {
  
  
  
  
  float stabilityValue = currentStability;
  float maxExpectedStability = 0.1f; 
  
  
  if (stabilityValue > maxExpectedStability) {
    stabilityValue = maxExpectedStability;
  }
  
  
  float amplitude = (stabilityValue / maxExpectedStability) * 8.0f;
  
  
  int waveformWidth = 30; 
  int waveformHeight = 12; 
  int startX = SCREEN_WIDTH - waveformWidth - 2; 
  int centerY = SCREEN_HEIGHT - 8; 
  
  
  display->fillRect(startX - 2, centerY - waveformHeight/2 - 2, 
                   waveformWidth + 4, waveformHeight + 4, BLACK);
  
  
  display->drawLine(startX, centerY, startX + waveformWidth, centerY, WHITE);
  
  
  unsigned long currentTime = millis();
  float timeFactor = currentTime * 0.01f; 
  
  for (int i = 0; i < waveformWidth; i++) {
    float x = i;
    
    float baseWave = sin(timeFactor + x * 0.3f) * amplitude;
    float randomPerturbation = ((float)rand() / RAND_MAX - 0.5f) * amplitude * 0.3f;
    float y = baseWave + randomPerturbation;
    
    int pixelY = centerY - (int)y; 
    
    
    if (pixelY >= 0 && pixelY < SCREEN_HEIGHT) {
      display->drawPixel(startX + i, pixelY, WHITE);
    }
  }
  
  
  char statusChar = ' ';
  if (stabilityValue < 0.02f) {
    statusChar = 'S'; 
  } else if (stabilityValue < 0.05f) {
    statusChar = 'M'; 
  } else {
    statusChar = 'U'; 
  }
  
  display->setTextSize(1);
  display->setTextColor(WHITE);
  display->setCursor(startX - 8, centerY - 4);
  display->print(statusChar);
}


void initMainDisplay() {
  
  loadPresetData(presetManagerState.selectedPreset, currentActivePreset);
  
  
  if (currentActivePreset.tiltModeEnabled != true && currentActivePreset.tiltModeEnabled != false) {
    currentActivePreset.tiltModeEnabled = false; 
  }
  
  
  
  if (isnan(currentActivePreset.zeroOffset) || currentActivePreset.zeroOffset < 0.0f || currentActivePreset.zeroOffset >= 360.0f) {
    currentActivePreset.zeroOffset = 0.0f;  
  }
  
  
  totalAmmoCapacity = currentActivePreset.ammoCount;
  if (totalAmmoCapacity <= 0) {
    totalAmmoCapacity = 30; 
  }
  currentAmmoCount = totalAmmoCapacity; 
}


void drawWindDirectionArrow(Adafruit_SSD1306* display, int x, int y, float direction) {
  
  
  
  float arrowDirection = direction + 90.0f;
  
  while (arrowDirection >= 360.0f) arrowDirection -= 360.0f;
  while (arrowDirection < 0.0f) arrowDirection += 360.0f;
  
  
  float rad = arrowDirection * PI / 180.0;
  
  
  int arrowLength = 8;
  
  
  int endX = x + (int)(arrowLength * cos(rad));
  int endY = y + (int)(arrowLength * sin(rad));
  
  
  display->fillRect(x - 5, y - 5, 11, 11, BLACK);
  
  
  display->drawLine(x, y, endX, endY, WHITE);
  
  
  int headSize = 3;
  float headAngle1 = rad + 2.6; 
  float headAngle2 = rad - 2.6;
  
  int headX1 = endX + (int)(headSize * cos(headAngle1));
  int headY1 = endY + (int)(headSize * sin(headAngle1));
  int headX2 = endX + (int)(headSize * cos(headAngle2));
  int headY2 = endY + (int)(headSize * sin(headAngle2));
  
  display->drawLine(endX, endY, headX1, headY1, WHITE);
  display->drawLine(endX, endY, headX2, headY2, WHITE);
}


void drawDistanceInfo(Adafruit_SSD1306* display, float distance) {
  if (distance < 0.0f) return; 
  
  display->setTextSize(1);
  display->setTextColor(WHITE);
  
  char distanceStr[10];
  dtostrf(distance, 4, 1, distanceStr);
  strcat(distanceStr, "m");
  
  
  int textWidth = strlen(distanceStr) * 6; 
  int x = SCREEN_WIDTH - textWidth - 2; 
  int y = 10;   // 罗盘改为顶部圆点条 + 方位数字后，距离下移到第二行右侧
  
  display->setCursor(x, y);
  display->print(distanceStr);
}

void drawCompassHeading(Adafruit_SSD1306* display) {
  
  bool compassEnabled = false;
  if (&currentActivePreset.compassEnabled != nullptr) {
    compassEnabled = currentActivePreset.compassEnabled;
  } else {
    compassEnabled = false; 
  }
  
  if (!compassEnabled) {
    
    return;
  }
  
  
  float heading = getCurrentHeading();
  
  
  extern bool compass_initialized;  
  
  if (!compass_initialized) {
    
    currentActivePreset.compassEnabled = false;
    
    
    PresetData presetToSave;
    loadPresetData(presetManagerState.selectedPreset, presetToSave);
    presetToSave.compassEnabled = false;
    savePresetData(presetManagerState.selectedPreset, presetToSave);
    
    return;  
  }
  
  
  display->setTextSize(1);
  display->setTextColor(WHITE);

  // 顶部圆点罗盘：x=0..70、y=0..7，视野 ±35°（1 px/度），刻度用圆点、中央用圆点指针
  const int cx = 35;
  const int yMid = 4;

  for (int deg = 0; deg < 360; deg += 15) {
    float d = (float)deg - heading;
    while (d > 180.0f) d -= 360.0f;
    while (d < -180.0f) d += 360.0f;
    if (fabsf(d) > 34.0f) continue;
    const int x = cx + (int)lroundf(d);
    if (x < 1 || x > 69) continue;
    const bool major = (deg % 90 == 0);
    if (major) display->fillRect(x, yMid - 1, 2, 3, WHITE);   // 长刻度：2×3 短竖块
    else       display->fillRect(x, yMid, 1, 1, WHITE);       // 短刻度：单点
  }

  // 中央圆点指针
  display->fillRect(cx - 1, yMid - 1, 3, 3, WHITE);

  // 方位数字（右对齐到右上角）
  char headBuf[10];
  snprintf(headBuf, sizeof(headBuf), "%.1f\xF7", heading);
  const int hw = (int)strlen(headBuf) * 6;
  display->setCursor(SCREEN_WIDTH - hw - 2, 0);
  display->print(headBuf);
}

void drawMainDisplay() {
  if (!g_display) return;
  
  
  updateIMUCache();
  
  
  updateStabilityCalculation();

  // 抖动强度归一化到 0~1（currentStability 以 0.1 为满量程），供动态准星使用
  {
    float s = currentStability / 0.1f;
    if (s < 0.0f) s = 0.0f;
    if (s > 1.0f) s = 1.0f;
    g_crosshairShakeNorm = s;
  }

  Adafruit_SSD1306* display = static_cast<Adafruit_SSD1306*>(g_display);
  display->clearDisplay();
  
  
  
  drawCompassHeading(display);
  
  
  display->setTextSize(1); 
  display->setTextColor(WHITE);
  display->setCursor(2, 10);
  
  
  
  display->setCursor(2, 10); 
  char presetStr[10];
  int presetNum = presetManagerState.selectedPreset + 1; 
  if (presetNum >= 1 && presetNum <= 3) {
    sprintf(presetStr, "set %d", presetNum);
  } else {
    strcpy(presetStr, "set -"); 
  }
  display->print(presetStr);
  
  
  
  int crosshairCenterX = SCREEN_WIDTH / 2 + currentActivePreset.mountAngleOffsetX;
  int crosshairCenterY = SCREEN_HEIGHT / 2 + currentActivePreset.mountAngleOffset;
  
  
  bool hasValidDistance = false;
  float displayDistance = rangeFinderState.distance;
  
  if (rangeFinderState.selectedMode == RANGE_MODE_SINGLE || 
      rangeFinderState.selectedMode == RANGE_MODE_CONTINUOUS) {
    drawDistanceInfo(display, displayDistance);
    
    if (displayDistance > 0.5f) { 
      hasValidDistance = true;
    }
  }
  
  
  if (hasValidDistance) {
    
    drawDropPoint(display, displayDistance);
  } else {
    
    int size = 3;
    int startX = crosshairCenterX - size / 2;
    int startY = crosshairCenterY - size / 2;
    
    if (startX < 0) startX = 0;
    if (startY < 0) startY = 0;
    if (startX + size > SCREEN_WIDTH) startX = SCREEN_WIDTH - size;
    if (startY + size > SCREEN_HEIGHT) startY = SCREEN_HEIGHT - size;
    
    display->fillRect(startX, startY, size, size, WHITE);
  }
  

  
  
  drawCrosshair(crosshairCenterX, crosshairCenterY, crosshairState.selectedType);
  
  
  
  drawAmmoInfo(display);
  
  
  // 动态准星已用十字线开合表达抖动，右下角波形不再重复显示
  if (crosshairState.selectedType != CROSSHAIR_DYNAMIC) {
    drawStabilityWaveform(display);
  }
  
  uiDisplay(display);
}

void handleMainDisplayInput() {
  
  if (rangeFinderState.selectedMode == RANGE_MODE_CONTINUOUS) {
    unsigned long currentTime = millis();
    
    if (currentTime - lastMeasurementTime >= 100) {
      float measuredDistance = readTOFDistance(); 
      
      if (measuredDistance >= 0.0f) {
        rangeFinderState.distance = measuredDistance;
        lastMeasurementTime = currentTime;
      }
      
      else {
        lastMeasurementTime = currentTime;
      }
    }
  }
  
  
  if (rangeFinderState.selectedMode == RANGE_MODE_SINGLE) {
    static bool downButtonPressed = false;
    static unsigned long lastDownButtonTime = 0;
    const unsigned long DOWN_BUTTON_DEBOUNCE = 50;
    
    if (digitalRead(BTN_DOWN) == LOW) {
      unsigned long currentTime = millis();
      if (currentTime - lastDownButtonTime > DOWN_BUTTON_DEBOUNCE) {
        downButtonPressed = true;
        lastDownButtonTime = currentTime;
      }
    } else {
      downButtonPressed = false;
    }
    
    if (downButtonPressed) {
      float measuredDistance = readTOFDistance();
      if (measuredDistance >= 0.0f) {
        rangeFinderState.distance = measuredDistance;
        downButtonPressed = false;
      }
    }
  }

  
  if (digitalRead(BTN_UP) == LOW) {
    unsigned long currentTime = millis();
    static unsigned long lastReloadTime = 0;
    const unsigned long RELOAD_DEBOUNCE = 200; 
    
    if (currentTime - lastReloadTime > RELOAD_DEBOUNCE) {
      
      currentAmmoCount = totalAmmoCapacity;
      lastReloadTime = currentTime;
    }
  }
  
  
  detectShotAndDecrementAmmo();
}


static float medianPitchBuffer[5] = {0.0f};


#define PITCH_HYSTERESIS_DEADZONE_DEG 0.15f


float getMedianPitch(float newPitch) {
    
    medianPitchBuffer[0] = medianPitchBuffer[1];
    medianPitchBuffer[1] = medianPitchBuffer[2];
    medianPitchBuffer[2] = medianPitchBuffer[3];
    medianPitchBuffer[3] = medianPitchBuffer[4];
    medianPitchBuffer[4] = newPitch;
    
    
    float sorted[5];
    for (int i = 0; i < 5; i++) {
        sorted[i] = medianPitchBuffer[i];
    }
    
    
    for (int i = 0; i < 4; i++) {
        for (int j = i + 1; j < 5; j++) {
            if (sorted[i] > sorted[j]) {
                float tmp = sorted[i];
                sorted[i] = sorted[j];
                sorted[j] = tmp;
            }
        }
    }
    
    return sorted[2]; 
}


float getDeadzonePitch(float rawPitch) {
    const float DEADZONE = PITCH_HYSTERESIS_DEADZONE_DEG * PI / 180.0f; 
    
    if (rawPitch > DEADZONE) {
        return rawPitch - DEADZONE;
    } else if (rawPitch < -DEADZONE) {
        return rawPitch + DEADZONE;
    } else {
        return 0.0f; 
    }
}


static float medianRollBuffer[5] = {0.0f};

float getMedianRoll(float newRoll) {
    
    medianRollBuffer[0] = medianRollBuffer[1];
    medianRollBuffer[1] = medianRollBuffer[2];
    medianRollBuffer[2] = medianRollBuffer[3];
    medianRollBuffer[3] = medianRollBuffer[4];
    medianRollBuffer[4] = newRoll;
    
    
    float sorted[5];
    for (int i = 0; i < 5; i++) {
        sorted[i] = medianRollBuffer[i];
    }
    
    
    for (int i = 0; i < 4; i++) {
        for (int j = i + 1; j < 5; j++) {
            if (sorted[i] > sorted[j]) {
                float tmp = sorted[i];
                sorted[i] = sorted[j];
                sorted[j] = tmp;
            }
        }
    }
    
    return sorted[2]; 
}


#define ROLL_HYSTERESIS_DEADZONE_DEG 0.15f

float getDeadzoneRoll(float rawRoll) {
    const float DEADZONE = ROLL_HYSTERESIS_DEADZONE_DEG * PI / 180.0f; 
    
    if (rawRoll > DEADZONE) {
        return rawRoll - DEADZONE;
    } else if (rawRoll < -DEADZONE) {
        return rawRoll + DEADZONE;
    } else {
        return 0.0f; 
    }
}