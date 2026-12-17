#include "attitude.h"
#include <math.h>

namespace {

#ifndef ATTITUDE_ALPHA
#define ATTITUDE_ALPHA 0.98f      // 陀螺权重
#endif
#define ATTITUDE_CORR_RATE 2.0f   // 加速度纠偏速率 = (1-α)/dt ≈ 2.0 /s
#define ATTITUDE_GYRO_LIMIT 6.0f  // 角速度上限（±344°/s），超过判为射击冲击，本次不用陀螺
#define ATTITUDE_TILT_LIMIT 1.55f // ±89°，物理上限
#define SIGN_WINDOW_SAMPLES 50    // 50 × 10ms = 0.5s 相关窗口
#define SIGN_MIN_DELTA 0.05f      // 5° 以上才认为有可靠运动

struct Channel {
  float fused;
  float sign;        // +1 / -1 / 0（未定）
  float accPrev;
  float sumAcc;
  float sumGyro;
  int samples;
  bool inited;
};

Channel sPitch = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0, false};
Channel sRoll = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0, false};

inline float wrapPi(float angle) {
  while (angle > PI) angle -= 2.0f * PI;
  while (angle < -PI) angle += 2.0f * PI;
  return angle;
}

void updateChannel(Channel& ch, float accelAngle, float gyroRate, float dt) {
  if (isnan(accelAngle)) {
    return;
  }
  if (!ch.inited) {
    ch.fused = accelAngle;
    ch.accPrev = accelAngle;
    ch.inited = true;
    return;
  }

  const float accelDelta = wrapPi(accelAngle - ch.accPrev);
  ch.accPrev = accelAngle;

  // 角速度饱和（射击后坐/磕碰）时本周期不信任陀螺
  if (fabs(gyroRate) > ATTITUDE_GYRO_LIMIT) {
    gyroRate = 0.0f;
  }

  if (ch.sign == 0.0f) {
    // 自动定向：累积加速度与陀螺的变化量，同号则 sign=+1
    ch.sumAcc += accelDelta;
    ch.sumGyro += gyroRate * dt;
    ch.samples++;
    if (ch.samples >= SIGN_WINDOW_SAMPLES) {
      if (fabs(ch.sumAcc) > SIGN_MIN_DELTA && fabs(ch.sumGyro) > SIGN_MIN_DELTA) {
        ch.sign = (ch.sumAcc * ch.sumGyro > 0.0f) ? 1.0f : -1.0f;
      }
      ch.sumAcc = 0.0f;
      ch.sumGyro = 0.0f;
      ch.samples = 0;
    }
    // 定向完成前只用加速度纠偏（与改动前行为等价）
    ch.fused += ATTITUDE_CORR_RATE * dt * wrapPi(accelAngle - ch.fused);
  } else {
    ch.fused += ch.sign * gyroRate * dt + ATTITUDE_CORR_RATE * dt * wrapPi(accelAngle - ch.fused);
  }

  if (ch.fused > ATTITUDE_TILT_LIMIT) ch.fused = ATTITUDE_TILT_LIMIT;
  if (ch.fused < -ATTITUDE_TILT_LIMIT) ch.fused = -ATTITUDE_TILT_LIMIT;
}

}  // namespace

void attitudeUpdate(float accelPitchRad, float accelRollRad,
                    float gyroXRadS, float gyroYRadS, float dtSec) {
  if (dtSec <= 0.0f || dtSec > 0.5f) {
    dtSec = 0.01f;
  }
  updateChannel(sPitch, accelPitchRad, gyroXRadS, dtSec);
  updateChannel(sRoll, accelRollRad, gyroYRadS, dtSec);
}

float attitudePitchRad() { return sPitch.fused; }
float attitudeRollRad() { return sRoll.fused; }

bool attitudeGyroSignKnown() { return sPitch.sign != 0.0f; }

void attitudeReset() {
  sPitch = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0, false};
  sRoll = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0, false};
}
