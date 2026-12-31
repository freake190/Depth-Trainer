# A toy holder that keeps score

[Português](../pt-br/como-funciona.md) · [Build guide](build-guide.md)

![Depth Trainer](../images/hero.jpg)

The Depth Trainer is a wall mount for a toy with a small box above it. The box measures how deep the player goes, counts, keeps time and reacts: with light, with sound, with a buzz from a second toy as a reward, or with a penalty. A partner can run it from a phone.

It is a toy for consenting adults who like a bit of structure, a goal and a consequence.

## How it knows

![How it measures](../images/how.jpg)

1. A small sensor under the light bar sends out invisible infrared light (a class 1 laser, the eye-safe class).
2. The light bounces off the body. The time it takes gives the distance.
3. The toy itself is not touched or changed. Any toy that fits the holder works.
4. The box turns the distance into a percentage and shows it on eight lights.

Each player calibrates once: lips at the tip is 0 %, full depth is 100 %. So 80 % means 80 % *of what that person can do*, not a number of centimetres.

![In use](../images/use.gif)

*A plain cylinder and a clear disc stand in for the toy and the body. The shocker and the vibrator float beside it only to show what they do. The first stroke misses the target: the lights flash red as a warning, then the shocker fires. The next two reach it: the lights turn green and the vibrator buzzes. The warning is shortened here; in reality it lasts three seconds.*

## Four ways to play

| Mode | The task |
|---|---|
| Freeform | None. It only counts |
| Reps | Reach the target depth a set number of times |
| Endurance | Collect time at the target depth. It tells you when to come up and breathe |
| Pace | Keep to the beat |

Two players have their own calibration, goals, rewards and penalties, which suits couples who switch.

## Reward and penalty

**Rewards** go to a vibrating toy: on each good stroke, after several in a row, or at the goal. The box talks to Satisfyer and Love Spouse toys directly.

**Penalties** go to an OpenShock device on the thigh: vibration, sound or shock. Each one is announced for three seconds, and the phone shows a large **Mercy** button. It can be cancelled on the box or the phone until the last moment. Strength, length and number are limited in the firmware, and there are 30 seconds between two penalties.

The phone page can be [tried without a box](../../demo/index.html): download the project and open the file in a browser.

## What we learned building it

**The toy that would not listen.** Our Love Spouse toy obeyed a phone but ignored the ESP32, although both sent exactly the same message. The reason was the frequency: the toy listens slightly beside the official channel. Tuning the radio about 300 kHz lower, on that channel only, made it work at once. The ToyTuning library does just that.

**Fast strokes were counted as misses.** To steady the sensor's readings, the box averaged them. At 90 strokes a minute, that average no longer reached the true peak. In simulation, 70 % of good strokes were called misses. Now it averages much less and throws out single wild readings instead.

**A safety part that caused trouble.** A diode was meant to protect the battery from USB power. It probably took so much voltage that the box restarted when WiFi came on. We left it out. The price is a rule you must keep: switch off before plugging in USB.

**One radio, two jobs.** WiFi and Bluetooth share one antenna on this chip. While the box searched for a toy that was off, updates failed. Now it stops searching after two minutes.

**Measure, do not guess.** Two dials had to be redesigned because we judged a toy's shape from photos. The caliper settled it.

## What it does not do

It cannot tell whether someone is well. It does not measure breathing, pain or consent. That stays with the people using it, so never play alone, and agree on a signal that works with a full mouth, such as dropping an object held in the hand.

Want one? Go to the [build guide](build-guide.md).
