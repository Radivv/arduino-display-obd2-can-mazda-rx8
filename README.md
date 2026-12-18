# RX-8 OBD2 Gauge Display

A small 1.5" colour OLED gauge for the **Mazda RX-8** (and most cars with a CAN bus): an Arduino reads live engine data over OBD2 and shows 8 values at once, turning a value red when it leaves the safe range.

<p align="center">
  <img src="docs/preview.png" alt="Screen layout preview" width="256"><br>
  <sub>Screen layout (drawn by <code>tools/preview.py</code> with the sketch's font and positions)</sub>
</p>

[![Compile](https://github.com/Radivv/arduino-display-obd2-can-mazda-rx8/actions/workflows/compile.yml/badge.svg)](https://github.com/Radivv/arduino-display-obd2-can-mazda-rx8/actions/workflows/compile.yml)
![Board: Arduino Uno / Nano](https://img.shields.io/badge/board-Arduino%20Uno%20%2F%20Nano-00979D)
![License: MIT](https://img.shields.io/badge/license-MIT-blue)

## Features

* **16 gauges**, any 8 on screen: coolant, intake air, EGT (catalyst temperature), oil temperature, oil pressure, voltage, AFR, lambda, fuel trim, timing, MAF, throttle, fuel level, fuel consumption, speed, RPM.
* **Warnings:** a value turns red above or below the limits you set (overheating, low oil pressure, low voltage, low fuel…).
* **Two analog inputs** for an oil temperature sender and an oil pressure sender, smoothed over 10 samples.
* **Real fuel consumption** from MAF and the commanded air-fuel ratio: l/100 km while driving, l/h when standing (mpg / gal/h in imperial).
* **Units:** °C or °F, km/h or mph, litres or US gallons, bar or psi.
* **No flicker:** a tile is redrawn only when its value changes.
* **Copes with missing PIDs:** a value the car does not report shows "-" and is retried every 20 s instead of slowing down the whole screen.
* Everything you may want to change is in one file: [`config.h`](additional_display/config.h).

## Hardware

| Part | Notes |
|---|---|
| Arduino Uno or Nano (ATmega328P) | the sketch uses about 28 KB of flash and 1.2 KB of RAM |
| MCP2515 CAN module | connected to the OBD2 port: CAN-H pin 6, CAN-L pin 14. 16 MHz crystal by default; for 8 MHz modules set `CAN_CRYSTAL_HZ` in `config.h` |
| Waveshare 1.5" RGB OLED, SSD1351, 128 × 128 | SPI |
| Oil temperature sender (optional) | resistive, with a reference resistor |
| Oil pressure sender (optional) | resistive, with a reference resistor |
| 12 V → 5 V step-down converter | power from the car |

### Wiring

**MCP2515 → Arduino**

| MCP2515 | Arduino |
|---|---|
| VCC | 5V |
| GND | GND |
| SCK | 13 |
| SO (MISO) | 12 |
| SI (MOSI) | 11 |
| CS | 10 |
| INT | 2 |

**SSD1351 OLED → Arduino**

| OLED | Arduino |
|---|---|
| VCC | 5V |
| GND | GND |
| SCK / SCL | 13 |
| MOSI / SDA | 11 |
| CS | 6 |
| DC | 7 |
| RST | 8 |

**Oil senders** (each one: 5 V → sender → analog pin → 218 Ω → GND)

| Sender | Arduino |
|---|---|
| Oil temperature | A2 |
| Oil pressure | A0 |

The CAN module and the display share the SPI bus (pins 11, 12, 13). Boards that run at 3.3 V need logic level converters. Use short, good-quality wires for the display: a poor connection shows up as a garbled or frozen image.

## Install

1. Install the [Arduino IDE](https://www.arduino.cc/en/software).
2. In **Library Manager** install: **CAN** and **OBD2** (both by Sandeep Mistry), **Adafruit GFX Library**, **Adafruit SSD1351 library**.
3. Open `additional_display/additional_display.ino`, pick your gauges and units in the `config.h` tab.
4. Select **Arduino Uno** (or Nano), upload, and plug the CAN module into the OBD2 port.

The Mazda logo stays on screen until the CAN module starts; then the 8 tiles appear.

## Configuration

Everything is in [`additional_display/config.h`](additional_display/config.h):

```cpp
#define GAUGE_LAYOUT                                \
  G_COOLANT_TEMP, G_AFR,                            \
  G_EGT,          G_VOLTAGE,                        \
  G_OIL_TEMP,     G_OIL_PRESSURE,                   \
  G_TIMING,       G_O2

const bool USE_CELSIUS = true;          // false = Fahrenheit
const float FUEL_TANK_LITRES = 61.0;    // Mazda RX-8: 61 l
const float WARN_COOLANT_ABOVE = 100;   // the value turns red above 100 °C
```

| Gauge | Source | Shown as |
|---|---|---|
| `G_COOLANT_TEMP` | PID 0x05 | °C / °F |
| `G_INTAKE_TEMP` | PID 0x0F | °C / °F |
| `G_EGT` | PID 0x3C (catalyst temperature, bank 1 sensor 1) | °C / °F, "1.2k" above 999 |
| `G_OIL_TEMP` | analog A2 | °C / °F, "-" below 30 °C |
| `G_OIL_PRESSURE` | analog A0 + RPM (PID 0x0C) | bar / psi, "-" with the engine off |
| `G_VOLTAGE` | PID 0x42 | V |
| `G_AFR` | PID 0x44 × 14.7 (commanded) | ratio |
| `G_O2` | PID 0x34 | lambda |
| `G_FUEL_TRIM` | PID 0x06 (short term, bank 1) | % |
| `G_TIMING` | PID 0x0E | ° |
| `G_MAF` | PID 0x10 | g/s |
| `G_THROTTLE` | PID 0x11 | % |
| `G_FUEL_LEVEL` | PID 0x2F × tank size | l / gal / % |
| `G_CONSUMPTION` | MAF ÷ (14.7 × lambda) ÷ fuel density, with speed | l/100 km, l/h / mpg, gal/h |
| `G_SPEED` | PID 0x0D | km/h / mph |
| `G_RPM` | PID 0x0C | rpm |
| `G_NONE` | – | empty tile |

The oil sender curves (`OIL_TEMP_AT_0_OHM`, `OIL_TEMP_FACTOR`, `OIL_PRESSURE_BAR_PER_OHM`) match the senders of the original build; adjust them for yours.

## What changed in 2.0

The sketch was rebuilt from the 2022 version:

* **Fits an Uno again:** 28 KB of flash instead of 32.6 KB (the old sketch no longer fits with current libraries), 1.2 KB of RAM instead of 1.45 KB.
* **Correct PIDs:** throttle now reads 0x11 (it read 0x43, absolute engine load) and fuel trim reads short term 0x06 (it read long term 0x07).
* **Correct fuel consumption:** the old formula multiplied AFR by MAF; now it is fuel mass flow ÷ fuel density, with l/100 km while driving.
* **Faster refresh:** the CAN module is started once instead of on every loop, each PID is asked once per refresh, and missing PIDs no longer block the screen.
* **Fixed oil temperature average** (10 samples were divided by 11) and a divide-by-zero in the sender reading.
* **Settings in `config.h`**, logo and font in their own files, one table of gauges instead of 16 copies of the same code.
* Values that are not available show "-" instead of "nan" or 0.

## Project layout

```
additional_display/
  additional_display.ino        reading, formatting and drawing
  config.h                      your settings
  types.h                       shared types
  font_roboto_mono_light_16.h   value font
  logo.h                        start-up logo
tools/preview.py                draws a preview of the screen layout
```

## Credits

* [arduino-CAN and arduino-OBD2](https://github.com/sandeepmistry/arduino-OBD2) by Sandeep Mistry (MIT)
* [Adafruit GFX and SSD1351](https://github.com/adafruit/Adafruit-SSD1351-library) libraries by Adafruit (BSD)
* Roboto Mono font by Christian Robertson, Apache License 2.0 (copy in [`LICENSES/`](LICENSES/Apache-2.0-RobotoMono.txt); newer releases of the font use the SIL Open Font License), converted to a bitmap with [oleddisplay.squix.ch](http://oleddisplay.squix.ch/)
* Logo converted with the [Marlin bitmap converter](https://marlinfw.org/tools/u8glib/converter.html)

## Licence

Mazda and the Mazda logo are trademarks of Mazda Motor Corporation. This hobby project is not affiliated with or endorsed by Mazda; the logo is only shown as a start-up screen on your own car.


[MIT](LICENSE). This is a hobby project: double-check readings against the car's own gauges and use it at your own risk.
