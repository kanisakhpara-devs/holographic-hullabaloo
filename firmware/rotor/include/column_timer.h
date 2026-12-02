#pragma once
#include <Arduino.h>
void column_timer_begin();
uint16_t column_timer_current();
void column_timer_sync(uint32_t rev_us);
void column_timer_stop();
