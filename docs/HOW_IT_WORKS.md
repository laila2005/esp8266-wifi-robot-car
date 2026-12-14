# How It Works

## Control flow

```
Phone app / Web dashboard
        │  button press (1) / release (0), slider value
        ▼
   blynk.cloud  ◄──────────── heartbeat: "is V0 still pressed?" every 200 ms
        │
        ▼  Wi-Fi
   NodeMCU (ESP8266)  ── IN1–IN4 direction, ENA/ENB PWM ──►  L298N  ──►  4 × DC motors
        ▲
        │  TRIG (D8) / ECHO (D7)            DATA (D0)
   HC-SR04 ultrasonic sensor          DHT11/DHT22 on a motor
     distance → V6, obstacle → V7       temperature → V8, status → V9   (back to the dashboard)
```

`loop()` only runs the Wi-Fi setup portal handler, `Blynk.run()` and `timer.run()`. Everything else happens in Blynk event handlers and `BlynkTimer` tasks, and there is no `delay()` anywhere.

## Firmware structure

| Part | What it does |
|---|---|
| `V0`–`V3` handlers | Push buttons: `1` = pressed, `0` = released. A new press takes over. If you release the active button while another is still held, the car switches to that one. When nothing is held, the car stops. |
| `V4` handler | Speed slider from 0 to 255. Values 1–255 are mapped to PWM 90–255 (`MIN_DRIVE_PWM`) so the motors never get too little power to turn. 0 means off. |
| `V5` handler | Emergency stop. It stops the motors and clears every held button. While it is held, all direction presses are ignored. |
| `BLYNK_CONNECTED()` | Stops the motors, resets V0–V3 and V5 on the server, syncs V4 to restore the last speed, and re-sends the sensor state (V7, V9; V6 and V8 follow on the next reading). |
| `BLYNK_DISCONNECTED()` | Stops the motors immediately. |
| `safetyTask()` | Runs every 50 ms and checks the failsafe layers below. |
| `sonarTask()` | Runs every 60 ms. Reads the last ping's result and fires the next ping (see [Obstacle sensor](#obstacle-sensor-hc-sr04)). |
| `sonarEchoIsr()` | Interrupt on D7. Times the echo pulse, so the firmware never waits for it. |
| `distanceReportTask()` | Runs every second. Sends the distance to V6 when it changed, and prints it if `sonar` logging is on. |
| `dhtStartTask()` / `dhtFinishRead()` | Every 2.5 s: pull the DHT data line LOW for 20 ms (on a timer, not a wait), then read the 40-bit answer (about 5 ms). |
| `serialCommandTask()` | Reads Serial Monitor commands (`resetwifi`, `sonar`, `temp`). |
| WiFiManager portal | Non-blocking captive portal (`RobotCar-Setup`), so Wi-Fi credentials are never in the code. |

## Dashboards

Both dashboards use the same datastreams, so the car can't tell whether a command came from the web or the phone. V0–V5 go from the dashboard to the car. V6–V9 go the other way: the car writes them and the dashboards only display them.

| Datastream | Web widget | Phone widget | What you see |
|---|---|---|---|
| V0–V3 | Buttons FORWARD, BACKWARD, LEFT, RIGHT | D-pad of ▲ ▼ ◀ ▶ | Hold to drive |
| V5 | Red EMERGENCY STOP button | Red STOP in the middle of the D-pad | Hold to stop and block driving |
| V4 | SPEED slider | Slider above the D-pad | Sent on release only |
| V6 | DISTANCE gauge, 0–400 cm | DISTANCE gauge | Updated at most once per second |
| V7 | OBSTACLE LED | OBSTACLE LED | Red while forward is blocked |
| V8 | MOTOR TEMP gauge, 0–80 °C, orange | MOTOR TEMP gauge | Updated when it changes by 0.5 °C |
| V9 | MOTOR STATUS label, coloured by value | STATUS labeled value | **OK**, **Warm** or **Hot** |

The firmware sends V9 as a plain number: `0`, `1` or `2`. V9 is an **Enum** datastream in Blynk, so the dashboards show the words OK, Warm and Hot instead. On the web the MOTOR STATUS box also turns green, orange or red. Keeping the words and colours in Blynk means they can be changed without reflashing the car.

## Failsafe layers

1. **Link loss.** If Wi-Fi or Blynk drops, the motors stop.
2. **500 ms heartbeat.** A Blynk Push button sends one message on press and one on release, and nothing in between. So "no command for 500 ms" can't be measured from the button alone. While moving, the car asks blynk.cloud for the held button's value every 200 ms. If no reply arrives within 500 ms, it stops.
3. **Maximum drive time (15 s).** If the phone or browser freezes while a button is held, the release is never sent. The car therefore stops after 15 s with no new button event (`MAX_CONTINUOUS_DRIVE_MS`; `0` disables it).
4. **Re-arm lockout (1 s).** After any safety stop, presses are ignored for 1 s, so a heartbeat reply already on its way can't restart the car.

## Obstacle sensor (HC-SR04)

**How a measurement works.** Every 60 ms the firmware sends a 10 µs pulse on TRIG. The sensor emits an ultrasonic burst and holds ECHO HIGH until the echo comes back. An interrupt on D7 records the time of the rising and falling edges, and the pulse width gives the distance: `cm = microseconds / 58` (sound travels about 343 m/s, there and back). Because the interrupt does the timing, nothing blocks. `pulseIn()` would freeze the loop for up to about 25 ms on every ping.

**What it does with the distance.**

- If **2 readings in a row** are closer than **25 cm**, an obstacle is confirmed. If the car is driving forward, forward stops at once, the V0 button is reset on the server and the dashboard's obstacle LED (V7) lights.
- While the obstacle is there, **forward presses are ignored**. Backward, Left and Right still work so you can steer away.
- The obstacle is cleared after 2 readings farther than **35 cm**. The 10 cm gap (hysteresis) stops the state flickering at the limit.
- After an obstacle stop, forward stays blocked for 1 s, the same idea as the re-arm lockout, so a heartbeat reply already on its way can't restart the car.

**When the sensor is missing or faulty.** After 10 pings with no echo (0.6 s), the firmware prints one warning and treats the path as clear, so the car stays drivable while the sensor is being connected. D7 uses `INPUT_PULLUP`, so an unplugged Echo wire reads a steady HIGH with no edges. It therefore shows up as "not responding" and never as a fake obstacle. Readings under 2 cm, below the sensor's range, are ignored as noise. Some HC-SR04 clones hold ECHO HIGH for about 200 ms when nothing echoes back; this is read as "nothing in range".

**Limits.** There is no rear sensor, so reversing is not protected. Soft or angled surfaces may not reflect enough sound to be seen. Thin objects such as chair legs can be missed. The sensor is a driving aid and doesn't replace the emergency stop.

## Motor temperature sensor (DHT11 / DHT22)

**Reading the sensor.** D0 is GPIO16. Unlike the other pins it has no internal pull-up and no interrupts, and the common DHT libraries rely on `INPUT_PULLUP`, which GPIO16 ignores. So the sketch has its own small reader that uses the external 10 kΩ pull-up. Every 2.5 s it pulls the line LOW, and a `BlynkTimer` timeout releases it 20 ms later instead of a `delay()`. The sensor then answers with 40 bits: a long HIGH is a `1`, a short HIGH is a `0`. Reading them takes about 5 ms with interrupts paused, because the bits are only microseconds apart. The bytes are checked with the sensor's checksum, and impossible values are thrown away. Because interrupts were paused, the next ultrasonic reading is skipped, since its echo may have been timed late.

**What it does with the temperature.**

| State (V9) | When | Dashboard | Effect |
|---|---|---|---|
| `0` OK | Below 40 °C | **OK**, green | None |
| `1` Warm | From 40 °C (`TEMP_WARN_C`) | **Warm**, orange | Warning on the dashboard and Serial Monitor |
| `2` Hot | From 45 °C (`TEMP_LIMIT_C`) | **Hot**, red | Speed capped at slider value 128 (about half), applied immediately, even mid-drive |

Each state only steps back down once the temperature is 3 °C below its threshold, so the speed doesn't flicker at the limit. The car is never stopped for heat; you can always drive it home slowly.

**When the sensor is missing or faulty.** After 3 failed reads (7.5 s), one warning is printed, the state returns to OK and the speed is not limited. Like the ultrasonic sensor, it fails open so the car stays usable.

**Limits.** A DHT measures the air at its grid, not the motor's copper, so it reads lower and responds over seconds. Treat the thresholds as "the area around the motor is getting hot", not as the motor's real temperature. A DHT11 can't read above 50 °C. A probe such as a DS18B20 or NTC thermistor would be more accurate, but needs a different pin.

## Tuning constants

| Constant | Default | Purpose |
|---|---|---|
| `DEFAULT_SPEED` | 200 | Speed used until the slider value is synced |
| `MIN_DRIVE_PWM` | 90 | Lowest PWM sent to the motors when moving |
| `PWM_FREQ_HZ` | 1000 | PWM frequency (good low-speed torque on the L298N) |
| `FAILSAFE_TIMEOUT_MS` | 500 | Heartbeat reply deadline |
| `HEARTBEAT_INTERVAL_MS` | 200 | Heartbeat request period |
| `ENABLE_MOTION_HEARTBEAT` | true | Turns failsafe layer 2 on or off |
| `MAX_CONTINUOUS_DRIVE_MS` | 15000 | Failsafe layer 3 |
| `REARM_LOCKOUT_MS` | 1000 | Failsafe layer 4 |
| `INVERT_LEFT` / `INVERT_RIGHT` | false | Flip a side's direction in software |
| `SONAR_ENABLED` | true | Turns the HC-SR04 code on or off |
| `OBSTACLE_STOP_ENABLED` | true | `false` = only measure and report, never block forward |
| `OBSTACLE_STOP_CM` | 25 | Forward is blocked closer than this. Raise it if the car is fast. |
| `OBSTACLE_CLEAR_CM` | 35 | Forward is allowed again farther than this |
| `OBSTACLE_CONFIRM_READS` | 2 | Readings in a row needed to change state |
| `SONAR_PING_INTERVAL_MS` | 60 | Time between pings (datasheet minimum: 60 ms) |
| `DISTANCE_SEND_INTERVAL_MS` | 1000 | Fastest V6 update rate |
| `DISTANCE_SEND_MIN_CHANGE_CM` | 3 | Smaller changes aren't sent to Blynk |
| `TEMP_SENSOR_ENABLED` | true | Turns the DHT code on or off |
| `DHT_MODEL` | 11 | `11` = DHT11 (blue), `22` = DHT22 (white) |
| `TEMP_WARN_C` | 40.0 | Warning from this temperature |
| `TEMP_LIMIT_C` | 45.0 | Speed capped from this temperature |
| `TEMP_HYSTERESIS_C` | 3.0 | How far it must cool to step back down |
| `HOT_SPEED_LIMIT` | 128 | Highest slider value allowed while hot |
| `DHT_READ_INTERVAL_MS` | 2500 | Time between readings (DHT22 needs at least 2 s) |

## Message budget

The heartbeat sends roughly 5 requests per second while the car is moving. The Blynk Free plan allows 100,000 device messages per month, which covers a few hours of driving. Check usage in the Blynk Console. To use fewer messages, set `HEARTBEAT_INTERVAL_MS = 300` and `FAILSAFE_TIMEOUT_MS = 800`, or set `ENABLE_MOTION_HEARTBEAT = false`. Layers 1, 3 and 4 still protect the car without the heartbeat.

The distance (V6) is sent at most once per second, and only when it changed by 3 cm or more, so a parked car sends almost nothing. The motor temperature (V8) is sent at most every 2.5 s and only when it changed by 0.5 °C, which is a few hundred messages per hour at most. Worst case, with something moving in front of the sensor all the time, is about 3,600 messages per hour. Set `SEND_SENSOR_DATA_TO_BLYNK = false` to stop the telemetry. The obstacle stop runs on the car and doesn't depend on Blynk.

## Why Push buttons instead of a joystick

| | Push buttons (used) | Joystick |
|---|---|---|
| Web dashboard | Yes (Button widget, Push mode) | No joystick widget on the web dashboard |
| Mobile app | Yes | Yes |
| Control | 4 fixed directions, easy to explain | Smooth analog steering |
| Firmware | One handler per direction | X/Y mixing, centring and deadband handling |

Push buttons behave the same on both dashboards, which keeps the firmware simple and the behaviour predictable.
