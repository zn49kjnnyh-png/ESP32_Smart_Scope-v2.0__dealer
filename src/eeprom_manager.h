#ifndef EEPROM_MANAGER_H
#define EEPROM_MANAGER_H

#include <Arduino.h>
#include <EEPROM.h>
#include "ballistic_calibration.h"


#define PRESET_COUNT 3


#define EEPROM_ACTIVE_PRESET_ADDR 0


#define EEPROM_PRESET_START_ADDR 1


#define EEPROM_MPU6050_START_ADDR (EEPROM_PRESET_START_ADDR + PRESET_COUNT * sizeof(PresetData))

// 独立配置块地址在文件末尾定义（依赖 MPU6050CalibrationData 的定义）


struct PresetData {
  float windSpeed;           
  float windDirection;       
  float bulletVelocity;      
  int crosshairType;         
  int arcPointState;         
  int ammoCount;             
  int rangeMode;             
  BallisticCalibrationData ballisticCalib; 
  
  
  bool shotDetectionEnabled; 
  float shotVibrationThreshold; 
  unsigned long shotDetectionTime; 
  
  
  bool tiltModeEnabled;      
  
  int mountAngleOffset;       
  int mountAngleOffsetX;      

  
  bool compassEnabled;         
  
  
  float x_offset;             
  float y_offset;             
  float z_offset;             
  bool is_calibrated;         
  
  
  float zeroOffset;           
  
  PresetData() {
    windSpeed = 0.0f;
    windDirection = 0.0f;
    bulletVelocity = 50.0f;  
    crosshairType = 0;       
    arcPointState = 0;       
    ammoCount = 0;           
    rangeMode = 0;           
    
    ballisticCalib.pixelOffset5m = 0;
    ballisticCalib.pixelOffset10m = 0;
    ballisticCalib.pixelOffset15m = 0;
    ballisticCalib.isCalibrated = false;
    ballisticCalib.calibratedPoints = 0;
    ballisticCalib.checksum = 0;
    
    
    shotDetectionEnabled = false;
    shotVibrationThreshold = 2.0f; 
    shotDetectionTime = 0;
    
    
    tiltModeEnabled = false;   
    mountAngleOffset = 0;        
    mountAngleOffsetX = 0;       
    
    compassEnabled = true;        
    
    
    x_offset = 0.0f;
    y_offset = 0.0f;
    z_offset = 0.0f;            
    is_calibrated = false;
    
    
    zeroOffset = 0.0f;          
  }
};


struct MPU6050CalibrationData {
  bool isCalibrated;         
  float gyroOffsetX;         
  float gyroOffsetY;         
  float gyroOffsetZ;         
  float accelOffsetX;        
  float accelOffsetY;        
  float accelOffsetZ;        
  float pitchAngleOffset;    
  
  
  MPU6050CalibrationData() {
    isCalibrated = false;
    gyroOffsetX = gyroOffsetY = gyroOffsetZ = 0.0f;
    accelOffsetX = accelOffsetY = accelOffsetZ = 0.0f;
    pitchAngleOffset = 0.0f;
  }
};


// 独立配置块（不改变 PresetData 布局，避免旧预设解析错乱）
#define EEPROM_AMMO_CONFIG_ADDR \
  (EEPROM_MPU6050_START_ADDR + (int)sizeof(MPU6050CalibrationData) + 8)
#define EEPROM_FOAM_CALIB_ADDR (EEPROM_AMMO_CONFIG_ADDR + 8)
#define EEPROM_FOAM_CALIB_SIZE (PRESET_COUNT * 8)
#define EEPROM_DISPLAY_CFG_ADDR (EEPROM_FOAM_CALIB_ADDR + EEPROM_FOAM_CALIB_SIZE + 8)
#define EEPROM_QUICK_ZERO_ADDR (EEPROM_DISPLAY_CFG_ADDR + 8)
#define EEPROM_QUICK_ZERO_SIZE (PRESET_COUNT * 16)

void initEEPROM();
int loadActivePreset();
void saveActivePreset(int presetIndex);
void loadPresetData(int presetIndex, PresetData& data);
void savePresetData(int presetIndex, const PresetData& data);
void loadMPU6050Calibration(MPU6050CalibrationData& data);
void saveMPU6050Calibration(const MPU6050CalibrationData& data);


void saveCurrentStateToPreset(int presetIndex);

void loadPresetToCurrentState(int presetIndex);


extern int g_activePresetIndex;

#endif 