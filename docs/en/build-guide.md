# Build guide

[Português](../pt-br/guia-de-montagem.md) · [What it is and how it works](how-it-works.md) · [Pins and wiring](../../hardware/README.md)

![The finished Depth Trainer](../images/hero.jpg)

You need basic soldering, a multimeter and a 3D printer. Plan a weekend, most of it printing.

> **Three rules that protect you and the box**
> 1. **Switch OFF before you plug USB into the ESP32.** There is no diode, so USB with the switch on pushes 5 V straight into the battery.
> 2. Lithium batteries burn when shorted, punctured or connected the wrong way round. Check the polarity with a meter; plug colours are not reliable.
> 3. The shocker is worn on the thigh, never on the neck or chest.

## 1. What to buy

| Part | Qty | Look for |
|---|---|---|
| ESP32-C3 SuperMini | 1 | With pin headers |
| VL53L0X sensor board (GY-530) | 1 | |
| OLED 0.91", 128x32, SSD1306, I2C | 1 | |
| WS2812 bar, 8 LEDs | 1 | About 55 x 10 mm |
| Push buttons, 6x6 mm | 3 | |
| Passive buzzer | 1 | About 22 mm across |
| Slide switch | 1 | Body about 13 x 6.7 mm |
| TP4056 charger with protection, USB-C | 1 | Has both B+/B- and OUT+/OUT- |
| LiPo 602030, 300 mAh, with its own protection | 1 | |
| Resistors | 2 x 1M, 1 x 4.7k | |
| Ceramic capacitors 100 nF | 2 | Marked 104 |
| Perfboard 50 x 70 mm, 24 x 18 holes | 1 | Separate pads, not strips |
| Female headers | 2 x 8 pins | About 8.3 mm tall |
| Male headers | 17 pins | |
| Dupont wires | 17 | Female on one end |
| Suction cups, 53 mm, mushroom head | 4 | |
| Self-tapping screws with washer head, 3.6 x 13 mm | 2 | Head about 9 mm |
| M2 countersunk screws, about 6 mm | 8 | |
| Acrylic disc, 99 mm, about 1.7 mm thick | 1 | For the suction dial |

You also need an OpenShock hub and shocker for penalties, and a supported vibrating toy for rewards. Both are optional: the box works without them.

## 2. Print the parts

![Printed parts](../images/printed.jpg)

| No. | Part | File in `case/stl` |
|---|---|---|
| 1 | Mounting plate | Plate v3 - screw hooks |
| 2 | Box | Box tub v8 |
| 3 | Lid | Box lid v7b |
| 4 | Suction dial | Dial v3 - suction - print face down |
| 5 | Button carrier | Button carrier v8 |
| 6 | Button caps | Button caps x3 |
| 7 | White window | LED diffuser 1.0 mm |
| 8 | Screw collars | Screw collars |

- We used ABS at 250 °C with a 100 °C bed, 0.2 mm layers, 5 walls and no supports. The complete settings are in `case/orca`.
- Print the window in **white PLA**, so the light spreads.
- Everything lies on the bed the way the picture shows. The lid goes face down.

### The dial that holds the toy

![Suction dial and example cap](../images/dials.jpg)

1. **Suction dial, the one to print.** An acrylic disc gives a smooth, flat surface for any toy with a suction cup. Print the file `Dial v3 - suction - print face down`, peel out the thin support grid and glue the 99 mm acrylic disc into the recess. Let the glue set fully before you load it.
2. **Glitter cap, an example only.** It clamps the base of one particular toy: round, 62 mm wide, with a 36.5 mm groove above it. **It will probably not fit yours.** Use it as a starting point for your own.

**Making a cap for your toy:** measure it with a caliper: base width, base thickness at the rim, neck and shaft. Then change the profile `prof_glit` in `toy_base_v3.scad`. Do not judge the shape from photos; that mistake cost us two redesigns.

## 3. Set the charger to the small battery

A new TP4056 board usually charges at 1 A. That is far too much for a 300 mAh battery.

Find the small resistor connected to pin 2 of the chip (usually marked 122, which is 1.2k) and replace it with **4.7k**. The charge current becomes about 255 mA.

**Check it:** put the meter across the new resistor while an empty battery charges. About 1 V is right.

## 4. Load the firmware

Do this first, while the ESP32 is still loose on the table. Follow "Build the firmware" in the [README](../../README.md).

Without the other parts, the serial monitor (115200) shows `oled=0 sensor=0`. That is normal.

Later the ESP32's USB port sits inside the closed box on purpose. From then on you update over WiFi.

## 5. Solder the carrier board

![Carrier board](../images/carrier.jpg)

Every module plugs into this board, so a broken part can be swapped without soldering. Holes are named by letter and number. **On the back the letters run the other way.**

1. **Sockets:** solder the female headers in C1-C8 and I1-I8. Plug the ESP32 in while soldering, so they stay straight. Its USB port points to row 1.
2. **Resistors:** 1M from A12 to A8, and 1M from A7 to A2.
3. **Pins:** put in the male headers as shown on the [front drawing](../../hardware/images/carrier-front.png).
4. **Bridges:** join J9-O9, L11-M11, L1-M1, N2-O2, A7-A8-C8 and A2-C2.
5. **Wires on the back:** nine wires, one at a time. Beep-test each one before the next.

![Back of the board](../../hardware/images/carrier-back.png)

6. **Capacitors on the back:** one from C2 to C3, one from A2 to A7.

![Capacitors](../../hardware/images/step-capacitors.png)

**Check before you go on** (meter on beep, nothing plugged in):

| Between | Must be |
|---|---|
| C2 (GND) and C3 (3.3 V) | Silent |
| C2 (GND) and C1 (5 V) | Silent |
| Each wire's two ends | Beep |
| Pins of different colours next to each other | Silent |

A very short beep at a capacitor is only the capacitor filling up.

## 6. Connect the power

![Power wires](../../hardware/images/step-power-wires.png)

1. Charger OUT+ to **A12** and to the **middle** pin of the switch.
2. One side pin of the switch to **C1** and to **O13**.
3. Charger OUT- to **O9**.
4. Switch OFF, ESP32 and all modules unplugged. Measure the battery's polarity, then solder it to B+ and B- **last**.

### Voltage test
Leave everything unplugged. Black probe on J9:

| Switch | Red probe on | Should show |
|---|---|---|
| OFF | A12 | Battery voltage, 3.7-4.2 V |
| OFF | C1 | 0 V |
| OFF | C8 | About half the battery |
| ON | C1 and O13 | Battery voltage |
| ON | C3 | About 0 V |

Leave it on for a minute. Nothing may get warm. If something does, switch off and look for a short.

## 7. Fill the box

![Inside the box](../images/inside.jpg)

| No. | Part |
|---|---|
| 1 | ESP32-C3 |
| 2 | Carrier board |
| 3 | Battery, on 1 mm foam tape |
| 4 | Charger, USB-C at the bottom |
| 5 | Buzzer, in its cradle |
| 6 | Switch |
| 7 | Buttons and carrier |

1. **Switch OFF.** Push the switch into its pocket. Put in the charger so its USB-C lines up with the opening.
2. Put the button caps through the holes from the inside. Press the buttons into the carrier and fix it with two M2 screws from the outside.
3. Screw down the carrier board with four M2 screws.
4. In the lid, put the white window in first, then the light bar. Add the screen and the sensor. A little hot glue at the edges is enough. **Keep the sensor's lens clean and free.**
5. Plug everything in:

| Module | Pins |
|---|---|
| Screen | GND J9, VCC L11, SCL N2, SDA L1 |
| Sensor | VIN M11, GND K9, SCL O2, SDA M1 |
| Buttons | Left L17, middle N7, right L13, common L9 |
| Light bar, IN end | +5V O13, GND M9, DIN L6 |
| Buzzer | + L15, - O9 |

**Careful:** the screen starts with GND and the sensor with VIN. Go by the printed names, not by position.

6. Switch on. The screen shows the version. If the screen stays dark, switch off at once and check the plugs.
7. Close the lid: hook it in at the top and add two M2 screws from below.

## 8. How it all fits together

![Exploded view](../images/exploded.jpg)

| No. | Part | No. | Part |
|---|---|---|---|
| 1 | Suction cups | 7 | Carrier board with ESP32, charger beside it |
| 2 | Mounting plate | 8 | Battery |
| 3 | Two screws, the hooks for the box | 9 | Screen, light bar, sensor |
| 4 | Dial | 10 | Lid |
| 5 | Box | 11 | White window |
| 6 | Buttons, carrier and caps | | |

## 9. Mount it

![Back with the suction cups](../images/back.jpg)

1. Drive the two washer-head screws into the plate from the front, each through a printed collar. Use the collar height that holds the box without play. Cut the tips flush at the back.
2. Press the four cups onto clean, smooth tile or glass. Hook the plate over their heads and pull it down until it clicks.
3. Hang the box on the two screws and push it down.
4. Set the dial in at the narrow mark (picture, 1) and turn it clockwise to the wide mark (2) until it clicks.

5. Press the toy's suction cup onto the acrylic. With a clamping cap, put the toy through the cap before you set it in.

![Dial open and locked](../images/lock.jpg)

**Pull hard on it by hand before every use.** Suction cups let go without warning on rough or damp surfaces.

## 10. First start

1. On the box open **Remote** and press MIDDLE. It starts the hotspot `DepthTrainer` and shows the password.
2. Join it with your phone and open `http://192.168.4.1`. User `admin`, same password.
3. Under **Connect**, enter your home WiFi. After the restart open `http://depthtrainer.local`.
4. **Rewards:** choose Satisfyer or Love Spouse. For a Satisfyer, close its own app, press Pair and hold the toy's button for about 4 seconds.
5. **Penalties:** enter your OpenShock token and shocker ID. The test button only vibrates.
6. **Calibrate** each player: once with the lips at the tip, once at full depth. Tip and full depth must be at least 3 cm apart.

Start with vibration, not shock. If you do use shock, start at strength 1.

## If something is wrong

| What you see | Likely reason |
|---|---|
| Screen, lights or buttons dead | A bad solder joint. This was our most common fault |
| Restarts when WiFi starts | Weak battery, or something between battery and ESP32 that drops voltage |
| `SENSOR MISSING` or `SENSOR LOST` | Plug, or SCL and SDA swapped |
| Page loads in the hotspot but not at home | Try the address shown under Remote |
| Page disappears with a Satisfyer connected | Turn xToys and Intiface off. Remote shows how often it happened |
| Love Spouse toy does not react | The ToyTuning library is missing from the build |
| Red flashing and an alarm | USB is in with the switch on. Unplug it at once |
