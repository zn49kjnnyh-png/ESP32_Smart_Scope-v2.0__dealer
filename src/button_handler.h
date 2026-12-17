#ifndef BUTTON_HANDLER_H
#define BUTTON_HANDLER_H

#include <Arduino.h>
#include "config.h"


#define BTN_INDEX_UP     0
#define BTN_INDEX_DOWN   1
#define BTN_INDEX_LEFT   2
#define BTN_INDEX_RIGHT  3
#define BTN_INDEX_ENTER  4


struct ButtonState {
  int pin;
  bool lastState;
  bool currentState;
  unsigned long lastDebounceTime;
  bool pressed;
  bool released;
  bool repeat;
  unsigned long nextRepeatAt;
  unsigned long repeatInterval;
  unsigned long pressStartAt;
};


extern ButtonState buttons[5];


void initButtons();
void updateButtons();
bool isButtonPressed(int index);
bool isButtonReleased(int index);   // 松手边沿（一次性）
bool isButtonDown(int index);       // 当前是否按住（电平）
bool isButtonRepeat(int index);     // 按住连发（首按 + 加速重复），一次性消费
unsigned long buttonHoldMs(int index);  // 已按住时长（ms），未按为 0
void clearButtonEvents();                // 丢弃所有未消费的按下/松手/连发事件
bool readButton(int index);

#endif 