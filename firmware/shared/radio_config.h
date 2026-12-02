#pragma once
#include <stdint.h>

static const uint8_t RADIO_CHANNELS[] = {1, 6, 11};
#define RADIO_CHANNEL_COUNT (sizeof(RADIO_CHANNELS) / sizeof(RADIO_CHANNELS[0]))

// all zeros = pair with the first board heard.
static const uint8_t BASE_MAC[6]  = {0, 0, 0, 0, 0, 0};
static const uint8_t ROTOR_MAC[6] = {0, 0, 0, 0, 0, 0};

#define RADIO_STATE_HZ        5
#define RADIO_STATUS_MS     500
#define RADIO_STATUS_SPIN_MS 40
#define RADIO_HOP_MS       1500
#define ROTOR_LINK_TIMEOUT_MS 2000

static inline bool mac_is_zero(const uint8_t* m) {
  for (int i = 0; i < 6; i++) if (m[i]) return false;
  return true;
}
