#include "quick_zero.h"

#include <EEPROM.h>

#define QUICK_ZERO_MAGIC 0x77
#define QUICK_ZERO_STRIDE 16

namespace {

QuickZeroData sQuickZero[PRESET_COUNT];

QuickZeroData makeDefault() {
  QuickZeroData d;
  d.enabled = false;
  d.pxY = 0;
  d.pxX = 0;
  d.refDistance = 0.0f;
  return d;
}

int entryAddr(int presetIndex) {
  return EEPROM_QUICK_ZERO_ADDR + presetIndex * QUICK_ZERO_STRIDE;
}

}  // namespace

void loadQuickZero() {
  for (int i = 0; i < PRESET_COUNT; i++) {
    sQuickZero[i] = makeDefault();
    const int base = entryAddr(i);
    if (EEPROM.read(base) != QUICK_ZERO_MAGIC) {
      continue;
    }
    QuickZeroData& d = sQuickZero[i];
    d.enabled = EEPROM.read(base + 1) != 0;
    d.pxY = (int16_t)(EEPROM.read(base + 4) | (EEPROM.read(base + 5) << 8));
    d.pxX = (int16_t)(EEPROM.read(base + 6) | (EEPROM.read(base + 7) << 8));
    EEPROM.get(base + 8, d.refDistance);
    if (isnan(d.refDistance) || d.refDistance < 0.0f || d.refDistance > FOAM_MAX_RANGE_M) {
      d.refDistance = 0.0f;
    }
    if (abs(d.pxY) > 64 || abs(d.pxX) > 64) {  // 越界视为无效记录
      d.pxY = 0;
      d.pxX = 0;
      d.enabled = false;
    }
  }
}

const QuickZeroData& getQuickZero(int presetIndex) {
  if (presetIndex < 0 || presetIndex >= PRESET_COUNT) {
    presetIndex = 0;
  }
  return sQuickZero[presetIndex];
}

void setQuickZero(int presetIndex, const QuickZeroData& data) {
  if (presetIndex < 0 || presetIndex >= PRESET_COUNT) {
    return;
  }
  QuickZeroData& d = sQuickZero[presetIndex];
  d = data;
  d.pxY = (int16_t)constrain((int)d.pxY, -64, 64);
  d.pxX = (int16_t)constrain((int)d.pxX, -64, 64);

  const int base = entryAddr(presetIndex);
  EEPROM.write(base, QUICK_ZERO_MAGIC);
  EEPROM.write(base + 1, d.enabled ? 1 : 0);
  EEPROM.write(base + 2, 0);
  EEPROM.write(base + 3, 0);
  EEPROM.write(base + 4, (uint8_t)(d.pxY & 0xFF));
  EEPROM.write(base + 5, (uint8_t)((d.pxY >> 8) & 0xFF));
  EEPROM.write(base + 6, (uint8_t)(d.pxX & 0xFF));
  EEPROM.write(base + 7, (uint8_t)((d.pxX >> 8) & 0xFF));
  EEPROM.put(base + 8, d.refDistance);
  EEPROM.commit();
}
