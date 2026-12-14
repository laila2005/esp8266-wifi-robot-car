# ESP8266 Wi-Fi Robot Car (Blynk IoT)

![Platform](https://img.shields.io/badge/platform-ESP8266%20NodeMCU-blue)
![Framework](https://img.shields.io/badge/framework-Arduino-00979D?logo=arduino&logoColor=white)
![Cloud](https://img.shields.io/badge/cloud-Blynk%20IoT-23C48E)
![License](https://img.shields.io/badge/license-MIT-green)

A 4WD robot car driven over Wi-Fi from a phone or a web browser. A NodeMCU (ESP8266) talks to **Blynk IoT** and controls four DC motors through an **L298N** driver. The car has hold-to-move controls, PWM speed control, an emergency stop and four independent failsafe layers.

---

## Demo

> **Demo video coming soon.**
<!-- Replace this block with the demo, e.g.:
[![Demo video](docs/screenshots/demo-thumbnail.png)](https://youtu.be/VIDEO_ID)
-->

## Screenshots

| Web dashboard (blynk.cloud) | Mobile dashboard (Blynk IoT app) |
|:---:|:---:|
| <img src="docs/screenshots/web-dashboard.png" alt="Blynk web dashboard with Forward, Backward, Left, Right, Emergency Stop and Speed widgets" width="520"> | <img src="docs/screenshots/mobile-dashboard.png" alt="Blynk mobile dashboard with a speed slider and a D-pad of push buttons around a red stop button" width="260"> |

---

## Features

- **Two ways to drive:** the Blynk web dashboard and the Blynk IoT mobile app, both live at the same time.
- **Hold-to-move controls:** Forward, Backward, Left and Right are Push buttons. The car moves only while you hold one.
- **Variable speed:** a 0–255 slider drives 1 kHz PWM on the L298N enable pins.
- **Emergency stop:** cuts both motors and blocks all direction input while held.
- **Four failsafe layers:** link loss, a 500 ms cloud heartbeat, a 15 s maximum drive time, and a 1 s re-arm lockout ([details](docs/HOW_IT_WORKS.md#failsafe-layers)).
- **No Wi-Fi details in the code:** a WiFiManager captive portal (`RobotCar-Setup`) saves the network from your phone.
- **Non-blocking firmware:** `BlynkTimer` tasks run the work, and there is no `delay()` anywhere.
- **Credentials kept out of git:** the Blynk token lives in a git-ignored `secrets.h`.

## System architecture

![System block diagram](docs/diagrams/block_diagram.png)

## Hardware

### Bill of materials

| Qty | Part | Notes |
|---|---|---|
| 1 | NodeMCU V3 (ESP8266, ESP-12E) | Main controller, 2.4 GHz Wi-Fi |
| 1 | L298N dual H-bridge motor driver | ENA/ENB jumpers removed for PWM |
| 4 | DC gear motors (yellow TT, 3–6 V) | Wired in parallel per side |
| 1 | 4WD robot chassis with wheels | |
| 2 | 18650 Li-ion cells + 2S holder | ~7.4 V for motors and the L298N 5 V regulator |
| 1 | Power switch, jumper wires | |
| 1 | 470–1000 µF capacitor (recommended) | Across the L298N 12 V/GND to stop brown-outs |

### Wiring

| L298N pin | NodeMCU pin | GPIO | Function |
|---|---|---|---|
| ENA | D5 | GPIO14 | Left motors speed (PWM) |
| IN1 | D1 | GPIO5 | Left motors direction A |
| IN2 | D2 | GPIO4 | Left motors direction B |
| IN3 | D3 | GPIO0 | Right motors direction A |
| IN4 | D4 | GPIO2 | Right motors direction B |
| ENB | D6 | GPIO12 | Right motors speed (PWM) |
| 5V | VIN | – | Powers the NodeMCU from the battery |
| GND | GND | – | Common ground |

![Circuit diagram](docs/diagrams/circuit_diagram.png)

> D3 (GPIO0) and D4 (GPIO2) are ESP8266 boot pins. The firmware drives them LOW straight after boot. If flashing fails while the driver is connected, see the [hardware notes](docs/SETUP_GUIDE.md#4-hardware-notes).

## Blynk datastreams

| Pin | Name | Type | Range | Widget |
|---|---|---|---|---|
| V0 | Forward | Integer | 0–1 | Button (Push) |
| V1 | Backward | Integer | 0–1 | Button (Push) |
| V2 | Left | Integer | 0–1 | Button (Push) |
| V3 | Right | Integer | 0–1 | Button (Push) |
| V4 | Speed | Integer | 0–255 (default 200) | Slider |
| V5 | Emergency Stop | Integer | 0–1 | Button (Push, red) |

## Quick start

1. **Blynk:** create the template, the six datastreams above, both dashboards and a device ([guide](docs/SETUP_GUIDE.md#1-blynk-setup)).
2. **Credentials:** in `firmware/WiFi_Robot_Car/`, copy `secrets.example.h` to `secrets.h` and paste your device's three `BLYNK_*` lines into it.
3. **Arduino IDE:** install the ESP8266 board package and the **Blynk** and **WiFiManager** libraries, then select **NodeMCU 1.0 (ESP-12E Module)** ([guide](docs/SETUP_GUIDE.md#2-arduino-ide-setup)).
4. **Flash** `firmware/WiFi_Robot_Car/WiFi_Robot_Car.ino` and open the Serial Monitor at 115200 baud.
5. **Wi-Fi:** on your phone, join the `RobotCar-Setup` hotspot (password `robotcar123`), open `192.168.4.1` and save your 2.4 GHz network.
6. **Drive:** when the device shows **Online** in Blynk, hold an arrow button.

The full walkthrough is in [docs/SETUP_GUIDE.md](docs/SETUP_GUIDE.md), and the firmware design is explained in [docs/HOW_IT_WORKS.md](docs/HOW_IT_WORKS.md).

## Repository structure

```
.
├── firmware/
│   └── WiFi_Robot_Car/
│       ├── WiFi_Robot_Car.ino     # Main sketch (motor control, Blynk handlers, failsafes)
│       └── secrets.example.h      # Template for secrets.h (Blynk credentials, git-ignored)
├── docs/
│   ├── SETUP_GUIDE.md             # Blynk, Arduino IDE, flashing, troubleshooting
│   ├── HOW_IT_WORKS.md            # Firmware design and failsafe layers
│   ├── diagrams/                  # Block diagram and circuit diagram (PNG + editable SVG)
│   └── screenshots/               # Dashboard screenshots
├── AI_USAGE.md                    # Where AI assistance was used
├── LICENSE
└── README.md
```

## Built with

- [ESP8266 Arduino core](https://github.com/esp8266/Arduino) 3.1
- [Blynk library](https://github.com/blynkkk/blynk-library) 1.x and [Blynk IoT](https://blynk.io)
- [WiFiManager](https://github.com/tzapu/WiFiManager) 2.x

The firmware compiles for NodeMCU 1.0 using 31% of flash and 41% of RAM.

## AI usage

An AI assistant helped with parts of this project. [AI_USAGE.md](AI_USAGE.md) lists exactly where it was used and what was done by hand.

## License

Released under the [MIT License](LICENSE).
