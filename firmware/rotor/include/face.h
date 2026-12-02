#pragma once
#include <Arduino.h>

void face_begin();
void face_update(uint32_t now_ms);
void face_set_state(uint8_t mode, uint8_t emotion, uint8_t mouth, int8_t look, uint8_t brightness);
bool face_data_ok();
