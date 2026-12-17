#ifndef OLED_PARTIAL_H
#define OLED_PARTIAL_H

#include <Adafruit_SSD1306.h>

// 增量刷新：只把与上一帧不同的「页 + 列区间」通过 I²C 发送，减少总线占用。
// 注意：Adafruit_SSD1306 的帧缓存是页式布局——buffer[page * 128 + column]，
//       每个字节的 bit0..bit7 对应同一列的 8 个垂直像素（bit0 在上）。
// 本模块按该真实布局工作。

void oledPartialInvalidate();                       // 标记下一帧必须整屏发送
void oledPartialFlush(Adafruit_SSD1306* d);         // 发送与上一帧的差异
void oledPartialSetEnabled(bool on);                // 关闭后一律整屏发送（调试/回退）
bool oledPartialEnabled();

#endif  // OLED_PARTIAL_H
