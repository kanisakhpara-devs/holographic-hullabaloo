#pragma once
#include <stdint.h>

#define PKT_MAGIC   0xFA
#define PKT_VERSION 1

enum PacketType : uint8_t {
  PKT_STATE     = 1,
  PKT_HEARTBEAT = 2,
  PKT_STATUS    = 3,
};

enum Mode : uint8_t { MODE_OFF = 0, MODE_SLEEP = 1, MODE_IDLE = 2, MODE_TALK = 3 };

enum Emotion : uint8_t {
  EMO_NEUTRAL = 0, EMO_HAPPY, EMO_SMUG, EMO_ANGRY, EMO_SURPRISED, EMO_SAD,
  EMO_CONFUSED, EMO_SLEEPY, EMO_BORED, EMO_SUSPICIOUS, EMO_LAUGHING, EMO_EYEROLL,
  EMO_COUNT
};

enum Viseme : uint8_t { VIS_CLOSED = 0, VIS_AH, VIS_OH, VIS_EE, VIS_OO, VIS_FV, VIS_COUNT };

#pragma pack(push, 1)
struct PacketHeader {
  uint8_t magic;
  uint8_t version;
  uint8_t type;
  uint8_t seq;
};

struct StatePacket {
  PacketHeader hdr;
  uint8_t mode;
  uint8_t emotion;
  uint8_t mouth;
  int8_t  look;
  uint8_t brightness;
  uint8_t crc;
};

struct StatusPacket {
  PacketHeader hdr;
  uint16_t battery_mv;
  uint8_t  flags;
  uint32_t rev_us;
  uint8_t  crc;
};
#pragma pack(pop)

static inline uint8_t crc8(const uint8_t* data, uint32_t len) {
  uint8_t crc = 0;
  for (uint32_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (int b = 0; b < 8; b++) crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
  }
  return crc;
}
