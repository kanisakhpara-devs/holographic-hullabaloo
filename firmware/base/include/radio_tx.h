#pragma once
#include <Arduino.h>
void radio_begin();
void radio_update(uint32_t now_ms);
void radio_set_state(uint8_t mode, uint8_t emotion, uint8_t mouth, int8_t look, uint8_t brightness);
bool radio_rotor_status(uint16_t* battery_mv, uint8_t* flags, uint32_t* rev_us, uint32_t* age_ms);
bool radio_rotor_ok();
uint32_t radio_rotor_rev_us();
