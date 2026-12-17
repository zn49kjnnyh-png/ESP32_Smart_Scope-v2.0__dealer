#ifndef CROSSHAIR_SETTINGS_H
#define CROSSHAIR_SETTINGS_H

#include <Arduino.h>
#include "config.h"


enum CrosshairType {
  CROSSHAIR_SIMPLE = 0,      
  CROSSHAIR_TSHAPE,             
  CROSSHAIR_DUAL_CIRCLE,     
  CROSSHAIR_RING_DOT,
  CROSSHAIR_PIG_HEAD,
  CROSSHAIR_MEME_POINTER,
  CROSSHAIR_DYNAMIC,          // 动态准星：十字线随抖动强度实时开合
  CROSSHAIR_COUNT
};

// 抖动强度 0.0~1.0（主显示每帧更新，动态准星读取；0 = 完全静止）
extern float g_crosshairShakeNorm;


struct CrosshairSettingsState {
  CrosshairType selectedType;    
  int selectedField;             
};


extern CrosshairSettingsState crosshairState;


void initCrosshairSettings();
void drawCrosshairSettingsScreen();
void handleCrosshairSettingsInput();
void drawCrosshair(int centerX, int centerY, CrosshairType type);

#endif 