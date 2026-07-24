# ☀️ Solar Microgrid with Hybrid Battery–Supercapacitor Storage

An ESP32-based solar microgrid energy management system that combines a
**battery** (high energy density, slow response) with a **supercapacitor**
(high power density, fast response) to smooth load transients and extend
battery life. Includes a ready-to-run **Wokwi** simulation.

```
Solar Panel ──► Charge Controller ──► ┌───────────────┐
                                       │  Energy Mgmt  │──► Load
                                       │   (ESP32)     │
                                       └───────┬───────┘
                                        ┌──────┴──────┐
                                    Battery       Supercapacitor
                                 (steady loads)   (peaks/spikes)
```

## Why hybrid storage?

| Storage | Energy density | Power density | Cycle life | Role |
|---|---|---|---|---|
| Battery (Li-ion) | High | Low–Med | ~500–2000 cycles | Baseline / steady-state supply, long-term storage |
| Supercapacitor | Low | Very high | ~500,000+ cycles | Absorbs surges, peak shaving, protects battery from high C-rates |

The controller routes power so that **fast transients** (sudden load
spikes, cloud-cover dips) are buffered by the supercapacitor, while the
**battery** handles the sustained baseline energy balance. This reduces
battery stress (fewer high-current cycles), improving lifetime and
round-trip efficiency of the whole microgrid.

## Repository layout

```
solar-microgrid-hybrid-storage/
├── firmware/
│   ├── sketch.ino          # ESP32 Arduino firmware (energy management + display)
│   └── config.h            # Tunable system parameters
├── wokwi/
│   ├── diagram.json        # Wokwi virtual circuit (ESP32, pots, LEDs, OLED)
│   ├── wokwi.toml          # Wokwi simulator project config
│   └── libraries.txt       # Arduino library dependencies for Wokwi
├── simulation/
│   └── energy_model.py     # Offline Python model + 24h energy-flow plot
├── docs/
│   ├── architecture.md     # System/control-loop design notes
│   └── circuit-diagram.md  # Wiring reference table
├── .github/workflows/
│   └── arduino-lint.yml    # CI: lint/compile-check the firmware
├── LICENSE
└── .gitignore
```

## Hardware (real-world) vs. Wokwi (simulated)

Wokwi has no native solar-panel, battery, or supercapacitor parts, so the
simulation substitutes **potentiometers** for the two real-world inputs
that vary over time, and the firmware runs a **software model** of the
battery/supercap state-of-charge (SOC) — the same control algorithm you'd
deploy on real hardware with an INA219/INA226 current sensor and a solar
MPPT front end.

| Signal | Real hardware | Wokwi stand-in |
|---|---|---|
| Solar irradiance / panel output | Solar panel + voltage divider | Potentiometer on `GPIO34` |
| Load demand | Actual load current (INA219) | Potentiometer on `GPIO35` |
| Battery SOC | Coulomb counter / fuel gauge IC | Software model in firmware |
| Supercapacitor SOC | Voltage-based SOC (V²∝E) | Software model in firmware |
| Status output | — | SSD1306 OLED (I2C) + 3 status LEDs |

## Quick start — run the Wokwi simulation

1. Go to [wokwi.com](https://wokwi.com/projects/new/esp32) → **New ESP32 project**.
2. Replace the generated `sketch.ino` with [`firmware/sketch.ino`](firmware/sketch.ino) and add [`firmware/config.h`](firmware/config.h) as a second tab.
3. Replace `diagram.json` with [`wokwi/diagram.json`](wokwi/diagram.json).
4. Add [`wokwi/libraries.txt`](wokwi/libraries.txt) so Wokwi installs `Adafruit_SSD1306` and `Adafruit_GFX`.
5. Press **▶ Start Simulation**.
6. Drag **Solar** and **Load** potentiometers to see the controller switch
   between battery/supercap sourcing in real time on the OLED.

Alternatively, clone this repo and open the `wokwi/` folder with the
**Wokwi VS Code extension**, which reads `wokwi.toml` automatically.

## Quick start — offline Python simulation

```bash
cd simulation
pip install -r requirements.txt   # numpy, matplotlib
python energy_model.py
```

Generates a 24-hour plot of solar input, load demand, battery SOC, and
supercapacitor SOC, saved to `simulation/energy_flow.png`.

## Control algorithm (summary)

1. Read solar input power and load demand every control cycle.
2. Compute `net = solar_power - load_power`.
3. **Surplus (`net > 0`)**: charge supercapacitor first (fast, until near-full), spill remainder into battery.
4. **Deficit (`net < 0`)**:
   - If the deficit is a **spike** (large step change) or supercap SOC is high → draw from supercapacitor.
   - Otherwise → draw from battery (steady-state).
5. Clamp all SOCs to `[0, 100]%`, apply round-trip efficiency losses, and update the OLED/LEDs.

See [`docs/architecture.md`](docs/architecture.md) for the full state machine and tunable thresholds.

## License

MIT — see [LICENSE](LICENSE).
