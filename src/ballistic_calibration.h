#ifndef BALLISTIC_CALIBRATION_H
#define BALLISTIC_CALIBRATION_H

#include <Arduino.h>
#include "config.h"


enum BallisticModelType {
  MODEL_TYPE_OFF = 0,             
  MODEL_TYPE_PHYSICS_DRAG = 1,    
  MODEL_TYPE_POLYNOMIAL_FIT = 2,  
  MODEL_TYPE_COUNT = 3            
};


typedef struct {
  float dragCoefficientK;    
} PhysicsDragModelParams;


typedef struct {
  float coefficientA;        
  float coefficientB;        
  float coefficientC;        
} PolynomialFitModelParams;


typedef struct {
  union {
    PhysicsDragModelParams physicsDrag;     
    PolynomialFitModelParams polynomialFit; 
  } modelParams;
  
  int pixelOffset5m;         
  int pixelOffset10m;        
  int pixelOffset15m;        
  int mountAngleOffset;      
  bool isCalibrated;         
  uint8_t calibratedPoints;  
  uint8_t modelType;         
  uint16_t checksum;         
} BallisticCalibrationData;  


enum CalibrationPoint {
  CALIB_POINT_5M = 0,   
  CALIB_POINT_10M = 1,  
  CALIB_POINT_15M = 2,  
  CALIB_POINT_COUNT = 3 
};


enum BallisticField {
  BALLISTIC_FIELD_MODEL_TYPE = 0,    
  BALLISTIC_FIELD_CALIBRATION = 1,   
  BALLISTIC_FIELD_SHOOT_ADJUST = 2,  
  BALLISTIC_FIELD_EXIT = 3,          
  BALLISTIC_FIELD_QUICK_ZERO = 4,   // 单点快速归零（开关 + 取点）
  BALLISTIC_FIELD_COUNT = 5          
};



enum CalibrationMode {
  CALIB_MODE_MENU = 0,        
  CALIB_MODE_ADJUSTING = 1,   
  CALIB_MODE_QUICK_ZERO = 2   // 单点快速归零取点
};


struct BallisticCalibrationState {
  int selectedField;                
  int currentPoint;                 
  int tempPixelOffsets[3];           
  bool pointRecorded[3];             
  BallisticCalibrationData result;  
  bool calibrationComplete;         
  
  int calibrationMode;              
  int impactX;                      
  int impactY;                      
  int centerX;                      
  int centerY;                      
};


extern BallisticCalibrationState ballisticState;


void initBallisticCalibration();
void drawBallisticCalibrationScreen();
void drawCalibrationAdjustScreen();
void handleBallisticCalibrationInput();
void handleCalibrationAdjustInput();


int calculateDropPointPixelOffset(int distance, const BallisticCalibrationData& calibData);

#endif