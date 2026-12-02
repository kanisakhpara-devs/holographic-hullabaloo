#include "power.h"
#include "pins.h"

static bool leds_ok = true;
static uint32_t last_check_ms = 0;

void power_begin() {
  pinMode(PIN_PGOOD, INPUT_PULLUP);
  pinMode(PIN_CHG, INPUT_PULLUP);
  analogSetPinAttenuation(PIN_VBAT_SENSE, ADC_11db);
}

uint16_t power_battery_mv() {
  uint32_t sum = 0;
  for (int i = 0; i < 8; i++) sum += analogReadMilliVolts(PIN_VBAT_SENSE);
  return (uint16_t)(sum * 2 / 8);
}

bool power_good() { return digitalRead(PIN_PGOOD) == LOW; }
bool power_charging() { return digitalRead(PIN_CHG) == LOW; }

bool power_leds_allowed() {
  if (power_good()) {
    leds_ok = true;
    return true;
  }
  uint32_t now = millis();
  if (now - last_check_ms < 200) return leds_ok;
  last_check_ms = now;
  uint16_t mv = power_battery_mv();
  if (leds_ok && mv < BATTERY_LED_CUTOFF_MV) leds_ok = false;
  else if (!leds_ok && mv > BATTERY_LED_CUTOFF_MV + 100) leds_ok = true;
  return leds_ok;
}
