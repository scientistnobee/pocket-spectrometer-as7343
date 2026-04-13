# Pocket Spectrometer — AS7343 Edition

A 12-channel pocket spectrometer running on an **M5StickC Plus** (ESP32) with an **Adafruit AS7343** 14-channel spectral sensor. Measurements are displayed on the onboard TFT and served over a built-in WiFi access point as an interactive web UI.

This is an upgrade of the [Pocket Spectrometer V2](https://github.com/scientistnobee/Pocket-Spectrometer-V2) project, replacing the AS7341 (9 channels) with the AS7343 (12 spectral channels, 405–855 nm).

---

## Hardware

| Component | Details |
|-----------|---------|
| Microcontroller | M5StickC Plus (ESP32-PICO-D4, 4 MB flash) |
| Spectral sensor | Adafruit AS7343 14-Channel Spectral Sensor |
| Connection | Grove Port A → Stemma QT cable (I2C) |
| I2C pins | SDA = GPIO 32, SCL = GPIO 33 |
| Sensor I2C address | 0x39 |

---

## Spectral Channels

The AS7343 is read in 18-channel auto-SMUX mode. Twelve narrowband spectral channels are extracted and displayed in wavelength order:

| Index | Channel | Wavelength | Colour |
|-------|---------|-----------|--------|
| 0 | F1 | 405 nm | Deep violet |
| 1 | F2 | 425 nm | Violet |
| 2 | FZ | 450 nm | Blue |
| 3 | F3 | 475 nm | Blue-cyan |
| 4 | F4 | 515 nm | Cyan-green |
| 5 | F5 | 550 nm | Green |
| 6 | FY | 555 nm | Yellow-green |
| 7 | FXL | 600 nm | Orange |
| 8 | F6 | 640 nm | Orange-red |
| 9 | F7 | 690 nm | Deep red |
| 10 | F8 | 745 nm | Dark red / near-IR |
| 11 | NIR | 855 nm | Near-IR |

The six clear channels returned by `readAllChannels()` are intentionally discarded.

---

## Features

- **TFT display** — horizontal bar chart of all 12 channels in real time
- **WiFi access point** — connect to `PocketSpectro` (password `spectro123`)
- **Web UI** — interactive spectrum chart at `http://192.168.4.1`
- **Adjustable gain** — 13 levels from 0.5× to 2048×
- **Adjustable integration time** — 6 presets (~28 ms to ~167 ms)
- **CSV download** — one-click data export from the web UI
- **Button controls** — cycle through Spectrum / Wavelength / Gain / Integration screens

### Button Map

| Button | In Spectrum mode | In other modes |
|--------|-----------------|----------------|
| A (front) | Take measurement | Cycle setting up |
| B (side) | Switch display mode | Switch display mode |

---

## Software Setup

### Arduino Libraries (install via Library Manager)

| Library | Version tested |
|---------|---------------|
| `Adafruit AS7343` | 1.1.0 |
| `Adafruit BusIO` | 1.17.4 |
| `M5Unified` | 0.2.13 |

### Board

Select **M5StickC Plus** (`m5stack:esp32:m5stack_stickc_plus`) in Arduino IDE.
Do **not** use the M5StickC Plus2 FQBN — it targets 8 MB flash and will boot-loop on the Plus (4 MB).

### Compile & Flash (arduino-cli)

```bash
# Install libraries
arduino-cli lib install "Adafruit AS7343" "Adafruit BusIO" "M5Unified"

# Compile
arduino-cli compile --fqbn m5stack:esp32:m5stack_stickc_plus \
  po_spectrometer_webserver_plus2_as7343

# Upload (replace port as needed)
arduino-cli upload --fqbn m5stack:esp32:m5stack_stickc_plus \
  --port /dev/cu.usbserial-XXXXXXXX \
  po_spectrometer_webserver_plus2_as7343
```

---

## I2C Initialisation Note

M5Unified's `begin()` leaves the Wire bus in a state that blocks sensor detection. The sketch works around this with:

```cpp
Wire.end();
Wire.begin(32, 33, 100000);   // SDA=32, SCL=33, 100 kHz
sensor.begin(AS7343_I2CADDR_DEFAULT, &Wire);
```

100 kHz is used instead of the default 400 kHz for Grove cable reliability over longer runs.

---

## Web Interface

Connect your phone or laptop to the `PocketSpectro` WiFi network and open `http://192.168.4.1`.

The interface shows:
- A live bar chart of all 12 channels (auto-refreshes every 2 s)
- Current gain and integration time
- Buttons to trigger a new measurement, adjust gain/integration, and cycle the selected channel
- A **Download Data (CSV)** button that saves the current spectrum with timestamp, gain, and integration time in the filename

---

## Known Sensor Characteristics

Based on the AS7343 datasheet and ams OSRAM application note AN001052:

- **Thermal drift** — Raw ADC counts drift upward over the first minutes of operation due to dark current accumulation. The sensor's `AZ_CONFIG` register (default `0xFF`) performs auto-zero only once after reset. Setting it to `0x01` enables auto-zero before every measurement and eliminates this drift.
- **Out-of-band leakage** — Channels FY, FXL, and NIR show systematically elevated counts due to filter stopband imperfections. A per-channel sensitivity correction matrix (derived against a calibrated reference spectrometer) is required for quantitatively accurate spectral reconstruction.
- **BasicCounts normalisation** — For gain/integration-time-invariant values, divide raw counts by `(gain × T_int)` where `T_int = (ATIME+1) × (ASTEP+1) × 2.78 µs`.

These improvements are planned for a future firmware revision.

---

## File Structure

```
po_spectrometer_webserver_plus2_as7343/
├── po_spectrometer_webserver_plus2_as7343.ino   # Main sketch
├── html_content.h                               # Web UI (PROGMEM HTML/JS)
└── README.md                                    # This file
```

---

## Acknowledgements

- Original Pocket Spectrometer V2 design: [scientistnobee/Pocket-Spectrometer-V2](https://github.com/scientistnobee/Pocket-Spectrometer-V2)
- AS7343 Arduino library: [Adafruit Industries](https://github.com/adafruit/Adafruit_AS7343)
- Sensor stability analysis: AS7343_Stability_Report, referencing ams OSRAM DS001046 and AN001052
