/*
 * Solar Microgrid with Hybrid Battery-Supercapacitor Storage
 * ------------------------------------------------------------
 * ESP32 energy management firmware.
 *
 * Solar input and load demand are read from potentiometers (Wokwi
 * stand-ins for a real solar MPPT front-end and a real load current
 * sensor). Battery and supercapacitor state-of-charge are tracked with a
 * software energy model so the exact same control algorithm below can be
 * reused on real hardware once real sensors (e.g. INA219) replace the pots.
 *
 * Control strategy:
 *   - Surplus solar power charges the supercapacitor first (fast), then
 *     spills into the battery.
 *   - Load deficits are covered by the supercapacitor when the deficit is
 *     a sudden spike (or the supercap is well charged), otherwise by the
 *     battery for steady-state demand. This keeps high C-rate transients
 *     off the battery and extends its cycle life.
 */

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "config.h"

Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);

float batterySOC  = INITIAL_BATTERY_SOC;   // %
float supercapSOC = INITIAL_SUPERCAP_SOC;  // %
float lastLoadPowerW = 0.0f;

unsigned long lastControlTick  = 0;
unsigned long lastDisplayTick  = 0;

enum PowerSource { SOURCE_NONE, SOURCE_BATTERY, SOURCE_SUPERCAP, SOURCE_SOLAR_DIRECT };
PowerSource activeSource = SOURCE_NONE;
bool isCharging = false;

// ---------------------------------------------------------------------------
float readSolarPowerW() {
  int raw = analogRead(PIN_SOLAR_POT);          // 0-4095 on ESP32 ADC
  float frac = raw / 4095.0f;
  return frac * MAX_SOLAR_POWER_W;
}

float readLoadPowerW() {
  int raw = analogRead(PIN_LOAD_POT);
  float frac = raw / 4095.0f;
  return frac * MAX_LOAD_POWER_W;
}

// Convert a power (W) applied for CONTROL_LOOP_MS to an energy delta (Wh)
float powerToEnergyWh(float powerW) {
  float hours = (CONTROL_LOOP_MS / 1000.0f) / 3600.0f;
  return powerW * hours;
}

// ---------------------------------------------------------------------------
void chargeStorage(float surplusW) {
  isCharging = true;
  float surplusWh = powerToEnergyWh(surplusW);

  // Fill the supercapacitor first (fast-absorbing buffer)
  float supercapHeadroomWh = (SUPERCAP_TARGET_SOC - supercapSOC) / 100.0f * SUPERCAP_CAPACITY_WH;
  if (supercapHeadroomWh > 0 && surplusWh > 0) {
    float toSupercapWh = min(surplusWh, supercapHeadroomWh);
    supercapSOC += (toSupercapWh * SUPERCAP_EFFICIENCY / SUPERCAP_CAPACITY_WH) * 100.0f;
    surplusWh -= toSupercapWh;
  }

  // Spill the remainder into the battery
  if (surplusWh > 0) {
    batterySOC += (surplusWh * BATTERY_EFFICIENCY / BATTERY_CAPACITY_WH) * 100.0f;
  }

  batterySOC  = constrain(batterySOC, 0.0f, BATTERY_MAX_SOC);
  supercapSOC = constrain(supercapSOC, 0.0f, 100.0f);
}

void dischargeStorage(float deficitW, bool isSpike) {
  isCharging = false;
  float deficitWh = powerToEnergyWh(deficitW);

  bool useSupercap = (isSpike && supercapSOC > SUPERCAP_MIN_SOC) ||
                      (supercapSOC > SUPERCAP_TARGET_SOC && supercapSOC > SUPERCAP_MIN_SOC);

  if (useSupercap) {
    activeSource = SOURCE_SUPERCAP;
    float availableWh = (supercapSOC - SUPERCAP_MIN_SOC) / 100.0f * SUPERCAP_CAPACITY_WH;
    float fromSupercapWh = min(deficitWh, max(availableWh, 0.0f));
    supercapSOC -= (fromSupercapWh / SUPERCAP_EFFICIENCY / SUPERCAP_CAPACITY_WH) * 100.0f;
    deficitWh -= fromSupercapWh;

    // Any remaining deficit the supercap couldn't cover falls to the battery
    if (deficitWh > 0 && batterySOC > BATTERY_MIN_SOC) {
      batterySOC -= (deficitWh / BATTERY_EFFICIENCY / BATTERY_CAPACITY_WH) * 100.0f;
    }
  } else {
    activeSource = SOURCE_BATTERY;
    if (batterySOC > BATTERY_MIN_SOC) {
      batterySOC -= (deficitWh / BATTERY_EFFICIENCY / BATTERY_CAPACITY_WH) * 100.0f;
    } else if (supercapSOC > SUPERCAP_MIN_SOC) {
      // Battery exhausted - fall back to supercap as last resort
      activeSource = SOURCE_SUPERCAP;
      supercapSOC -= (deficitWh / SUPERCAP_EFFICIENCY / SUPERCAP_CAPACITY_WH) * 100.0f;
    }
  }

  batterySOC  = constrain(batterySOC, 0.0f, BATTERY_MAX_SOC);
  supercapSOC = constrain(supercapSOC, 0.0f, 100.0f);
}

// ---------------------------------------------------------------------------
void updateLEDs() {
  digitalWrite(PIN_LED_CHARGING, isCharging ? HIGH : LOW);
  digitalWrite(PIN_LED_BATTERY,  activeSource == SOURCE_BATTERY  ? HIGH : LOW);
  digitalWrite(PIN_LED_SUPERCAP, activeSource == SOURCE_SUPERCAP ? HIGH : LOW);
}

void updateDisplay(float solarW, float loadW, float netW) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  display.setCursor(0, 0);
  display.println("Solar Microgrid  [Hybrid]");
  display.drawLine(0, 9, 128, 9, SSD1306_WHITE);

  display.setCursor(0, 13);
  display.print("Solar: "); display.print(solarW, 1); display.println(" W");

  display.setCursor(0, 23);
  display.print("Load : "); display.print(loadW, 1); display.println(" W");

  display.setCursor(0, 33);
  display.print("Batt SOC: "); display.print(batterySOC, 0); display.println("%");

  display.setCursor(0, 43);
  display.print("SCap SOC: "); display.print(supercapSOC, 0); display.println("%");

  display.setCursor(0, 54);
  if (isCharging) {
    display.print("Mode: CHARGING (net +");
    display.print(netW, 1);
    display.print("W)");
  } else {
    display.print("Source: ");
    switch (activeSource) {
      case SOURCE_BATTERY:  display.print("BATTERY");  break;
      case SOURCE_SUPERCAP: display.print("SUPERCAP"); break;
      default:              display.print("NONE");     break;
    }
  }

  display.display();
}

// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED_CHARGING, OUTPUT);
  pinMode(PIN_LED_BATTERY, OUTPUT);
  pinMode(PIN_LED_SUPERCAP, OUTPUT);

  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
    Serial.println("SSD1306 allocation failed");
  }
  display.clearDisplay();
  display.display();

  Serial.println("Solar Microgrid Hybrid Storage - booting...");
}

void loop() {
  unsigned long now = millis();

  if (now - lastControlTick >= CONTROL_LOOP_MS) {
    lastControlTick = now;

    float solarW = readSolarPowerW();
    float loadW  = readLoadPowerW();
    float netW   = solarW - loadW;

    bool isSpike = fabs(loadW - lastLoadPowerW) >= LOAD_SPIKE_THRESHOLD_W;
    lastLoadPowerW = loadW;

    if (netW >= 0) {
      activeSource = SOURCE_SOLAR_DIRECT;
      chargeStorage(netW);
    } else {
      dischargeStorage(-netW, isSpike);
    }

    updateLEDs();

    Serial.printf("Solar=%.1fW Load=%.1fW Net=%.1fW | Batt=%.0f%% SCap=%.0f%% | %s\n",
                  solarW, loadW, netW, batterySOC, supercapSOC,
                  isCharging ? "CHARGING" :
                  (activeSource == SOURCE_BATTERY ? "BATTERY" : "SUPERCAP"));

    if (now - lastDisplayTick >= DISPLAY_REFRESH_MS) {
      lastDisplayTick = now;
      updateDisplay(solarW, loadW, netW);
    }
  }
}
