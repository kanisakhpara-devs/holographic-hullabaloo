# Calculations

## 1\. Display

Status: Frozen Nov 8 2026, reworked Nov 9 to 10 2026 (2 blades, 2.5 mm pitch, parallel LED chains, Adafruit LEDs)

### What I picked

* Two blades opposite each other, 50 mm from the axis. One blade at 25 spins/s flickers, two blades give 50 Hz and balance each other.
* APA102-2020 LEDs (Adafruit 3341, which is the 8-pad APA102-2020-256-8). They have a separate clock line so they update way faster than WS2812, and they don't smear when spinning.
* I hand solder them, because JLC and LCSC had none in stock.
* 72 LEDs tall on each blade. Enough to show expressions properly.
* 2.5 mm between LEDs. The LEDs are 2.0 mm wide, so there's 0.5 mm between bodies, and the footprint uses small 0.6 x 0.45 mm pads that stay under each LED.
* 200 columns per spin. More columns means sharper curves sideways, and it costs zero extra hardware.
* 25 spins per second (1500 RPM).
* Both blades show the same picture, blade 2 is just 100 columns ahead of blade 1.
* Each blade is split into 2 chains of 36 LEDs, both running upwards: chain A starts at the middle and runs to the top, chain B starts at the bottom (next to the wire tab) and runs to the middle. The firmware corrects the small timing step where the two halves meet.
* All 4 chains get sent at the same time by the ESP32-S3's SPI bus in quad mode (one data line per chain), with one shared clock that gets buffered into 4 copies, one per chain.
* Brightness only uses the 8-bit colour values. The 5-bit global brightness stays at max (31) because it's a slow PWM that would chop each column into dashes.

### What that works out to

* Height: 72 LEDs x 2.5 mm = 180 mm tall.
* Width: 50 mm x 2 = 100 mm across.
* Each column is 2 x pi x 50 / 200 = about 1.57 mm wide, so a pixel is 2.5 mm tall by 1.57 mm wide.
* Each column gets 1 / (200 x 25) = 200 microseconds before the next one.
* Every spot on the cylinder gets passed by a blade 2 x 25 = 50 times a second.
* Each spot is only lit 2 x 200 us out of every 40 ms, so 1 percent of the time.
* One chain per column: 36 x 4 bytes + 4 start bytes + 4 end bytes = 152 bytes = 1216 bits.
* At 12 MHz that takes about 100 us, so the bus is busy half the column.
* Inside each half, the top LED updates about 100 us after the bottom one, which is half a column (about 0.8 mm). Both halves slant the same way, so without a fix a vertical line would have a half-column step where the halves meet in the middle. The firmware fixes it by blending each LED between this column and the next, by how late that LED updates, so vertical lines stay straight.
* Quad SPI sends 4 bits per clock, one per chain, so each column is 608 bytes in the DMA buffer. Two of them take turns: core 1 fills one while the other is being sent.
* One full frame is 72 x 200 x 3 bytes = about 43 KB.
* The colour PWM runs at about 20 kHz, so about 4 PWM cycles fit in each column. No visible dashes.
* Everything on the blades feels about 126 g at this speed.

### Does it work?

* Flicker: 50 Hz is around where flicker stops being obvious. Yes.
* Clock: 12 MHz against a 15 MHz max in the 2020 datasheet, so only 1.25x headroom. If it glitches I drop to 10 MHz (about 121 us, 61 percent busy). Still works.
* RAM: two frame buffers are 86 KB plus about 1.2 KB of DMA buffers, and the ESP32-S3 has 512 KB. Easily.
* Blade alignment: if blade 2 isn't exactly opposite, the face doubles up. 0.5 mm off is about 0.3 of a column, so the firmware gets an angle trim per blade and the blade mounts get slotted holes to line up the rows.
* Frame swaps: the new frame swaps in at the index pulse, which is right before the face for blade 1 and exactly on the hair seam at the back for blade 2, so neither blade shows a tear.
* Pitch: at 2.5 mm the pads of neighbouring LEDs are well apart, since every pad sits under its own LED body. Enough to hand solder without bridges.
* Soldering: 2020s have their pads underneath, so a soldering iron can't do them. Stencil paste onto the whole blade, place all 72 LEDs, then reflow the whole blade in one hot air pass (the datasheet says reflow only once).

## 2\. Position sensing

Status: Frozen Nov 8 2026, reworked Nov 9 to 10 2026 (moved outside the coil, 35 mm)

### What I picked

* A DRV5023FAQDBZR hall sensor on the underside of the hub PCB, facing down, 35 mm from the axis. It senses all the time instead of sampling, runs on 3.3 V, and only needs one magnet.
* It sits at 35 mm so it's well outside the wireless power coil, which is 43 mm across (21.5 mm radius). At 15 mm it would be right on top of it.
* One neodymium magnet (6 x 3 mm, the seller doesn't state the grade) in the top of the base, also at 35 mm. Every time the sensor passes it, that's angle zero.
* The gap between the magnet and the chip is about 7.5 mm: the 3 mm air gap between the coils plus the receive coil and ferrite hanging below the hub PCB.
* 10 kOhm pull-up to 3.3 V on the output, 0.1 uF cap right next to VCC.
* The output goes LOW when the magnet is under it (open drain), so the capture triggers on the falling edge, which is the magnet's entry point.
* It only reacts to a south pole, so the magnet's south face points up at the chip.
* The ESP32-S3's capture unit timestamps the pulse in hardware, so radio stuff can't mess up the timing.
* A hardware timer on core 1 handles the columns. The radio lives on core 0.
* I guess the next spin's length by averaging the last 4 spins.
* The magnet sits just before where blade 1 starts drawing the face, so blade 1's timing drift ends up on the hair at the back.
* One magnet is enough for both blades, because blade 2 is always 180 degrees from blade 1.

### What that works out to

* One spin takes 1 / 25 = 40 ms.
* Each column is 360 / 200 = 1.8 degrees.
* The sensor moves at 2 x pi x 0.035 x 25 = about 5.5 m/s.
* So the pulse lasts roughly 6 mm / 5.5 m/s = about 1.1 ms.
* The magnet gives about 19 mT at about 7.5 mm, and the sensor needs 6.8 mT at most to trigger.
* The sensor has 13 us of delay (25 us max), which is 0.07 to 0.13 of a column. It's always the same, so I just shift the image to cancel it.
* If the motor speed changes between spins, the error at the end of the spin is (speed change) x 200 columns.
* 1 percent change = 2 columns off. You'd see a tear.
* 0.25 percent change = half a column off. Fine.
* Blade 2 reaches the face halfway through the spin, so it gets half of that: a quarter column at 0.25 percent.

### Does it work?

* Jitter: I want it under a quarter column (50 us). The hardware timestamp is accurate to about 12.5 ns. Way under.
* Pulse length: 1.1 ms is way longer than a 200 us column, so the edge is clean. Yes.
* Field: about 3x more than it needs. Yes.
* Drift on blade 2: a quarter column at worst on the face. Fine.
* Coil: the coil's outer edge is at 21.5 mm, so the sensor at 35 mm has 13.5 mm of clearance. Check on the scope with the coil running that there are no extra pulses.
* Speed stability: the motor has to stay within 0.25 percent between spins. Section 3.

## 3\. Mechanics

Status: Frozen Nov 8 2026, reworked Nov 9 to 10 2026 (2 blades, battery on the axis, coil stack, 180 mm blades)

### What I picked

* Rotor is a U frame made of aluminium: a bottom bar on the motor, a blade post 50 mm out on each side, and a top bar joining the two posts
* The bottom bar is 30 mm wide (not a full disc), solid in the middle where the flange coupling bolts on, with one thin slot cut from the middle out to one side so eddy currents from the coil can't loop around in it
* Each blade PCB (about 190 mm long, to fit the mounting holes and wire pads) is bolted to a 10 x 10 x 1 mm aluminium angle with M2 screws, nylon washers and Kapton tape in between (no straps, they creep), with slotted holes so the two blades can be lined up
* All the aluminium is matte dark grey or black (epoxy primer plus matte black spray)
* The two blades balance each other; trim weights are M3 screws and washers, which also cancel the ESP32 module sitting off centre on the hub and the battery wires running down one post
* The LiPo sits on top of the top bar, centred on the axis, so it adds no imbalance and feels almost no spinning force
* The hub PCB hangs 13.5 mm under the bottom bar (12 mm nylon standoffs plus washers), so the 17 mm motor shaft goes 6.3 mm into the coupling
* On the underside of the hub: the receive coil, a ferrite sheet between the coil and the PCB, and the hall sensor at 35 mm
* The transmit coil sits in the top of the base facing up, with its own ferrite under it and a 3 mm air gap to the receive coil
* The ESP32-S3 antenna sticks out sideways past the edge of the bottom bar with about 12 mm clear, away from the coil
* Each blade gets 6 wires from the hub (5 V, GND, and a clock + data pair for each chain), tied down along the bar and the post
* Motor is a 12 V brushed DC motor with ball bearings, about 3000 RPM with no load, 5 mm shaft, rigid flange coupling under 22 mm across
* Base ESP32 drives the motor with PWM through a logic level MOSFET and a flyback diode
* The rotor sends its spin time to the base over ESP-NOW every spin, and the base runs a PI loop to hold 25 rev/s
* No 3D printed parts on the rotor; base parts get printed in PETG

### What that works out to

* Spin speed: 2 x pi x 25 = about 157 rad/s
* Pull at 50 mm: 157 x 157 x 0.05 = about 1230 m/s^2, which is about 126 g
* Tip speed: 157 x 0.05 = about 7.9 m/s
* Each blade: PCB about 6 g + aluminium angle about 9 g (180 mm long) = about 15 g
* Force on each blade: 0.015 x 1230 = about 18 N
* With the aluminium angle in the U frame each blade bends about 0.12 mm
* Balance: each blade is about 15 g x 50 mm = 750 g mm, and they cancel each other out
* Leftover imbalance target: under 20 g mm, which is about 0.5 N on the motor bearing
* Battery on the axis: a 25 g battery 1 mm off centre is already 25 g mm, so it has to sit within about 0.5 mm of the axis or get trimmed out
* Whole rotor: about 123 g with the 30 mm bars, about 1.5 J stored when spinning
* Rotor sweep is about 104 mm, so the cover is about 125 mm across and about 252 mm tall above the base
* Motor runs at about half its no load speed, so the PI loop has room to push

### Does it work?

* Bending: yes, 0.12 mm is nothing and the LED solder joints won't flex
* Balance: yes once it's trimmed; two matching blades start out close to balanced, then spin up slowly and add washers until the shaking stops
* Coil: ferrite behind both coils, the hub 13.5 mm below the bar, and a slot in the bar so eddy currents can't circulate, so no real heating; the exact coil size comes from the coil I pick
* Speed: the PI loop plus the rotor's own inertia should hold 0.25 percent spin to spin, but I'll only know for sure when I check the hall pulse on the scope
* Paint: adds almost no weight; paint before balancing, and keep the Kapton because paint isn't a reliable insulator
* Safety: 7.9 m/s and 1.5 J is low, the battery barely feels the spin, and the cover catches anything that comes loose
* Parts picked: YUTH 775 motor (12 to 36 V, about 3000 to 3500 RPM at 12 V), 5 mm rigid flange coupling, XKT-412 type coil pair with 43 mm coils

## 4\. Power

Status: Frozen Nov 9 2026

### What I picked

* Charger: BQ24073RGTR (C15220), power path, OUT holds 4.4 V while plugged in (swapped from the BQ24072, whose OUT just follows the battery)
* Input limit: 1.1k on ILIM, about 1.45 A in (1.36 to 1.55 A)
* Charge current: 1.18k on ISET, about 750 mA, which is half of the 1500 mAh battery
* Boost: TPS61088 to 5 V, 316k / 100k on FB (5.04 V), 330k on FSW (about 500 kHz), 267k on ILIM (about 4.5 A), 2.2 uH inductor
* 3.3 V: AMS1117-3.3
* Switches: Q1 (AO3401A) is the main power switch between the charger OUT and the boost input; Q2 (AO3401A) cuts the 5 V to the blades
* Firmware LED cap: 0.8 A (was 1.0 A)
* Base: 12 V 3 A adapter. An MP1584 buck set to 5.0 V feeds the base 5 V rail through an SS34 diode, and USB power comes in through another SS34, so the two can't push into each other
* Base bulk cap: 470 uF 25 V on the 12 V rail for the motor's start surge

### What that works out to

* Max into the boost while plugged in: 1.45 A x 4.4 V = about 6.4 W, so about 5.7 W out at 5 V
* Peak with the cap: 0.8 A LEDs + 0.14 A idle + 0.1 A ESP32 = about 1.04 A at 5 V = 5.2 W, about 5.8 W before the boost
* Typical: about 4 W at 5 V, 4.4 W before the boost, so about 2 W is left over to charge the battery
* Charger heat: (5 - 4.4) x 1.45 A = about 0.9 W
* Battery only, worst case: 5.8 W / 3.3 V = about 1.8 A into the boost, about 2.3 A peak with ripple
* AO3401A heat at that: about 0.26 W, fine for a SOT-23
* Base 5 V rail: about 4.6 V after the diode, about 1.2 A peak (ESP32, amp at full volume, sensors)

### Does it work?

* Yes. Plugged in, the peak (5.8 W) stays under what the charger lets through (6.4 W), so the battery never helps, it only charges
* Boost current limit is about 4.5 A typ, 3.2 A worst case, above the 2.3 A worst real peak
* The inductor has to saturate above about 5.5 A
* If the coil only gives about 1 A on the bench test, the LED cap drops to about 0.55 A
* Still open: inductor Isat, TMR pin, COMP values, coil bench test

## 5\. Wireless

Status: Frozen Nov 9 2026

### What I picked

* Laptop to base: one USB-C cable into the base ESP32-S3's native USB, which shows up as a serial port and a USB sound card
* Base to rotor and back: ESP-NOW on one Wi-Fi channel (picked at boot, see below), no router, no venue Wi-Fi
* Every packet starts with a magic byte, a version byte, a type byte and a sequence number; serial packets are different: fixed 5 bytes (header, command, 2 values, checksum), see docs/PROTOCOL.md
* Commands always carry the whole state (mode, emotion, mouth shape 0 to 5 (closed ah oh ee oo fv), look angle, brightness), never "change X by Y", so one lost packet gets fixed by the next one
* Sequence numbers let the rotor throw away old or repeated packets
* The laptop sends the base a command whenever something changes, and mouth shapes at up to 30 per second while talking (one per frame of the 30 fps lip sync, faster is pointless)
* The base sends the rotor everything new straight away, plus a heartbeat with the full state 5 times a second; the heartbeat carries the laptop's latest state, or the base's own idle state if the laptop is quiet
* The rotor sends a status packet once every spin: spin time, battery voltage, whether the coil is powering it
* The base sends the laptop button presses, both distance sensor readings, the rotor's battery and whether the link is up
* The base and rotor only accept packets from each other's MAC address, and ESP-NOW encryption is on, because other people at the faire might be using ESP-NOW too
* On boot the base scans for the quietest channel out of 1, 6 and 11 and uses it; the rotor tries channels until it hears the base's heartbeat
* The laptop sends each mouth shape about 50 ms before its bit of audio plays, so the mouth lines up with the sound; the exact lead gets tuned by filming it
* Sleep is run by the base, because the distance sensors are on the base: nobody around and it shows a dim sleeping face but keeps spinning, so walking up wakes it in under 1 s
* Nobody around for 10 minutes: the LEDs get cut and the motor stops; walking up then takes about 3 s to spin back up
* Failsafes: no command for 1 s and the rotor goes back to its own idle animations (blinking, looking around); no laptop for 2 s (unplugged or app closed) and the base switches the rotor to idle, and the base still runs off the 12 V adapter so sleep and waking keep working
* No rotor status for 0.5 s and the base holds its last motor PWM; nothing for 10 s and it spins down and tells the laptop
* The motor PWM has a hard cap so even with no feedback it can't go past about 28 rev/s
* Rotor firmware gets flashed over the hub's USB-C with the rotor stopped

### What that works out to

* Command packet: 4 header bytes + about 6 bytes of state = about 10 bytes
* Rotor status packet: 4 header bytes + 4 (spin time) + 2 (battery) + 1 (flags) + 1 (CRC) = 12 bytes
* Serial: about 30 packets a second x about 12 bytes = about 360 bytes/s, tiny next to what USB full speed carries alongside the audio
* Radio: about 30 packets a second down (up to 30 mouth plus 5 heartbeats) and 25 up, so about 55 packets a second
* Each ESP-NOW packet takes about 1 ms of air time at the default 1 Mbit/s, including the reply, so about 5.5 percent of the air
* Base to rotor distance is about 5 to 10 cm, so the signal is strong even while the aluminium spins past
* Latency, laptop to face: serial about 1 to 5 ms, radio about 1 to 3 ms (up to about 20 ms if it has to retry), then up to 40 ms waiting for the next spin to swap in the new frame
* That's about 25 to 45 ms normally, about 65 ms at worst
* Lip sync: people notice a mouth trailing the sound by more than about 45 ms, so sending mouth shapes 50 ms early covers the worst case

### Does it work?

* Latency: 65 ms at worst against a 100 ms target. Yes.
* Bandwidth: serial and radio are both barely used. Yes.
* Lost packets: every packet carries the full state and there's a heartbeat 5 times a second, so a lost packet is fixed within 200 ms at most. Yes.
* Waking up: under 1 s from the sleeping face, about 3 s after it's been off for 10 minutes.
* Speed control without the radio: the rotor's inertia holds it within 0.25 percent spin to spin and the rotor measures every spin anyway, so the face stays steady; the PI loop only keeps the average at 25 rev/s. Yes.
* Overspeed: capped in the base firmware, so a dead link can't double the speed.
* Crowded 2.4 GHz at the faire: quietest channel at boot, retries, and a 5 percent air time load. It should hold up, but I'll test it next to a busy Wi-Fi network before the faire.
* Timing: the radio runs on core 0, the column timer and LED DMA on core 1, so radio traffic can't shift the columns.
* Motor noise: 100 nF caps across the motor terminals and from each terminal to the motor case keep brush noise out of the base.
* Coil: it runs at a few hundred kHz, nowhere near 2.4 GHz, so it doesn't bother the radio.
* Base enclosure: the top panel can't be metal, because the rotor's antenna talks to the base through it.

## 6\. Audio

Status: Added Nov 19 2026 (speaker and mic moved into the base)

### What I picked

* Speaker: 40 mm, 4 ohm, 3 W, behind a grille in the front wall of the base
* Amp: MAX98357A on the base PCB, I2S in from the ESP32-S3, 9 dB gain (GAIN pin left open), mono mix set by a 1M resistor on SD_MODE
* Mic: INMP441 I2S MEMS mic behind a pinhole in the front wall
* Both go to the laptop as a USB sound card over the same cable as the serial link
* Push to talk, and the speaker is muted while listening, so the mic doesn't hear the device's own voice

### What that works out to

* Audio both ways: 16 kHz, 16-bit, mono = 256 kbit/s each way, about 32 KB/s
* USB full speed is 12 Mbit/s, so audio plus serial uses about 5 percent of it
* Amp output: up to about 3.2 W into 4 ohm at 5 V, a bit less (about 2.7 W) at 4.6 V after the diode

### Does it work?

* Bandwidth: yes, the USB link is barely used
* Loudness: about 2.7 W from a 40 mm speaker is plenty for a desk
* Noise: the mic shares the base with the motor and the speaker, so push to talk plus muting the speaker keeps the recording clean; the motor caps from section 5 keep brush noise off the rails
* Still open: the Arduino core can't do USB audio, so the base firmware needs ESP-IDF / TinyUSB for the sound card
