#include "compass_settings.h"
#include "ui_anim.h"
#include "ui_roll.h"
#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_SSD1306.h>
#include "menu_system.h"
#include "eeprom_manager.h"
#include "config.h"
#include "button_handler.h"
#include <math.h>
#include "preset_manager.h"  
#include "system_init.h"     
#include "cjk_text.h"
#include "eeprom_manager.h"  

extern void* g_display;
extern SystemMode currentMode;
extern PresetManagerState presetManagerState;  
extern MPU6050CalibrationData cachedMPUCalibrationData;  


#define HMC5883L_ADDRESS 0x1E 


bool compass_initialized = false;


int16_t x_min = 32767, x_max = -32768;
int16_t y_min = 32767, y_max = -32768;
int16_t z_min = 32767, z_max = -32768;  
float x_offset = 0, y_offset = 0, z_offset = 0;  
bool is_calibrated = false;
unsigned long calibration_start_time = 0;
const unsigned long CALIBRATION_DURATION = 10000; 


const float SMOOTHING_FACTOR = 0.2f; 
float filtered_heading = 0.0f; 
bool first_reading = true; 


float current_heading = 0.0f;


CompassMenuState g_compassMenuState = COMPASS_MENU_DISPLAY_HEADING;
CompassCalibrationState g_compassCalibState = COMPASS_CALIB_IDLE;
unsigned long g_calibrationStartTime = 0;


int g_compassScrollOffset = 0;  
const int COMPASS_ITEMS_PER_PAGE = 3;  
const int COMPASS_TOTAL_ITEMS = 4;     


static bool lastEnterPressed = false;
static bool lastLeftPressed = false;
static bool lastRightPressed = false;
static bool lastUpPressed = false;
static bool lastDownPressed = false;


static PresetData cached_preset_data[3]; 
static bool preset_data_cached[3] = {false, false, false}; 
static unsigned long last_heading_read_time = 0;
static const unsigned long HEADING_READ_INTERVAL = 50; 


float getMpuPitchRadians() {
  if (!mpu6050Working) {
    return 0.0f;
  }
  
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);
  
  if (isnan(a.acceleration.y) || isnan(a.acceleration.z)) {
    return 0.0f;
  }
  
  
  
  float accelY = a.acceleration.y;
  float accelZ = -a.acceleration.z;  
  
  if (fabs(accelZ) < 0.01f) {
    accelZ = (accelZ >= 0) ? 0.01f : -0.01f;
  }
  
  float pitch = atan2(accelY, accelZ);
  
  
  if (cachedMPUCalibrationData.isCalibrated) {
    pitch -= cachedMPUCalibrationData.pitchAngleOffset;
  }
  
  return pitch;
}


float getMpuRollRadians() {
  if (!mpu6050Working) {
    return 0.0f;
  }
  
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);
  
  if (isnan(a.acceleration.x) || isnan(a.acceleration.z)) {
    return 0.0f;
  }
  
  
  
  float accelX = a.acceleration.x;
  float accelZ = -a.acceleration.z;  
  
  if (fabs(accelZ) < 0.01f) {
    accelZ = (accelZ >= 0) ? 0.01f : -0.01f;
  }
  
  float roll = atan2(accelX, accelZ);
  
  
  return roll;
}

void initCompass() {
  if (compass_initialized) return;
  
  
  Wire.begin(MPU6050_SDA, MPU6050_SCL);
  Wire.setClock(I2C_CLOCK_HZ);
  
  
  if (!mpu6050Working) {
    if (!mpu.begin()) {
      Serial.println("Failed to find MPU6050!");
    } else {
      mpu.setI2CBypass(true); 
      delay(100);
      mpu6050Working = true;
    }
  } else {
    mpu.setI2CBypass(true); 
    delay(100);
  }
  
  
  Wire.beginTransmission(HMC5883L_ADDRESS);
  Wire.write(0x02); 
  Wire.write(0x00); 
  if (Wire.endTransmission() != 0) {
    Serial.println("Failed to connect to HMC5883L!");
    compass_initialized = false;
    return;
  }
  
  compass_initialized = true;
  Serial.println("HMC5883L initialized successfully");
}

float getCurrentHeading() {
  unsigned long current_time = millis();
  
  int currentPresetIndex = presetManagerState.selectedPreset;
  
  
  if (currentPresetIndex >= 0 && currentPresetIndex < 3) {
    if (!preset_data_cached[currentPresetIndex]) {
      loadPresetData(currentPresetIndex, cached_preset_data[currentPresetIndex]);
      preset_data_cached[currentPresetIndex] = true;
    }
  } else {
    
    return filtered_heading;
  }
  
  
  PresetData& preset = cached_preset_data[currentPresetIndex];
  
  if (!preset.compassEnabled || !compass_initialized) {  
    initCompass();
    if (!preset.compassEnabled || !compass_initialized) return filtered_heading;
  }
  
  if (!compass_initialized) {
    initCompass();
    if (!compass_initialized) return filtered_heading;
  }
  
  
  if (current_time - last_heading_read_time < HEADING_READ_INTERVAL) {
    
    return filtered_heading;
  }
  
  last_heading_read_time = current_time;
  
  int16_t x, y, z;
  
  
  Wire.beginTransmission(HMC5883L_ADDRESS);
  Wire.write(0x03); 
  Wire.endTransmission();
  Wire.requestFrom(HMC5883L_ADDRESS, 6);
  
  if (Wire.available() >= 6) {
    uint8_t xha = Wire.read();
    uint8_t xla = Wire.read();
    uint8_t zha = Wire.read();
    uint8_t zla = Wire.read();
    uint8_t yha = Wire.read();
    uint8_t yla = Wire.read();
    
    x = (xha << 8) | xla;
    z = (zha << 8) | zla;
    y = (yha << 8) | yla;
    
    
    if (!is_calibrated && g_calibrationStartTime > 0) {
      if (millis() - g_calibrationStartTime < CALIBRATION_DURATION) {
        
        if (x < x_min) x_min = x;
        if (x > x_max) x_max = x;
        if (y < y_min) y_min = y;
        if (y > y_max) y_max = y;
        if (z < z_min) z_min = z;
        if (z > z_max) z_max = z;
      } else {
        
        x_offset = ((int32_t)x_max + x_min) / 2.0f;
        y_offset = ((int32_t)y_max + y_min) / 2.0f;
        z_offset = ((int32_t)z_max + z_min) / 2.0f;
        is_calibrated = true;
        g_compassCalibState = COMPASS_CALIB_COMPLETED;
        g_calibrationStartTime = 0;
      }
    }
    
    
    float cal_x = x - x_offset;
    float cal_y = y - y_offset;
    float cal_z = z - z_offset;
    
    
    float pitch = getMpuPitchRadians(); 
    float roll = getMpuRollRadians();
    
    
    float cosRoll = cos(roll);
    float sinRoll = sin(roll);
    float cosPitch = cos(pitch);
    float sinPitch = sin(pitch);
    
    
    float xH = cal_x * cosPitch + cal_z * sinPitch;
    float yH = cal_x * sinRoll * sinPitch + cal_y * cosRoll - cal_z * sinRoll * cosPitch;
    
    
    
    float heading = atan2(yH, xH);
    float headingDegrees = heading * 180.0f / M_PI;
    
    
    if (headingDegrees < 0) {
      headingDegrees += 360.0f;
    } else if (headingDegrees >= 360.0f) {
      headingDegrees -= 360.0f;
    }
    
    
    headingDegrees -= preset.zeroOffset;
    
    
    if (headingDegrees < 0) {
      headingDegrees += 360.0f;
    } else if (headingDegrees >= 360.0f) {
      headingDegrees -= 360.0f;
    }
    
    
    if (first_reading) {
      filtered_heading = headingDegrees;
      first_reading = false;
      return filtered_heading;
    }
    
    
    
    float angleDiff = headingDegrees - filtered_heading;
    
    
    if (angleDiff > 180.0f) {
      angleDiff -= 360.0f;
    } else if (angleDiff < -180.0f) {
      angleDiff += 360.0f;
    }
    
    
    filtered_heading += angleDiff * SMOOTHING_FACTOR;
    
    
    if (filtered_heading < 0) {
      filtered_heading += 360.0f;
    } else if (filtered_heading >= 360.0f) {
      filtered_heading -= 360.0f;
    }
    
    return filtered_heading;
  }
  
  return filtered_heading; 
}


float getCurrentHeadingWithoutZeroOffset() {
  unsigned long current_time = millis();
  
  int currentPresetIndex = presetManagerState.selectedPreset;
  
  
  if (currentPresetIndex >= 0 && currentPresetIndex < 3) {
    if (!preset_data_cached[currentPresetIndex]) {
      loadPresetData(currentPresetIndex, cached_preset_data[currentPresetIndex]);
      preset_data_cached[currentPresetIndex] = true;
    }
  } else {
    return 0.0f; 
  }
  
  
  PresetData& preset = cached_preset_data[currentPresetIndex];
  
  if (!preset.compassEnabled || !compass_initialized) {
    initCompass();
    if (!preset.compassEnabled || !compass_initialized) return 0.0f;
  }
  
  if (!compass_initialized) {
    initCompass();
    if (!compass_initialized) return 0.0f;
  }
  
  
  Wire.beginTransmission(HMC5883L_ADDRESS);
  Wire.write(0x03); 
  Wire.endTransmission();
  Wire.requestFrom(HMC5883L_ADDRESS, 6);
  
  if (Wire.available() >= 6) {
    uint8_t xha = Wire.read();
    uint8_t xla = Wire.read();
    uint8_t zha = Wire.read();
    uint8_t zla = Wire.read();
    uint8_t yha = Wire.read();
    uint8_t yla = Wire.read();
    
    int16_t x = (xha << 8) | xla;
    int16_t z = (zha << 8) | zla;
    int16_t y = (yha << 8) | yla;
    
    
    float cal_x = x - x_offset;
    float cal_y = y - y_offset;
    float cal_z = z - z_offset;
    
    
    float pitch = getMpuPitchRadians(); 
    float roll = getMpuRollRadians();
    
    
    float cosRoll = cos(roll);
    float sinRoll = sin(roll);
    float cosPitch = cos(pitch);
    float sinPitch = sin(pitch);
    
    
    float xH = cal_x * cosPitch + cal_z * sinPitch;
    float yH = cal_x * sinRoll * sinPitch + cal_y * cosRoll - cal_z * sinRoll * cosPitch;
    
    
    float heading = atan2(yH, xH);
    float headingDegrees = heading * 180.0f / M_PI;
    
    
    if (headingDegrees < 0) {
      headingDegrees += 360.0f;
    } else if (headingDegrees >= 360.0f) {
      headingDegrees -= 360.0f;
    }
    
    return headingDegrees;
  }
  
  return 0.0f; 
}

void drawCompassMenu() {
  if (!g_display) return;
  
  Adafruit_SSD1306* display = static_cast<Adafruit_SSD1306*>(g_display);
  display->clearDisplay();
  
  
  uiHeader(display);
  display->setTextSize(1);
  display->setTextColor(SSD1306_WHITE);
  drawCN(display, 5, 0, "罗盘设置");
  
  display->setTextColor(SSD1306_WHITE);
  display->setTextSize(1);
  
  
  char headingBuf[24];
  snprintf(headingBuf, sizeof(headingBuf), "航向:%.1f\xF7", current_heading);
  drawCN(display, 6, 16, headingBuf);
  
  
  PresetData preset;
  loadPresetData(presetManagerState.selectedPreset, preset);
  
  
  const char* menuItems[] = {"状态:", "微调", "归零", "保存退出"};
  CompassMenuState menuStates[] = {COMPASS_MENU_STATUS, COMPASS_MENU_ADJUST, COMPASS_MENU_ZERO, COMPASS_MENU_SAVE_EXIT};
  
  
  const int MAX_DISPLAY_ITEMS = 2;
  int startIdx = g_compassScrollOffset;
  int endIdx = min(startIdx + MAX_DISPLAY_ITEMS, COMPASS_TOTAL_ITEMS);
  
  
  for (int i = startIdx; i < endIdx; i++) {
    int y = 32 + (i - startIdx) * 16;
    
    
    if (g_compassMenuState == menuStates[i]) {
      uiSelectTarget(y);
      (display)->setTextColor(WHITE);
    } else {
      display->setTextColor(SSD1306_WHITE);
    }
    
    drawCN(display, 6, y, menuItems[i]);
    
    
    if (i == 0) { 
      const char* stName = preset.compassEnabled ? "开" : "关";
      const int vx = 6 + textWidthCN(menuItems[0]) + 4;
      uiRollText(display, 11, vx, y, stName, false);
      if (g_compassMenuState == menuStates[i]) uiSelectWidth(vx + textWidthCN(stName) + 8);
    } else {
      if (g_compassMenuState == menuStates[i]) uiSelectWidth(6 + textWidthCN(menuItems[i]) + 8);
    }
    
    
    if (i == 1 && !is_calibrated && g_calibrationStartTime > 0) { 
      unsigned long remaining = CALIBRATION_DURATION - (millis() - g_calibrationStartTime);
      if (remaining > 0) {
        int seconds = remaining / 1000;
        char secBuf[8];
        snprintf(secBuf, sizeof(secBuf), "%ds", seconds);
        drawCN(display, 80, y, secBuf);
      }
    }
  }
  
  
  if (COMPASS_TOTAL_ITEMS > MAX_DISPLAY_ITEMS) {
    if (g_compassScrollOffset > 0) {
      display->setTextColor(SSD1306_WHITE);
      drawCN(display, SCREEN_WIDTH - 8, 16, "^");
    }
    if (g_compassScrollOffset + MAX_DISPLAY_ITEMS < COMPASS_TOTAL_ITEMS) {
      display->setTextColor(SSD1306_WHITE);
      drawCN(display, SCREEN_WIDTH - 8, 48, "v");
    }
  }
  
  uiDisplay(display);
}

void handleCompassNavigation() {
  
  bool currentUpPressed = isButtonRepeat(BTN_INDEX_UP);
  bool currentDownPressed = isButtonRepeat(BTN_INDEX_DOWN);
  bool currentEnterPressed = uiConfirmClicked();
  bool currentRightPressed = isButtonRepeat(BTN_INDEX_RIGHT);
  bool currentLeftPressed = isButtonRepeat(BTN_INDEX_LEFT);
  
  
  if (currentUpPressed && !lastUpPressed) {
    if (g_compassMenuState > COMPASS_MENU_DISPLAY_HEADING) {
      g_compassMenuState = static_cast<CompassMenuState>(g_compassMenuState - 1);
      
      
      int menuIndex = static_cast<int>(g_compassMenuState) - 1; 
      if (menuIndex < g_compassScrollOffset) {
        g_compassScrollOffset = menuIndex;
        if (g_compassScrollOffset < 0) g_compassScrollOffset = 0;
      }
    }
  }
  
  
  if (currentDownPressed && !lastDownPressed) {
    if (g_compassMenuState < COMPASS_MENU_SAVE_EXIT) {
      g_compassMenuState = static_cast<CompassMenuState>(g_compassMenuState + 1);
      
      
      int menuIndex = static_cast<int>(g_compassMenuState) - 1; 
      if (menuIndex >= g_compassScrollOffset + COMPASS_ITEMS_PER_PAGE) {
        g_compassScrollOffset = menuIndex - COMPASS_ITEMS_PER_PAGE + 1;
        if (g_compassScrollOffset > COMPASS_TOTAL_ITEMS - COMPASS_ITEMS_PER_PAGE) {
          g_compassScrollOffset = COMPASS_TOTAL_ITEMS - COMPASS_ITEMS_PER_PAGE;
        }
        if (g_compassScrollOffset < 0) g_compassScrollOffset = 0;
      }
    }
  }
  
  
  lastUpPressed = currentUpPressed;
  lastDownPressed = currentDownPressed;
  
  
  if ((currentEnterPressed && !lastEnterPressed) || 
      (currentRightPressed && !lastRightPressed) || 
      (currentLeftPressed && !lastLeftPressed)) {
    
    if (g_compassMenuState == COMPASS_MENU_STATUS) {
      
      PresetData preset;
      loadPresetData(presetManagerState.selectedPreset, preset);
      
      
      if (currentLeftPressed && !lastLeftPressed) {
        preset.compassEnabled = false;  
      } else if (currentRightPressed && !lastRightPressed) {
        preset.compassEnabled = true;   
      } else if (currentEnterPressed && !lastEnterPressed) {
        preset.compassEnabled = !preset.compassEnabled;  
      }
      
      
      
      cached_preset_data[presetManagerState.selectedPreset] = preset;
      preset_data_cached[presetManagerState.selectedPreset] = true;
      
      Serial.print("Compass status toggled to: ");
      Serial.println(preset.compassEnabled ? "ON" : "OFF");
      
      
      drawCompassMenu();
    } else if (g_compassMenuState == COMPASS_MENU_ADJUST) {
      
      x_min = 32767; x_max = -32768;
      y_min = 32767; y_max = -32768;
      z_min = 32767; z_max = -32768;
      g_calibrationStartTime = millis();
      g_compassCalibState = COMPASS_CALIB_IN_PROGRESS;
      is_calibrated = false; 
      Serial.println("Starting compass calibration...");
    } else if (g_compassMenuState == COMPASS_MENU_ZERO) {
      
      PresetData preset;
      loadPresetData(presetManagerState.selectedPreset, preset);
      
      
      
      float currentRawHeading = getCurrentHeadingWithoutZeroOffset();
      
      
      preset.zeroOffset = currentRawHeading;
      
      
      cached_preset_data[presetManagerState.selectedPreset] = preset;
      preset_data_cached[presetManagerState.selectedPreset] = true;
      
      Serial.print("Compass zeroed at: ");
      Serial.print(currentRawHeading, 1);
      Serial.println(" degrees");
      
      
      current_heading = getCurrentHeading(); 
      drawCompassMenu();
    } else if (g_compassMenuState == COMPASS_MENU_SAVE_EXIT) {
      
      PresetData preset;
      loadPresetData(presetManagerState.selectedPreset, preset);
      
      
      if (g_compassCalibState == COMPASS_CALIB_IN_PROGRESS) {
        unsigned long remaining = CALIBRATION_DURATION - (millis() - g_calibrationStartTime);
        if (remaining <= 0) {
          
          x_offset = ((int32_t)x_max + x_min) / 2.0f;
          y_offset = ((int32_t)y_max + y_min) / 2.0f;
          is_calibrated = true;
          g_compassCalibState = COMPASS_CALIB_COMPLETED;
          g_calibrationStartTime = 0;
        }
      }
      
      
      preset.compassEnabled = cached_preset_data[presetManagerState.selectedPreset].compassEnabled;
      preset.x_offset = x_offset;
      preset.y_offset = y_offset;
      preset.z_offset = z_offset;  
      preset.is_calibrated = is_calibrated;
      preset.zeroOffset = cached_preset_data[presetManagerState.selectedPreset].zeroOffset; 
      
      
      savePresetData(presetManagerState.selectedPreset, preset);
      
      Serial.println("Compass settings saved to EEPROM");
      
      leaveSettingsPage();
      return;
    }
  }
  
  
  static unsigned long last_update_time = 0;
  const unsigned long UPDATE_INTERVAL = 100;
  if (millis() - last_update_time > UPDATE_INTERVAL) {
    current_heading = getCurrentHeading();
    last_update_time = millis();
  }
  
  drawCompassMenu();
}

void compassSettings() {
  currentMode = MODE_COMPASS;
  g_compassMenuState = COMPASS_MENU_DISPLAY_HEADING;
  g_calibrationStartTime = 0;
  g_compassScrollOffset = 0; 
  
  
  initCompass();
  
  
  PresetData preset;
  loadPresetData(presetManagerState.selectedPreset, preset);
  
  
  x_offset = preset.x_offset;
  y_offset = preset.y_offset;
  z_offset = preset.z_offset;  
  is_calibrated = preset.is_calibrated;
  
  
  x_min = 32767; x_max = -32768;
  y_min = 32767; y_max = -32768;
  z_min = 32767; z_max = -32768;  
  
  
  current_heading = getCurrentHeading();
  
  
  lastEnterPressed = false;
  lastLeftPressed = false;
  lastRightPressed = false;
  lastUpPressed = false;
  lastDownPressed = false;
  
  drawCompassMenu();
}