// ============================================================================
//  User settings. This is the only file you normally need to edit.
// ============================================================================
#pragma once
#include <Arduino.h>

// ---------------------------------------------------------------------------
//  What the 8 tiles show (left to right, top to bottom).
//
//  Available gauges:
//    G_COOLANT_TEMP    coolant temperature            (OBD2 PID 0x05)
//    G_SPEED           vehicle speed                  (OBD2 PID 0x0D)
//    G_INTAKE_TEMP     intake air temperature         (OBD2 PID 0x0F)
//    G_MAF             mass air flow, g/s             (OBD2 PID 0x10)
//    G_THROTTLE        throttle position, %           (OBD2 PID 0x11)
//    G_FUEL_LEVEL      fuel tank level, l / gal / %   (OBD2 PID 0x2F)
//    G_EGT             catalyst temperature (EGT)     (OBD2 PID 0x3C)
//    G_VOLTAGE         control module voltage         (OBD2 PID 0x42)
//    G_AFR             commanded air-fuel ratio       (OBD2 PID 0x44)
//    G_CONSUMPTION     fuel consumption, l/100 km or l/h when standing
//    G_FUEL_TRIM       short term fuel trim, %        (OBD2 PID 0x06)
//    G_TIMING          ignition timing advance, deg   (OBD2 PID 0x0E)
//    G_O2              O2 sensor 1 equivalence ratio  (OBD2 PID 0x34)
//    G_RPM             engine speed                   (OBD2 PID 0x0C)
//    G_OIL_TEMP        oil temperature  (analog sensor, see below)
//    G_OIL_PRESSURE    oil pressure     (analog sensor, see below)
//    G_NONE            empty tile
// ---------------------------------------------------------------------------
#define GAUGE_LAYOUT                                \
  G_COOLANT_TEMP, G_AFR,                            \
  G_EGT,          G_VOLTAGE,                        \
  G_OIL_TEMP,     G_OIL_PRESSURE,                   \
  G_TIMING,       G_O2

// Other ready-made layouts from the original project:
//   G_NONE, G_MAF, G_CONSUMPTION, G_THROTTLE, G_FUEL_TRIM, G_FUEL_LEVEL, G_TIMING, G_O2   (no extra sensors)
//   G_COOLANT_TEMP, G_OIL_TEMP, G_OIL_PRESSURE, G_VOLTAGE, G_CONSUMPTION, G_FUEL_LEVEL, G_EGT, G_AFR

// ---------------------------------------------------------------------------
//  Units
// ---------------------------------------------------------------------------
const bool USE_CELSIUS        = true;   // false = Fahrenheit
const bool USE_METRIC         = true;   // false = mph and US gallons
const bool USE_BAR            = true;   // false = psi
const bool FUEL_IN_PERCENT    = false;  // true = fuel level in %, false = litres / gallons

// ---------------------------------------------------------------------------
//  Car
// ---------------------------------------------------------------------------
const float FUEL_TANK_LITRES  = 61.0;   // Mazda RX-8: 61 l
const float FUEL_DENSITY_G_L  = 745.0;  // petrol; used for consumption from MAF and AFR

// ---------------------------------------------------------------------------
//  Warnings: the value turns red outside these limits (in Celsius / bar / volts / %)
// ---------------------------------------------------------------------------
const float WARN_COOLANT_ABOVE   = 100;
const float WARN_INTAKE_ABOVE    = 50;
const float WARN_OIL_TEMP_ABOVE  = 110;
const float WARN_OIL_PRESS_BELOW = 0.75;  // bar (about 11 psi), checked only above OIL_PRESSURE_MIN_RPM
const float WARN_FUEL_BELOW      = 10;    // %
const float WARN_VOLTAGE_BELOW   = 12.0;
const float WARN_EGT_ABOVE       = 900;

// ---------------------------------------------------------------------------
//  Analog oil sensors (voltage divider: 5 V -> sensor -> A pin -> REFERENCE_OHMS -> GND)
// ---------------------------------------------------------------------------
const uint8_t PIN_OIL_TEMP          = A2;
const uint8_t PIN_OIL_PRESSURE      = A0;
const float   SENSOR_REFERENCE_OHMS = 218.0;

// Oil temperature sensor curve: temp = OIL_TEMP_AT_0_OHM * OIL_TEMP_FACTOR ^ ohms
// (fitted to the sensor used in the original build; adjust for yours)
const float OIL_TEMP_AT_0_OHM = 150.0;
const float OIL_TEMP_FACTOR   = 0.99693;

// Oil pressure sender: bar per ohm (0.0632 = value used in the original build)
const float OIL_PRESSURE_BAR_PER_OHM = 0.0632;
const int   OIL_PRESSURE_MIN_RPM     = 500;   // below this the engine is off: show "-"

// ---------------------------------------------------------------------------
//  Display (Waveshare 1.5" RGB OLED, SSD1351, 128 x 128)
// ---------------------------------------------------------------------------
const uint8_t PIN_OLED_CS  = 6;
const uint8_t PIN_OLED_DC  = 7;
const uint8_t PIN_OLED_RST = 8;
// SCK = 13, MOSI = 11 (hardware SPI)

const uint8_t DISPLAY_ROTATION = 0;     // 0 = in the gauge cluster, 2 = upside down (e.g. LHD mount)

// MCP2515 CAN board: CS = 10, INT = 2 (defaults of the CAN library)
const long CAN_CRYSTAL_HZ = 16000000;   // crystal on the MCP2515 module: 16 MHz or 8 MHz (8000000)

// ---------------------------------------------------------------------------
//  Timing
// ---------------------------------------------------------------------------
const unsigned long OBD_TIMEOUT_MS   = 150;  // how long to wait for one PID answer
const unsigned long SENSOR_PERIOD_MS = 100;  // analog oil sensors sampling period
const uint8_t       SENSOR_AVERAGE   = 10;   // samples averaged for the oil sensors

#define SERIAL_DEBUG 0                        // 1 = print values to Serial at 115200 baud
