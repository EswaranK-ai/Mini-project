"""
Offline energy-flow simulation for the Solar Microgrid with Hybrid
Battery-Supercapacitor Storage project.

Mirrors the control algorithm implemented in firmware/sketch.ino so you can
tune thresholds and capacities before flashing real hardware.

Usage:
    pip install -r requirements.txt
    python energy_model.py
"""

import numpy as np
import matplotlib.pyplot as plt

# --- System parameters (match firmware/config.h) ----------------------------
MAX_SOLAR_POWER_W = 40.0
MAX_LOAD_POWER_W = 30.0
BATTERY_CAPACITY_WH = 60.0
SUPERCAP_CAPACITY_WH = 2.0
BATTERY_EFFICIENCY = 0.92
SUPERCAP_EFFICIENCY = 0.98

SUPERCAP_MIN_SOC = 15.0
SUPERCAP_TARGET_SOC = 90.0
BATTERY_MIN_SOC = 5.0
BATTERY_MAX_SOC = 100.0
LOAD_SPIKE_THRESHOLD_W = 8.0

DT_HOURS = 1.0 / 60.0  # 1-minute simulation steps


def solar_profile(t_hours):
    """Bell-shaped daylight curve peaking at midday, zero at night."""
    return MAX_SOLAR_POWER_W * np.clip(np.sin(np.pi * (t_hours - 6) / 12), 0, 1) ** 1.5


def load_profile(t_hours, rng):
    """Baseline load plus random short spikes (e.g. a pump or appliance)."""
    base = MAX_LOAD_POWER_W * (0.25 + 0.15 * np.sin(2 * np.pi * (t_hours - 8) / 24))
    spike = MAX_LOAD_POWER_W * 0.6 if rng.random() < 0.02 else 0.0
    return max(base + spike, 0)


def simulate(hours=24, seed=42):
    rng = np.random.default_rng(seed)
    steps = int(hours / DT_HOURS)

    battery_soc = 60.0
    supercap_soc = 50.0
    last_load = 0.0

    t_arr, solar_arr, load_arr = [], [], []
    batt_arr, scap_arr, source_arr = [], [], []

    for i in range(steps):
        t = i * DT_HOURS
        solar = solar_profile(t)
        load = load_profile(t, rng)
        net = solar - load
        is_spike = abs(load - last_load) >= LOAD_SPIKE_THRESHOLD_W
        last_load = load

        source = "solar"
        if net >= 0:
            surplus_wh = net * DT_HOURS
            headroom = (SUPERCAP_TARGET_SOC - supercap_soc) / 100 * SUPERCAP_CAPACITY_WH
            to_scap = min(surplus_wh, max(headroom, 0))
            supercap_soc += to_scap * SUPERCAP_EFFICIENCY / SUPERCAP_CAPACITY_WH * 100
            surplus_wh -= to_scap
            if surplus_wh > 0:
                battery_soc += surplus_wh * BATTERY_EFFICIENCY / BATTERY_CAPACITY_WH * 100
        else:
            deficit_wh = -net * DT_HOURS
            use_scap = (is_spike and supercap_soc > SUPERCAP_MIN_SOC) or \
                       (supercap_soc > SUPERCAP_TARGET_SOC)
            if use_scap:
                source = "supercap"
                available = max((supercap_soc - SUPERCAP_MIN_SOC) / 100 * SUPERCAP_CAPACITY_WH, 0)
                from_scap = min(deficit_wh, available)
                supercap_soc -= from_scap / SUPERCAP_EFFICIENCY / SUPERCAP_CAPACITY_WH * 100
                deficit_wh -= from_scap
                if deficit_wh > 0 and battery_soc > BATTERY_MIN_SOC:
                    battery_soc -= deficit_wh / BATTERY_EFFICIENCY / BATTERY_CAPACITY_WH * 100
            else:
                source = "battery"
                if battery_soc > BATTERY_MIN_SOC:
                    battery_soc -= deficit_wh / BATTERY_EFFICIENCY / BATTERY_CAPACITY_WH * 100
                elif supercap_soc > SUPERCAP_MIN_SOC:
                    source = "supercap"
                    supercap_soc -= deficit_wh / SUPERCAP_EFFICIENCY / SUPERCAP_CAPACITY_WH * 100

        battery_soc = float(np.clip(battery_soc, 0, BATTERY_MAX_SOC))
        supercap_soc = float(np.clip(supercap_soc, 0, 100))

        t_arr.append(t)
        solar_arr.append(solar)
        load_arr.append(load)
        batt_arr.append(battery_soc)
        scap_arr.append(supercap_soc)
        source_arr.append(source)

    return {
        "t": np.array(t_arr), "solar": np.array(solar_arr), "load": np.array(load_arr),
        "battery_soc": np.array(batt_arr), "supercap_soc": np.array(scap_arr),
        "source": source_arr,
    }


def plot_results(result, out_path="energy_flow.png"):
    fig, axes = plt.subplots(3, 1, figsize=(11, 9), sharex=True)

    axes[0].plot(result["t"], result["solar"], label="Solar power (W)", color="orange")
    axes[0].plot(result["t"], result["load"], label="Load demand (W)", color="crimson")
    axes[0].set_ylabel("Power (W)")
    axes[0].legend(loc="upper right")
    axes[0].set_title("Solar Microgrid - Hybrid Battery/Supercapacitor Simulation (24h)")

    axes[1].plot(result["t"], result["battery_soc"], label="Battery SOC (%)", color="green")
    axes[1].plot(result["t"], result["supercap_soc"], label="Supercap SOC (%)", color="blue")
    axes[1].set_ylabel("State of Charge (%)")
    axes[1].set_ylim(0, 100)
    axes[1].legend(loc="upper right")

    source_numeric = np.array([{"solar": 0, "battery": 1, "supercap": 2}[s] for s in result["source"]])
    axes[2].step(result["t"], source_numeric, where="post", color="black")
    axes[2].set_yticks([0, 1, 2])
    axes[2].set_yticklabels(["Solar direct", "Battery", "Supercap"])
    axes[2].set_ylabel("Active source")
    axes[2].set_xlabel("Time (hours)")

    fig.tight_layout()
    fig.savefig(out_path, dpi=150)
    print(f"Saved plot to {out_path}")


if __name__ == "__main__":
    result = simulate(hours=24)
    plot_results(result)
