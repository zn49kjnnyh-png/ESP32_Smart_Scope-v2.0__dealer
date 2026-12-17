#ifndef QUICK_ZERO_H
#define QUICK_ZERO_H

#include <Arduino.h>
#include "config.h"
#include "eeprom_manager.h"

// 单点快速归零：在某个距离打一发，把实际弹着点对齐到准星。
// 本质是把「瞄准线—弹道」在参考距离处交会（即传统归零），
// 效果是整体零点平移：参考距离处归零，近处偏高、远处偏低，与真实归零行为一致。
//
// 与「三点校准」的分工：
//   - 三点校准：修弹道形状（不同距离的下坠曲线）
//   - 快速归零：修零点（一个距离打一发即可，取代完整三点流程的临时方案）
// 与「安装角度」的分工：安装角度是手动填像素偏移，快速归零是从实弹落点自动换算，并且可开关。

struct QuickZeroData {
  bool enabled;         // 是否生效
  int16_t pxY;          // 竖直偏移（像素，正值=落点偏低）
  int16_t pxX;          // 水平偏移（像素，正值=落点偏右）
  float refDistance;    // 归零时的实际距离（米，仅用于显示）
};

void loadQuickZero();                              // 从 EEPROM 读取全部预设
const QuickZeroData& getQuickZero(int presetIndex);
void setQuickZero(int presetIndex, const QuickZeroData& data);  // 写缓存 + EEPROM

#endif  // QUICK_ZERO_H
