# Birthday Capacitor 🎂⚡

A fake 10000µF electrolytic capacitor that *should* explode when you "reverse the polarity"…
but instead it pops open and reveals a **HAPPY BIRTHDAY** banner with lights inside.

Press the button → Happy Birthday plays on the buzzer → "CHARGING" bar on the LCD →
"REVERSING POLARITY" → 3…2…1 → the capacitor opens.

Made by **Khalif Builds** — full tutorial on YouTube.

---

## Parts list

### Electronics
| Qty | Part | Notes |
|---|---|---|
| 1 | ESP32 dev board (ESP32-WROOM DevKit) | Board in Arduino IDE: **ESP32 Dev Module** |
| 1 | 16×2 LCD with I2C backpack (PCF8574) | 4 pins: GND, VCC, SDA, SCL |
| 1 | Buzzer (passive, or 3-pin buzzer module) | Must be able to play tones |
| 1 | Micro servo SG90 | Opens the capacitor |
| 1 | Push button | 4-leg tactile switch |
| 3 | LEDs for the board (red, yellow, green) | |
| 3 | 220 Ω resistors | For the board LEDs |
| 3 | Small LEDs (3 mm) inside the capacitor | Wired in parallel |
| 1 | NPN transistor (2N2222 / PN2222 or BC547) | Switches the inner LEDs |
| 1 | 1 kΩ resistor | Transistor base |
| 1 | 47–68 Ω resistor | For the inner LEDs |
| 1 | Breadboard + jumper wires | |
| – | Thin wire | For the LEDs inside the capacitor |

### Mechanical / decoration
| Qty | Part | Notes |
|---|---|---|
| 1 | 3D-printed hinged capacitor, Ø25 × 40 mm | Two halves + hinge |
| 13 | 3D-printed letter tiles (HAPPY BIRTHDAY) | Painted letters |
| – | Thin string | Banner |
| – | Clear fishing line | Servo pulls the lid open with it |
| 1 | Printed sleeve (sticker or photo print) | Brown or dark blue "10000µF 50V" look |
| 2 | Stiff wires | Fake capacitor legs |
| – | Paint (dark blue inside, silver top) | Optional, looks more real |

---

## Wiring

| Part | ESP32 pin |
|---|---|
| Buzzer | GPIO 25 (other leg / GND to GND) |
| Red / yellow / green LED | GPIO 26 / 27 / 14 (each through 220 Ω to GND) |
| Push button | GPIO 13 and GND |
| Servo signal | GPIO 18 (servo + to **5V/VIN**, − to GND) |
| Inner LEDs | GPIO 19 → 1 kΩ → transistor base |
| LCD SDA / SCL | GPIO 21 / 22 (VCC to 5V, GND to GND) |

**Inner LEDs with the transistor:**
3.3V → 47–68 Ω → LED + (anodes) … LED − (cathodes) → transistor collector, emitter → GND.

All grounds must be connected together.

---

## Software

1. Install **Arduino IDE** and the **esp32** boards package (Boards Manager).
2. Install the libraries (Library Manager):
   - **ESP32Servo** (by Kevin Harrington)
   - **LiquidCrystal I2C**
3. Open `birthday_capacitor_lcd/birthday_capacitor_lcd.ino`.
4. Select **ESP32 Dev Module** and your port, then upload.

### Settings at the top of the code
| Setting | What it does |
|---|---|
| `SERVO_CLOSED` / `SERVO_OPEN` | Servo angles. If it turns the wrong way, set `SERVO_OPEN` to `0` |
| `TEMPO` | Song speed |
| `LCD_ADDR` | Try `0x3F` if the LCD stays blank |
| `BUZZER_ACTIVE_LOW` | `true` for 3-pin buzzer modules. If your buzzer is silent, set to `false` |

---

## Troubleshooting

- **Compile error about `lcd.begin()` or `lcd.init()`:** different LCD libraries use different names. Swap `lcd.begin();` for `lcd.init();` (or the other way round).
- **LCD shows only blocks or nothing:** turn the small blue screw (contrast) on the back of the I2C board, or change `LCD_ADDR`.
- **Upload fails (`termios.error` / "Invalid argument"):** Tools → Upload Speed → **115200**, close the Serial Monitor, unplug the servo while uploading.
- **"This chip is ESP32, not ESP32-C3":** wrong board selected, choose **ESP32 Dev Module**.
- **Buzzer beeps constantly when idle:** set `BUZZER_ACTIVE_LOW = true`.
- **Button does nothing:** use two diagonally opposite legs of the button.

---

## License
Code: MIT. Have fun and make someone's birthday 🎉
