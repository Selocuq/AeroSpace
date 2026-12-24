# AeroSpace — Dormitory Microclimate Monitoring & Ventilation Cueing Device

> **GLB 300-S1 — Group 8 (Aero)** | Abdullah Gül University  
> 🌐 **Project Showcase (QR Target):** https://selocuq.github.io/AeroSpace/  
> 📄 **Final Print Poster (50 × 70 cm PDF):** [AeroSpace_mail.pdf](docs/assets/AeroSpace_mail.pdf)

---

## 📌 Project Overview

**AeroSpace** is an affordable, room-level indoor air quality (IAQ) monitoring and ventilation cueing prototype designed for shared student dormitory rooms. It tracks air stagnation (MQ-135), temperature, and relative humidity (DHT11), turning invisible air degradation into clear visual cues (16×2 I2C LCD) and gentle intermittent buzzer reminders—helping roommates agree on when and how to ventilate without friction.

---

## 🎬 Demo & Circuit-Building Videos

> *Videos recorded during Week 5 are being edited and will be uploaded as YouTube Unlisted links.*

- 🔧 **Circuit Assembly & Wiring Walkthrough:** `[PLACEHOLDER: YouTube Unlisted linki]`
- 🎥 **Working Prototype Demo:** `[PLACEHOLDER: YouTube Unlisted linki]`
- ⏱️ **Dormitory Room Ventilation Trial:** `[PLACEHOLDER: YouTube Unlisted linki]`

---

## 🖼️ Prototype Photos & Final Poster

| Assembled Prototype (Live Alert) | 3D Dormitory Suite Model | 45 s Response Trial Graph |
| :---: | :---: | :---: |
| ![Prototype](docs/assets/w4-prototype-working.jpg) | ![3D Dorm Suite](docs/assets/w4-dorm-suite-3d.jpg) | ![45s Trial Graph](docs/assets/w4-trial-trigger-recovery.png) |

- **Download Final Poster (for printing & sharing):** [`docs/assets/AeroSpace_mail.pdf`](docs/assets/AeroSpace_mail.pdf)

---

## 🛠️ Hardware & Verified Pinout

| Component | Arduino Uno Pin | Role / Notes |
| :--- | :---: | :--- |
| **MQ-135 Gas Sensor (`AO`)** | `A0` | Rows `5–8`, direct `5V` & star-grounded `GND` (`Rs/Rs_baz` model, `CAL` baseline `B ≈ 90`) |
| **DHT11 Climate Sensor** | `A1` | Rows `22–25`, `10 kΩ` pull-up resistor to `5V` |
| **Active Piezo Buzzer (`+`)** | `A2` | Rows `36–39`, 60 s startup `WARMUP` mute, intermittent cue patterns |
| **Tactile Push Button** | `A3` | Rows `50–52`, `INPUT_PULLUP` (snooze / pages / mode / vent timer / 7 s `CAL`) |
| **1602A 16×2 I2C LCD (`0x27`)** | `SDA`, `SCL` (`AREF` side) | Rows `58–60` end, 4-wire I2C interface (`GND, VCC, SDA, SCL`) |
| **Power Supply** | `5V` / `GND` | USB (PC) or Portable Power Bank (row-30 rail split bridged) |

Full design rules, thresholds, `v2.0` calibration notes, wiring steps, and future plans: [`AEROSPACE_SPEC.md`](AEROSPACE_SPEC.md) · [`WIRING_GUIDE.md`](WIRING_GUIDE.md) · [`USAGE_GUIDE.md`](USAGE_GUIDE.md) · [`ROADMAP.md`](ROADMAP.md).

---

## 📂 Repository Structure

```text
.
├── firmware/
│   ├── aerospace/
│   │   ├── aerospace.ino         # Main AeroSpace v2.0 firmware (Rs/Rs_baz, 60s WARMUP, seasonal WINTER RH)
│   │   └── mq135_model.h         # Modular editable MQ-135 calibration & threshold constants
│   └── tests/
│       ├── hardware_test/
│       │   └── hardware_test.ino # Standalone sensor/button/buzzer diagnostic sketch
│       └── lcd_test/
│           └── lcd_test.ino      # Standalone I2C scanner & 1602A LCD test sketch
├── tools/
│   ├── dashboard.py              # Local interactive web dashboard, metadata logger & auto-PNG backend
│   ├── dashboard_ui.html         # HiDPI Python-style live charts, (i) guide & structured trial recorder
│   └── plot_csv.py               # 300-DPI zero-overlap CSV graph generator with metadata subtitles
├── data/
│   └── trials/                   # Raw CSVs (w4 + E01–E14), 300-DPI PNGs & trials_meta.json
├── docs/
│   ├── index.html                # GitHub Pages mobile-friendly QR showcase site
│   └── assets/                   # Single-source photos, schematic, final poster PDF & QR SVG
├── AEROSPACE_SPEC.md             # Thresholds, calibration notes, alert rules & test plan
├── WIRING_GUIDE.md               # Step-by-step breadboard wiring guide (video checklist)
├── USAGE_GUIDE.md                # v2.0 operating modes, button holds & calibration guide
├── ROADMAP.md                    # Planned experiments, tool upgrades & hardware v3.0 ideas
└── README.md
```

---

## 🚀 Build, Upload & Live Graphing

### 1. Arduino Firmware (`arduino-cli`)
```bash
# Install core & libraries
arduino-cli core update-index
arduino-cli core install arduino:avr
arduino-cli lib install "DHT sensor library" "LiquidCrystal I2C"

# Compile & upload main AeroSpace firmware
arduino-cli compile --fqbn arduino:avr:uno firmware/aerospace
arduino-cli upload -p /dev/ttyUSB0 --fqbn arduino:avr:uno firmware/aerospace

# Optional standalone diagnostic sketches
arduino-cli compile --fqbn arduino:avr:uno firmware/tests/hardware_test
arduino-cli compile --fqbn arduino:avr:uno firmware/tests/lcd_test
```

### 2. Live Web Dashboard & CSV Plotter
```bash
# Launch live control panel & CSV logger at http://localhost:8765
python3 tools/dashboard.py

# Plot any recorded CSV file to a 300-DPI PNG
python3 tools/plot_csv.py data/trials/w4-trial-trigger-recovery.csv --title "Dorm Trial"
```

---

## 📊 Experimental Test Results

- **Controlled Trigger & Recovery Trial (`Poster_Test_v0`, 45 s):** Starting from a calibrated clean-air baseline of `135`, a controlled exposure peaked at `365` raw (`275` 10-sample rolling average, hitting `+140` critical within `15 s`) and recovered fully back to `135` within `30 s` alongside live DHT11 tracking (`26.4 °C`; RH `30% → 36% → 31%`).
  - Raw CSV: [`data/trials/w4-trial-trigger-recovery.csv`](data/trials/w4-trial-trigger-recovery.csv)
  - 300-DPI Plot: [`docs/assets/w4-trial-trigger-recovery.png`](docs/assets/w4-trial-trigger-recovery.png)
- **Outdoor & Dormitory Microclimate Trials (`E01–E14`, Dec 23–25, 2026):** Structured CSVs, 300-DPI plots, and [`trials_meta.json`](data/trials/trials_meta.json) in [`data/trials/`](data/trials/) documenting:
  - Post-burn-in clean-air baseline stabilization (`~264 → ~135 → ~90` across Weeks 3–5).
  - Star-grounding noise reduction on the full system (`135 → 125` ADC at rest).
  - Closed-room accumulation (`125 → 141 → 284 → 315`) and ventilation recovery (`E13 → E14`: `315 → 236` after ~13 min window airing).
- **Continuous 15-min Cross-Ventilation Recovery & Optional Lab Validation (`E15+`):** Tracked in [`ROADMAP.md`](ROADMAP.md).

> *Note on MQ-135 baseline (`v2.0`):* SnO₂ sensors shift resistance with humidity, temperature, and burn-in aging. AeroSpace v2.0 normalizes readings to a per-environment clean-air baseline (`CAL`) using the dimensionless **`Rs / Rs_baz`** ratio (`≤ 0.73` Warning, `≤ 0.57` Critical) and derives an **`eCO₂` proxy index** (not laboratory NDIR CO₂ ppm).

---

## 👥 Team (Group 8 — Aero)

| Member | Department | Key Contributions |
| :--- | :--- | :--- |
| **Ege Peköz** | Electrical & Electronics Engineering | Circuit hardware, I2C LCD soldering, sensor setup, poster preparation |
| **Sadettin Barış Onar** | Electrical & Electronics Engineering | Circuit assembly, I2C LCD soldering, Tinkercad schematic, poster support |
| **Selimcan Yaşar** | Computer Engineering | Arduino firmware, diagnostics, wiring reorganization, Python dashboard/plotter, repo & QR page |
| **Emirhan Doğan** | Civil Engineering | 3D dormitory modeling, placement analysis, ventilation strategy, poster support |

---

## 📄 Course Note

Developed for **GLB 300** at Abdullah Gül University (2026–2027).
