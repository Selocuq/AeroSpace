# AeroSpace — Dormitory Microclimate Monitoring & Ventilation Cueing Device

> **GLB 300 — Group 8** | Abdullah Gül University  
> 🌐 **Project Showcase (QR Target):** https://selocuq.github.io/AeroSpace/  
> 📄 **Project Poster (PDF):** `[PLACEHOLDER: Poster PDF linki veya docs/assets/poster.pdf]`

---

## 📌 Project Overview

**AeroSpace** is an affordable, room-level indoor air quality (IAQ) monitoring and ventilation cueing prototype designed for shared student dormitory rooms. It tracks air stagnation (MQ-135), temperature, and relative humidity (DHT11), providing objective, neutral visual (16×2 I2C LCD) and gentle audible (active buzzer) cues—helping roommates agree on when and how to ventilate without friction.

- `[PLACEHOLDER: Kısa 1-2 cümlelik son proje özeti / fuar notu]`

---

## 🎬 Demo & Setup Videos

> *İpucu: Videoları YouTube'a **Liste Dışı (Unlisted)** olarak yükleyip linkleri buraya ve `docs/index.html` içine yapıştırın.*

- 🎥 **Working Prototype Demo:** `[PLACEHOLDER: YouTube Unlisted linki]`
- 🔧 **Circuit Setup & Wiring Walkthrough:** `[PLACEHOLDER: YouTube Unlisted linki]`
- ⏱️ **Dormitory Room Ventilation Trial:** `[PLACEHOLDER: YouTube Unlisted linki]`

---

## 🖼️ Prototype Photos

| Assembled Prototype | Working LCD & Alert View | 3D Room & Enclosure Concept |
| :---: | :---: | :---: |
| `[PLACEHOLDER: docs/assets/prototype.jpg]` | `[PLACEHOLDER: docs/assets/lcd_demo.jpg]` | `[PLACEHOLDER: docs/assets/enclosure_3d.jpg]` |

---

## 🛠️ Hardware & Verified Pinout

- **Microcontroller:** Arduino Uno (ATmega328P / CH340)
- **Gas / Air Quality Sensor:** MQ-135 (`A0`, analog `0–1023`, fresh-air baseline `~264`)
- **Temperature & Humidity Sensor:** DHT11 (`D2`, with `10 kΩ` pull-up resistor)
- **Display:** RoHS 1602A (v5.5) 16×2 LCD with I2C backpack (`A4` SDA, `A5` SCL, I2C address `0x27`)
- **Audible Cue:** Active Piezo Buzzer (`D6`)
- **User Input:** Tactile Push Button (`D7`, `INPUT_PULLUP`)
- **Power:** USB (PC) or Portable Power Bank

Full design rules, thresholds, buzzer patterns, LCD screen flow, and test protocol are documented in [`AEROSPACE_SPEC.md`](AEROSPACE_SPEC.md).

---

## 📂 Repository Structure

```text
.
├── aerospace/
│   └── firmware/
│       └── firmware.ino          # Main AeroSpace firmware (MQ-135 + DHT11 + LCD + Buzzer + Button + CSV)
├── hardware_test/
│   └── hardware_test.ino         # Standalone sensor/button/buzzer diagnostic sketch
├── lcd_test/
│   └── lcd_test.ino              # Standalone I2C scanner & 1602A LCD test sketch
├── docs/
│   ├── index.html                # GitHub Pages mobile-friendly QR showcase site
│   └── assets/                   # [PLACEHOLDER] Photos, poster PDF, test charts
├── Implementation/               # Weekly progress reports (Week 1–4) & circuit photos
├── AEROSPACE_SPEC.md             # Thresholds, buzzer/LCD/button rules & test plan
└── Proposal.docx                 # Initial project proposal
```

---

## 🚀 Build & Upload (`arduino-cli`)

```bash
# 1. Install core & libraries
arduino-cli core update-index
arduino-cli core install arduino:avr
arduino-cli lib install "DHT sensor library" "LiquidCrystal I2C"

# 2. Compile & upload main AeroSpace firmware
arduino-cli compile --fqbn arduino:avr:uno aerospace/firmware
arduino-cli upload -p /dev/ttyUSB0 --fqbn arduino:avr:uno aerospace/firmware

# 3. Open Serial Monitor (9600 baud — CSV logging + commands: HELP, CAL, VENT, DEMO ON)
arduino-cli monitor -p /dev/ttyUSB0 -c baudrate=9600
```

---

## 📊 Experimental Test Results

- **Test A (Warm-up & Stability — 30–45 min):** `[PLACEHOLDER: Grafik görseli + kısa bulgu]`
- **Test B (Dormitory Room Stagnation & 15-min Cross-Ventilation Recovery):** `[PLACEHOLDER: Grafik görseli + % düşüş sonucu]`
- **Test C (Rapid Trigger & Demo Response ≤ 10 s):** `[PLACEHOLDER: Tepki süresi ve test özeti]`

---

## 👥 Team (Group 8)

| Member | Department | Key Contributions |
| :--- | :--- | :--- |
| **Ege Peköz** | Electrical & Electronics Engineering | Circuit hardware, soldering (I2C LCD), sensor setup |
| **Sadettin Barış Onar** | Electrical & Electronics Engineering | Circuit hardware, soldering (I2C LCD), hardware verification |
| **Selimcan Yaşar** | Computer Engineering | Arduino firmware, diagnostics, threshold/alert logic, documentation & GitHub Pages |
| **Emirhan Doğan** | Civil Engineering | 3D dormitory modeling, enclosure design, ventilation ergonomics & room trials |

---

## 📄 License / Course Note

Developed for **GLB 300** at Abdullah Gül University (`[PLACEHOLDER: Akademik dönem / tarih]`).
