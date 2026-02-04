<p align="center">
  <img width=128px height=128px src="https://img.icons8.com/ios-filled/128/ffffff/timer.png" alt="TimeBox">
</p>

<h2 align="center">TimeBox — A Dedicated Deep Work Device</h2>

<p align="center">
  A distraction-free productivity timer built on ESP32. Combines NTP time synchronization, Pomodoro-based focus enforcement, environment monitoring, and intentional interaction design. No apps. No notifications. No negotiation.
</p>

---

## Table of Contents

- [About](#about)
- [Design Philosophy](#design-philosophy)
- [Hardware](#hardware)
- [Pin Mapping](#pin-mapping)
- [Features](#features)
- [Getting Started](#getting-started)
- [Configuration](#configuration)
- [Usage](#usage)
- [Known Limitations](#known-limitations)
- [Libraries](#libraries)
- [Target Audience](#target-audience)
- [License](#license)

---

## About

TimeBox is a purpose-built hardware device for deep work. It is not a phone app, not a browser extension, and not a smartwatch widget. It is a physical object that enforces focus through friction and commitment.

The device synchronizes time over Wi-Fi using NTP, runs a full Pomodoro system with focus lock, monitors ambient temperature, humidity, and air quality, and provides audible alerts that demand acknowledgment before transitions occur.

This is a first-generation prototype. The hardware is fixed, the feature set is intentional, and the limitations are deliberate.

---

## Design Philosophy

- **Phones are negotiable. Hardware is not.** A physical timer cannot be swiped away, muted, or overridden with a tap. TimeBox creates real friction.
- **Focus requires commitment.** The Focus Lock feature prevents casual navigation during work sessions. Aborting requires a deliberate long-press.
- **Clarity over animation.** The interface is functional, not decorative. Information is presented clearly without visual noise.
- **Honest reporting.** Sensor data is smoothed and displayed qualitatively. No fabricated PPM values or misleading precision.
- **Volatile by design.** Session state is not persisted. Every power cycle is a clean slate. This is intentional.

---

## Hardware

| Component | Description |
|-----------|-------------|
| ESP32 NodeMCU Dev Board | CP2102 USB-Serial, 30-pin variant |
| 0.96" OLED Display | SSD1306 controller, I2C interface, 128×64 resolution |
| Rotary Encoder | With integrated push button for navigation and selection |
| DHT11 Sensor | Temperature and humidity monitoring |
| MQ-135 Sensor | Analog air quality sensing |
| Active Piezo Buzzer | 3–24V, continuous tone output |
| Power | USB 5V (no battery, no RTC, no EEPROM, no SD card) |

This is the complete hardware specification. No additional components are required or supported.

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
- IST timezone support (UTC +5:30, configurable via `IST_OFFSET`)
- Automatic re-sync on Wi-Fi reconnect
- Continues local timekeeping if Wi-Fi drops
- Seconds displayed on home screen clock

### Pomodoro System

This is the core feature. The implementation follows proper Pomodoro semantics:

| Mode | Duration |
|------|----------|
| Standard Focus | 25 minutes |
| Short Break | 5 minutes |
| Deep Focus | 50 minutes |
| Long Break | 15 minutes (after 4 focus cycles) |

**Behavior:**
- Timer stops at phase end and triggers buzzer
- Buzzer remains active until user acknowledges
- Next phase starts only after explicit user action
- Cycle counter tracks progress (1/4, 2/4, etc.)
- After 4 focus cycles, a long break is automatically scheduled

### Focus Lock Mode

During active focus sessions:
- Screen navigation is disabled
- Only pause/resume is permitted via short press
- Aborting the session requires a deliberate **long-press** (1.5 seconds)
- Designed to prevent impulsive quitting

### Menu System

Rotary encoder-driven navigation with the following options:
- **Go to Pomodoro** — Navigate to the Pomodoro screen
- **Deep Focus** — Start a 50-minute locked focus session
- **Reset Pomodoro** — Clear cycle count and return to ready state
- **Back** — Return to home screen

The menu is context-aware: navigation is disabled when Focus Lock is active.

### Environment Monitoring

**Temperature and Humidity (DHT11):**
- Sampled every 2 seconds
- Averaged over 5 readings before display update
- Displayed in Celsius with relative humidity percentage

**Air Quality (MQ-135):**
- Sampled every 1 second
- Moving average over 25 samples
- Qualitative status display:
  - `GOOD` — ADC value below 1200
  - `MODERATE` — ADC value 1200–2000
  - `POOR` — ADC value above 2000

No PPM conversion is performed. The raw averaged ADC value is displayed alongside the qualitative status.

### Alerts and Feedback

- Active buzzer sounds continuously at phase completion
- Buzzer remains on until user presses the encoder button
- Fully non-blocking implementation using `millis()`-based timing

### User Interface

Five screens accessible via rotary encoder:

| Screen | Content |
|--------|---------|
| Home | Real-time clock with Wi-Fi status |
| Environment | Temperature and humidity readings |
| Air Quality | MQ-135 status and averaged value |
| Pomodoro | Timer, cycle count, and session state |
| Menu | Navigation options |

**Auto-timeout:** Screens return to Home after 10 seconds of inactivity.  
**Exception:** The Pomodoro screen is sticky during active sessions.

---

## Getting Started

### Prerequisites

- Arduino IDE (1.8.x or 2.x)
- ESP32 board support package installed
- Required libraries (see [Libraries](#libraries))

### Build and Upload

1. Clone or download this repository
2. Open `main.ino` in Arduino IDE
3. Create `config.h` from `config.example.h` (see [Configuration](#configuration))
4. Select board: **ESP32 Dev Module**
5. Select the correct COM port (CP2102 USB-Serial)
6. Upload

No special flash settings or partition schemes are required.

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

Ensure `config.h` is added to `.gitignore` to avoid committing credentials.

### Timing Configuration

Default durations are defined in `main.ino`:

```cpp
const unsigned long FOCUS_DURATION      = 25UL * 60UL * 1000UL;  // 25 minutes
const unsigned long BREAK_DURATION      =  5UL * 60UL * 1000UL;  //  5 minutes
const unsigned long DEEP_FOCUS_DURATION = 50UL * 60UL * 1000UL;  // 50 minutes
const unsigned long LONG_BREAK_DURATION = 15UL * 60UL * 1000UL;  // 15 minutes
```

Modify these values only if you understand the implications for Pomodoro semantics.

---

## Usage

### Navigation

- **Rotate encoder** — Cycle through screens (Home → Environment → Air Quality → Pomodoro → Menu)
- **Short press** — Context-dependent action (start timer, acknowledge alert, select menu item, or open menu)
- **Long press (1.5s)** — Force abort current session or open menu

### Pomodoro Workflow

1. Navigate to Pomodoro screen
2. **Short press** to start a 25-minute focus session
3. Timer runs in locked mode (navigation disabled)
4. At completion, buzzer sounds continuously
5. **Short press** to acknowledge and transition to break
6. After 4 focus cycles, a 15-minute long break is scheduled

### Deep Focus

1. Open Menu via short press or long press
2. Select **Deep Focus**
3. A 50-minute focus session starts immediately in locked mode
4. Long-press to abort if necessary

> **Note:** Deep Focus mode is visually indicated by the timer starting at **50:00** instead of the standard 25:00. There is no separate on-screen label—the extended duration is the identifier. This design choice keeps the display clean and avoids text overlap with the timer.

### Reset

Select **Reset Pomodoro** from the menu to clear all session state and cycle count.

---

## Known Limitations

These are intentional design decisions, not oversights:

| Limitation | Rationale |
|------------|-----------|
| No persistence across power loss | Sessions are meant to be volatile. Each power cycle is a clean start. |
| No mobile app | The entire point is to avoid phone interaction. |
| No notifications | Notifications are distractions. The buzzer is the only alert. |
| No cloud connectivity | This is a local device. No data leaves the hardware. |
| No configuration storage | Settings are compiled into firmware. This is deliberate simplicity. |
| No RTC | NTP is sufficient. The device requires Wi-Fi on boot for accurate time. |
| MQ-135 qualitative only | PPM values require calibration. Raw ADC with qualitative labels is honest. |

---

## Libraries

| Library | Purpose |
|---------|---------|
| `WiFi.h` | ESP32 Wi-Fi connectivity |
| `time.h` | NTP time synchronization |
| `Wire.h` | I2C communication for OLED |
| `Adafruit_GFX.h` | Graphics primitives for display |
| `Adafruit_SSD1306.h` | SSD1306 OLED driver |
| `DHT.h` | DHT11 temperature/humidity sensor |

All libraries are available through the Arduino Library Manager.

---

## Target Audience

TimeBox is designed for individuals who:

- Need a physical barrier against digital distraction
- Prefer dedicated tools over multi-purpose devices
- Understand that focus requires commitment and friction
- Value simplicity and reliability over feature count

This includes students, developers, writers, researchers, and anyone seeking deep, uninterrupted work.

---

## Engineering Notes

- **Non-blocking architecture:** All timing uses `millis()`. No `delay()` calls in the main loop.
- **Interrupt-driven encoder:** Rotation is captured via hardware interrupt for responsive input.
- **State machine design:** Pomodoro logic is implemented as a clean state machine with explicit transitions.
- **Sensor smoothing:** Both DHT11 and MQ-135 readings are averaged to reduce noise and provide stable output.
- **Error handling:** OLED initialization failure triggers a buzzer pattern to indicate hardware error.

---

## License

This project is provided as-is for educational and personal use.

---

<div align="center">

**TimeBox** — Focus is not optional.

*Built for those who take their work seriously.*

</div>
