# Setup Guide

This guide takes you from a new Blynk account to a car you can drive from your phone. You only do it once: after that, the car reconnects to Wi-Fi and Blynk by itself every time it is switched on.

## Before you start

| You need | Details |
|---|---|
| **The assembled car** | Wired as shown in the README's [wiring section](../README.md#wiring). The two sensors are optional; the car drives without them. |
| **A Blynk account** | The free plan is enough. You use [blynk.cloud](https://blynk.cloud) in a browser and the **Blynk IoT** phone app, both signed in to the same account. |
| **A computer** | With **Arduino IDE 2.x** and a USB cable that carries data, not just charge. |
| **A 2.4 GHz Wi-Fi network** | The ESP8266 can't see 5 GHz networks. A phone hotspot set to 2.4 GHz also works. |

## Steps at a glance

| Part | What you do | Where | Done when |
|---|---|---|---|
| [1. Blynk setup](#1-blynk-setup) | Create the template, datastreams, both dashboards and the device | blynk.cloud and the Blynk IoT app | `secrets.h` holds your three credential lines |
| [2. Arduino IDE setup](#2-arduino-ide-setup) | Install the board package and two libraries | Your computer | The board's port appears under **Tools → Port** |
| [3. Flash and first boot](#3-flash-and-first-boot) | Upload the firmware and give the car your Wi-Fi details | Arduino IDE and your phone | The device shows **Online** in Blynk |
| [4. Hardware notes](#4-hardware-notes) | Fix common wiring problems and connect the sensors | The car | `sonar` and `temp` print sensible values |
| [5. Troubleshooting](#5-troubleshooting) | Look up a Serial Monitor message or a dashboard problem | — | — |

---

## 1. Blynk setup

In this part you tell Blynk what the car can do (the **template** and its **datastreams**), design the two control screens (the **dashboards**), and register your car (the **device**).

### 1.1 Create the template

1. On blynk.cloud, go to **Developer Zone → My Templates → + New Template**.
2. Fill in the form:

   | Field | Value |
   |---|---|
   | Name | `WiFi Robot Car` |
   | Hardware | `ESP8266` |
   | Connection type | `WiFi` |

3. Click **Done**.

### 1.2 Create the datastreams

A datastream is one value shared between the car and the dashboards, identified by a virtual pin (V0–V9). Open **Template → Datastreams → + New Datastream → Virtual Pin**, create these ten, then click **Save**.

| Name | Pin | Data type | Min | Max | Default | Units | Sent by |
|---|---|---|---|---|---|---|---|
| Forward | V0 | Integer | 0 | 1 | 0 | — | Dashboard |
| Backward | V1 | Integer | 0 | 1 | 0 | — | Dashboard |
| Left | V2 | Integer | 0 | 1 | 0 | — | Dashboard |
| Right | V3 | Integer | 0 | 1 | 0 | — | Dashboard |
| Speed | V4 | Integer | 0 | 255 | 200 | — | Dashboard |
| Emergency Stop | V5 | Integer | 0 | 1 | 0 | — | Dashboard |
| Distance | V6 | Integer | 0 | 400 | 0 | Centimeter | Car |
| Obstacle | V7 | Integer | 0 | 1 | 0 | — | Car |
| Motor Temp | V8 | Double | 0 | 80 | 0 | Celsius, decimals `#.#` | Car |
| Temp Status | V9 | Enum | — | — | OK | — | Car |

**Temp Status (V9)** is an **Enum**, so the dashboard shows a word instead of a number. Give it these three values:

| Value | Label | Colour | Meaning |
|---|---|---|---|
| 0 | OK | green | Normal |
| 1 | Warm | orange | Warning only |
| 2 | Hot | red | The car limits its speed |

### 1.3 Build the web dashboard

Open **Template → Web Dashboard → Edit**, add these widgets, and set each one's datastream, title and settings.

| Widget | Datastream | Title | Settings |
|---|---|---|---|
| Button | Forward (V0) | `FORWARD` | **Mode → Push** |
| Button | Backward (V1) | `BACKWARD` | **Mode → Push** |
| Button | Left (V2) | `LEFT` | **Mode → Push** |
| Button | Right (V3) | `RIGHT` | **Mode → Push** |
| Button | Emergency Stop (V5) | `EMERGENCY STOP` | **Mode → Push**, labels `STOP` / `STOPPED`, colour red |
| LED | Obstacle (V7) | `OBSTACLE` | Colour red, one grid cell wider so the title fits |
| Slider | Speed (V4) | `SPEED` | **Send values on release only**: on |
| Gauge | Distance (V6) | `DISTANCE` | — |
| Gauge | Motor Temp (V8) | `MOTOR TEMP` | Colour orange |
| Label | Temp Status (V9) | `MOTOR STATUS` | Content centred, **Change color based on value** on (0 green, 1 orange, 2 red), as tall as the gauges |

> [!WARNING]
> Use the **Button** widget in **Push** mode for driving, never the **Switch** widget. A switch stays on after you click it, so the car would keep driving on its own.

**Tip:** set up the Forward button first, then duplicate it for the other four buttons and change only the datastream, title and labels.

**Layout:** put the five buttons and the OBSTACLE LED in the top row, and SPEED, DISTANCE, MOTOR TEMP and MOTOR STATUS in the second row.

**Finish:** click **Save And Apply** (not just Save). Your dashboard should look like this:

<p align="center">
  <img src="screenshots/web-dashboard.png" alt="Finished web dashboard" width="525">
</p>

### 1.4 Build the phone dashboard

The phone dashboard is separate from the web one and can only be built in the **Blynk IoT** app.

1. Install **Blynk IoT** from the App Store or Google Play and sign in.
2. Tap the **wrench icon** to enter Developer Mode, then open the **WiFi Robot Car** template.
3. Tap **+** and add these widgets:

   | Widget | Datastream | Title | Label (OFF and ON) | Other settings |
   |---|---|---|---|---|
   | Button | Forward (V0) | `FORWARD` | `▲` | **Mode: Push** |
   | Button | Backward (V1) | `BACK` | `▼` | **Mode: Push** |
   | Button | Left (V2) | `LEFT` | `◀` | **Mode: Push** |
   | Button | Right (V3) | `RIGHT` | `▶` | **Mode: Push** |
   | Button | Emergency Stop (V5) | *none* | `STOP` | **Mode: Push**, red under **Design → Style** |
   | Slider | Speed (V4) | *none* | — | **Send on release**: on |
   | LED | Obstacle (V7) | `OBSTACLE` | — | Red |
   | Labeled Value | Temp Status (V9) | `STATUS` | — | — |
   | Gauge | Distance (V6) | `DISTANCE` | — | — |
   | Gauge | Motor Temp (V8) | `MOTOR TEMP` | — | Orange under **Design → Color** |

   Titles and labels are set in each widget's **Design** tab. Centre the titles.

4. Arrange the widgets by long-pressing and dragging them. Long-press a widget to show its resize handles.
   - **Top:** the speed slider across the full width.
   - **Below it:** OBSTACLE on the left, STATUS on the right.
   - **Middle:** the four arrow buttons as a D-pad, with STOP in the centre.
   - **Bottom:** the DISTANCE and MOTOR TEMP gauges side by side.
   - If `OBSTACLE` or `STATUS` is cut off, widen the widget.
5. Tap **✕** to save.

<p align="center">
  <img src="screenshots/mobile-dashboard.png" alt="Finished phone dashboard" width="300">
</p>

### 1.5 Create the device and save its credentials

1. Go to **Devices → + New Device → From template → WiFi Robot Car → Create**.
2. Blynk shows three lines. You can find them again later under **Device Info**.

   ```cpp
   #define BLYNK_TEMPLATE_ID   "TMPL..."
   #define BLYNK_TEMPLATE_NAME "WiFi Robot Car"
   #define BLYNK_AUTH_TOKEN    "..."
   ```

3. In `firmware/WiFi_Robot_Car/`, copy `secrets.example.h` to a new file named **`secrets.h`**, and paste the three lines into it.

> [!IMPORTANT]
> The auth token in `secrets.h` lets anyone control your car. The file is listed in `.gitignore` so it stays out of git. Never commit it, paste it into an issue, or show it in a screenshot.

**Done when:** `secrets.h` exists next to the `.ino` file and holds your three lines.

---

## 2. Arduino IDE setup

### 2.1 Install the tools (once)

1. Install **Arduino IDE 2.x**.
2. Open **File → Preferences**, and in **Additional boards manager URLs** add:

   ```
   https://arduino.esp8266.com/stable/package_esp8266com_index.json
   ```

3. Open **Tools → Board → Boards Manager** and install **esp8266 by ESP8266 Community**.
4. Open **Tools → Manage Libraries** and install:

   | Library | Author | Version |
   |---|---|---|
   | **Blynk** | Volodymyr Shymanskyy | 1.x |
   | **WiFiManager** | tzapu | 2.x |

5. Plug in the board. If no new port appears under **Tools → Port**, install the USB-serial driver: most NodeMCU V3 boards use **CH340**, some use **CP2102**.

### 2.2 Choose the board settings

Set these in the **Tools** menu:

| Setting | Value |
|---|---|
| Board | **NodeMCU 1.0 (ESP-12E Module)** |
| Upload Speed | 115200 (921600 once uploads are reliable) |
| CPU Frequency | 80 MHz |
| Flash Size | 4MB (FS:2MB OTA:~1019KB) |
| Port | Your board's COM port |

**Done when:** the board's COM port is selected under **Tools → Port**.

---

## 3. Flash and first boot

> [!CAUTION]
> Before you plug in USB, unplug the wire from the L298N `5V` terminal to the NodeMCU `VIN` pin. Otherwise the board is powered by the battery and USB at the same time. See [Before you power on](#41-before-you-power-on).

### 3.1 Upload the firmware

1. Open `firmware/WiFi_Robot_Car/WiFi_Robot_Car.ino`. The IDE also opens `secrets.h` as a tab.
2. Click **Upload**.
3. Open the **Serial Monitor** at **115200 baud**. It shows what the car is doing at every step.

### 3.2 Connect the car to Wi-Fi (first boot only)

The car has no saved network yet, so it opens its own setup hotspot:

```
[WIFI] No saved network yet
[SETUP] Setup hotspot started
[SETUP] Join Wi-Fi "RobotCar-Setup" (password "robotcar123"), then open http://192.168.4.1
```

1. On your phone, join the Wi-Fi network **RobotCar-Setup**, password `robotcar123`.
2. A setup page opens. If it doesn't, open `http://192.168.4.1` in the phone's browser.
3. Tap **Configure WiFi**, pick your **2.4 GHz** network, type its password and tap **Save**.

The car connects, closes the hotspot and remembers the network, even after it is switched off:

```
[SETUP] Saved "HomeWiFi". Setup hotspot closed.
[WIFI] Connected  IP: 192.168.1.42  RSSI: -55 dBm
[BLYNK] Connected to blynk.cloud
[CMD] V4 Speed = 200 (PWM 219)
```

### 3.3 First drive test

1. Check that the device shows **Online** in Blynk.
2. Lift the car so the **wheels are off the ground**.
3. Hold **FORWARD** on either dashboard. The wheels should turn forward and stop when you let go, and the Serial Monitor should show:

   ```
   [CMD] V0 Forward = 1
   [MOTOR] STOP -> FORWARD (PWM 219)
   ```

4. Try the other buttons and **EMERGENCY STOP**. If a side turns the wrong way, see [Common fixes](#42-common-fixes).

**Done when:** every button moves the wheels the right way and they stop when you let go.

> [!TIP]
> **Changing networks:** if the saved network can't be reached within 20 seconds, the setup hotspot opens again by itself. To open it on purpose, type `resetwifi` in the Serial Monitor, with the line ending set to *Newline*.

---

## 4. Hardware notes

### 4.1 Before you power on

- **Unplug the L298N `5V → VIN` wire before connecting USB.** Otherwise the battery regulator and USB power the board at the same time.
- **If flashing stalls at "Connecting…", or the board won't boot while wired:** `D3` (GPIO0) and `D4` (GPIO2) must be HIGH at boot. Unplug the `IN3` and `IN4` wires, flash, then reconnect them. You can also hold **FLASH** while pressing **RST**.

### 4.2 Common fixes

| Symptom | Fix |
|---|---|
| The onboard blue LED is lit while the car is idle | Normal: the LED shares pin D4 with IN4. |
| One side spins backward | Swap that side's motor wires (`OUT1`↔`OUT2` or `OUT3`↔`OUT4`), or set `INVERT_LEFT` / `INVERT_RIGHT = true` in the sketch. |
| Left and Right are swapped | Swap the left and right motor pairs on the OUT terminals, or swap the `PIN_IN1/IN2/ENA` and `PIN_IN3/IN4/ENB` constants. |
| The board resets when the motors start | The battery voltage is dropping. Charge the 18650 cells and add a 470–1000 µF capacitor across the L298N `12V` and `GND` terminals. |
| The motors hum but don't turn at low speed | Raise `MIN_DRIVE_PWM`, for example to 120. |

### 4.3 HC-SR04 obstacle sensor

The car stops driving forward when something is closer than 25 cm.

![HC-SR04 wiring](diagrams/sensor_wiring.png)

| HC-SR04 pin | Connect to |
|---|---|
| VCC | 5 V: the L298N `5V` terminal (the same rail as NodeMCU `VIN`) |
| Trig | `D8`. Never add a pull-up here: D8 must be LOW at boot. |
| Echo | `D7` **through a voltage divider**: Echo → 1 kΩ → D7, and D7 → 2 kΩ → GND |
| GND | Common GND |

> [!WARNING]
> Don't connect Echo straight to D7. The HC-SR04 outputs 5 V on Echo, and ESP8266 pins are rated for 3.3 V. If you don't have a 2 kΩ resistor, use 2.2 kΩ or two 1 kΩ in series. A 3.3 V version (HC-SR04P or RCWL-1601) can be wired directly and powered from `3V3`.

- **Mounting:** fix it to the front, facing straight ahead, with no part of the chassis or wires in front of its two "eyes".
- **Test:** type `sonar` in the Serial Monitor to print the distance once per second, and type it again to stop. Move your hand in front of the sensor and check that the number follows.
- **Without the sensor:** the car drives normally and prints one warning. To switch the sensor off completely, set `SONAR_ENABLED = false`.

### 4.4 DHT11 / DHT22 motor temperature sensor

The car shows a warning at 40 °C and limits its speed at 45 °C.

| DHT pin | Connect to |
|---|---|
| VCC (`+`) | `3V3` |
| DATA (`out` / `S`) | `D0`, plus a **10 kΩ resistor from DATA to 3V3** |
| GND (`−`) | GND |

- **Pull-up resistor:** 3-pin DHT modules (sensor on a small board) already have the 10 kΩ resistor, so wire them straight. A bare 4-pin DHT needs it added. With the grid facing you, a bare sensor's pins are 1 VCC, 2 DATA, 3 unused, 4 GND.
- **Model:** set `DHT_MODEL = 11` for a blue DHT11, or `22` for a white DHT22. A wrong setting gives wrong readings.
- **Mounting:** tape or zip-tie the sensor's grid flat against the hottest motor's casing (usually a rear motor), away from the wheel. It measures the air at the casing, so it reads a few degrees below the motor itself.
- **Test:** type `temp` in the Serial Monitor. Warm the sensor with your fingers and check that the number rises.
- **Limits:** a DHT11 only measures 0–50 °C, which is why the defaults are `TEMP_WARN_C = 40` and `TEMP_LIMIT_C = 45`. With a DHT22 (up to 80 °C) you can raise them.
- **Without the sensor:** the car drives normally with no speed limit and prints one warning. Set `TEMP_SENSOR_ENABLED = false` to switch it off.

---

## 5. Troubleshooting

Find the message or symptom you see in the left column.

### 5.1 Serial Monitor messages

| Message | Cause and fix |
|---|---|
| `SSID not found` | The ESP8266 only sees **2.4 GHz** networks. Check the network name, or switch your hotspot to 2.4 GHz. |
| `connection failed` | Wrong Wi-Fi password. Wait 20 s for the setup hotspot, or type `resetwifi`, and enter it again. |
| Setup page doesn't open | Stay connected to **RobotCar-Setup** even if the phone says "no internet", and open `http://192.168.4.1`. Turn off mobile data if needed. |
| `Invalid auth token` | Copy the three lines from **this** device into `secrets.h` again ([1.5](#15-create-the-device-and-save-its-credentials)). |
| `fatal error: secrets.h: No such file` | Copy `secrets.example.h` to `secrets.h` ([1.5](#15-create-the-device-and-save-its-credentials)). |
| `heartbeat timeout` while driving | The network is slow. Raise `FAILSAFE_TIMEOUT_MS` to 800–1000. |
| `Ignored: safety lockout` | Normal after a safety stop. Release the button and press it again. |
| `[SONAR] No echo from HC-SR04` | The sensor isn't answering. Check that VCC is 5 V, GND is shared, Trig is on D8, and Echo reaches D7 through the divider. Driving isn't blocked meanwhile. |
| `Ignored: obstacle ahead` | Something is closer than 25 cm. Reverse or turn away. If nothing is there, check that the chassis isn't in the sensor's view. |
| `[TEMP] No reading from the DHT sensor` | Check VCC is 3V3, GND, DATA on D0, the 10 kΩ pull-up (bare 4-pin sensors), and `DHT_MODEL`. Speed isn't limited meanwhile. |
| `[TEMP] Motor HOT ... speed limited` | Normal protection. Let the car rest until the temperature drops 3 °C below `TEMP_LIMIT_C`. |
| Temperature stuck around 0–1 °C | `DHT_MODEL` is `11` but the sensor is a white DHT22. Set it to `22`. (The opposite mistake shows up as "No reading".) |
| Distance stuck or jumping | Soft surfaces (fabric, foam) and steep angles reflect sound badly. Point the sensor straight ahead and test against a wall. |

### 5.2 Dashboard problems

| What you see | Cause and fix |
|---|---|
| The device shows **Offline** and the sensor widgets show `–` | The car isn't connected to Blynk. Check the Serial Monitor for `[BLYNK] Connected to blynk.cloud`, then work through the table above. |
| A web dashboard change doesn't reach the device | Click **Save And Apply**, not just Save, and wait for "Changes applied to 1 device". |
| The web and phone dashboards look different | They are edited separately. Repeat the change in the Blynk app ([1.4](#14-build-the-phone-dashboard)). |
| MOTOR STATUS shows `0`, `1` or `2` instead of OK, Warm or Hot | **Temp Status (V9)** is still an Integer. Change it to an **Enum** with the three values in [1.2](#12-create-the-datastreams), then **Save And Apply**. |
| MOTOR STATUS shows the word but doesn't change colour | In the web Label settings, turn on **Change color based on value** and check the steps are 0 green, 1 orange, 2 red. |
| The car keeps driving after you let go of a button | That widget is a **Switch**, or a Button in Switch mode. Use a **Button** with **Mode → Push** ([1.3](#13-build-the-web-dashboard)). |
| Speed only changes when you release the slider | Normal: **Send values on release only** is on, which saves Blynk messages. |
| DISTANCE or MOTOR TEMP doesn't move | Values are only sent when they change by 3 cm or 0.5 °C, so a parked car shows a steady value. If it never changes, check that the sensor is wired and that `SEND_SENSOR_DATA_TO_BLYNK` is `true`. |
| OBSTACLE stays red | Something is still within 35 cm. Forward unlocks once the path is clear for two readings. Check that the chassis or wires aren't in front of the sensor. |
| A widget title is cut off (`OBSTAC…`, `MOTOR STATU`) | The widget is too narrow. Widen it by one grid cell, or use a shorter title. |
| Tapping a widget option opens a **Billing** page | That option needs a paid Blynk plan. Close the page; nothing in this guide needs one. |
