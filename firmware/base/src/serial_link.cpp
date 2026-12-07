#include "serial_link.h"
#include "pins.h"
#include "packet.h"
#include "radio_tx.h"
#include "sensors.h"

enum : uint8_t { CMD_FACE = 1, CMD_MOUTH, CMD_POWER, CMD_PING, CMD_BRIGHTNESS, CMD_SLEEP_ANIM, CMD_TEST_EMOTION, CMD_LOOK };
enum : uint8_t { RX_PROXIMITY = 1, RX_BUTTON, RX_PONG, RX_ROTOR_STATUS, RX_BRIGHTNESS_ACK, RX_ROTOR_POWER, RX_ROTOR_SPIN };
static const uint8_t H_TX = 0xA5, H_RX = 0x5A;

static const uint32_t TALK_HOLD_MS = 400;
static const uint32_t TEST_EMOTION_MS = 3000;
static const uint32_t DEEP_SLEEP_AFTER_MS = 600000;
static const uint32_t ROTOR_STATUS_EVERY_MS = 5000;
static const uint32_t ROTOR_REPORT_EVERY_MS = 1000;
static const uint32_t BUTTON_DEBOUNCE_MS = 30;

static bool awake = false;
static uint32_t last_near_ms = 0;
static uint8_t current_mode = MODE_SLEEP;
static uint8_t emotion = EMO_NEUTRAL, mouth = VIS_CLOSED, brightness = 255;
static int8_t look = 0;
static uint32_t last_open_mouth_ms = 0;
static bool talked = false;
static uint8_t test_emotion = 0xFF;
static uint32_t test_until_ms = 0;

static uint8_t buf[64];
static uint8_t buf_n = 0;

static int8_t rotor_ok_sent = -1;
static uint32_t rotor_status_ms = 0;
static uint32_t rotor_report_ms = 0;
static int8_t near_sent = -1;
static bool button_down = false;
static uint32_t button_change_ms = 0;

static void send(uint8_t cmd, uint8_t a = 0, uint8_t b = 0) {
  if (Serial.availableForWrite() < 5) return;
  uint8_t p[5] = {H_RX, cmd, a, b, (uint8_t)(cmd + a + b)};
  Serial.write(p, 5);
}

static void handle(uint8_t cmd, uint8_t a, uint8_t b, uint32_t now) {
  switch (cmd) {
    case CMD_FACE:
      if (a < EMO_COUNT) emotion = a;
      break;
    case CMD_MOUTH:
      if (a < VIS_COUNT) mouth = a;
      if (mouth != VIS_CLOSED) {
        last_open_mouth_ms = now;
        talked = true;
      }
      break;
    case CMD_POWER:
      awake = a != 0;
      break;
    case CMD_PING:
      send(RX_PONG);
      break;
    case CMD_BRIGHTNESS:
      brightness = a;
      send(RX_BRIGHTNESS_ACK, brightness);
      break;
    case CMD_SLEEP_ANIM:
      break;
    case CMD_TEST_EMOTION:
      if (a < EMO_COUNT) {
        test_emotion = a;
        test_until_ms = now + TEST_EMOTION_MS;
      }
      break;
    case CMD_LOOK:
      look = (int8_t)a;
      if (look > 100) look = 100;
      if (look < -100) look = -100;
      break;
    default:
      break;
  }
}

static bool parse(uint32_t now) {
  bool got = false;
  for (;;) {
    uint8_t i = 0;
    while (i < buf_n && buf[i] != H_TX) i++;
    if (i) {
      memmove(buf, buf + i, buf_n - i);
      buf_n -= i;
    }
    if (buf_n < 5) break;
    uint8_t cmd = buf[1], a = buf[2], b = buf[3];
    if ((uint8_t)(cmd + a + b) == buf[4]) {
      handle(cmd, a, b, now);
      got = true;
      memmove(buf, buf + 5, buf_n - 5);
      buf_n -= 5;
    } else {
      memmove(buf, buf + 1, buf_n - 1);
      buf_n -= 1;
    }
  }
  return got;
}

static void report_rotor(uint32_t now) {
  bool ok = radio_rotor_ok();
  if (ok != (rotor_ok_sent == 1) || now - rotor_status_ms >= ROTOR_STATUS_EVERY_MS) {
    send(RX_ROTOR_STATUS, ok ? 1 : 0);
    rotor_ok_sent = ok ? 1 : 0;
    rotor_status_ms = now;
  }
  if (!ok || now - rotor_report_ms < ROTOR_REPORT_EVERY_MS) return;
  uint16_t mv;
  uint8_t flags;
  uint32_t rev, age;
  if (!radio_rotor_status(&mv, &flags, &rev, &age)) return;
  rotor_report_ms = now;
  int a = ((int)mv - 2500) / 10;
  if (a < 0) a = 0;
  if (a > 255) a = 255;
  send(RX_ROTOR_POWER, (uint8_t)a, flags & 3);
  uint32_t rpm = rev ? 60000000UL / rev : 0;
  if (rpm > 65535) rpm = 65535;
  send(RX_ROTOR_SPIN, rpm >> 8, rpm & 0xFF);
}

static void report_inputs(uint32_t now) {
  bool down = digitalRead(PIN_TALK_BUTTON) == LOW;
  if (down != button_down && now - button_change_ms >= BUTTON_DEBOUNCE_MS) {
    button_down = down;
    button_change_ms = now;
    if (down) send(RX_BUTTON);
  }
  bool near = sensors_someone_near();
  if ((int8_t)near != near_sent) {
    if (near_sent != -1 || near) send(RX_PROXIMITY, near ? 1 : 0);
    near_sent = near ? 1 : 0;
  }
}

void serial_begin() {
  Serial.setRxBufferSize(512);
  Serial.begin(921600);
  Serial.setTxTimeoutMs(0);
}

bool serial_poll() {
  uint32_t now = millis();
  while (Serial.available() && buf_n < sizeof(buf)) buf[buf_n++] = (uint8_t)Serial.read();
  bool got = parse(now);
  if (buf_n == sizeof(buf)) buf_n = 0;

  uint8_t mode;
  if (sensors_someone_near() || awake) last_near_ms = now;
  if (!awake) mode = (now - last_near_ms >= DEEP_SLEEP_AFTER_MS) ? MODE_OFF : MODE_SLEEP;
  else if (talked && now - last_open_mouth_ms < TALK_HOLD_MS) mode = MODE_TALK;
  else mode = MODE_IDLE;
  uint8_t emo = emotion;
  if (test_emotion != 0xFF) {
    if ((int32_t)(test_until_ms - now) > 0) {
      emo = test_emotion;
      if (mode == MODE_OFF) mode = MODE_IDLE;
    } else {
      test_emotion = 0xFF;
    }
  }
  current_mode = mode;
  radio_set_state(mode, emo, mouth, look, brightness);

  report_inputs(now);
  report_rotor(now);
  return got;
}

bool serial_awake() { return awake; }

bool serial_should_spin() { return current_mode != MODE_OFF; }
