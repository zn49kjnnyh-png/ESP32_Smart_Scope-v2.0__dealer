#ifndef SELF_TEST_H
#define SELF_TEST_H

#include <Arduino.h>
#include "config.h"

// 开机自检：I2C 设备（屏 0x3C / MPU 0x68 / 罗盘 0x1E）、TOF 串口数据、EEPROM 可读性。
// 开机时显示约 2 秒（有失败项则显示 4 秒），也可从菜单「系统自检」重新运行。

struct SelfTestResult {
  uint8_t i2cCount;   // 0~3
  bool tofOk;         // TOF 串口在 120ms 内有数据
  bool eepromOk;      // 活动预设索引可读且有效
};

const SelfTestResult& runSelfTest();
bool selfTestAllPass();

void drawSelfTestScreen();
void handleSelfTestInput();

void showSelfTestAtBoot();   // 开机调用：跑一次 + 显示 + 等待

#endif  // SELF_TEST_H
