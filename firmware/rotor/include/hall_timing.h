#pragma once
#include <Arduino.h>
void hall_begin();
uint32_t hall_rev_us();
bool hall_spinning();
uint32_t hall_pulses();
