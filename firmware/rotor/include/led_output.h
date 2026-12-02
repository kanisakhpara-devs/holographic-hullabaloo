#pragma once
#include <Arduino.h>
void led_begin();
void led_power(bool on);
void led_send_column(uint16_t column);
uint32_t led_late_columns();
