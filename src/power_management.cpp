#include "power_management.h"
#include "ui_anim.h"
#include "system_init.h"
#include "menu_system.h"  
#include <esp_sleep.h>
#include <driver/gpio.h>
#include <HardwareSerial.h>  
#include "range_finder.h" 
#include "config.h"       


RTC_DATA_ATTR int motionCheckCounter = 0;


RTC_DATA_ATTR unsigned long last_activity_check_time = 0;


PowerState currentPowerState = STATE_ACTIVE;
unsigned long stateTimer = 0;
unsigned long lastSampleTime = 0;
float accelerationSamples[SLIDING_WINDOW_SIZE] = {0};
int sampleIndex = 0;
int validSamples = 0;
bool motionDetectedInWindow = false;


const unsigned char sleep_bitmap_[] PROGMEM = {
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x00, 0x00, 0x00, 0x00, 0x34, 0x00, 0x00, 0x00, 
	0x00, 0x26, 0x00, 0x00, 0x00, 0x00, 0x43, 0xe7, 0x00, 0x00, 0x01, 0xc0, 0x19, 0x00, 0x00, 0x0e, 
	0x00, 0x01, 0x00, 0x00, 0x38, 0x00, 0x01, 0x00, 0x00, 0x60, 0x00, 0x02, 0x00, 0x00, 0xc0, 0x00, 
	0x02, 0x00, 0x01, 0x80, 0x0c, 0x02, 0x00, 0x03, 0x00, 0x00, 0x56, 0x00, 0x02, 0x00, 0x00, 0x04, 
	0x00, 0x06, 0x00, 0x00, 0x0c, 0x00, 0x04, 0x00, 0x08, 0x19, 0x00, 0x04, 0x00, 0x07, 0xf0, 0x80, 
	0x08, 0x00, 0x00, 0x00, 0x80, 0x08, 0x00, 0x00, 0x00, 0x80, 0x08, 0x00, 0x00, 0x00, 0x80, 0x08, 
	0x00, 0x01, 0xf0, 0x80, 0x08, 0x00, 0x00, 0x20, 0x80, 0x08, 0x00, 0x00, 0x60, 0x80, 0x08, 0x0e, 
	0x78, 0x40, 0x80, 0x0c, 0x02, 0x10, 0x40, 0x80, 0x04, 0x04, 0x10, 0x81, 0x80, 0x04, 0x04, 0x20, 
	0xf1, 0x00, 0x02, 0x0b, 0x3c, 0x03, 0x00, 0x03, 0x08, 0x00, 0x02, 0x00, 0x01, 0x00, 0x00, 0x04, 
	0x00, 0x00, 0x80, 0x00, 0x0c, 0x00, 0x00, 0x40, 0x00, 0x18, 0x00, 0x00, 0x30, 0x00, 0x60, 0x00, 
	0x00, 0x1c, 0x01, 0xc0, 0x00, 0x00, 0x03, 0xff, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};


float calculateVariance(float* samples, int count) {
  if (count <= 1) return 0.0f;
  
  
  float sum = 0.0f;
  for (int i = 0; i < count; i++) {
    sum += samples[i];
  }
  float mean = sum / count;
  
  
  float varianceSum = 0.0f;
  for (int i = 0; i < count; i++) {
    float diff = samples[i] - mean;
    varianceSum += diff * diff;
  }
  
  return varianceSum / count;
}


void addAccelerationSample(float acceleration) {
  accelerationSamples[sampleIndex] = acceleration;
  sampleIndex = (sampleIndex + 1) % SLIDING_WINDOW_SIZE;
  
  if (validSamples < SLIDING_WINDOW_SIZE) {
    validSamples++;
  }
}


bool isIMUActiveAdvanced() {
  if (!mpu6050Working) {
    Serial.println("MPU6050 not working, considering as inactive");
    return false;
  }

  
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);
  
  
  float acceleration = sqrt(
    a.acceleration.x * a.acceleration.x +
    a.acceleration.y * a.acceleration.y +
    a.acceleration.z * a.acceleration.z
  );
  
  
  addAccelerationSample(acceleration);
  
  
  if (validSamples >= SLIDING_WINDOW_SIZE / 2) { 
    float variance = calculateVariance(accelerationSamples, validSamples);
    Serial.print("Acceleration variance: ");
    Serial.println(variance);
    
    
    if (variance > VARIANCE_THRESHOLD) {
      Serial.println("Significant motion detected by variance analysis");
      return true;
    }
  }
  
  return false;
}


void configureGPIOWakeup() {
  Serial.println("[配置] 开始执行 ESP32-C3 专用深睡眠防锁死配置...");

  
  gpio_deep_sleep_hold_dis(); 
  
  #if CONFIG_IDF_TARGET_ESP32C3
  
  gpio_hold_dis(GPIO_NUM_4);
  #endif

  
  gpio_config_t io_conf = {};
  io_conf.intr_type = GPIO_INTR_DISABLE;              
  io_conf.mode = GPIO_MODE_INPUT;                     
  io_conf.pin_bit_mask = (1ULL << 4);               
  io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;       
  io_conf.pull_up_en = GPIO_PULLUP_DISABLE;           
  gpio_config(&io_conf);

  
  esp_err_t err = gpio_wakeup_enable(GPIO_NUM_4, GPIO_INTR_LOW_LEVEL);
  if (err == ESP_OK) {
    Serial.println("-> GPIO4 唤醒功能配置【成功】！");
  } else {
    Serial.printf("-> GPIO4 唤醒功能配置失败，错误码：%d\n", err);
  }

  
  err = esp_deep_sleep_enable_gpio_wakeup((1ULL << 4), ESP_GPIO_WAKEUP_GPIO_LOW);
  
  if (err == ESP_OK) {
    Serial.println("-> [成功] GPIO 4 唤醒源已成功注入！");
  } else {
    Serial.printf("-> [失败] 唤醒源注入错误，代码: 0x%x\n", err);
  }

  
  #if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 0, 0)
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON); 
  #endif

  Serial.println("GPIO4 唤醒源配置完成");
}


void preparePeripheralsForSleep() {
  Serial.println("Preparing peripherals for sleep...");
  
  
  sendStopCommandToTOF();
  
  
  if (g_display) {
    Adafruit_SSD1306* display = static_cast<Adafruit_SSD1306*>(g_display);
    
    
    display->ssd1306_command(SSD1306_SETCONTRAST);
    display->ssd1306_command(5); 
    
    
    display->ssd1306_command(SSD1306_SETPRECHARGE);
    display->ssd1306_command(0x22); 
    
    
    display->ssd1306_command(SSD1306_SETVCOMDETECT);
    display->ssd1306_command(0x00); 
    
    
    display->clearDisplay();
    
    
    int x = (display->width() - 39) / 2;  
    int y = (display->height() - 37) / 2; 
    
    display->drawBitmap(x, y, sleep_bitmap_, 39, 37, 1);
    
    
    uiDisplay(display);
    
    Serial.println("OLED display showing sleep pattern with reduced brightness using multiple register adjustments");
  } else {
    Serial.println("g_display is null, cannot show sleep pattern");
  }
  
  Serial.println("Prepared peripherals for sleep");
}


void restorePeripheralsAfterWakeup() {
  Serial.println("Restoring peripherals after wakeup...");
  
  
  if (g_display) {
    Adafruit_SSD1306* display = static_cast<Adafruit_SSD1306*>(g_display);
    
    
    display->ssd1306_command(SSD1306_SETCONTRAST);
    display->ssd1306_command(200); 
    
    
    display->ssd1306_command(SSD1306_SETPRECHARGE);
    display->ssd1306_command(0xF1); 
    
    
    display->ssd1306_command(SSD1306_SETVCOMDETECT);
    display->ssd1306_command(0x20); 
    
    display->clearDisplay(); 
    Serial.println("OLED display restored to normal brightness with default register settings");
  } else {
    Serial.println("g_display is null, cannot restore OLED");
  }
  
  
  gpio_config_t io_conf = {};
  io_conf.intr_type = GPIO_INTR_DISABLE;
  io_conf.mode = GPIO_MODE_INPUT;
  io_conf.pin_bit_mask = (1ULL << 4);
  io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
  io_conf.pull_up_en = GPIO_PULLUP_ENABLE;
  gpio_config(&io_conf);
  
  Serial.println("Restored peripherals after wakeup");
}


void enterDeepSleep() {
  Serial.println("Preparing to enter deep sleep mode...");
  
  
  preparePeripheralsForSleep();
  
  
  configureGPIOWakeup();
  
  Serial.println("Entering deep sleep now...");
  Serial.flush();
  delay(100);
  
  
  esp_deep_sleep_start();
}


bool updatePowerManagement() {
  unsigned long currentTime = millis();
  
  switch (currentPowerState) {
    case STATE_ACTIVE:
      
      if (currentTime - stateTimer >= INTERVAL_5_MIN) {
        Serial.println("5分钟倒计时结束，进入30秒考核期");
        currentPowerState = STATE_LOW_POWER_CHECK;
        stateTimer = currentTime;
        lastSampleTime = currentTime;
        sampleIndex = 0;
        validSamples = 0;
        motionDetectedInWindow = false;
        
        for (int i = 0; i < SLIDING_WINDOW_SIZE; i++) {
          accelerationSamples[i] = 0;
        }
      }
      break;
      
    case STATE_LOW_POWER_CHECK:
      
      if (currentTime - lastSampleTime >= SAMPLING_INTERVAL_MS) {
        lastSampleTime = currentTime;
        
        
        if (isIMUActiveAdvanced()) {
          motionDetectedInWindow = true;
          Serial.println("在考核期内检测到用户活动，立即返回活跃状态");
          
          
          currentPowerState = STATE_ACTIVE;
          stateTimer = currentTime;
          return true; 
        }
      }
      
      
      if (currentTime - stateTimer >= LOW_POWER_CHECK_DURATION) {
        if (!motionDetectedInWindow) {
          Serial.println("30秒考核期结束，未检测到活动，进入深度睡眠");
          enterDeepSleep();
          
          return false;
        } else {
          
          currentPowerState = STATE_ACTIVE;
          stateTimer = currentTime;
        }
      }
      break;
  }
  
  return true; 
}


void initPowerManagement() {
  Serial.println("Initializing power management...");
  
  
  if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_UNDEFINED) {
    Serial.println("Woke up from deep sleep");
    
    
    switch (esp_sleep_get_wakeup_cause()) {
      case ESP_SLEEP_WAKEUP_TIMER: {
        Serial.println("Woken up by timer");
        break;
      }
      case ESP_SLEEP_WAKEUP_GPIO: {
        Serial.println("Woken up by GPIO (button press)");
        motionCheckCounter = 0; 
        
        restorePeripheralsAfterWakeup();
        break;
      }
      default: {
        Serial.println("Woken up by other source");
        break;
      }
    }
    
    
    currentPowerState = STATE_ACTIVE;
    stateTimer = millis();
  } else {
    
    currentPowerState = STATE_ACTIVE;
    stateTimer = millis();
  }
  
  
  gpio_config_t io_conf = {};
  io_conf.intr_type = GPIO_INTR_DISABLE;
  io_conf.mode = GPIO_MODE_INPUT;
  io_conf.pin_bit_mask = (1ULL << 4);
  io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
  io_conf.pull_up_en = GPIO_PULLUP_ENABLE;
  gpio_config(&io_conf);
}