#include "button_handler.h"

ButtonState buttons[5] = {
  {BTN_UP, HIGH, HIGH, 0, false, false, false, 0, 0},
  {BTN_DOWN, HIGH, HIGH, 0, false, false, false, 0, 0},
  {BTN_LEFT, HIGH, HIGH, 0, false, false, false, 0, 0},
  {BTN_RIGHT, HIGH, HIGH, 0, false, false, false, 0, 0},
  {BTN_ENTER, HIGH, HIGH, 0, false, false, false, 0, 0}
};

void initButtons() {
  pinMode(BTN_UP, INPUT_PULLUP);
  pinMode(BTN_DOWN, INPUT_PULLUP);
  pinMode(BTN_LEFT, INPUT_PULLUP);
  pinMode(BTN_RIGHT, INPUT_PULLUP);
  pinMode(BTN_ENTER, INPUT_PULLUP);
  
  for (int i = 0; i < 5; i++) {
    
    bool initialState = digitalRead(buttons[i].pin);
    buttons[i].lastState = initialState;
    buttons[i].currentState = initialState;
    buttons[i].lastDebounceTime = 0;
    buttons[i].pressed = false;
    buttons[i].released = false;
  }
}

bool readButton(int index) {
  if (index < 0 || index >= 5) return false;
  
  ButtonState& btn = buttons[index];
  bool reading = digitalRead(btn.pin);
  
  
  if (reading != btn.lastState) {
    btn.lastDebounceTime = millis();
  }
  
  
  btn.lastState = reading;

  
  if ((millis() - btn.lastDebounceTime) > DEBOUNCE_DELAY) {
    if (reading != btn.currentState) {
      btn.currentState = reading;
      
      
      if (btn.currentState == LOW) {
        btn.pressed = true;
        btn.pressStartAt = millis();
        btn.nextRepeatAt = millis() + BTN_REPEAT_DELAY;
        btn.repeatInterval = BTN_REPEAT_FIRST;
        return true;
      } else {
        btn.released = true;
      }
    }
  }
  
  return false;
}

void clearButtonEvents() {
  for (int i = 0; i < 5; i++) {
    buttons[i].pressed = false;
    buttons[i].released = false;
    buttons[i].repeat = false;
    buttons[i].nextRepeatAt = 0;
  }
}

void updateButtons() {
  const unsigned long now = millis();
  for (int i = 0; i < 5; i++) {
    // 清掉上一轮没人消费的边沿事件，避免跨页面误触发（按下 / 松手都只在本轮有效）
    buttons[i].released = false;
    buttons[i].pressed = false;
    readButton(i);

    // 长按连发：延迟后按当前间隔产生一次，间隔逐渐缩短（加速）
    ButtonState& btn = buttons[i];
    if (btn.currentState == LOW && btn.nextRepeatAt != 0 && now >= btn.nextRepeatAt) {
      btn.repeat = true;
      if (btn.repeatInterval > BTN_REPEAT_MIN) {
        btn.repeatInterval = (btn.repeatInterval > BTN_REPEAT_MIN + BTN_REPEAT_STEP)
                                 ? btn.repeatInterval - BTN_REPEAT_STEP
                                 : BTN_REPEAT_MIN;
      }
      btn.nextRepeatAt = now + btn.repeatInterval;
    }
    if (btn.currentState == HIGH) {
      btn.nextRepeatAt = 0;
      btn.repeat = false;
    }
  }
}

bool isButtonReleased(int index) {
  if (index < 0 || index >= 5) return false;
  bool released = buttons[index].released;
  if (released) {
    buttons[index].released = false;
  }
  return released;
}

unsigned long buttonHoldMs(int index) {
  if (index < 0 || index >= 5) return 0;
  const ButtonState& btn = buttons[index];
  if (btn.currentState != LOW || btn.pressStartAt == 0) return 0;
  return millis() - btn.pressStartAt;
}

bool isButtonRepeat(int index) {
  if (index < 0 || index >= 5) return false;
  bool hit = buttons[index].pressed || buttons[index].repeat;
  buttons[index].pressed = false;
  buttons[index].repeat = false;
  return hit;
}

bool isButtonDown(int index) {
  if (index < 0 || index >= 5) return false;
  return buttons[index].currentState == LOW;
}

bool isButtonPressed(int index) {
  if (index < 0 || index >= 5) return false;
  
  
  bool pressed = buttons[index].pressed;
  if (pressed) {
    buttons[index].pressed = false;
  }
  return pressed;
}
