#include "radio_tx.h"
#include "packet.h"
#include "radio_config.h"
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

static const uint8_t BROADCAST[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static uint8_t rotor_mac[6];
static volatile bool rotor_known = false;
static bool rotor_peer_added = false;
static uint8_t channel = 1;

static StatePacket state = {};
static bool state_dirty = true;
static uint32_t last_send_ms = 0;
static uint8_t seq = 0;

static portMUX_TYPE status_lock = portMUX_INITIALIZER_UNLOCKED;
static StatusPacket last_status = {};
static volatile bool have_status = false;
static volatile uint32_t status_ms = 0;

static uint8_t pick_channel() {
  int n = WiFi.scanNetworks(false, true);
  int best = RADIO_CHANNELS[0];
  long best_score = LONG_MAX;
  for (size_t c = 0; c < RADIO_CHANNEL_COUNT; c++) {
    long score = 0;
    for (int i = 0; i < n; i++) {
      int d = abs(WiFi.channel(i) - RADIO_CHANNELS[c]);
      if (d <= 2) score += 100 + WiFi.RSSI(i);
    }
    if (score < best_score) {
      best_score = score;
      best = RADIO_CHANNELS[c];
    }
  }
  WiFi.scanDelete();
  return (uint8_t)best;
}

static void on_recv(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  if (len != (int)sizeof(StatusPacket)) return;
  const StatusPacket* s = (const StatusPacket*)data;
  if (s->hdr.magic != PKT_MAGIC || s->hdr.version != PKT_VERSION || s->hdr.type != PKT_STATUS) return;
  if (crc8(data, sizeof(StatusPacket) - 1) != s->crc) return;
  if (rotor_known && memcmp(info->src_addr, rotor_mac, 6) != 0) return;
  if (!rotor_known) {
    memcpy(rotor_mac, info->src_addr, 6);
    rotor_known = true;
  }
  portENTER_CRITICAL(&status_lock);
  last_status = *s;
  portEXIT_CRITICAL(&status_lock);
  status_ms = millis();
  have_status = true;
}

static bool add_peer(const uint8_t* mac) {
  if (esp_now_is_peer_exist(mac)) return true;
  esp_now_peer_info_t p = {};
  memcpy(p.peer_addr, mac, 6);
  p.channel = channel;
  p.ifidx = WIFI_IF_STA;
  p.encrypt = false;
  return esp_now_add_peer(&p) == ESP_OK;
}

void radio_begin() {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  esp_wifi_set_ps(WIFI_PS_NONE);
  channel = pick_channel();
  esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE);
  if (!mac_is_zero(ROTOR_MAC)) {
    memcpy(rotor_mac, ROTOR_MAC, 6);
    rotor_known = true;
  }
  if (esp_now_init() != ESP_OK) return;
  esp_now_register_recv_cb(on_recv);
  add_peer(BROADCAST);
  state.mode = MODE_OFF;
  state.emotion = EMO_NEUTRAL;
  state.mouth = VIS_CLOSED;
  state.look = 0;
  state.brightness = 255;
}

void radio_set_state(uint8_t mode, uint8_t emotion, uint8_t mouth, int8_t look, uint8_t brightness) {
  if (mode != state.mode || emotion != state.emotion || mouth != state.mouth || look != state.look ||
      brightness != state.brightness)
    state_dirty = true;
  state.mode = mode;
  state.emotion = emotion;
  state.mouth = mouth;
  state.look = look;
  state.brightness = brightness;
}

void radio_update(uint32_t now) {
  if (rotor_known && !rotor_peer_added) rotor_peer_added = add_peer(rotor_mac);
  if (!state_dirty && now - last_send_ms < 1000 / RADIO_STATE_HZ) return;
  state.hdr = {PKT_MAGIC, PKT_VERSION, PKT_STATE, seq++};
  state.crc = crc8((const uint8_t*)&state, sizeof(state) - 1);
  esp_now_send(rotor_peer_added ? rotor_mac : BROADCAST, (const uint8_t*)&state, sizeof(state));
  last_send_ms = now;
  state_dirty = false;
}

bool radio_rotor_status(uint16_t* battery_mv, uint8_t* flags, uint32_t* rev_us, uint32_t* age_ms) {
  if (!have_status) return false;
  portENTER_CRITICAL(&status_lock);
  StatusPacket s = last_status;
  portEXIT_CRITICAL(&status_lock);
  if (battery_mv) *battery_mv = s.battery_mv;
  if (flags) *flags = s.flags;
  if (rev_us) *rev_us = s.rev_us;
  if (age_ms) *age_ms = millis() - status_ms;
  return true;
}

bool radio_rotor_ok() { return have_status && millis() - status_ms < ROTOR_LINK_TIMEOUT_MS; }

uint32_t radio_rotor_rev_us() {
  uint32_t rev = 0;
  if (!radio_rotor_ok() || !radio_rotor_status(nullptr, nullptr, &rev, nullptr)) return 0;
  return rev;
}
