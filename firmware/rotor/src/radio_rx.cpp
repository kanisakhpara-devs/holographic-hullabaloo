#include "radio_rx.h"
#include "packet.h"
#include "radio_config.h"
#include "face.h"
#include "hall_timing.h"
#include "power.h"
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

static uint8_t base_mac[6];
static volatile bool base_known = false;
static volatile bool base_peer_added = false;
static volatile bool have_state = false;
static volatile uint32_t last_packet_ms = 0;
static volatile bool newly_paired = false;
static uint8_t chan_i = 0;
static uint32_t chan_since_ms = 0;
static uint32_t last_status_ms = 0;
static uint8_t seq = 0;

static bool same_mac(const uint8_t* a, const uint8_t* b) { return memcmp(a, b, 6) == 0; }

static void on_recv(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  if (len < (int)sizeof(PacketHeader)) return;
  const PacketHeader* h = (const PacketHeader*)data;
  if (h->magic != PKT_MAGIC || h->version != PKT_VERSION) return;
  if (base_known && !same_mac(info->src_addr, base_mac)) return;

  if (h->type == PKT_STATE && len == (int)sizeof(StatePacket)) {
    const StatePacket* s = (const StatePacket*)data;
    if (crc8(data, sizeof(StatePacket) - 1) != s->crc) return;
    face_set_state(s->mode, s->emotion, s->mouth, s->look, s->brightness);
    have_state = true;
  } else if (h->type == PKT_HEARTBEAT) {
  } else {
    return;
  }
  if (!base_known) {
    memcpy(base_mac, info->src_addr, 6);
    base_known = true;
    newly_paired = true;
  }
  last_packet_ms = millis();
}

static void set_channel(uint8_t ch) {
  esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
}

void radio_begin() {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  esp_wifi_set_ps(WIFI_PS_NONE);
  if (!mac_is_zero(BASE_MAC)) {
    memcpy(base_mac, BASE_MAC, 6);
    base_known = true;
  }
  set_channel(RADIO_CHANNELS[0]);
  chan_since_ms = millis();
  if (esp_now_init() != ESP_OK) {
    Serial.println("radio: esp_now_init failed");
    return;
  }
  esp_now_register_recv_cb(on_recv);
  Serial.printf("radio: rotor MAC %s\n", WiFi.macAddress().c_str());
}

static void add_base_peer() {
  esp_now_peer_info_t p = {};
  memcpy(p.peer_addr, base_mac, 6);
  p.channel = 0;
  p.ifidx = WIFI_IF_STA;
  p.encrypt = false;
  if (esp_now_add_peer(&p) == ESP_OK || esp_now_is_peer_exist(base_mac)) base_peer_added = true;
}

void radio_update(uint32_t now) {
  if (newly_paired) {
    newly_paired = false;
    Serial.printf("radio: paired with base %02X:%02X:%02X:%02X:%02X:%02X (put it in radio_config.h BASE_MAC)\n",
                  base_mac[0], base_mac[1], base_mac[2], base_mac[3], base_mac[4], base_mac[5]);
  }

  uint32_t quiet_since = last_packet_ms > chan_since_ms ? last_packet_ms : chan_since_ms;
  if (now - quiet_since > RADIO_HOP_MS) {
    chan_i = (chan_i + 1) % RADIO_CHANNEL_COUNT;
    set_channel(RADIO_CHANNELS[chan_i]);
    chan_since_ms = now;
  }

  if (base_known && !base_peer_added) add_base_peer();
  bool spinning = hall_spinning();
  if (!base_peer_added || now - last_status_ms < (spinning ? RADIO_STATUS_SPIN_MS : RADIO_STATUS_MS)) return;
  last_status_ms = now;

  StatusPacket s = {};
  s.hdr = {PKT_MAGIC, PKT_VERSION, PKT_STATUS, seq++};
  s.battery_mv = power_battery_mv();
  s.flags = (power_good() ? 1 : 0) | (power_charging() ? 2 : 0);
  s.rev_us = spinning ? hall_rev_us() : 0;
  s.crc = crc8((const uint8_t*)&s, sizeof(s) - 1);
  esp_now_send(base_mac, (const uint8_t*)&s, sizeof(s));
}

bool radio_have_state() { return have_state; }
uint32_t radio_last_packet_ms() { return last_packet_ms; }
