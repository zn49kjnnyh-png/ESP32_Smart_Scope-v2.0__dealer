#ifndef UI_ROLL_H
#define UI_ROLL_H

#include <Adafruit_SSD1306.h>
#include <Arduino.h>

// 数值"滚轮"：值变化时逐字符纵向滚动（旧字向上走、新字从下方进来），而不是瞬间跳变。
// 带 8px 粒度的裁剪，滚动过程不会污染上下相邻的行。

#define UI_ROLL_SLOT_MAX 12

// slot 由调用方指定（同一位置用固定编号）；rightX 为右对齐边界
void uiRollText(Adafruit_SSD1306* d, int slot, int x, int y, const char* text, bool rightAligned = true);
void uiRollReset();

#endif  // UI_ROLL_H
