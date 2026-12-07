#pragma once
#include <Arduino.h>
void serial_begin();
bool serial_poll();
bool serial_awake();
bool serial_should_spin();
