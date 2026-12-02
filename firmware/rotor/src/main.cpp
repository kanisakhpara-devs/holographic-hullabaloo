#include <Arduino.h>
#include "pins.h"
#include "config.h"
#include "packet.h"
#include "hall_timing.h"
#include "column_timer.h"
#include "led_output.h"
#include "framebuffer.h"
#include "face.h"
#include "radio_rx.h"
#include "power.h"

void setup() {
  Serial.begin(115200);
  pinMode(PIN_STATUS_LED, OUTPUT);
  power_begin();
  fb_begin();
  led_begin();
  face_begin();
  column_timer_begin();
  hall_begin();
  radio_begin();
}

void loop() {
  uint32_t now = millis();
  radio_update(now);
  face_update(now);
  bool spinning = hall_spinning();
  if (!spinning) fb_swap();
  led_power(spinning && power_leds_allowed());
  bool base = radio_have_state() && now - radio_last_packet_ms() < HEARTBEAT_TIMEOUT_MS;
  digitalWrite(PIN_STATUS_LED, (now / (base ? 125 : 500)) % 2);
  static uint32_t last_print = 0;
  if (now - last_print > 2000) {
    last_print = now;
    Serial.printf("rev %lu us, spinning %d, pulses %lu, late cols %lu, %u mV, pgood %d, base %d, LED est %lu mA\n",
                  (unsigned long)hall_rev_us(), spinning, (unsigned long)hall_pulses(),
                  (unsigned long)led_late_columns(), power_battery_mv(), power_good(), base,
                  (unsigned long)fb_estimated_ma());
  }
  delay(1);
}
