#ifndef AMMO_TYPE_H
#define AMMO_TYPE_H

#include <Arduino.h>
#include "config.h"

// 弹种配置：水弹（原版三点校准） / 软弹（空气动力学模型）
// 独立存放于 EEPROM 尾部，避免改动 PresetData 布局导致已有预设与校准数据失效。

// 软弹三点校准数据（与水弹的 PresetData.ballisticCalib 平行，各自独立）
struct FoamCalibData {
  int16_t px5;       // 5 米实测像素偏移
  int16_t px10;      // 10 米
  int16_t px15;      // 15 米
  uint8_t points;    // 已记录点数（0~3）
  bool isCalibrated; // 三点齐备
};

void loadAmmoConfig();          // 从 EEPROM 读取（无效时回落到默认值）
void saveAmmoConfig();          // 写回 EEPROM

int getAmmoType();              // AMMO_TYPE_WATER / AMMO_TYPE_FOAM
void setAmmoType(int type);

float getFoamMassG();           // 软弹质量（g）
void setFoamMassG(float grams);

bool isFoamMode();

// 软弹校准：按预设（0~2）独立存储，与水弹校准互不影响
const FoamCalibData& getFoamCalib(int presetIndex);
void setFoamCalib(int presetIndex, const FoamCalibData& data);

#endif  // AMMO_TYPE_H
