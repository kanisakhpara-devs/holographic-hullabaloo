#pragma once
#include <Arduino.h>
void radio_begin();
void radio_update(uint32_t now_ms);
bool radio_have_state();
uint32_t radio_last_packet_ms();
