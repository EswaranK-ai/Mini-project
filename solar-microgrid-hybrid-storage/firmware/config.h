#ifndef CONFIG_H
#define CONFIG_H

// ---------------------------------------------------------------------------
// Pin map
// ---------------------------------------------------------------------------
#define PIN_SOLAR_POT     34   // Analog: simulated solar irradiance / panel output
#define PIN_LOAD_POT      35   // Analog: simulated load demand
#define PIN_LED_CHARGING  25   // Solar is net-charging storage
#define PIN_LED_BATTERY   26   // Battery is actively supplying the load
#define PIN_LED_SUPERCAP  27   // Supercapacitor is actively supplying the load
#define PIN_I2C_SDA       21
#define PIN_I2C_SCL       22
#define OLED_ADDRESS      0x3C
#define OLED_WIDTH        128
#define OLED_HEIGHT       64

// ---------------------------------------------------------------------------
// System power ratings (Wh / W) - tune to match your real panel/loads
// ---------------------------------------------------------------------------
#define MAX_SOLAR_POWER_W      40.0f   // Power at 100% pot = full sun
#define MAX_LOAD_POWER_W       30.0f   // Power at 100% pot = max load
#define BATTERY_CAPACITY_WH    60.0f   // Li-ion pack
#define SUPERCAP_CAPACITY_WH   2.0f    // Supercap bank (small, fast)

// ---------------------------------------------------------------------------
// Round-trip efficiencies
// ---------------------------------------------------------------------------
#define BATTERY_EFFICIENCY     0.92f
#define SUPERCAP_EFFICIENCY    0.98f

// ---------------------------------------------------------------------------
// Control thresholds
// ---------------------------------------------------------------------------
#define SUPERCAP_MIN_SOC        15.0f  // Below this, stop drawing from supercap
#define SUPERCAP_TARGET_SOC     90.0f  // Charge supercap up to this before spilling to battery
#define BATTERY_MIN_SOC          5.0f  // Low-voltage cutoff / load shed threshold
#define BATTERY_MAX_SOC        100.0f
#define LOAD_SPIKE_THRESHOLD_W  8.0f   // Step-change in load power that counts as a "spike"

#define CONTROL_LOOP_MS         500    // Control cycle period
#define DISPLAY_REFRESH_MS      500

// Initial state-of-charge (for simulation only)
#define INITIAL_BATTERY_SOC     60.0f
#define INITIAL_SUPERCAP_SOC    50.0f

#endif // CONFIG_H
