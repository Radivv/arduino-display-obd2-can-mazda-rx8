// Types shared by the sketch (kept in a header so the Arduino IDE can see them early).
#pragma once
#include <Arduino.h>

enum Gauge : uint8_t {
  G_NONE, G_COOLANT_TEMP, G_SPEED, G_INTAKE_TEMP, G_MAF, G_THROTTLE, G_FUEL_LEVEL, G_EGT,
  G_VOLTAGE, G_AFR, G_CONSUMPTION, G_FUEL_TRIM, G_TIMING, G_O2, G_RPM, G_OIL_TEMP, G_OIL_PRESSURE
};

enum Unit : uint8_t { U_NONE, U_TEMP, U_DEGREE, U_PERCENT, U_VOLT, U_VOLUME, U_PRESSURE, U_SPEED };

const uint8_t NO_PID = 0xFF;

// One OBD2 PID: last value, whether it was read in this refresh, and failure back-off.
struct PidSlot {
  uint8_t pid = NO_PID;
  float value = NAN;
  bool fresh = false;
  uint8_t failures = 0;
  unsigned long retryAt = 0;
};
