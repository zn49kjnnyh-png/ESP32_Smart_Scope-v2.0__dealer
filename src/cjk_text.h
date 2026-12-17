#ifndef CJK_TEXT_H
#define CJK_TEXT_H

#include <Adafruit_GFX.h>

// 中英混排绘制：ASCII 走 Adafruit 内置 5x7 字体（字宽 6px），
// 汉字走 cjk_font.h 的 16x16 点阵（字宽 16px，墨迹占 1..13 行）。
// 汉字点阵与内置字体同属 16px 行高，可直接沿用现有行距 16 的布局。

// 从当前光标位置绘制，绘制后光标移到字符串末尾
void drawCN(Adafruit_GFX* display, const char* text);

// 在指定坐标绘制（左上角对齐）
void drawCN(Adafruit_GFX* display, int16_t x, int16_t y, const char* text);

// 字符串像素宽度，用于居中/右对齐计算
int16_t textWidthCN(const char* text);

#endif  // CJK_TEXT_H
