# Circuit / Wiring Reference

## Wokwi simulation wiring (as defined in wokwi/diagram.json)

| ESP32 pin | Connected to | Purpose |
|---|---|---|
| GPIO34 (ADC) | Potentiometer 1 wiper | Simulated solar irradiance / panel power |
| GPIO35 (ADC) | Potentiometer 2 wiper | Simulated load demand |
| GPIO25 | LED (yellow) via 220Ω | "Charging" indicator |
| GPIO26 | LED (green) via 220Ω | "Battery supplying load" indicator |
| GPIO27 | LED (blue) via 220Ω | "Supercapacitor supplying load" indicator |
| GPIO21 (SDA) | SSD1306 OLED SDA | I2C data |
| GPIO22 (SCL) | SSD1306 OLED SCL | I2C clock |
| 3V3 | Pot VCC, OLED VCC | Power |
| GND | Pot GND, LED cathodes, OLED GND | Common ground |

## Real-world hardware wiring (recommended for a physical build)

```
 Solar Panel (12V nominal)
      │
      ▼
 MPPT Charge Controller ── Vbatt_out ──► Battery pack (Li-ion, protected, w/ BMS)
      │                                        │
      │                                   Buck/Boost + MOSFET switch (GPIO-controlled)
      ▼                                        │
 Supercapacitor bank (series-balanced, ─────────┤
 with balancing resistors)                     │
      │                                        ▼
      └──────────────► DC bus ──────────► Load (via current sensor, e.g. INA219)
                                                │
                                          ESP32 (I2C to INA219 x2/x3,
                                          ADC to battery/supercap voltage
                                          dividers, GPIO to MOSFET gate drivers)
```

### Key real-hardware components

- **Solar panel**: sized to `MAX_SOLAR_POWER_W` in `config.h`.
- **MPPT charge controller**: converts variable panel voltage to a
  regulated charge bus (e.g. TI BQ24650, or an off-the-shelf 12V/24V MPPT module).
- **Supercapacitor bank**: series stack (e.g. 6× 2.7V cells for a ~16V bus)
  with a passive/active balancing circuit — never charge cells in series
  without balancing.
- **Battery pack**: Li-ion/LiFePO4 with a BMS for over-charge/discharge and
  short-circuit protection.
- **Power routing switches**: N-channel MOSFETs or relay modules gated by
  ESP32 GPIOs (`PIN_LED_*` pins in the simulation map 1:1 to gate-driver pins
  in a real build).
- **Sensing**: INA219/INA226 (I2C) for bus voltage + current on the solar
  input, battery branch, supercap branch, and load — replacing the
  simulation's potentiometers and software SOC model.

⚠️ **Safety note**: Supercapacitor banks can source very high fault
currents. Always fuse each branch and use appropriately rated MOSFETs/relays
before connecting real hardware.
