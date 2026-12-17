#include "sub_menu_template.h"
#include "ui_anim.h"
#include <Adafruit_SSD1306.h>
#include "button_handler.h"
#include "cjk_text.h"
#include "menu_system.h"


TemplateState templateState = {0, 0, 0};

void initTemplateSubMenu() {
  
  templateState.param1 = 0;
  templateState.param2 = 0;
  templateState.selectedField = 0;
}

void drawTemplateSubMenuScreen() {
  if (!g_display) return;
  
  Adafruit_SSD1306* display = static_cast<Adafruit_SSD1306*>(g_display);
  display->clearDisplay();
  
  
  uiHeader(display);
  display->setTextSize(1);
  display->setTextColor(WHITE);
  drawCN(display, 5, 0, "子菜单模板");
  
  
  display->setTextColor(WHITE);
  display->setTextSize(1);
  drawCN(display, 6, 16, "参数1:");
  
  if (templateState.selectedField == TEMPLATE_FIELD_PARAM1) {
    display->fillRect(64, 16, SCREEN_WIDTH - 64, 16, WHITE);
    display->setTextColor(BLACK);
  }
  char param1Str[10];
  dtostrf(templateState.param1, 4, 1, param1Str);
  drawCN(display, 72, 16, param1Str);
  
  
  display->setTextColor(WHITE);
  drawCN(display, 6, 32, "参数2:");
  
  if (templateState.selectedField == TEMPLATE_FIELD_PARAM2) {
    display->fillRect(64, 32, SCREEN_WIDTH - 64, 16, WHITE);
    display->setTextColor(BLACK);
  }
  char param2Str[10];
  itoa(templateState.param2, param2Str, 10);
  drawCN(display, 72, 32, param2Str);
  
  
  display->setTextColor(WHITE);
  if (templateState.selectedField == TEMPLATE_FIELD_SAVE) {
    display->fillRect(0, 48, SCREEN_WIDTH, 16, WHITE);
    display->setTextColor(BLACK);
  }
  drawCN(display, 6, 48, "保存设置");
  
  
  uiDisplay(display);
}

void handleTemplateSubMenuInput() {
  if (!g_display) return;
  
  bool needRedraw = false;
  
  
  if (isButtonPressed(BTN_INDEX_UP)) {
    if (templateState.selectedField > 0) {
      templateState.selectedField--;
      needRedraw = true;
    }
  }
  
  if (isButtonPressed(BTN_INDEX_DOWN)) {
    if (templateState.selectedField < TEMPLATE_FIELD_COUNT - 1) {
      templateState.selectedField++;
      needRedraw = true;
    }
  }
  
  
  if (templateState.selectedField == TEMPLATE_FIELD_PARAM1) {
    if (isButtonPressed(BTN_INDEX_LEFT)) {
      templateState.param1 -= 0.1;  
      if (templateState.param1 < 0.0) templateState.param1 = 0.0;
      needRedraw = true;
    }
    if (isButtonPressed(BTN_INDEX_RIGHT)) {
      templateState.param1 += 0.1;
      
      needRedraw = true;
    }
  }
  else if (templateState.selectedField == TEMPLATE_FIELD_PARAM2) {
    if (isButtonPressed(BTN_INDEX_LEFT)) {
      templateState.param2 -= 1;
      if (templateState.param2 < 0) templateState.param2 = 0;
      needRedraw = true;
    }
    if (isButtonPressed(BTN_INDEX_RIGHT)) {
      templateState.param2 += 1;
      
      needRedraw = true;
    }
  }
  
  
  if (uiConfirmClicked()) {
    if (templateState.selectedField == TEMPLATE_FIELD_SAVE) {
      Serial.println("Template SubMenu Saved");
      
      
      leaveSettingsPage();
      return;
    }
  }
  
  if (needRedraw) {
    drawTemplateSubMenuScreen();
  }
}