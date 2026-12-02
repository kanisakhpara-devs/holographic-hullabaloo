#pragma once
#include <Arduino.h>
#include "config.h"

typedef uint8_t fb_frame_t[COLUMNS_PER_REV][ROWS][3];

void fb_begin();
fb_frame_t& fb_back();           // only write while no swap is pending
const fb_frame_t& fb_front();
void fb_commit();
bool fb_swap_pending();
void fb_swap();
uint32_t fb_estimated_ma();
