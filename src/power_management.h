#ifndef POWER_MANAGEMENT_H
#define POWER_MANAGEMENT_H

#include <Arduino.h>
#include <esp_sleep.h>
#include <Adafruit_MPU6050.h>


#define INTERVAL_5_MIN (5 * 60 * 1000UL)        
#define LOW_POWER_CHECK_DURATION (30 * 1000UL)  
#define SAMPLING_INTERVAL_MS 500                
#define SLIDING_WINDOW_SIZE 10                  
#define VARIANCE_THRESHOLD 0.5f                 


enum PowerState {
  STATE_ACTIVE,           
  STATE_LOW_POWER_CHECK   
};


extern RTC_DATA_ATTR int motionCheckCounter;
extern RTC_DATA_ATTR unsigned long last_activity_check_time;


extern PowerState currentPowerState;
extern unsigned long stateTimer;
extern unsigned long lastSampleTime;
extern float accelerationSamples[SLIDING_WINDOW_SIZE];
extern int sampleIndex;
extern int validSamples;
extern bool motionDetectedInWindow;


void initPowerManagement();


bool updatePowerManagement();


bool isIMUActiveAdvanced();


float calculateVariance(float* samples, int count);


void addAccelerationSample(float acceleration);


void enterDeepSleep();


void preparePeripheralsForSleep();


void restorePeripheralsAfterWakeup();


void configureGPIOWakeup();

#endif 