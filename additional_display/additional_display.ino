// ============================================================================
//  Additional OBD2 / CAN display for the Mazda RX-8 (works with most CAN cars)
//
//  Hardware: Arduino Uno / Nano, MCP2515 CAN module, Waveshare 1.5" RGB OLED (SSD1351),
//            optional analog oil temperature and oil pressure senders.
//  Libraries: CAN + OBD2 (Sandeep Mistry), Adafruit GFX, Adafruit SSD1351.
//
//  Settings live in config.h.
// ============================================================================
#include <SPI.h>
#include <CAN.h>
#include <OBD2.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1351.h>

#include "types.h"
#include "config.h"
#include "logo.h"
#include "font_roboto_mono_light_16.h"

// ---------------------------------------------------------------------------
//  Colours (RGB565)
// ---------------------------------------------------------------------------
const uint16_t COLOR_BLACK = 0x0000;
const uint16_t COLOR_WHITE = 0xFFFF;
const uint16_t COLOR_RED   = 0xF800;
const uint16_t COLOR_GREY  = 0x7BEF;

Adafruit_SSD1351 oled(128, 128, &SPI, PIN_OLED_CS, PIN_OLED_DC, PIN_OLED_RST);

// ---------------------------------------------------------------------------
//  Gauges
// ---------------------------------------------------------------------------
const uint8_t TILE_COUNT = 8;
const Gauge LAYOUT[TILE_COUNT] = { GAUGE_LAYOUT };


const char* gaugeLabel(Gauge g, float speed) {
  switch (g) {
    case G_COOLANT_TEMP: return "COOLANT";
    case G_SPEED:        return "SPEED";
    case G_INTAKE_TEMP:  return "INTAKE";
    case G_MAF:          return "MAF g/s";
    case G_THROTTLE:     return "THROTTLE";
    case G_FUEL_LEVEL:   return "FUEL";
    case G_EGT:          return "EGT";
    case G_VOLTAGE:      return "VOLTAGE";
    case G_AFR:          return "AFR";
    case G_CONSUMPTION:
      if (speed > 5) return USE_METRIC ? "L/100KM" : "MPG";
      return USE_METRIC ? "L/H" : "GAL/H";
    case G_FUEL_TRIM:    return "FUEL TRIM";
    case G_TIMING:       return "TIMING";
    case G_O2:           return "LAMBDA";
    case G_RPM:          return "RPM";
    case G_OIL_TEMP:     return "OIL TEMP";
    case G_OIL_PRESSURE: return "OIL PRESS";
    default:             return "";
  }
}

Unit gaugeUnit(Gauge g) {
  switch (g) {
    case G_COOLANT_TEMP: case G_INTAKE_TEMP: case G_EGT: case G_OIL_TEMP: return U_TEMP;
    case G_TIMING:       return U_DEGREE;
    case G_THROTTLE: case G_FUEL_TRIM: return U_PERCENT;
    case G_FUEL_LEVEL:   return FUEL_IN_PERCENT ? U_PERCENT : U_VOLUME;
    case G_VOLTAGE:      return U_VOLT;
    case G_OIL_PRESSURE: return U_PRESSURE;
    case G_SPEED:        return U_SPEED;
    default:             return U_NONE;
  }
}

// ---------------------------------------------------------------------------
//  OBD2 reading
//  - a per-refresh cache: each PID is asked once per screen refresh,
//  - a PID that does not answer 3 times in a row is skipped for 20 s,
//    so a PID the car does not support does not slow the whole screen.
// ---------------------------------------------------------------------------
const uint8_t SLOTS = 12;
PidSlot slots[SLOTS];

PidSlot* slotFor(uint8_t pid) {
  for (uint8_t i = 0; i < SLOTS; i++) if (slots[i].pid == pid) return &slots[i];
  for (uint8_t i = 0; i < SLOTS; i++) if (slots[i].pid == NO_PID) { slots[i].pid = pid; return &slots[i]; }
  return nullptr;
}

float readPid(uint8_t pid) {
  if (pid == NO_PID) return NAN;
  PidSlot* s = slotFor(pid);
  if (!s) return OBD2.pidRead(pid);
  if (s->fresh) return s->value;
  s->fresh = true;
  if (s->failures >= 3 && millis() < s->retryAt) return s->value = NAN;

  s->value = OBD2.pidRead(pid);
  if (isnan(s->value)) {
    if (++s->failures >= 3) s->retryAt = millis() + 20000UL;
  } else {
    s->failures = 0;
  }
  return s->value;
}

void startRefresh() {
  for (uint8_t i = 0; i < SLOTS; i++) slots[i].fresh = false;
}

// ---------------------------------------------------------------------------
//  Analog oil sensors (moving average)
// ---------------------------------------------------------------------------
float oilTempSum = 0, oilPressSum = 0;
uint8_t sensorSamples = 0;
float oilTemperature = NAN;   // Celsius
float oilPressure = NAN;      // bar
unsigned long lastSensorRead = 0;

// Sensor resistance from the divider: 5 V -> sensor -> pin -> reference -> GND
float sensorOhms(uint8_t pin) {
  int raw = analogRead(pin);
  if (raw <= 0) return NAN;                       // nothing connected
  float vout = raw * 5.0 / 1023.0;
  if (vout >= 4.99) return 0;                     // sensor shorted
  return SENSOR_REFERENCE_OHMS * (5.0 / vout - 1.0);
}

bool usesGauge(Gauge g) {
  for (uint8_t t = 0; t < TILE_COUNT; t++) if (LAYOUT[t] == g) return true;
  return false;
}

void readOilSensors() {
  if (millis() - lastSensorRead < SENSOR_PERIOD_MS) return;
  lastSensorRead = millis();

  float rt = sensorOhms(PIN_OIL_TEMP);
  float rp = sensorOhms(PIN_OIL_PRESSURE);
  oilTempSum  += isnan(rt) ? 0 : OIL_TEMP_AT_0_OHM * pow(OIL_TEMP_FACTOR, rt);
  oilPressSum += isnan(rp) ? 0 : rp * OIL_PRESSURE_BAR_PER_OHM;

  if (++sensorSamples >= SENSOR_AVERAGE) {
    oilTemperature = oilTempSum / sensorSamples;
    oilPressure    = oilPressSum / sensorSamples;
    oilTempSum = oilPressSum = 0;
    sensorSamples = 0;
  }
}

// ---------------------------------------------------------------------------
//  Value of a gauge in display units. NAN = no data.
//  `warn` is set when the value is outside the limits from config.h.
// ---------------------------------------------------------------------------
float toDisplayTemp(float c) { return USE_CELSIUS ? c : c * 1.8 + 32; }

float gaugeValue(Gauge g, bool& warn) {
  warn = false;
  float v;
  switch (g) {
    case G_COOLANT_TEMP:
      v = readPid(ENGINE_COOLANT_TEMPERATURE); warn = v > WARN_COOLANT_ABOVE; return toDisplayTemp(v);
    case G_INTAKE_TEMP:
      v = readPid(AIR_INTAKE_TEMPERATURE); warn = v > WARN_INTAKE_ABOVE; return toDisplayTemp(v);
    case G_EGT:
      v = readPid(CATALYST_TEMPERATURE_BANK_1_SENSOR_1); warn = v > WARN_EGT_ABOVE; return toDisplayTemp(v);
    case G_OIL_TEMP:
      v = oilTemperature; warn = v > WARN_OIL_TEMP_ABOVE;
      return v < 30 ? NAN : toDisplayTemp(v);       // sender reads nothing useful when cold
    case G_SPEED:
      v = readPid(VEHICLE_SPEED); return USE_METRIC ? v : v * 0.621371;
    case G_FUEL_LEVEL:
      v = readPid(FUEL_TANK_LEVEL_INPUT); warn = v < WARN_FUEL_BELOW;
      if (FUEL_IN_PERCENT) return v;
      v = v * FUEL_TANK_LITRES / 100.0;
      return USE_METRIC ? v : v * 0.264172;
    case G_VOLTAGE:
      v = readPid(CONTROL_MODULE_VOLTAGE); warn = v < WARN_VOLTAGE_BELOW; return v;
    case G_AFR:
      v = readPid(FUEL_AIR_COMMANDED_EQUIVALENCE_RATE);
      return (v > 0) ? v * 14.7 : NAN;
    case G_O2:
      return readPid(0x34);
    case G_OIL_PRESSURE: {
      float rpm = readPid(ENGINE_RPM);
      if (!(rpm >= OIL_PRESSURE_MIN_RPM)) return NAN;     // engine off or no RPM
      v = oilPressure; warn = v < WARN_OIL_PRESS_BELOW;
      return USE_BAR ? v : v * 14.5038;
    }
    case G_CONSUMPTION: {
      float maf = readPid(MAF_AIR_FLOW_RATE);                          // g of air / s
      float lambda = readPid(FUEL_AIR_COMMANDED_EQUIVALENCE_RATE);
      float speed = readPid(VEHICLE_SPEED);                            // km/h
      if (isnan(maf) || !(lambda > 0)) return NAN;
      float litresPerHour = maf / (14.7 * lambda) / FUEL_DENSITY_G_L * 3600.0;
      if (speed > 5) {
        float l100 = litresPerHour / speed * 100.0;
        if (USE_METRIC) return min(l100, 99.9f);
        return l100 > 0 ? 235.215 / l100 : NAN;                        // US mpg
      }
      return USE_METRIC ? litresPerHour : litresPerHour * 0.264172;
    }
    case G_MAF:       return readPid(MAF_AIR_FLOW_RATE);
    case G_THROTTLE:  return readPid(THROTTLE_POSITION);
    case G_FUEL_TRIM: return readPid(SHORT_TERM_FUEL_TRIM_BANK_1);
    case G_TIMING:    return readPid(TIMING_ADVANCE);
    case G_RPM:       return readPid(ENGINE_RPM);
    default:          return NAN;
  }
}

uint8_t gaugeDecimals(Gauge g, float v) {
  switch (g) {
    case G_VOLTAGE: case G_AFR: case G_MAF: case G_CONSUMPTION: return 1;
    case G_OIL_PRESSURE: return USE_BAR ? 1 : 0;
    case G_FUEL_TRIM: return fabs(v) < 10 ? 1 : 0;
    case G_O2: return 2;
    default: return 0;
  }
}

// Text for the value; shortened to fit the tile ("1.2k" for 1200).
void formatValue(Gauge g, float v, char* out, uint8_t maxChars) {
  if (isnan(v) || isinf(v)) { strcpy(out, "-"); return; }
  if (fabs(v) >= 1000 && g != G_RPM) {                    // e.g. EGT 1203 -> 1.2k
    dtostrf(v / 1000.0, 0, 1, out); strcat(out, "k"); return;
  }
  uint8_t dec = gaugeDecimals(g, v);
  for (;;) {
    dtostrf(v, 0, dec, out);
    if (strlen(out) <= maxChars || dec == 0) return;
    dec--;
  }
}

// ---------------------------------------------------------------------------
//  Drawing
//  The screen is 2 x 4 tiles of 64 x 32 px: value (big font) on top, label below.
// ---------------------------------------------------------------------------
const uint8_t TILE_W = 64, TILE_H = 32;
const uint8_t CHAR_W = 11;                 // Roboto Mono Light 16 advance

char     shownText[TILE_COUNT][8];
uint16_t shownColor[TILE_COUNT];
const char* shownLabel[TILE_COUNT];

void drawDegreeSign(int16_t x, int16_t baseline, uint16_t color) {
  oled.drawCircle(x + 2, baseline - 10, 2, color);
}

// Unit next to the value; returns nothing, draws at x (left edge), baseline y.
void drawUnit(Unit u, int16_t x, int16_t y, uint16_t color) {
  oled.setTextColor(color);
  switch (u) {
    case U_TEMP:
      drawDegreeSign(x, y, color);
      oled.setFont(&Roboto_Mono_Light_16); oled.setCursor(x + 5, y); oled.print(USE_CELSIUS ? 'C' : 'F');
      break;
    case U_DEGREE:   drawDegreeSign(x, y, color); break;
    case U_PERCENT:  oled.setFont(&Roboto_Mono_Light_16); oled.setCursor(x, y); oled.print('%'); break;
    case U_VOLT:     oled.setFont(&Roboto_Mono_Light_16); oled.setCursor(x, y); oled.print('V'); break;
    case U_VOLUME:   oled.setFont(&Roboto_Mono_Light_16); oled.setCursor(x, y); oled.print(USE_METRIC ? 'l' : 'G'); break;
    case U_PRESSURE:
      oled.setFont(); oled.setCursor(x, y - 7); oled.print(USE_BAR ? "bar" : "psi"); break;
    case U_SPEED:
      oled.setFont(); oled.setCursor(x, y - 7); oled.print(USE_METRIC ? "kmh" : "mph"); break;
    default: break;
  }
}

uint8_t unitWidth(Unit u) {
  switch (u) {
    case U_NONE: return 0;
    case U_DEGREE: return 6;
    case U_TEMP: return 16;
    case U_PRESSURE: case U_SPEED: return 18;
    default: return 11;
  }
}

void drawLabel(uint8_t tile, const char* label) {
  int16_t x0 = (tile % 2) * TILE_W, y0 = (tile / 2) * TILE_H;
  oled.fillRect(x0 + 1, y0 + 21, TILE_W - 2, 10, COLOR_BLACK);
  oled.setFont();
  oled.setTextSize(1);
  oled.setTextColor(COLOR_GREY);
  oled.setCursor(x0 + (TILE_W - (int)strlen(label) * 6) / 2, y0 + 22);
  oled.print(label);
}

void drawTile(uint8_t tile, const char* text, uint16_t color) {
  Gauge g = LAYOUT[tile];
  int16_t x0 = (tile % 2) * TILE_W, y0 = (tile / 2) * TILE_H;
  Unit u = gaugeUnit(g);
  uint8_t uw = unitWidth(u);
  int16_t textW = strlen(text) * CHAR_W;
  int16_t blockW = textW + (uw ? uw + 1 : 0);
  int16_t x = x0 + (TILE_W - blockW) / 2;
  int16_t baseline = y0 + 17;

  oled.fillRect(x0 + 1, y0 + 1, TILE_W - 2, 19, COLOR_BLACK);
  oled.setFont(&Roboto_Mono_Light_16);
  oled.setTextColor(color);
  oled.setCursor(x, baseline);
  oled.print(text);
  if (uw && strcmp(text, "-") != 0) drawUnit(u, x + textW + 1, baseline, color);
}

void drawGrid() {
  oled.fillScreen(COLOR_BLACK);
  oled.drawFastVLine(64, 0, 128, COLOR_WHITE);
  oled.drawFastHLine(0, 32, 128, COLOR_WHITE);
  oled.drawFastHLine(0, 64, 128, COLOR_WHITE);
  oled.drawFastHLine(0, 96, 128, COLOR_WHITE);
  for (uint8_t t = 0; t < TILE_COUNT; t++) {
    shownText[t][0] = 0;
    shownColor[t] = 0;
    shownLabel[t] = nullptr;
  }
}

// Redraws a tile only when its text, colour or label changed (no flicker).
void updateTile(uint8_t tile) {
  Gauge g = LAYOUT[tile];
  if (g == G_NONE) return;

  bool warn;
  float v = gaugeValue(g, warn);
  uint8_t maxChars = gaugeUnit(g) == U_NONE ? 5 : 4;
  char text[8];
  formatValue(g, v, text, maxChars);
  uint16_t color = (warn && !isnan(v)) ? COLOR_RED : COLOR_WHITE;

  const char* label = gaugeLabel(g, g == G_CONSUMPTION ? readPid(VEHICLE_SPEED) : 0);
  if (label != shownLabel[tile]) { drawLabel(tile, label); shownLabel[tile] = label; }

  if (strcmp(text, shownText[tile]) != 0 || color != shownColor[tile]) {
    drawTile(tile, text, color);
    strcpy(shownText[tile], text);
    shownColor[tile] = color;
  }

#if SERIAL_DEBUG
  Serial.print(label); Serial.print(F(": ")); Serial.println(text);
#endif
}

// ---------------------------------------------------------------------------
void setup() {
#if SERIAL_DEBUG
  Serial.begin(115200);
#endif
  oled.begin();
  oled.setRotation(DISPLAY_ROTATION);
  oled.fillScreen(COLOR_BLACK);
  oled.drawBitmap((128 - LOGO_WIDTH) / 2, 25, LOGO_BITMAP, LOGO_WIDTH, LOGO_HEIGHT, COLOR_WHITE);

  // wait for the CAN module, then for the car
  CAN.setClockFrequency(CAN_CRYSTAL_HZ);
  while (!OBD2.begin()) delay(200);
  OBD2.setTimeout(OBD_TIMEOUT_MS);

  drawGrid();
}

void loop() {
  static const bool oilSensors = usesGauge(G_OIL_TEMP) || usesGauge(G_OIL_PRESSURE);

  startRefresh();                       // fresh OBD2 values for this refresh
  for (uint8_t t = 0; t < TILE_COUNT; t++) {
    updateTile(t);
    if (oilSensors) readOilSensors();      // keep sampling between slow OBD2 answers
  }
}
