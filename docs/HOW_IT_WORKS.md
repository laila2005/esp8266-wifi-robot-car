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
        │  TRIG (D0) / ECHO (D7)
   HC-SR04 ultrasonic sensor  ──►  distance → V6, obstacle → V7 (back to the dashboard)
```

`loop()` only runs the Wi-Fi setup portal handler, `Blynk.run()` and `timer.run()`. Everything else happens in Blynk event handlers and `BlynkTimer` tasks, and there is no `delay()` anywhere.

## Firmware structure

| Part | What it does |
|---|---|
| `V0`–`V3` handlers | Push buttons: `1` = pressed, `0` = released. A new press takes over. If you release the active button while another is still held, the car switches to that one. When nothing is held, the car stops. |
| `V4` handler | Speed slider from 0 to 255. Values 1–255 are mapped to PWM 90–255 (`MIN_DRIVE_PWM`) so the motors never get too little power to turn. 0 means off. |
| `V5` handler | Emergency stop. It stops the motors and clears every held button. While it is held, all direction presses are ignored. |
| `BLYNK_CONNECTED()` | Stops the motors, resets V0–V3 and V5 on the server, syncs V4 to restore the last speed, and re-sends the sensor state (V6/V7). |
| `BLYNK_DISCONNECTED()` | Stops the motors immediately. |
| `safetyTask()` | Runs every 50 ms and checks the failsafe layers below. |
| `sonarTask()` | Runs every 60 ms. Reads the last ping's result and fires the next ping (see [Obstacle sensor](#obstacle-sensor-hc-sr04)). |
| `sonarEchoIsr()` | Interrupt on D7. Times the echo pulse, so the firmware never waits for it. |
| `distanceReportTask()` | Runs every second. Sends the distance to V6 when it changed, and prints it if `sonar` logging is on. |
| `serialCommandTask()` | Reads Serial Monitor commands (`resetwifi`, `sonar`). |
| WiFiManager portal | Non-blocking captive portal (`RobotCar-Setup`), so Wi-Fi credentials are never in the code. |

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

## Message budget

The heartbeat sends roughly 5 requests per second while the car is moving. The Blynk Free plan allows 100,000 device messages per month, which covers a few hours of driving. Check usage in the Blynk Console. To use fewer messages, set `HEARTBEAT_INTERVAL_MS = 300` and `FAILSAFE_TIMEOUT_MS = 800`, or set `ENABLE_MOTION_HEARTBEAT = false`. Layers 1, 3 and 4 still protect the car without the heartbeat.

The distance (V6) is sent at most once per second, and only when it changed by 3 cm or more, so a parked car sends almost nothing. Worst case, with something moving in front of the sensor all the time, is about 3,600 messages per hour. Set `SEND_DISTANCE_TO_BLYNK = false` to stop the telemetry. The obstacle stop runs on the car and doesn't depend on Blynk.

## Why Push buttons instead of a joystick

| | Push buttons (used) | Joystick |
|---|---|---|
| Web dashboard | Yes (Button widget, Push mode) | No joystick widget on the web dashboard |
| Mobile app | Yes | Yes |
| Control | 4 fixed directions, easy to explain | Smooth analog steering |
| Firmware | One handler per direction | X/Y mixing, centring and deadband handling |

Push buttons behave the same on both dashboards, which keeps the firmware simple and the behaviour predictable.
