# AI Usage Disclosure

This project used an AI assistant. This file states where it was used, what it produced, and what was done by me.

| | |
|---|---|
| **Tool** | Claude (Anthropic), used through the Claude Code desktop app |
| **Period** | December 2026 |
| **How it was used** | As a coding and documentation assistant working from my written requirements, with every output reviewed by me |

## What I did

- Defined the project: a Wi-Fi controlled 4WD robot car on an ESP8266 NodeMCU, controlled through Blynk IoT from both the web dashboard and the mobile app.
- Wrote the requirements the AI worked from: the hardware (NodeMCU V3, L298N, 4 DC motors), the full pin map, the Blynk virtual-pin plan (V0–V5), hold-to-move controls, PWM speed control, the emergency stop, the 500 ms failsafe and the non-blocking loop.
- Chose and assembled the hardware and wired the car.
- Chose to add the HC-SR04 ultrasonic sensor for obstacle detection and a DHT sensor for motor temperature, chose how the car reacts to a hot motor, and connect both sensors to the car.
- Set up and signed in to my own Blynk and GitHub accounts, and approved each action the AI took in them.
- Directed the changes along the way, for example asking for Wi-Fi settings that don't have to be edited in the code, the sensor widgets on both dashboards, and a more professional dashboard look.
- Kept my phone unlocked and connected while the AI worked on the mobile dashboard, and handled the prompts that appeared on it myself.
- Reviewed the code, documentation and diagrams.
- Flash, test and demonstrate the car on the real hardware. Test results and the demo video come from my own testing.

## Where AI was used

| Area | What the AI did | Files |
|---|---|---|
| Firmware | Wrote the Arduino sketch from my requirements: motor control, Blynk handlers, the four failsafe layers, and later the WiFiManager setup portal and the `secrets.h` credentials split. Compile-checked it with `arduino-cli` for NodeMCU 1.0. | `firmware/WiFi_Robot_Car/` |
| Obstacle sensor | Added the HC-SR04 ultrasonic sensor code at my request: interrupt-timed distance measurement, blocking forward driving near obstacles, and sending distance and obstacle state to the dashboard (V6/V7). Compile-checked; not yet tested on the car. Also drew the sensor wiring diagram with the voltage divider. | `firmware/WiFi_Robot_Car/`, `docs/diagrams/sensor_wiring.*` |
| Motor temperature sensor | Added code for a DHT11/DHT22 on a motor at my request, with my chosen behaviour (warn, then slow down): a custom reader for D0/GPIO16, warning and speed-limit thresholds, and dashboard telemetry (V8/V9). Moved the ultrasonic TRIG pin to D8 to free D0. Compile-checked; not yet tested on the car. | `firmware/WiFi_Robot_Car/`, docs and diagrams |
| Documentation | Drafted the README, the setup guide and the firmware explanation, and updated them as the sensors and dashboards changed. This included the dashboard section in `HOW_IT_WORKS.md` and the dashboard troubleshooting table in the setup guide. | `README.md`, `docs/SETUP_GUIDE.md`, `docs/HOW_IT_WORKS.md` |
| Diagrams | Produced the system block diagram and circuit diagram as SVG and exported them to PNG. | `docs/diagrams/` |
| Blynk configuration | With my permission and in my signed-in account, created the template, the ten datastreams (V0–V9), the web dashboard and the device in the browser. It built the mobile dashboard by controlling my phone through screen mirroring. Later, at my request, it added the sensor widgets to both dashboards and restyled them (titles, colours, arrow buttons, an OK/Warm/Hot status). | Not in the repo (Blynk cloud) |
| Screenshots | Captured the web and mobile dashboard screenshots, and retook both after the dashboard redesign. They are cropped so that no auth token or personal details are visible. | `docs/screenshots/` |
| Repository | Organised the folder structure, `.gitignore`, license and commit history, and checked that no secrets were committed. | Whole repository |

## What was not done by AI

- Building and wiring the physical car, including the ultrasonic and temperature sensors.
- Flashing the board, hardware testing and the recorded test results.
- The demo video.

## Verification

- The firmware compiles without errors for NodeMCU 1.0 (ESP-12E) with ESP8266 core 3.1.2, Blynk 1.4.0 and WiFiManager 2.0.17.
- Behaviour on the real car (driving, speed control, emergency stop and failsafes) is verified by my own hardware tests, not by the AI.
- The Blynk datastreams and dashboard widgets were checked by reading their settings back in the Blynk Console and app. They haven't yet been seen with live readings from the car, because the sensors aren't connected yet.
- AI-generated content can contain mistakes. I reviewed all of it, and I am responsible for the final submission.
