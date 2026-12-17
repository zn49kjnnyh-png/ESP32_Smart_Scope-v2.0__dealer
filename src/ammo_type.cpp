#include "ammo_type.h"

#include <EEPROM.h>

#include "eeprom_manager.h"

#define AMMO_CONFIG_MAGIC 0xA5

// 软弹校准块：紧跟弹种配置之后，每组 8 字节（地址见 eeprom_manager.h）
#define FOAM_CALIB_ENTRY_SIZE 8
#define FOAM_CALIB_MAGIC 0x5A
#define FOAM_CALIB_MAX_ABS 120
#define CALIB_POINTS_REQUIRED 3

namespace {

int sAmmoType = AMMO_TYPE_DEFAULT;
float sFoamMassG = FOAM_DART_MASS_DEFAULT_G;
FoamCalibData sFoamCalib[PRESET_COUNT];

}  // namespace

void loadAmmoConfig() {
  const int addr = EEPROM_AMMO_CONFIG_ADDR;
  uint8_t magic = EEPROM.read(addr);
  uint8_t type = EEPROM.read(addr + 1);
  float mass = 0.0f;
  EEPROM.get(addr + 4, mass);

  if (magic != AMMO_CONFIG_MAGIC) {
    sAmmoType = AMMO_TYPE_DEFAULT;
    sFoamMassG = FOAM_DART_MASS_DEFAULT_G;
  } else {
    sAmmoType = (type == AMMO_TYPE_FOAM) ? AMMO_TYPE_FOAM : AMMO_TYPE_WATER;
    if (isnan(mass) || mass < FOAM_DART_MASS_MIN_G || mass > FOAM_DART_MASS_MAX_G) {
      mass = FOAM_DART_MASS_DEFAULT_G;
    }
    sFoamMassG = mass;
  }

  for (int i = 0; i < PRESET_COUNT; i++) {
    const int base = EEPROM_FOAM_CALIB_ADDR + i * FOAM_CALIB_ENTRY_SIZE;
    FoamCalibData& fc = sFoamCalib[i];
    fc.px5 = fc.px10 = fc.px15 = 0;
    fc.points = 0;
    fc.isCalibrated = false;
    if (EEPROM.read(base) != FOAM_CALIB_MAGIC) {
      continue;
    }
    fc.points = EEPROM.read(base + 1);
    fc.px5 = (int16_t)(EEPROM.read(base + 2) | (EEPROM.read(base + 3) << 8));
    fc.px10 = (int16_t)(EEPROM.read(base + 4) | (EEPROM.read(base + 5) << 8));
    fc.px15 = (int16_t)(EEPROM.read(base + 6) | (EEPROM.read(base + 7) << 8));
    if (fc.px5 > FOAM_CALIB_MAX_ABS || fc.px5 < -FOAM_CALIB_MAX_ABS ||
        fc.px10 > FOAM_CALIB_MAX_ABS || fc.px10 < -FOAM_CALIB_MAX_ABS ||
        fc.px15 > FOAM_CALIB_MAX_ABS || fc.px15 < -FOAM_CALIB_MAX_ABS) {
      fc.points = 0;
    }
    fc.isCalibrated = (fc.points >= CALIB_POINTS_REQUIRED);
  }

}

void saveAmmoConfig() {
  const int addr = EEPROM_AMMO_CONFIG_ADDR;
  EEPROM.write(addr, AMMO_CONFIG_MAGIC);
  EEPROM.write(addr + 1, static_cast<uint8_t>(sAmmoType));
  EEPROM.write(addr + 2, 0);
  EEPROM.write(addr + 3, 0);
  EEPROM.put(addr + 4, sFoamMassG);
  EEPROM.commit();
}

int getAmmoType() {
  return sAmmoType;
}

void setAmmoType(int type) {
  sAmmoType = (type == AMMO_TYPE_FOAM) ? AMMO_TYPE_FOAM : AMMO_TYPE_WATER;
}

float getFoamMassG() {
  return sFoamMassG;
}

void setFoamMassG(float grams) {
  if (isnan(grams)) {
    return;
  }
  if (grams < FOAM_DART_MASS_MIN_G) grams = FOAM_DART_MASS_MIN_G;
  if (grams > FOAM_DART_MASS_MAX_G) grams = FOAM_DART_MASS_MAX_G;
  sFoamMassG = grams;
}

bool isFoamMode() {
  return sAmmoType == AMMO_TYPE_FOAM;
}

const FoamCalibData& getFoamCalib(int presetIndex) {
  if (presetIndex < 0 || presetIndex >= PRESET_COUNT) {
    presetIndex = 0;
  }
  return sFoamCalib[presetIndex];
}

void setFoamCalib(int presetIndex, const FoamCalibData& data) {
  if (presetIndex < 0 || presetIndex >= PRESET_COUNT) {
    return;
  }
  FoamCalibData& fc = sFoamCalib[presetIndex];
  fc.px5 = (int16_t)constrain((int)data.px5, -FOAM_CALIB_MAX_ABS, FOAM_CALIB_MAX_ABS);
  fc.px10 = (int16_t)constrain((int)data.px10, -FOAM_CALIB_MAX_ABS, FOAM_CALIB_MAX_ABS);
  fc.px15 = (int16_t)constrain((int)data.px15, -FOAM_CALIB_MAX_ABS, FOAM_CALIB_MAX_ABS);
  fc.points = data.points;
  fc.isCalibrated = (data.points >= CALIB_POINTS_REQUIRED);

  const int base = EEPROM_FOAM_CALIB_ADDR + presetIndex * FOAM_CALIB_ENTRY_SIZE;
  EEPROM.write(base, FOAM_CALIB_MAGIC);
  EEPROM.write(base + 1, fc.points);
  EEPROM.write(base + 2, (uint8_t)(fc.px5 & 0xFF));
  EEPROM.write(base + 3, (uint8_t)((fc.px5 >> 8) & 0xFF));
  EEPROM.write(base + 4, (uint8_t)(fc.px10 & 0xFF));
  EEPROM.write(base + 5, (uint8_t)((fc.px10 >> 8) & 0xFF));
  EEPROM.write(base + 6, (uint8_t)(fc.px15 & 0xFF));
  EEPROM.write(base + 7, (uint8_t)((fc.px15 >> 8) & 0xFF));
  EEPROM.commit();
}
