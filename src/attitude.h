#ifndef ATTITUDE_H
#define ATTITUDE_H

#include <Arduino.h>

// 姿态融合（互补滤波）
//
// 加速度计：长期绝对、但受线性加速度污染且噪声大
// 陀螺仪  ：短期极准、但积分会漂
// 融合     ：pitch/roll 各一路，α 等效 0.98（dt=10ms 时时间常数 ≈0.5s）
//
// 陀螺方向不写死：上电后对比「加速度角变化」与「陀螺积分变化」的相关性自动定向，
// 避免不同安装方向导致符号反了。未定向完成前只用加速度（等同原有行为）。

void attitudeUpdate(float accelPitchRad, float accelRollRad,
                    float gyroXRadS, float gyroYRadS, float dtSec);

float attitudePitchRad();
float attitudeRollRad();

bool attitudeGyroSignKnown();   // 自动定向是否完成
void attitudeReset();           // 校准后调用，清除积分状态

#endif  // ATTITUDE_H
