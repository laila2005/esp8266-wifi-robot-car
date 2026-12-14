# ESP8266 Wi-Fi Robot Car (Blynk IoT)

![Platform](https://img.shields.io/badge/platform-ESP8266%20NodeMCU-blue)
![Framework](https://img.shields.io/badge/framework-Arduino-00979D?logo=arduino&logoColor=white)
![Cloud](https://img.shields.io/badge/cloud-Blynk%20IoT-23C48E)
![License](https://img.shields.io/badge/license-MIT-green)

A four-wheel-drive robot car that you drive over Wi-Fi from your phone or a web browser. It stops itself before it hits an obstacle, slows down if a motor gets too hot, and stops automatically if the connection drops.

| Part | Details |
|---|---|
| **Controller** | NodeMCU V3 (ESP8266) running one Arduino sketch |
| **Motors** | 4 DC gear motors through an L298N driver |
| **Sensors** | HC-SR04 ultrasonic (front), DHT11/DHT22 temperature (on a motor) |
| **Control** | [Blynk IoT](https://blynk.io) web dashboard and phone app |
| **In this repo** | The firmware (`firmware/WiFi_Robot_Car/WiFi_Robot_Car.ino`), setup guide, design notes and diagrams. The dashboards are set up in the Blynk cloud by following the [setup guide](docs/SETUP_GUIDE.md). |

> The car is controlled through the Blynk cloud, so it needs Wi-Fi with internet access. See [What it cannot do (yet)](#what-it-cannot-do-yet).

---

## Demo

> **Demo video coming soon.**
<!-- Replace this block with the demo, e.g.:
[![Demo video](docs/screenshots/demo-thumbnail.png)](https://youtu.be/VIDEO_ID)
-->

## Screenshots

<p align="center">
  <img src="docs/screenshots/web-dashboard.png" alt="Blynk web dashboard: Forward, Backward, Left, Right and Emergency Stop buttons with an Obstacle LED, then a Speed slider, Distance and Motor Temp gauges and a green Motor Status box reading OK" width="525"><br>
  <em>Web dashboard (blynk.cloud)</em>
</p>

<p align="center">
  <img src="docs/screenshots/mobile-dashboard.png" alt="Blynk mobile dashboard: speed slider, Obstacle LED and Status reading OK, a D-pad of arrow buttons around a red STOP button, and Distance and Motor Temp gauges" width="300"><br>
  <em>Phone dashboard (Blynk IoT app)</em>
</p>

---

## Features

### Driving

| Feature | What it does |
|---|---|
| **Phone or browser** | Drive from the Blynk web dashboard or the Blynk IoT app. Both work at the same time. |
| **Hold to move** | The car moves only while you hold a direction button, and stops when you let go. |
| **Speed control** | A slider sets the speed. |
| **Turn on the spot** | Left and Right spin the car in place. |

### Safety

| Feature | What it does |
|---|---|
| **Emergency stop** | A red STOP button stops both motors and blocks driving while you hold it. |
| **Obstacle stop** | An ultrasonic sensor stops the car before it drives into anything closer than 25 cm. You can still reverse or turn away. [More](docs/HOW_IT_WORKS.md#obstacle-sensor-hc-sr04) |
| **Overheat protection** | A temperature sensor on a motor shows a warning at 40 °C and halves the top speed at 45 °C, until the motor cools down. [More](docs/HOW_IT_WORKS.md#motor-temperature-sensor-dht11--dht22) |
| **Stops if the connection drops** | The car stops if Wi-Fi or the cloud link is lost, or if the dashboard stops answering for half a second. It also stops after 15 s of holding one button, in case the app froze. [More](docs/HOW_IT_WORKS.md#failsafe-layers) |

### Dashboard

| Feature | What it does |
|---|---|
| **Live readings** | Gauges show the distance ahead and the motor temperature. A light turns red when an obstacle blocks the way. |
| **Motor status at a glance** | A status box shows **OK**, **Warm** or **Hot** in green, orange or red. [More](docs/HOW_IT_WORKS.md#dashboards) |

### Setup and security

| Feature | What it does |
|---|---|
| **No Wi-Fi details in the code** | On first start the car opens a setup hotspot. You choose your Wi-Fi network from your phone, and the car remembers it. |
| **No secrets in git** | The Blynk login token stays in a local `secrets.h` file that is never committed. |

<details>
<summary><b>Technical details</b></summary>

- **Speed:** the 0–255 slider drives 1 kHz PWM on the L298N enable pins. 0 is off, and 1–255 is mapped to PWM 90–255 so the motors always get enough power to turn.
- **Turning:** skid-steer. The two sides run in opposite directions.
- **Failsafes:** four layers. Link loss, a 500 ms cloud heartbeat while moving, a 15 s maximum drive time without a new button event, and a 1 s re-arm lockout after any safety stop.
- **Non-blocking firmware:** `BlynkTimer` tasks do the work, and the sketch never calls `delay()`. The one deliberate wait is at boot, when it tries the saved Wi-Fi for up to 20 s with the motors off.
- **Wi-Fi setup:** a WiFiManager captive portal named `RobotCar-Setup`.

</details>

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
| 1 | HC-SR04 ultrasonic distance sensor | Mounted on the front, facing forward |
| 2 | 1 kΩ and 2 kΩ resistors | Voltage divider: ECHO is 5 V, ESP8266 pins take 3.3 V |
| 1 | DHT11 or DHT22 temperature sensor | Taped against one motor |
| 1 | 10 kΩ resistor | DHT data pull-up (not needed for 3-pin DHT modules) |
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

| HC-SR04 pin | NodeMCU pin | GPIO | Function |
|---|---|---|---|
| VCC | 5 V (L298N 5V) | – | Sensor power (needs 5 V) |
| Trig | D8 | GPIO15 | Trigger pulse |
| Echo | D7 through a 1 kΩ / 2 kΩ divider | GPIO13 | Echo pulse, reduced from 5 V to about 3.3 V |
| GND | GND | – | Common ground |

| DHT11/DHT22 pin | NodeMCU pin | GPIO | Function |
|---|---|---|---|
| VCC | 3V3 | – | Sensor power |
| DATA | D0, plus 10 kΩ to 3V3 | GPIO16 | Temperature and humidity data |
| GND | GND | – | Common ground |

![Circuit diagram](docs/diagrams/circuit_diagram.png)

<details>
<summary>Sensor wiring close-up (voltage divider)</summary>

![HC-SR04 wiring](docs/diagrams/sensor_wiring.png)

</details>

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
| V6 | Distance | Integer | 0–400 cm | Gauge (car → dashboard) |
| V7 | Obstacle | Integer | 0–1 | LED, red (car → dashboard) |
| V8 | Motor Temp | Double | 0–80 °C | Gauge, orange (car → dashboard) |
| V9 | Temp Status | Enum | 0 OK / 1 Warm / 2 Hot | Label (web) or Labeled Value (phone), coloured by value (car → dashboard) |

## Quick start

1. **Blynk:** create the template, the ten datastreams above, both dashboards and a device ([guide](docs/SETUP_GUIDE.md#1-blynk-setup)).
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
│       ├── WiFi_Robot_Car.ino     # Main sketch (motors, Blynk handlers, failsafes, sensors)
│       └── secrets.example.h      # Template for secrets.h (Blynk credentials, git-ignored)
├── docs/
│   ├── SETUP_GUIDE.md             # Blynk, Arduino IDE, flashing, troubleshooting
│   ├── HOW_IT_WORKS.md            # Firmware design and failsafe layers
│   ├── diagrams/                  # Block, circuit and sensor wiring diagrams (PNG + editable SVG)
│   └── screenshots/               # Dashboard screenshots
├── AI_USAGE.md                    # Where AI assistance was used
├── LICENSE
└── README.md
```

## Built with

- [ESP8266 Arduino core](https://github.com/esp8266/Arduino) 3.1
- [Blynk library](https://github.com/blynkkk/blynk-library) 1.x and [Blynk IoT](https://blynk.io)
- [WiFiManager](https://github.com/tzapu/WiFiManager) 2.x

The firmware was compile-checked for NodeMCU 1.0 (ESP-12E) with ESP8266 core 3.1.2, Blynk 1.4.0 and WiFiManager 2.0.17 (see [AI_USAGE.md](AI_USAGE.md)). After adding the two sensors it was re-measured at 32% of flash, 42% of RAM and 94% of IRAM.

## What it cannot do (yet)

Gaps found by reading the firmware:

- **Cloud-dependent.** Every command goes phone/browser -> blynk.cloud -> car. There is no local (LAN) control mode, so it will not work without internet access, and latency depends on the cloud round trip.
- **Continuous driving is capped at 15 s per press.** The 15 s limit counts from the last button press/release, and heartbeat replies do not reset it, so holding one button for more than 15 s stops the car and starts the 1 s lockout (release and press again). This is intentional (`MAX_CONTINUOUS_DRIVE_MS`) but is a real limit.
- **Limited sensing.** The HC-SR04 only looks forward, so reversing and turning are not protected, and soft, angled or thin objects can be missed. The DHT measures the air next to the motor, not the motor itself, so it reads lower and reacts in seconds rather than instantly; a DHT11 also stops at 50 °C. There is no line following, camera, battery monitoring or odometry. Telemetry is limited to distance, obstacle, motor temperature and temperature status (V6–V9).
- **No on-car screen yet.** A display is planned but not connected. With both sensors fitted, the only pins left are RX/TX and A0.
- **Sensor code not yet tested on the car.** The HC-SR04 and DHT code compiles, but it hasn't been run on the hardware yet because the sensors are still being connected.
- **No autonomous or recorded driving.** Control is manual, one direction at a time; there are no analog/joystick controls (Push buttons are used on purpose, see [HOW_IT_WORKS](docs/HOW_IT_WORKS.md#why-push-buttons-instead-of-a-joystick)).
- **The failsafe heartbeat uses Blynk messages** (about 5 requests per second while moving). Long sessions count against the Blynk plan's message quota; the heartbeat can be tuned or disabled in the sketch.
- **The setup hotspot password is public.** `robotcar123` is hard-coded in the sketch (and in this README), so anyone nearby who knows it can join the setup portal while it is open. Change `SETUP_AP_PASS` before relying on it.
- **Boot is not instant.** With a saved but unreachable network, the car waits up to 20 s before opening the setup hotspot; while the hotspot is open the car cannot be driven.
- **Boot-pin wiring.** D3 (GPIO0) and D4 (GPIO2) are used for motor direction, which can interfere with flashing when the L298N is connected.
- **No automated tests and no recorded test results in the repo.** The only verification stated is a compile check; driving behaviour on the hardware is claimed by the author but no measurements, logs or video are included yet (the demo video is still "coming soon").
- **Blynk setup is manual.** The template, datastreams and dashboards are not exported to the repo; you recreate them by following [docs/SETUP_GUIDE.md](docs/SETUP_GUIDE.md).

## AI usage

An AI assistant helped with parts of this project. [AI_USAGE.md](AI_USAGE.md) lists exactly where it was used and what was done by hand.

## License

Released under the [MIT License](LICENSE).
