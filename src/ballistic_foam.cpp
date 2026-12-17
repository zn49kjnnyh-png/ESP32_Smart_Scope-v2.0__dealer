#include "ballistic_foam.h"
#include <cmath>

namespace {

// 迎面面积 A = pi * d^2 / 4（圆形截面）
const float FOAM_AREA_M2 =
    3.14159265f * FOAM_DART_DIAMETER_M * FOAM_DART_DIAMETER_M / 4.0f;

inline float clampFloat(float value, float low, float high) {
  if (value < low) return low;
  if (value > high) return high;
  return value;
}

}  // namespace

float foamDragFactor(float massGrams) {
  float massKg = clampFloat(massGrams, FOAM_DART_MASS_MIN_G, FOAM_DART_MASS_MAX_G) / 1000.0f;
  if (massKg <= 0.0f) {
    return 0.0f;
  }
  return 0.5f * AIR_DENSITY_KGM3 * FOAM_DRAG_COEFF * FOAM_AREA_M2 / massKg;
}

FoamSolution solveFoamBallistics(float distance,
                                 float muzzleVelocity,
                                 float massGrams,
                                 float windSpeed,
                                 float windDirectionDeg) {
  FoamSolution solution = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false};

  if (distance <= 0.0f || distance > FOAM_MAX_RANGE_M ||
      muzzleVelocity <= 0.0f || isnan(distance) || isnan(muzzleVelocity)) {
    return solution;
  }

  const float k = foamDragFactor(massGrams);
  solution.dragFactor = k;
  if (k <= 0.0f) {
    return solution;
  }

  // 二次阻力的解析解：v(x) = v0 * exp(-k*x)，飞行时间 t(x) = (exp(k*x) - 1) / (k*v0)
  const float kx = k * distance;
  if (kx > 6.0f) {
    // exp(k*x) 过大：弹丸早已失去动能，判为不可解
    return solution;
  }

  const float impactVelocity = muzzleVelocity * expf(-kx);
  if (impactVelocity < FOAM_MIN_IMPACT_SPEED) {
    return solution;
  }

  const float flightTime = (expf(kx) - 1.0f) / (k * muzzleVelocity);
  if (flightTime <= 0.0f || flightTime > 30.0f) {
    return solution;
  }

  // 重力下坠（阻力的竖直分量在低速小角度下可忽略）
  const float drop = 0.5f * GRAVITY_ACCEL * flightTime * flightTime;

  // 横风：轻质慢速弹丸会很快被气流带走，用风跟随因子近似
  const float windDirRad = windDirectionDeg * PI / 180.0f;
  const float crossWind = -windSpeed * sinf(windDirRad);
  const float lateralDrift = crossWind * FOAM_WIND_FOLLOW * flightTime;

  solution.dropMeters = drop;
  solution.flightTime = flightTime;
  solution.impactVelocity = impactVelocity;
  solution.pitchRad = atanf(drop / distance);
  solution.yawRad = atanf(lateralDrift / distance);
  solution.isValid = true;

  return solution;
}

float calibrateFoamPixels(float distance,
                          float modelPx,
                          float muzzleVelocity,
                          float massGrams,
                          float pxPerRad,
                          const int16_t measuredPx[3]) {
  const float refDistance[3] = {5.0f, 10.0f, 15.0f};
  float modelRef[3];
  float delta[3];

  for (int i = 0; i < 3; i++) {
    FoamSolution ref = solveFoamBallistics(refDistance[i], muzzleVelocity, massGrams, 0.0f, 0.0f);
    if (!ref.isValid) {
      return modelPx;  // 参考点无解：不加修正，避免把落点画飞
    }
    modelRef[i] = ref.pitchRad * pxPerRad;
    delta[i] = static_cast<float>(measuredPx[i]) - modelRef[i];
  }

  float correction;
  if (distance <= refDistance[0]) {
    correction = delta[0] * (distance / refDistance[0]);
  } else if (distance <= refDistance[1]) {
    const float r = (distance - refDistance[0]) / (refDistance[1] - refDistance[0]);
    correction = delta[0] + (delta[1] - delta[0]) * r;
  } else if (distance <= refDistance[2]) {
    const float r = (distance - refDistance[1]) / (refDistance[2] - refDistance[1]);
    correction = delta[1] + (delta[2] - delta[1]) * r;
  } else {
    const float slope = (delta[2] - delta[1]) / (refDistance[2] - refDistance[1]);
    correction = delta[2] + slope * (distance - refDistance[2]);
  }

  return modelPx + correction;
}
