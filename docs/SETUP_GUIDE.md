# Setup Guide

This guide takes you from an empty Blynk account to a car driving from your phone.

1. [Blynk setup](#1-blynk-setup)
2. [Arduino IDE setup](#2-arduino-ide-setup)
3. [Flash and first boot](#3-flash-and-first-boot)
4. [Hardware notes](#4-hardware-notes)
5. [Troubleshooting](#5-troubleshooting)

---

## 1. Blynk setup

Everything below is done at [blynk.cloud](https://blynk.cloud) and in the **Blynk IoT** phone app, both with the same account. The free plan is enough.

### 1.1 Create the template
1. Go to **Developer Zone → My Templates → + New Template**.
2. Fill in:
   - **Name:** `WiFi Robot Car`
   - **Hardware:** `ESP8266`
   - **Connection type:** `WiFi`
3. Click **Done**.

### 1.2 Create the datastreams
Open **Template → Datastreams → + New Datastream → Virtual Pin** and create these ten, then click **Save**:

| Name | Pin | Data type | Min | Max | Default |
|---|---|---|---|---|---|
| Forward | V0 | Integer | 0 | 1 | 0 |
| Backward | V1 | Integer | 0 | 1 | 0 |
| Left | V2 | Integer | 0 | 1 | 0 |
| Right | V3 | Integer | 0 | 1 | 0 |
| Speed | V4 | Integer | 0 | 255 | 200 |
| Emergency Stop | V5 | Integer | 0 | 1 | 0 |
| Distance | V6 | Integer | 0 | 400 | 0 |
| Obstacle | V7 | Integer | 0 | 1 | 0 |
| Motor Temp | V8 | Double | 0 | 80 | 0 |
| Temp Status | V9 | Enum | — | — | OK |

For **Distance (V6)**, set **Units** to `Centimeter`. For **Motor Temp (V8)**, set **Units** to `Celsius` and **Decimals** to `#.#`. Make **Temp Status (V9)** an **Enum** with three values, so the dashboard shows words instead of numbers:

| Value | Label | Colour |
|---|---|---|
| 0 | OK | green |
| 1 | Warm | orange |
| 2 | Hot | red |

`Warm` is a warning; at `Hot` the car limits its speed. V6–V9 are written by the car; the dashboard only displays them.

### 1.3 Web dashboard
1. Open **Template → Web Dashboard → Edit**.
2. Add a **Button** widget, open its settings, link it to **Forward (V0)** and set **Mode → Push**.
3. Duplicate it three times and link the copies to **Backward (V1)**, **Left (V2)** and **Right (V3)**. Check that each one is still in Push mode.
   - Don't use the **Switch** widget. It toggles on and off, so the car would keep driving after you click.
4. Duplicate once more for **Emergency Stop (V5)**. Set the labels to `STOP` / `STOPPED` and make it red.
5. Add a **Slider** linked to **Speed (V4)**, and keep **Send values on release only** turned on.
6. Add an **LED** linked to **Obstacle (V7)**, title it `OBSTACLE`, colour it red, and put it at the end of the button row. Widen it by one grid cell so the title fits.
7. Add two **Gauges**: `DISTANCE` linked to **Distance (V6)**, and `MOTOR TEMP` linked to **Motor Temp (V8)** coloured orange.
8. Add a **Label** linked to **Temp Status (V9)** and title it `MOTOR STATUS`. Centre the content, turn on **Change color based on value**, and check that the colour steps are 0 green, 1 orange, 2 red. Stretch it to the height of the gauges.
9. Use upper-case titles throughout so they match the buttons. Click **Save And Apply**. The finished layout looks like [this screenshot](screenshots/web-dashboard.png).

### 1.4 Mobile dashboard
The phone dashboard can only be built inside the Blynk IoT app.

1. Install **Blynk IoT** (App Store / Google Play) and sign in.
2. Tap the **wrench icon** to enter Developer Mode, then open the **WiFi Robot Car** template.
3. Tap **+ → Button**, then set **Datastream: Forward (V0)** and **Mode: Push**.
4. Repeat for **V1**, **V2**, **V3** and **V5**. Colour the V5 button red under **Design → Style**.
5. Tap **+ → Slider** and link it to **Speed (V4)** (Send on release: on).
6. Tap **+ → LED** for **Obstacle (V7)** (red) and **+ → Labeled Value** for **Temp Status (V9)**. Put them at the top, either side of the D-pad.
7. Tap **+ → Gauge** twice, for **Distance (V6)** and **Motor Temp (V8)**, and put them under the D-pad. Colour the Motor Temp gauge orange under **Design → Color**.
8. Long-press and drag the buttons into a D-pad, with V5 in the middle, as in [the screenshot](screenshots/mobile-dashboard.png). Long-press a widget to show its resize handles.
9. Open each widget's **Design** tab:
   - **Title**: `FORWARD`, `BACK`, `LEFT`, `RIGHT`, `OBSTACLE`, `STATUS`, `DISTANCE` and `MOTOR TEMP`, centred. Leave V5 without a title.
   - **Labels** (buttons only): set both OFF and ON to `▲`, `▼`, `◀` or `▶` for the four directions, and `STOP` for V5.
   - If `OBSTACLE` or `STATUS` is cut off, widen the widget.
10. Tap **✕** to save.

### 1.5 Create the device and get the credentials
1. Go to **Devices → + New Device → From template → WiFi Robot Car → Create**.
2. Blynk shows three lines; they are also under **Device Info**:
   ```cpp
   #define BLYNK_TEMPLATE_ID   "TMPL..."
   #define BLYNK_TEMPLATE_NAME "WiFi Robot Car"
   #define BLYNK_AUTH_TOKEN    "..."
   ```
3. In `firmware/WiFi_Robot_Car/`, copy `secrets.example.h` to **`secrets.h`** and paste the three lines into it.

`secrets.h` is listed in `.gitignore`, so the auth token never ends up in git. Never commit it.

---

## 2. Arduino IDE setup

### 2.1 One-time setup
1. Install **Arduino IDE 2.x**.
2. In **File → Preferences → Additional boards manager URLs**, add:
   ```
   https://arduino.esp8266.com/stable/package_esp8266com_index.json
   ```
3. In **Tools → Board → Boards Manager**, install **esp8266 by ESP8266 Community**.
4. In **Tools → Manage Libraries**, install:
   - **Blynk** by Volodymyr Shymanskyy (1.x)
   - **WiFiManager** by tzapu (2.x)
5. If no COM port appears when the board is plugged in, install the USB-serial driver. Most NodeMCU V3 boards use **CH340**, and some use **CP2102**.

### 2.2 Board settings (Tools menu)
| Setting | Value |
|---|---|
| Board | **NodeMCU 1.0 (ESP-12E Module)** |
| Upload Speed | 115200 (921600 once uploads are reliable) |
| CPU Frequency | 80 MHz |
| Flash Size | 4MB (FS:2MB OTA:~1019KB) |
| Port | Your board's COM port |

---

## 3. Flash and first boot

1. Open `firmware/WiFi_Robot_Car/WiFi_Robot_Car.ino`. The IDE also opens `secrets.h` as a tab.
2. Click **Upload**, then open the **Serial Monitor at 115200 baud**.
3. **First boot (Wi-Fi setup).** The car has no saved network yet, so it opens its own hotspot:
   ```
   [WIFI] No saved network yet
   [SETUP] Setup hotspot started
   [SETUP] Join Wi-Fi "RobotCar-Setup" (password "robotcar123"), then open http://192.168.4.1
   ```
   On your phone, join **RobotCar-Setup** (password `robotcar123`). A setup page opens; if it doesn't, browse to `192.168.4.1`. Tap **Configure WiFi**, pick your **2.4 GHz** network, type its password and tap **Save**.
4. The car connects and remembers the network across power cycles:
   ```
   [SETUP] Saved "HomeWiFi". Setup hotspot closed.
   [WIFI] Connected  IP: 192.168.1.42  RSSI: -55 dBm
   [BLYNK] Connected to blynk.cloud
   [CMD] V4 Speed = 200 (PWM 219)
   [CMD] V0 Forward = 1
   [MOTOR] STOP -> FORWARD (PWM 219)
   ```
5. The device now shows **Online** in Blynk. Do the first drive test with the **wheels off the ground**.

**Changing networks:** if the saved network can't be reached within 20 s, the setup hotspot opens again by itself. To force it, type `resetwifi` in the Serial Monitor (line ending: *Newline*).

---

## 4. Hardware notes

- **Unplug the L298N `5V → VIN` wire before connecting USB.** Otherwise the battery regulator and USB power the board at the same time.
- **Flashing stalls at "Connecting…" or the board won't boot when wired:** `D3` (GPIO0) and `D4` (GPIO2) must be HIGH at boot. Unplug the `IN3`/`IN4` wires, flash, then reconnect them. You can also hold **FLASH** while pressing **RST**.
- **The onboard blue LED is lit when the car is idle.** It shares D4 (IN4), so this is normal.
- **One side spins backward:** swap that side's motor wires (`OUT1`↔`OUT2` or `OUT3`↔`OUT4`), or set `INVERT_LEFT` / `INVERT_RIGHT = true`.
- **Left and Right are swapped:** swap the left and right motor pairs on the OUT terminals, or swap the `PIN_IN1/IN2/ENA` and `PIN_IN3/IN4/ENB` constants.
- **The board resets when the motors start:** the battery is sagging. Charge the 18650 cells and add a 470–1000 µF capacitor across the L298N `12V`/`GND` terminals.
- **The motors hum but don't turn at low speed:** raise `MIN_DRIVE_PWM`, for example to 120.

### 4.1 HC-SR04 ultrasonic sensor

![HC-SR04 wiring](diagrams/sensor_wiring.png)

| HC-SR04 | Connect to |
|---|---|
| VCC | 5 V: the L298N `5V` terminal (the same rail as NodeMCU `VIN`) |
| Trig | `D8` (never add a pull-up here: D8 must be LOW at boot) |
| Echo | `D7` **through a divider**: Echo → 1 kΩ → D7, and D7 → 2 kΩ → GND |
| GND | Common GND |

- **Don't connect Echo straight to D7.** The HC-SR04 outputs 5 V on Echo, and ESP8266 pins are rated for 3.3 V. If you don't have a 2 kΩ resistor, use 2.2 kΩ or two 1 kΩ in series. A 3.3 V version (HC-SR04P or RCWL-1601) can be wired directly and powered from `3V3`.
- **Mount it on the front, facing straight ahead,** with no part of the chassis or wires in front of the two "eyes".
- **Test it before driving.** Type `sonar` in the Serial Monitor to print the distance once per second (type it again to stop). Move your hand in front of the sensor and check that the number follows.
- **The car works without the sensor.** If it isn't connected yet, the car drives normally and prints one warning. To switch the sensor off completely, set `SONAR_ENABLED = false`.

### 4.2 DHT11 / DHT22 motor temperature sensor

| DHT | Connect to |
|---|---|
| VCC (`+`) | `3V3` |
| DATA (`out` / `S`) | `D0`, plus a **10 kΩ resistor from DATA to 3V3** |
| GND (`−`) | GND |

- **Pull-up:** 3-pin DHT modules (sensor on a small board) already have the 10 kΩ resistor, so wire them straight. A bare 4-pin DHT needs it added. On a bare sensor, with the grid facing you, the pins are 1 VCC, 2 DATA, 3 unused, 4 GND.
- **Set the model** in the sketch: `DHT_MODEL = 11` for a blue DHT11, or `22` for a white DHT22. A wrong setting gives wrong numbers.
- **Mounting:** tape or zip-tie the sensor's grid flat against the motor's casing (the hottest one, usually a rear motor), away from the wheel. It measures the air right at the casing, so it reads a few degrees below the motor itself.
- **Test it:** type `temp` in the Serial Monitor. Warm the sensor with your fingers and check the number rises.
- **Limits:** a DHT11 only measures 0–50 °C, which is why the defaults are `TEMP_WARN_C = 40` and `TEMP_LIMIT_C = 45`. With a DHT22 (up to 80 °C) you can raise them.
- **Without the sensor** the car drives normally with no speed limit and prints one warning. Set `TEMP_SENSOR_ENABLED = false` to switch it off.

---

## 5. Troubleshooting

### 5.1 Serial Monitor

| Serial message | Fix |
|---|---|
| `SSID not found` | The ESP8266 only sees **2.4 GHz** networks. Check the name or switch your hotspot to 2.4 GHz. |
| `connection failed` | Wrong Wi-Fi password. Wait 20 s for the setup hotspot, or type `resetwifi`, and enter it again. |
| Setup page doesn't open | Stay connected to **RobotCar-Setup** even if the phone says "no internet", and browse to `http://192.168.4.1`. Turn off mobile data if needed. |
| `Invalid auth token` | Copy the three lines from **this** device into `secrets.h` again. |
| `fatal error: secrets.h: No such file` | Copy `secrets.example.h` to `secrets.h` (step 1.5). |
| `heartbeat timeout` while driving | The network is slow. Raise `FAILSAFE_TIMEOUT_MS` to 800–1000. |
| `Ignored: safety lockout` | Normal after a safety stop. Release the button and press it again. |
| `[SONAR] No echo from HC-SR04` | The sensor isn't answering. Check VCC is 5 V, GND is shared, Trig is on D8, and Echo reaches D7 through the divider. Driving isn't blocked meanwhile. |
| `Ignored: obstacle ahead` | Something is closer than 25 cm. Reverse or turn away. If nothing is there, check that the chassis isn't in the sensor's view. |
| `[TEMP] No reading from the DHT sensor` | Check VCC is 3V3, GND, DATA on D0, the 10 kΩ pull-up (bare 4-pin sensors), and `DHT_MODEL`. Speed isn't limited meanwhile. |
| `[TEMP] Motor HOT ... speed limited` | Normal protection. Let the car rest until the temperature drops 3 °C below `TEMP_LIMIT_C`. |
| Temperature stuck around 0–1 °C | `DHT_MODEL` is `11` but the sensor is a white DHT22. Set it to `22`. (The opposite mistake shows up as "No reading".) |
| Distance stuck or jumping | Soft surfaces (fabric, foam) and steep angles reflect badly. Point the sensor straight ahead and test against a wall. |

### 5.2 Dashboard

| What you see | Fix |
|---|---|
| Device shows **Offline** and the sensor widgets show `–` | The car isn't connected to Blynk. Check the Serial Monitor for `[BLYNK] Connected to blynk.cloud`, then work through the table above. |
| A web dashboard change doesn't reach the device | Click **Save And Apply**, not just Save, and wait for "Changes applied to 1 device". |
| The web and phone dashboards look different | They are edited separately. Changing one doesn't change the other; repeat the change in the Blynk app (§1.4). |
| MOTOR STATUS shows `0`, `1` or `2` instead of OK, Warm or Hot | **Temp Status (V9)** is still an Integer. Change it to an **Enum** with the three values in §1.2, then **Save And Apply**. |
| MOTOR STATUS shows the word but doesn't change colour | In the web Label settings, turn on **Change color based on value** and check the steps are 0 green, 1 orange, 2 red. |
| The car keeps driving after you let go of a button | That button is a **Switch**, or in Switch mode. Set it to **Button** with **Mode → Push** (§1.3). |
| Speed only changes when you release the slider | Normal: **Send values on release only** is on, which saves Blynk messages. |
| DISTANCE or MOTOR TEMP doesn't move | It is only sent when it changes by 3 cm or 0.5 °C, so a parked car shows a steady value. If it never changes, check that the sensor is wired, and that `SEND_SENSOR_DATA_TO_BLYNK` is `true`. |
| OBSTACLE stays red | Something is still within 35 cm. Forward unlocks once the path is clear for two readings. Check that the chassis or wires aren't in front of the sensor. |
| A widget title is cut off (`OBSTAC…`, `MOTOR STATU`) | The widget is too narrow. Widen it by one grid cell, or use a shorter title. |
| Tapping a widget option opens a **Billing** page | That option needs a paid Blynk plan. Close the page; nothing in this guide needs a paid plan. |
