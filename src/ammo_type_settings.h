#ifndef AMMO_TYPE_SETTINGS_H
#define AMMO_TYPE_SETTINGS_H

#include <Arduino.h>
#include "config.h"

enum AmmoTypeField {
  AMMO_TYPE_FIELD_TYPE = 0,
  AMMO_TYPE_FIELD_VELOCITY,
  AMMO_TYPE_FIELD_MASS,
  AMMO_TYPE_FIELD_SAVE
};

#define AMMO_TYPE_TOTAL_ITEMS 4
#define AMMO_TYPE_ITEMS_PER_PAGE 3

struct AmmoTypeState {
  int selectedField;
  int type;         // AMMO_TYPE_WATER / AMMO_TYPE_FOAM
  int velocity;     // 初速（m/s）
  float massG;      // 软弹质量（g）
};

extern AmmoTypeState ammoTypeState;

void initAmmoTypeSettings();
void drawAmmoTypeSettingsScreen();
void handleAmmoTypeSettingsInput();

#endif  // AMMO_TYPE_SETTINGS_H
