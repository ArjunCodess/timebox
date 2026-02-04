<p align="center">
  <img src="images/hardware.png" alt="TimeBox Hardware" width="600">
</p>

<h2 align="center">TimeBox — A Dedicated Deep Work Device</h2>

<p align="center">
  A distraction-free productivity timer built on ESP32. Combines NTP time synchronization, Pomodoro-based focus enforcement, environment monitoring, and intentional interaction design. No apps. No notifications. No negotiation.
</p>

---

## Table of Contents

- [About](#about)
- [Hardware](#hardware)
- [Pin Mapping](#pin-mapping)
- [Features](#features)
- [Screens](#screens)
- [Getting Started](#getting-started)
- [Configuration](#configuration)
- [Usage](#usage)
- [Libraries](#libraries)

---

## About

TimeBox is a purpose-built hardware device for deep work. It synchronizes time over Wi-Fi using NTP, runs a full Pomodoro system with focus lock, monitors ambient temperature, humidity, and air quality, and provides audible alerts that demand acknowledgment before transitions occur.

This is a first-generation prototype. The hardware is fixed, the feature set is intentional, and the limitations are deliberate.

---

## Hardware

| Component | Description |
|-----------|-------------|
| ESP32 NodeMCU Dev Board | CP2102 USB-Serial, 30-pin variant |
| 0.96" OLED Display | SSD1306 controller, I2C interface, 128×64 resolution |
| Rotary Encoder | With integrated push button |
| DHT11 Sensor | Temperature and humidity |
| MQ-135 Sensor | Analog air quality sensing |
| Active Piezo Buzzer | 3–24V, continuous tone |
| Power | USB 5V |

---

## Pin Mapping

```
Component        Signal      GPIO
─────────────────────────────────────
OLED Display     SDA         21
                 SCL         22

Rotary Encoder   CLK         16
                 DT          17
                 SW          18

DHT11            DATA        4

MQ-135           AO          34 (ADC1)

Buzzer           +           27

All components share a common GND.
```

---

## Features

### Time and Clock

- Wi-Fi-based NTP synchronization using `time.google.com`
- IST timezone support (UTC +5:30)
- Automatic re-sync on Wi-Fi reconnect
- Continues local timekeeping if Wi-Fi drops

### Pomodoro System

| Mode | Duration |
|------|----------|
| Standard Focus | 25 minutes |
| Short Break | 5 minutes |
| Deep Focus | 50 minutes |
| Long Break | 15 minutes (after 4 focus cycles) |

- Timer stops at phase end and triggers buzzer
- Buzzer remains active until user acknowledges
- Next phase starts only after explicit user action
- Cycle counter tracks progress (1/4, 2/4, etc.)

### Focus Lock Mode

During active focus sessions:

- Screen navigation is disabled
- Only pause/resume is permitted via short press
- Aborting requires a **long-press** (1.5 seconds)

### Environment Monitoring

**DHT11:** Sampled every 2s, averaged over 5 readings. Displays temperature (°C) and humidity (%).

**MQ-135:** Sampled every 1s, moving average over 25 samples. Qualitative display:
- `GOOD` — ADC < 1200
- `MODERATE` — ADC 1200–2000
- `POOR` — ADC > 2000

### Menu System

- **Go to Pomodoro** — Navigate to Pomodoro screen
- **Deep Focus** — Start 50-minute locked session
- **Reset Pomodoro** — Clear cycle count
- **Back** — Return to home

---

## Screens

<table>
  <tr>
    <td align="center">
      <img src="images/screens/time.png" alt="Home Screen" width="200"><br>
      <b>Home</b><br>
      Clock with Wi-Fi status
    </td>
    <td align="center">
      <img src="images/screens/environment.png" alt="Environment Screen" width="200"><br>
      <b>Environment</b><br>
      Temperature & Humidity
    </td>
    <td align="center">
      <img src="images/screens/air_quality.png" alt="Air Quality Screen" width="200"><br>
      <b>Air Quality</b><br>
      MQ-135 status
    </td>
  </tr>
  <tr>
    <td align="center">
      <img src="images/screens/pomodoro.png" alt="Pomodoro Screen" width="200"><br>
      <b>Pomodoro</b><br>
      Timer & cycle count
    </td>
    <td align="center">
      <img src="images/screens/pomodoro_menu.png" alt="Menu Screen" width="200"><br>
      <b>Menu</b><br>
      Navigation options
    </td>
    <td></td>
  </tr>
</table>

---

## Getting Started

### Prerequisites

- Arduino IDE (1.8.x or 2.x)
- ESP32 board support package
- Required libraries (see [Libraries](#libraries))

### Build and Upload

1. Clone or download this repository
2. Open `main.ino` in Arduino IDE
3. Create `config.h` from `config.example.h` (see [Configuration](#configuration))
4. Select board: **ESP32 Dev Module**
5. Select the correct COM port
6. Upload

---

## Configuration

Copy `config.example.h` to `config.h` and update with your Wi-Fi credentials:

```cpp
#ifndef CONFIG_H
#define CONFIG_H

#define WIFI_SSID "your_wifi_ssid"
#define WIFI_PASS "your_wifi_password"

#endif
```

Add `config.h` to `.gitignore`.

### Timing Defaults

```cpp
FOCUS_DURATION      = 25 minutes
BREAK_DURATION      =  5 minutes
DEEP_FOCUS_DURATION = 50 minutes
LONG_BREAK_DURATION = 15 minutes
```

---

## Usage

### Navigation

| Input | Action |
|-------|--------|
| Rotate encoder | Cycle through screens |
| Short press | Start timer / acknowledge alert / select menu item |
| Long press (1.5s) | Abort session / open menu |

### Pomodoro Workflow

1. Navigate to Pomodoro screen
2. Short press to start 25-minute focus
3. Timer runs in locked mode
4. Buzzer sounds at completion
5. Short press to acknowledge and start break
6. After 4 cycles, long break is scheduled

Auto-timeout returns to Home after 10s of inactivity (except during Pomodoro).

---

## Libraries

| Library | Purpose |
|---------|---------|
| `WiFi.h` | ESP32 Wi-Fi connectivity |
| `time.h` | NTP time synchronization |
| `Wire.h` | I2C communication |
| `Adafruit_GFX.h` | Graphics primitives |
| `Adafruit_SSD1306.h` | SSD1306 OLED driver |
| `DHT.h` | DHT11 sensor |

All available through Arduino Library Manager.

---

<div align="center">

**TimeBox** — Focus is not optional.

</div>
