# Laptop <-> base ESP32-S3 serial protocol

Implemented by `software/companion/device.py` and `firmware/base/src/serial_link.cpp`, tested by `software/tests/test_device.py`.

## Link

- USB serial (CDC) on the ESP32-S3 native USB, VID:PID `303A:1001`, 921600 baud, 8N1, no flow control.
- DTR and RTS held low.
- Binary, fixed 5 byte packets, no length field, no escaping.
- Laptop to device packets start with `0xA5`. Device to laptop packets start with `0x5A`.
- Layout: `[header, cmd, a, b, checksum]` with `checksum = (cmd + a + b) & 0xFF`. The header is not summed.
- Unused `a` or `b` are sent as `0x00`.

## Resync

Drop bytes until the header is first, wait for 5, check the sum. Bad sum: drop one byte and search again.

## Laptop to device (header 0xA5)

| cmd | name | a | b | meaning |
|---|---|---|---|---|
| 1 | FACE | emotion index 0..11 | 0 | show this face |
| 2 | MOUTH | viseme index 0..5 | 0 | show this mouth shape |
| 3 | POWER | 0 sleep, 1 awake | 0 | sleeping: dim sleepy face, keeps spinning. awake: show |
| 4 | PING | 0 | 0 | heartbeat, device answers PONG |
| 5 | BRIGHTNESS | cap 0..255 | 0 | LED brightness cap, device answers BRIGHTNESS_ACK |
| 6 | SLEEP_ANIM | 0 | 0 | reserved, device ignores it for now |
| 7 | SHOW_EMOTION_TEST | emotion index 0..11 | 0 | hold this face for 3 s (diagnostics), then go back |
| 8 | LOOK | head turn in columns, signed (-100..100, two's complement) | 0 | turn the whole head (music bobbing). 0 = straight ahead |

Emotion index order: `neutral happy smug angry surprised sad confused sleepy bored suspicious laughing eyeroll`
(0 to 11). Viseme index order: `closed ah oh ee oo fv` (0 to 5).

Examples (hex):

| what | bytes | check |
|---|---|---|
| FACE smug (index 2) | `a5 01 02 00 03` | 1 + 2 + 0 = 3 |
| MOUTH ee (index 3) | `a5 02 03 00 05` | 2 + 3 + 0 = 5 |
| POWER awake | `a5 03 01 00 04` | 3 + 1 + 0 = 4 |
| PING | `a5 04 00 00 04` | 4 |
| BRIGHTNESS 128 | `a5 05 80 00 85` | 5 + 128 = 133 = 0x85 |
| SLEEP_ANIM | `a5 06 00 00 06` | 6 |
| SHOW_EMOTION_TEST eyeroll (index 11) | `a5 07 0b 00 12` | 7 + 11 = 18 = 0x12 |
| LOOK -3 columns | `a5 08 fd 00 05` | 8 + 253 = 261, & 0xFF = 0x05 |

## Device to laptop (header 0x5A)

| cmd | name | a | b | meaning |
|---|---|---|---|---|
| 1 | PROXIMITY | 1 near, 0 far | 0 | proximity sensor changed (send on change only) |
| 2 | BUTTON | 0 | 0 | talk button pressed (one packet per press) |
| 3 | PONG | 0 | 0 | answer to PING (any packet also counts as a heartbeat) |
| 4 | ROTOR_STATUS | 1 ok, 0 fault | 0 | rotor radio link and motor state, send on change and every 5 s |
| 5 | BRIGHTNESS_ACK | cap now in force | 0 | answer to BRIGHTNESS |
| 6 | ROTOR_POWER | (battery mV - 2500) / 10 | bit0 power good, bit1 charging | from the rotor's StatusPacket, about once a second |
| 7 | ROTOR_SPIN | RPM high byte | RPM low byte | measured spin speed from the rotor, about once a second (1500 = target) |

Examples (hex):

| what | bytes | check |
|---|---|---|
| PROXIMITY near | `5a 01 01 00 02` | 1 + 1 = 2 |
| BUTTON | `5a 02 00 00 02` | 2 |
| PONG | `5a 03 00 00 03` | 3 |
| ROTOR_STATUS ok | `5a 04 01 00 05` | 4 + 1 = 5 |
| BRIGHTNESS_ACK 200 | `5a 05 c8 00 cd` | 5 + 200 = 205 = 0xCD |
| ROTOR_POWER 3950 mV, power good + charging | `5a 06 91 03 9a` | 6 + 145 + 3 = 154 = 0x9A |
| ROTOR_SPIN 1500 rpm | `5a 07 05 dc e8` | 7 + 5 + 220 = 232 = 0xE8 |

## Link (laptop side)

- PING every 2 s. Link up on the first valid packet, then BRIGHTNESS is sent. Link down after 6 s with no valid packet.
- Auto-picks only a `303A:1001` port unless one is set in Settings.
- FACE, MOUTH and POWER are dropped while the link is down and resent on link up.

## Base

- ROTOR_POWER and ROTOR_SPIN once a second while the rotor is heard (rpm = 60,000,000 / rev_us, 0 when stopped).
  ROTOR_STATUS on change and every 5 s.
- POWER sleep = rotor mode SLEEP (sleepy face at 30% brightness, still spinning). After 10 min asleep with nobody near, mode OFF and the motor stops; someone near brings it back to SLEEP. POWER awake = IDLE, or TALK while a non-closed MOUTH arrived in the last 400 ms.
- SHOW_EMOTION_TEST holds the face for 3 s, even while asleep.

## Rates

- MOUTH at most 30 per second (the lip sync timeline is 30 fps).
- FACE only when a face changes.
- LOOK at most 30 per second (only while music reactions are on).
- The firmware must answer PING within 100 ms. Keep the PONG path out of anything that blocks on the radio.

## Not covered here

Audio goes through the base's USB sound card, not this port.
