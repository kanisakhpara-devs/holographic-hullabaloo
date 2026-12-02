#pragma once
#include <Arduino.h>
void motor_begin();
void motor_set_target(bool spin);
void motor_update(uint32_t rotor_rev_us);
