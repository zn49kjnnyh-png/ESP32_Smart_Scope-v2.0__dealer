#ifndef COMPASS_SETTINGS_H
#define COMPASS_SETTINGS_H

#include <Arduino.h>
#include "config.h"


enum CompassCalibrationState {
  COMPASS_CALIB_IDLE,        
  COMPASS_CALIB_IN_PROGRESS, 
  COMPASS_CALIB_COMPLETED    
};


enum CompassMenuState {
  COMPASS_MENU_DISPLAY_HEADING,  
  COMPASS_MENU_STATUS,           
  COMPASS_MENU_ADJUST,           
  COMPASS_MENU_ZERO,             
  COMPASS_MENU_SAVE_EXIT         
};

struct CompassCalibrationData {
  bool isCalibrated;         
  float xOffset;             
  float yOffset;             
  
  CompassCalibrationData() {
    isCalibrated = false;
    xOffset = 0.0f;
    yOffset = 0.0f;
  }
};


void compassSettings();
void drawCompassMenu();
void handleCompassNavigation();
float getCurrentHeading();
float getCurrentHeadingWithoutZeroOffset(); 
void startCompassCalibration();
void updateCompassCalibration();
void saveCompassCalibration();

extern CompassCalibrationData g_compassCalibData;
extern CompassMenuState g_compassMenuState;
extern CompassCalibrationState g_compassCalibState;
extern unsigned long g_calibrationStartTime;

#endif