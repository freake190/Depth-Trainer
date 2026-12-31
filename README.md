# Depth Trainer (Public)

[Português do Brasil](README.pt-BR.md)

![Depth Trainer](docs/images/hero.jpg)

Firmware v1.1.4 (Public)

A wall-mounted toy holder with a small electronics box that measures depth, counts strokes and holds, and gives rewards and penalties. It is run with three buttons on the box or from a phone page. For consenting adults.

**Try the phone page without the hardware:** open `demo/index.html` in a browser.

![In use](docs/images/use.gif)

**Start here:** [What it is and how it works](docs/en/how-it-works.md) · [Build guide](docs/en/build-guide.md)

## What it does
- **Modes:** Freeform, Reps, Endurance (time held) and Pace (metronome).
- **Two players,** each with their own calibration, goals, rewards and penalties.
- **Rewards** on a vibrating toy: Satisfyer or Love Spouse straight from the box, others through xToys or Intiface.
- **Penalties** through OpenShock: vibration, sound or shock.

## What is in here
| Folder | Contents |
|---|---|
| `firmware/` | Arduino sketch, phone page, ToyTuning library |
| `hardware/` | Pins, wiring, parts, carrier board drawings |
| `case/` | OpenSCAD sources, STL files, Orca projects |
| `demo/` | Phone page with a simulated box |
| `docs/` | Guides in English and Portuguese, pictures, notes on the Love Spouse radio |

## Build the firmware
1. Install the Arduino core **esp32** (built with 3.3.13).
2. Install these libraries (built with): Adafruit SSD1306 2.5.18, Adafruit GFX 2.0.0, Adafruit BusIO 1.17.4, Adafruit NeoPixel 1.15.6, VL53L0X by Pololu 1.3.1, WebSockets by Markus Sattler 2.7.2, NimBLE-Arduino 2.6.0.
3. Copy `firmware/libraries/ToyTuning` into your Arduino `libraries` folder.
4. Board **ESP32C3 Dev Module**, USB CDC On Boot **Enabled**, Partition Scheme **Minimal SPIFFS (1.9MB APP with OTA)**.
5. Open `firmware/depth_trainer/depth_trainer.ino` and upload.

After changing `app.html`, run `python make_page.py` in the same folder.

**Your own names:** create `firmware/depth_trainer/names.h` with this line. Git ignores the file.

    #define PLAYER_NAMES {"Name 1", "Name 2"}

**First start:** on the box, open Remote and press MIDDLE to start the hotspot. Join it, open `http://192.168.4.1` and log in as `admin` with the device password shown on the box. Later versions can be installed at `http://depthtrainer.local/update`.

WiFi password, OpenShock token and xToys ID are stored on the box only, never in this code.

## Safety
- **Never wear the shocker on the neck or chest.** This build uses it on the thigh. Read the shocker maker's own warnings first.
- Never use it alone. Agree on a way to stop that works without speaking.
- Every penalty has a 3 second warning. Holding MIDDLE, Stop or Mercy cancels it. There is a 30 second cooldown and a limit of 5 per session. Strength is capped at 60 of 100 and length at 1.5 seconds.
- Shocks above strength 5 wait until the player is off the toy, because a jerk with the toy deep inside can injure.
- **Switch the box OFF before plugging USB into the ESP32.** There is no diode, so USB with the switch on feeds 5 V into the battery. The box sounds an alarm but cannot cut the power.
- Switch the box off while charging.

## Current state
- v1.1.4 (Public) has been compiled and its page tested in a browser. It has not run on the box yet.
- With the Satisfyer connected directly, keep xToys and Intiface off. With xToys on, the page became unreachable for minutes at a time. The cause is not known.
- The connection to OpenShock does not check the server's certificate.
- The suction dial takes any toy with a suction cup. The "glitter cap" is an example for one toy and may not fit yours.

## Credits
This project stands on work that other people shared openly. Thank you to:
- **[Buttplug / Intiface](https://github.com/buttplugio/buttplug)** (Nonpolynomial Labs) and its [protocol notes](https://buttplug.io/stpihkal/): the Satisfyer protocol, the list of Satisfyer models and their motors, and the Intiface connection.
- **[MuSe-Protocol](https://github.com/arz321/MuSe-Protocol)** (arz321) and **[LVS-Gateway](https://github.com/IngeniousKink/LVS-Gateway)** (IngeniousKink): groundwork on how Love Spouse / MuSe toys listen.
- The people in the [Love Spouse discussion](https://github.com/buttplugio/docs.buttplug.io/issues/2) of the Buttplug docs.
- **[OpenShock](https://openshock.org)** for an open shocker platform, and the xToys script VisualStimEdger, which this box can talk to.
- The authors of the Arduino core for ESP32 and of all the libraries listed under "Build the firmware".

None of them are responsible for this project or have endorsed it.

## Licence
You may build it, change it and share it, but not make money from it. Code: PolyForm Noncommercial 1.0.0. Case, hardware and documents: CC BY-NC-SA 4.0. See `LICENSE.md`.
