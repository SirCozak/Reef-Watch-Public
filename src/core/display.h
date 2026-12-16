#pragma once
#include <Arduino.h>

void     displayInit();          // panel, touch, LVGL driver registration
void     displaySetBrightness(uint8_t level);
uint32_t displayLastTouchMs();   // millis() of last touch
void displayPoke();             // count as a touch now (keeps a view open for a screenshot)
void     displaySetAsleep(bool asleep);
void     displaySetShade(uint8_t percent);   // Pro: dark layer over the picture (night dimming); Lite: nothing   // screen switched off by the schedule: the next touch only wakes it
