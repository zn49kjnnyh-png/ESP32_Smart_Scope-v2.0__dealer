#ifndef BALLISTIC_FOAM_H
#define BALLISTIC_FOAM_H

#include <Arduino.h>
#include "config.h"

#ifndef GRAVITY_ACCEL
#define GRAVITY_ACCEL 9.80665f  // 与 ballistic_calc.h 保持一致
#endif

// 软弹（短海绵弹）空气动力学弹道解算
//
// 与「水弹」的三点校准查表模型并列，本模型从物理出发：
//   1. 二次阻力：a = -k * v^2，k = 0.5 * rho * Cd * A / m
//   2. 由阻力方程解析解出飞行时间与落速
//   3. 重力下坠 drop = 0.5 * g * t^2，俯仰角 = atan(drop / distance)
//   4. 横风漂移按「风跟随」因子近似，偏航角 = atan(drift / distance)
//
// 典型输入：直径 13 mm、长 36 mm、质量 0.8~1.5 g、初速 25~50 m/s。

struct FoamSolution {
  float dropMeters;      // 弹道下坠量（米）
  float pitchRad;        // 需要的俯仰修正角（弧度）
  float yawRad;          // 需要的偏航修正角（弧度，正值向右）
  float flightTime;      // 飞行时间（秒）
  float impactVelocity;  // 落点速度（m/s）
  float dragFactor;      // 阻力系数 k（1/m）
  bool isValid;          // 解算是否有效
};

// 阻力系数 k = 0.5 * rho * Cd * A / m，单位 1/m
float foamDragFactor(float massGrams);

FoamSolution solveFoamBallistics(float distance,
                                 float muzzleVelocity,
                                 float massGrams,
                                 float windSpeed,
                                 float windDirectionDeg);

// 三点实测校准修正：把模型俯仰像素与 5/10/15 米实测像素的偏差做分段线性插值，
// 叠加到模型结果上。measuredPx 顺序固定为 5m / 10m / 15m。
// 任一参考点模型无解时原样返回 modelPx（不做修正）。
float calibrateFoamPixels(float distance,
                          float modelPx,
                          float muzzleVelocity,
                          float massGrams,
                          float pxPerRad,
                          const int16_t measuredPx[3]);

#endif  // BALLISTIC_FOAM_H
