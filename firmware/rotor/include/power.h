#pragma once
#include <Arduino.h>
#define BATTERY_LED_CUTOFF_MV 3400
void power_begin();
uint16_t power_battery_mv();
bool power_good();
bool power_charging();
bool power_leds_allowed();
