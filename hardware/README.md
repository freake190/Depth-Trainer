# Hardware

## Parts
| Part | Notes |
|---|---|
| ESP32-C3 SuperMini | On female sockets |
| VL53L0X (GY-530) | Distance sensor, I2C |
| 0.91" OLED, SSD1306, 128x32 | I2C, mounted upside down |
| WS2812 bar, 8 LEDs | Powered after the switch |
| 3 push buttons, passive buzzer, slide switch | |
| TP4056 charger with protection | Charge resistor changed to 4.7k, about 255 mA |
| LiPo 602030, 300 mAh | |
| 2 x 1M resistors, 2 x 100 nF ceramic capacitors | Battery measurement and decoupling |
| Perfboard, 24 x 18 holes, male and female headers, Dupont wires | |
| 4 suction cups, 53 mm, mushroom head | Mounting plate |
| Acrylic disc, 99 mm, about 1.7 mm thick | Suction dial |

## Pins
| GPIO | Use | Socket |
|---|---|---|
| 0 | Battery measurement | C8 |
| 1 | Left button | C7 |
| 3 | Buzzer | C5 |
| 4 | Right button | C4 |
| 5 | SDA | I1 |
| 6 | SCL | I2 |
| 10 | LED bar data | I6 |
| 20 | Middle button | I7 |
| 5V / GND / 3V3 | | C1 / C2 / C3 |

GPIO 2, 7 and 21 are free. Avoid 8 and 9 (boot pins).

## Carrier board (v9)
![Front](images/carrier-front.png)
![Back](images/carrier-back.png)

| Wire on the back | From | To |
|---|---|---|
| GND | C2 | J9 |
| 3V3 | C3 | L11 |
| Right button | C4 | L13 |
| Buzzer | C5 | L15 |
| Left button | C7 | L17 |
| SDA | I1 | L1 |
| SCL | I2 | N2 |
| LED data | I6 | L6 |
| Middle button | I7 | N7 |

Solder bridges: J9-O9 (GND), L11-M11 (3V3), L1-M1 (SDA), N2-O2 (SCL), A7-A8-C8 (battery measurement), A2-C2 (GND).
Resistors: A12-A8 and A7-A2. Capacitors on the back: C2-C3 and A2-A7.

## Power
Charger OUT+ goes to A12 and to the middle of the switch. The switched side goes to C1 (ESP 5V) and O13 (LED bar +). Charger OUT- goes to O9.

**There is no diode. Switch OFF before plugging USB into the ESP32.** Solder the battery last, with the switch OFF and the ESP32 and all modules unplugged. Then do the voltage test below before plugging anything in.

![Capacitors](images/step-capacitors.png)
![Power wires](images/step-power-wires.png)
![Test without modules](images/step-smoke-test.png)
![Where to plug what](images/step-plug-map.png)

`Carrier board template v8.pdf` is the older v8 layout. Use it for the board size only, not for wiring.
