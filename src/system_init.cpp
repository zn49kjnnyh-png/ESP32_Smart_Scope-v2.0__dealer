#include "system_init.h"
#include "ui_anim.h"
#include "button_handler.h"
#include "menu_system.h"
#include "wind_compensation.h"
#include "bullet_velocity.h"
#include "crosshair_settings.h"
#include "arc_points_settings.h"
#include "sensor_calibration.h"
#include "display_settings.h"
#include "self_test.h"
#include "cjk_text.h"
#include "ammo_count.h"
#include "preset_manager.h"
#include "range_finder.h"
#include "ballistic_calc.h"
#include "eeprom_manager.h"
#include "main_display.h"
#include "ballistic_calibration.h"
#include "power_management.h"
#include "ui_wipe.h"

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
Adafruit_MPU6050 mpu;

bool mpu6050Working = false;

MPU6050CalibrationData cachedMPUCalibrationData;

// 画开机画面到缓冲（progress 0~1 渐显；showText 控制版本号闪烁）
static void drawBootFrame(float progress, bool showText) {
  Adafruit_SSD1306* d = &display;
  d->clearDisplay();

  const int centerX = SCREEN_WIDTH / 2;
  const int centerY = SCREEN_HEIGHT / 2;

  if (progress > 0.2f) {
    int outerRadius = (int)(15 * progress);
    if (outerRadius > 15) outerRadius = 15;
    for (int angle = 0; angle < 360; angle += 10) {
      float rad = angle * PI / 180.0f;
      int x1 = centerX + (int)(outerRadius * cos(rad));
      int y1 = centerY + (int)(outerRadius * sin(rad));
      int x2 = centerX + (int)((outerRadius - 1) * cos(rad));
      int y2 = centerY + (int)((outerRadius - 1) * sin(rad));
      d->drawLine(x1, y1, x2, y2, WHITE);
    }
  }
  if (progress > 0.1f) {
    int crossSize = (int)(8 * progress);
    if (crossSize > 8) crossSize = 8;
    d->drawLine(centerX, centerY - crossSize, centerX, centerY + crossSize, WHITE);
    d->drawLine(centerX - crossSize, centerY, centerX + crossSize, centerY, WHITE);
  }
  if (progress > 0.3f) d->drawPixel(centerX, centerY, WHITE);
  if (progress > 0.5f && showText) {
    d->setTextSize(1);
    d->setTextColor(WHITE);
    drawCN(d, (SCREEN_WIDTH - textWidthCN("DSD-v1.0__dealer")) / 2, centerY + 16, "DSD-v1.0__dealer");
  }
}

void showBootAnimation() {
  Adafruit_SSD1306* d = &::display;

  static uint8_t frameBlack[SCREEN_WIDTH / 8 * SCREEN_HEIGHT];
  static uint8_t frameFirst[SCREEN_WIDTH / 8 * SCREEN_HEIGHT];

  // 1) 黑屏 → logo 转场 → 开机动画（揭出 60% 进度，准星已成形）
  memset(frameBlack, 0, sizeof(frameBlack));
  drawBootFrame(0.6f, false);
  memcpy(frameFirst, d->getBuffer(), sizeof(frameFirst));
  uiWipeBegin(frameBlack, frameFirst);
  uiWipeRunBlocking(d);

  // 2) 续播渐显动画（0.6 → 1.0，准星收尾 + 版本号出现）
  const int animationSteps = 20;
  for (int step = 12; step <= animationSteps; step++) {
    float progress = (float)step / animationSteps;
    bool showText = (((int)(progress * 10)) % 2 == 0) || progress > 0.8f;
    drawBootFrame(progress, showText);
    d->display();
    delay(50);
  }
  // 3) 完整画面停留 + 文字闪烁（约 0.6s）
  for (int i = 0; i < 6; i++) {
    drawBootFrame(1.0f, (i % 2) == 0);
    d->display();
    delay(100);
  }
}

void initSystem() {
  Serial.begin(115200);
  Serial.println();
  Serial.println(F("[FW] SmartScope classic-menu build 2026-12-17"));  // 烧录后串口可见，用于确认新固件确实运行
  Serial.println("System Initialization Starting...");
  
  Wire.begin(MPU6050_SDA, MPU6050_SCL);
  Wire.setClock(I2C_CLOCK_HZ);   // 400 kHz：全屏帧约 92ms → 23ms
  
  if (!initDisplay()) {
    Serial.println(F("Display initialization failed!"));
    for (;;);
  }
  
  showBootAnimation();
  
  mpu6050Working = initSensors();
  
  initEEPROM();
  loadDisplaySettings();
  applyDisplayContrast();
  
  initModules();
  
  loadSystemState();
  
  showSelfTestAtBoot();
  
  checkStartupMode();
  
  Serial.println("System Initialization Complete!");
}

bool initDisplay() {
  if (!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    Serial.println(F("SSD1306 allocation failed"));
    return false;
  }
  
  display.setRotation(0);
  display.ssd1306_command(0xA0); 
  display.clearDisplay();
  display.display();
  
  g_display = &display;
  
  Serial.println("Display initialized successfully");
  return true;
}

bool initSensors() {
  Serial.println("Scanning I2C bus for devices...");
  for (byte addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    byte error = Wire.endTransmission();
    if (error == 0) {
      Serial.print("I2C device found at address 0x");
      Serial.println(addr, HEX);
    }
  }
  
  if (!mpu.begin(MPU6050_ADDR)) {
    Serial.println("Failed to find MPU6050 chip");
    return false;
  } else {
    Serial.println("MPU6050 Found!");
    
    mpu.setGyroRange(MPU6050_RANGE_500_DEG);
    mpu.setAccelerometerRange(MPU6050_RANGE_2_G);
    mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);
    
    return true;
  }
}

void initModules() {
  initButtons();
  initMenuSystem();
  initWindCompensation();
  initBulletVelocity();
  initCrosshairSettings();
  initArcPointsSettings();
  initSensorCalibration();
  initAmmoCount();
  initPresetManager();
  initRangeFinder();
  initMainDisplay();
  
  Serial.println("All modules initialized");
}

void loadSystemState() {
  int activePreset = loadActivePreset();
  Serial.print("Loading active preset: ");
  Serial.println(activePreset + 1);
  loadPresetToCurrentState(activePreset);
  presetManagerState.selectedPreset = activePreset;
  
  loadMPU6050Calibration(cachedMPUCalibrationData);
  Serial.print("MPU6050 calibration loaded - isCalibrated: ");
  Serial.println(cachedMPUCalibrationData.isCalibrated ? "true" : "false");
}