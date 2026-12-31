> Written before the cause was found. Result: the ESP32-C3 has to be tuned about 300 kHz lower on the toy's channel. That is what `firmware/libraries/ToyTuning` does. The test firmware named here is not in this repository.

# Love Spouse radio test: handoff

Side project, split off from the depth trainer chat on 2026-12-30.

## Goal
Make an ESP32-C3 SuperMini control a Love Spouse toy (product code 5881, a consensual adult toy) directly over Bluetooth, with no phone and no internet.
The trainer itself already works without this, through xToys on the phone (firmware v0.5.1). **Do not change the trainer firmware from this chat.**

## What is proven
- nRF Connect on a phone moves the toy with ONE plain packet. No app, no QR code, no pairing, no unlock.
  - Company ID `0x00FF`, data `6DB643CE97FE427CE7075E` (medium). Connectable AND Discoverable ticked, no name, no Adv. Extension.
  - Stop: `6DB643CE97FE427CE5157D`. The toy holds the last command until it hears stop.
- xToys and the Love Spouse app on the phone also work.
- The trainer's ESP32-C3 sends, and a phone hears it at -47 dBm every 33 ms, but the toy never reacts.

## Protocol
Whole advertising packet, 18 bytes: `02 01 02 | 0E FF FF 00 | 6D B6 43 CE 97 FE 42 7C | cmd | checksum (2)`
- The 3 flag bytes at the front matter: the toy reads the raw radio bits at a fixed position, so everything must sit at the same offset.
- Command bytes on air (with checksum): stop `E5157D`, level 1 `E49C6C`, level 2 `E7075E`, level 3 `E68E4F`.
- Plain command = first byte XOR E5 (00 stop, 01, 02, 03). Checksum = CRC-16, polynomial 0x8408, scrambled; working code is in `depth_trainer.ino` (`lsFrame`, `lsCrc`).
- The Love Spouse app sends each command as a burst of about 0.6 s, then silence. Nonstop from the phone also works.

## Tried on the trainer's ESP32-C3, all silent
WiFi on; fixed and random address; flags 1A and 06 with an extra AE8F field; bursts, nonstop, restarted every second; a "7B" unlock in several forms (the maker's database flags 5881 with it, but the app never sent it).
v0.4.9 then sent the phone's packet with WiFi off, at power -18 to +15 dBm, on channel 37 only and on all channels, connectable and not.

## Main suspect
The board's crystal is slightly off, so its radio is off frequency. Phones tolerate that; a simple toy receiver may not. NOT proven.

## The test in this folder
`lovespouse_test_v1.bin`: for a BARE spare ESP32-C3 on USB. Sends the phone's packet at 13 frequencies: 0, +30, -30, +60, -60, +90, -90, +120, -120, +150, -150, +200, -200 kHz.
- Each step: 4 s buzz (LED flickers), 2 s stop, then the board restarts on the next step. The sweep repeats for ever.
- Toy buzzes: press BOOT at once. The board keeps that step, repeats it, and blinks its number. It remembers it after a power cut. Hold BOOT 2 s to start over.
- Serial monitor, 115200: shows step, offset and "frequency patch: active".
- Compiled and checked in the disassembly. NOT yet run on hardware.

How it works: the radio library (`libphy.a`) fills its channel table through `rfpll_set_freq(MHz, xtal, offset kHz, out)`, always with offset 0. The linker flag `-Wl,--wrap=rfpll_set_freq` puts our function in between.
Build: Arduino core esp32 3.3.13, NimBLE-Arduino, board ESP32C3 Dev Module, USB CDC On Boot enabled, partition Minimal SPIFFS, plus that linker flag. The plain Arduino IDE has no field for it, so use the .bin.

Flash: Chrome or Edge on the PC, https://espressif.github.io/esptool-js/ , connect, address `0x0`, file `lovespouse_test_v1.bin`. This erases whatever was on that board. No battery, not in the trainer box.

## How to read the result
| Result | Meaning | Next |
|---|---|---|
| Buzzes at step 1 (0 kHz) | The spare's radio is fine; the trainer's board or firmware is the problem | Flash the same .bin on the trainer's ESP to tell which |
| Buzzes only at another step | Off-frequency crystal, proven | Find the middle of the working range; the same patch can go into the trainer |
| Never buzzes | Not a small frequency error | Try a different chip (ESP32 or ESP32-S3), which other Love Spouse projects use |

## Ground rules
- Hold the toy in the hand while testing, not worn. Keep the toy's own button in reach, since it holds the last command.
- Close the Love Spouse app, xToys and nRF Connect first, or the phone may be what moves the toy.
