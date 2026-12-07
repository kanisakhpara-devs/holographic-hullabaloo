// Serial is the binary laptop link (docs/PROTOCOL.md): never print debug text on it.
#include <Arduino.h>
#include "pins.h"
#include "packet.h"
#include "motor.h"
#include "sensors.h"
#include "serial_link.h"
#include "radio_tx.h"

void setup() {
  pinMode(PIN_TALK_BUTTON, INPUT_PULLUP);
  pinMode(PIN_STATUS_LED, OUTPUT);
  serial_begin();
  sensors_begin();
  radio_begin();
  motor_begin();
}

void loop() {
  uint32_t now = millis();
  serial_poll();
  motor_set_target(serial_should_spin());
  motor_update(radio_rotor_rev_us());
  radio_update(now);
  digitalWrite(PIN_STATUS_LED, radio_rotor_ok() ? HIGH : (now / 500) % 2);
  delay(1);
}
