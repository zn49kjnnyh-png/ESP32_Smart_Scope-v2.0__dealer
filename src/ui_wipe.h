#ifndef UI_WIPE_H
#define UI_WIPE_H

#include <Adafruit_SSD1306.h>
#include <Arduino.h>

// HUD → 菜单的「盖子」转场：
//   1) 从右上角斜向铺满黑色（盖子合上）
//   2) 全黑停留 0.5s
//   3) 从左下角开始抽走（露出下面已经画好的菜单）
// 需要两张 1KB 帧缓存：from（HUD）、to（菜单）。

void uiWipeBegin(const uint8_t* from, const uint8_t* to);
bool uiWipeActive();
void uiWipeUpdate(Adafruit_SSD1306* d);   // 合成一帧并输出

// 阻塞式跑完一次转场（开机等非主循环场景用；需先调用 uiWipeBegin）
void uiWipeRunBlocking(Adafruit_SSD1306* d);

bool uiWipeSuppressDisplay();             // uiDisplay 用：转场期间禁止页面自行刷屏
void uiWipeSuppress(bool on);

#endif  // UI_WIPE_H
