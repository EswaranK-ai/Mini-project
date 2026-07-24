# Architecture & Control Loop

## System overview

```
                 ┌─────────────────────────────────────────────┐
                 │                 ESP32 Controller             │
                 │                                               │
 Solar ──ADC────►│  Read solar_power, load_power                │
 (pot A)         │        │                                      │
                 │        ▼                                      │
 Load  ──ADC────►│  net = solar_power - load_power               │
 (pot B)         │        │                                      │
                 │   net>=0 │  net<0                              │
                 │        ▼        ▼                              │
                 │  Charge Storage  Discharge Storage             │
                 │  (supercap→batt) (supercap or battery)         │
                 │        │                │                      │
                 │        ▼                ▼                      │
                 │   Update SOC models, drive LEDs, OLED           │
                 └─────────────────────────────────────────────┘
```

## State variables

| Variable | Type | Range | Description |
|---|---|---|---|
| `batterySOC` | float | 0–100% | Software model of battery state of charge |
| `supercapSOC` | float | 0–100% | Software model of supercapacitor state of charge |
| `activeSource` | enum | `NONE / BATTERY / SUPERCAP / SOLAR_DIRECT` | Which source is currently serving the load |
| `isCharging` | bool | — | True when solar surplus is charging storage |

## Control loop (runs every `CONTROL_LOOP_MS`, default 500 ms)

1. **Sense**: read `solar_power_W` and `load_power_W`.
2. **Balance**: `net_W = solar_power_W - load_power_W`.
3. **Spike detection**: `is_spike = |load_power_W - previous_load_power_W| >= LOAD_SPIKE_THRESHOLD_W`.
4. **Surplus branch** (`net_W >= 0`):
   - Convert surplus power to energy over the loop period.
   - Charge the supercapacitor up to `SUPERCAP_TARGET_SOC` first (fast buffer).
   - Spill any remaining surplus energy into the battery.
5. **Deficit branch** (`net_W < 0`):
   - If `is_spike` and supercap SOC is above `SUPERCAP_MIN_SOC`, OR the supercap is already above its target SOC (excess "spare" energy sitting there), draw from the **supercapacitor**.
   - Otherwise draw from the **battery**.
   - If the primary source can't fully cover the deficit, spill the remainder to the other source.
6. **Protect**: clamp both SOCs to `[0, 100]%`; if the battery hits `BATTERY_MIN_SOC`, fall back to the supercapacitor as a last resort (and vice versa in real deployments you'd add load-shedding here).
7. **Actuate**: drive status LEDs and refresh the OLED.

## Why this ordering?

- **Charging the supercap first** means short bursts of extra solar
  (e.g. a momentary cloud gap) don't force a full charge cycle on the
  battery — they're absorbed and released quickly.
- **Spike detection routes transient loads to the supercapacitor**, which
  tolerates high C-rates and hundreds of thousands of cycles, keeping the
  battery's charge/discharge profile smooth and extending its calendar life.
- **The battery is the fallback for sustained deficits**, since it holds
  far more usable energy per kg/₹ than a supercapacitor bank of the same
  size.

## Tunable parameters

All thresholds live in `firmware/config.h` (and are mirrored in
`simulation/energy_model.py` for the offline model):

- `SUPERCAP_MIN_SOC` / `SUPERCAP_TARGET_SOC`
- `BATTERY_MIN_SOC` / `BATTERY_MAX_SOC`
- `LOAD_SPIKE_THRESHOLD_W`
- `BATTERY_CAPACITY_WH` / `SUPERCAP_CAPACITY_WH`
- `BATTERY_EFFICIENCY` / `SUPERCAP_EFFICIENCY`

## Moving from simulation to real hardware

| Simulated | Replace with |
|---|---|
| Solar potentiometer | MPPT charge controller analog/I2C output, or a voltage divider off the panel |
| Load potentiometer | INA219/INA226 current+voltage sensor on the load rail |
| Software battery SOC | Coulomb counter (e.g. BQ27441) or a voltage-based SOC curve for your chemistry |
| Software supercap SOC | Direct voltage measurement (`SOC ∝ V²`, since `E = ½CV²`) |
| LEDs | MOSFET/relay gate drivers routing actual current paths |
