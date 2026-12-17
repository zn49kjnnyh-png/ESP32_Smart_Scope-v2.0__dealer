#ifndef DISPLAY_SETTINGS_H
#define DISPLAY_SETTINGS_H

#include <Arduino.h>
#include "config.h"

// 显示设置：对比度（SSD1306 0x81 寄存器）
// 默认档位与出厂一致（芯片复位值 0x7F），不改动时观感与之前完全相同。

#define DISPLAY_CONTRAST_LEVEL_COUNT 5
#define DISPLAY_CONTRAST_DEFAULT_INDEX 2  // 中（0x7F，SSD1306 复位默认值）

void loadDisplaySettings();          // 从 EEPROM 读取（无效时回落到默认档）
void saveDisplaySettings();
void applyDisplayContrast();         // 把当前档位下发到屏（需 EEPROM/display 已就绪）

int getContrastIndex();              // 0~(COUNT-1)
void setContrastIndex(int index);
uint8_t getContrastValue(int index);  // 档位 -> 0x81 寄存器值

// 菜单页
void initDisplaySettingsPage();
void drawDisplaySettingsScreen();
void handleDisplaySettingsInput();

#endif  // DISPLAY_SETTINGS_H
