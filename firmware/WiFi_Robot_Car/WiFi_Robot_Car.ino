/*
 * =============================================================================
 *  ESP8266 Wi-Fi Controlled 4WD Robot Car  —  Blynk IoT (https://blynk.cloud)
 * =============================================================================
 *  Board  : NodeMCU V3 (ESP8266 / ESP-12E)  ->  "NodeMCU 1.0 (ESP-12E Module)"
 *  Driver : L298N dual H-bridge (ENA/ENB jumpers REMOVED for PWM speed control)
 *  Motors : 4 x yellow DC gear motors, wired in parallel per side
 *             Left  pair -> OUT1 / OUT2      Right pair -> OUT3 / OUT4
 *  Cloud  : Blynk IoT (Blynk 2.0) — Web Dashboard + Mobile App
 *
 *  Virtual pins (datastreams)
 *    V0  Forward         Integer 0-1   (Push button)
 *    V1  Backward        Integer 0-1   (Push button)
 *    V2  Left (spin)     Integer 0-1   (Push button)
 *    V3  Right (spin)    Integer 0-1   (Push button)
 *    V4  Speed           Integer 0-255 (Slider, default 200)
 *    V5  Emergency Stop  Integer 0-1   (Push button)
 *    V6  Distance (cm)   Integer 0-400 (Gauge / Value display)  car -> app
 *    V7  Obstacle        Integer 0-1   (LED)                    car -> app
 *
 *  Sensor : HC-SR04 ultrasonic on the front. The car refuses to drive
 *           FORWARD while something is closer than OBSTACLE_STOP_CM;
 *           backward and turning still work so you can steer away. See part 6.
 *
 *  Safety layers (all non-blocking, checked every 50 ms by a BlynkTimer)
 *    1. BLYNK_DISCONNECTED() and Wi-Fi/Blynk polling stop the motors at once.
 *    2. Motion heartbeat: while moving, the car asks blynk.cloud for the
 *       current value of the held button every 200 ms. If no reply arrives
 *       within 500 ms the motors stop (catches a dead or very slow link).
 *    3. Max drive time without new input (default 15 s): catches the case
 *       where the phone/browser dies while a button is held, so the
 *       "release" is never sent.
 *    4. After any safety stop, new presses are ignored for 1 s so a reply
 *       already on its way cannot restart the car.
 *
 *  Wi-Fi is set from a phone through a setup hotspot (WiFiManager), so the
 *  network name and password never have to be edited in the code. See part 2.
 *
 *  Libraries: "Blynk" by Volodymyr Shymanskyy, "WiFiManager" by tzapu.
 *  Serial Monitor commands (115200 baud): resetwifi, sonar
 *
 *  loop() contains only the setup-page handler, Blynk.run() and timer.run();
 *  no delay() anywhere.
 * =============================================================================
 */

// =============================================================================
//  1. BLYNK CREDENTIALS  — must stay ABOVE every #include (Blynk 2.0 rule)
//     They live in secrets.h, which is kept out of git. First time:
//     copy secrets.example.h to secrets.h and paste the 3 lines from
//     blynk.cloud -> your Device -> Device Info.
// =============================================================================
#include "secrets.h"

#define BLYNK_PRINT Serial   // Show Blynk library messages on the Serial Monitor

#include <ESP8266WiFi.h>
#include <BlynkSimpleEsp8266.h>
#include <WiFiManager.h>     // Library Manager: "WiFiManager" by tzapu

// =============================================================================
//  2. WI-FI SETUP PORTAL  (no Wi-Fi name/password in the code)
//     The car remembers the last Wi-Fi network it joined. If it has none, or
//     can't reach it within WIFI_CONNECT_TIMEOUT_S, it opens its own hotspot:
//       1. On your phone/laptop, join the Wi-Fi network SETUP_AP_NAME
//          (password SETUP_AP_PASS).
//       2. A setup page opens (if not, browse to http://192.168.4.1).
//       3. Tap "Configure WiFi", pick your network, type its password, Save.
//     The car then connects and remembers it. Type "resetwifi" in the Serial
//     Monitor to forget the saved network. ESP8266 = 2.4 GHz networks only.
// =============================================================================
const char          SETUP_AP_NAME[]        = "RobotCar-Setup";
const char          SETUP_AP_PASS[]        = "robotcar123";  // 8+ chars, or "" for an open hotspot
const unsigned long WIFI_CONNECT_TIMEOUT_S = 20;             // Try the saved network this long

// =============================================================================
//  3. PIN MAP  (L298N -> NodeMCU) — matches the assembled hardware
// =============================================================================
const uint8_t PIN_ENA = D5;  // GPIO14  Left speed (PWM)
const uint8_t PIN_IN1 = D1;  // GPIO5   Left direction A
const uint8_t PIN_IN2 = D2;  // GPIO4   Left direction B
const uint8_t PIN_IN3 = D3;  // GPIO0   Right direction A  (boot pin: driven LOW in setup)
const uint8_t PIN_IN4 = D4;  // GPIO2   Right direction B  (boot pin + onboard LED)
const uint8_t PIN_ENB = D6;  // GPIO12  Right speed (PWM)

// HC-SR04 ultrasonic sensor. ECHO is a 5 V signal: read part 6 before wiring.
const uint8_t PIN_SONAR_TRIG = D0;  // GPIO16  Trigger pulse out
const uint8_t PIN_SONAR_ECHO = D7;  // GPIO13  Echo in (interrupt-timed)

// =============================================================================
//  4. MOTOR TUNING
// =============================================================================
// Set to true if one side spins the wrong way (instead of swapping motor wires).
const bool INVERT_LEFT  = false;
const bool INVERT_RIGHT = false;

const uint8_t  DEFAULT_SPEED = 200;   // Used until the V4 slider value is synced
const uint8_t  MIN_DRIVE_PWM = 90;    // Slider 1..255 is mapped to 90..255 so the
                                      // motors never get a PWM too weak to turn
                                      // (slider 0 = motors off). Raise it if the
                                      // car hums but doesn't move at low speeds.
const uint16_t PWM_FREQ_HZ   = 1000;  // 1 kHz: good low-speed torque on the L298N

// =============================================================================
//  5. SAFETY / FAILSAFE
// =============================================================================
const unsigned long FAILSAFE_TIMEOUT_MS      = 500;   // Stop if no reply from the cloud
                                                      // for this long while moving
const bool          ENABLE_MOTION_HEARTBEAT  = true;  // See the guide: uses Blynk
                                                      // messages while driving
const unsigned long HEARTBEAT_INTERVAL_MS    = 200;   // Heartbeat request period
const unsigned long MAX_CONTINUOUS_DRIVE_MS  = 15000; // Stop if no new button event
                                                      // for this long (0 = disabled)
const unsigned long REARM_LOCKOUT_MS         = 1000;  // Ignore presses after a safety stop
const unsigned long SAFETY_CHECK_INTERVAL_MS = 50;    // How often the safety task runs
const unsigned long STATUS_LOG_INTERVAL_MS   = 5000;  // "Still connecting..." log period
const bool          LOG_HEARTBEAT_REPLIES    = false; // true = print every heartbeat reply

// =============================================================================
//  6. ULTRASONIC OBSTACLE SENSOR  (HC-SR04, facing forward)
//     Wiring:  VCC -> 5 V (L298N 5V or NodeMCU VIN)    GND  -> GND
//              TRIG -> D0                               ECHO -> D7 via a divider:
//                  ECHO --[1 kΩ]--+-- D7
//                                 +--[2 kΩ]-- GND
//     ECHO outputs 5 V and ESP8266 pins take 3.3 V max, so do not skip the
//     divider. (A 3.3 V "HC-SR04P" / RCWL-1601 can go straight to D7 and VCC 3V3.)
//
//     Behaviour: forward is blocked while an obstacle is closer than
//     OBSTACLE_STOP_CM, and released once it is farther than OBSTACLE_CLEAR_CM.
//     If the sensor is unplugged or not answering, the car drives normally and
//     the Serial Monitor says so, so the car stays usable while you wire it.
//     Type "sonar" in the Serial Monitor to print live distances.
// =============================================================================
const bool          SONAR_ENABLED            = true;  // false = ignore the sensor entirely
const bool          OBSTACLE_STOP_ENABLED    = true;  // false = only measure and report
const uint16_t      OBSTACLE_STOP_CM         = 25;    // Block forward closer than this
const uint16_t      OBSTACLE_CLEAR_CM        = 35;    // ...until it is farther than this
const uint8_t       OBSTACLE_CONFIRM_READS   = 2;     // Readings in a row needed to change state
const uint16_t      SONAR_MAX_CM             = 400;   // HC-SR04 range; "nothing seen" reports this
const unsigned long SONAR_PING_INTERVAL_MS   = 60;    // Datasheet: at least 60 ms between pings
const uint8_t       SONAR_FAIL_READS         = 10;    // Pings with no echo -> "not responding"
const bool          SEND_DISTANCE_TO_BLYNK   = true;  // V6 / V7 telemetry
const unsigned long DISTANCE_SEND_INTERVAL_MS = 1000; // Max one V6 update per second
const uint16_t      DISTANCE_SEND_MIN_CHANGE_CM = 3;  // Skip V6 updates smaller than this

// =============================================================================
//  INTERNAL STATE  (no need to edit below this line)
// =============================================================================
enum Motion : uint8_t { MOTION_STOP, MOTION_FORWARD, MOTION_BACKWARD, MOTION_LEFT, MOTION_RIGHT };
const char *const MOTION_NAMES[] = { "STOP", "FORWARD", "BACKWARD", "LEFT", "RIGHT" };

// Direction buttons: index 0..3  <->  V0..V3  <->  FORWARD, BACKWARD, LEFT, RIGHT
const uint8_t DIR_COUNT = 4;
const char *const DIR_NAMES[DIR_COUNT] = { "Forward", "Backward", "Left", "Right" };

BlynkTimer  timer;
WiFiManager wifiManager;
bool        portalRunning = false;   // true while the setup hotspot is open

bool    dirHeld[DIR_COUNT] = { false, false, false, false };
int8_t  activeDir          = -1;              // Button currently driving the car (-1 = none)
Motion  currentMotion      = MOTION_STOP;
uint8_t speedSetting       = DEFAULT_SPEED;   // Raw slider value 0..255
bool    eStopHeld          = false;

unsigned long lastLinkProofMs     = 0;  // Last time ANY message arrived from the cloud
unsigned long lastUserCommandMs   = 0;  // Last real button press/release
unsigned long lastHeartbeatSentMs = 0;
unsigned long lockoutStartMs      = 0;
bool          lockoutActive       = false;
bool          lastWifiUp          = false;

// Ultrasonic sensor: written by the echo interrupt
volatile uint32_t sonarRiseUs   = 0;      // micros() at the echo's rising edge
volatile uint32_t sonarPulseUs  = 0;      // Width of the last complete echo pulse
volatile bool     sonarInPulse  = false;  // Echo is HIGH right now
volatile bool     sonarEchoDone = false;  // A new complete pulse is waiting

// Ultrasonic sensor: main-code state
bool          sonarOk          = false;   // Valid echoes are arriving
int16_t       distanceCm       = -1;      // Last valid distance (-1 = none yet)
bool          obstacleAhead    = false;   // Confirmed obstacle within OBSTACLE_STOP_CM
uint8_t       nearCount        = 0;       // Consecutive readings < OBSTACLE_STOP_CM
uint8_t       farCount         = 0;       // Consecutive readings > OBSTACLE_CLEAR_CM
uint8_t       missCount        = 0;       // Consecutive pings with no echo
unsigned long obstacleStopMs   = 0;       // When the sensor last stopped the car
bool          obstacleStopped  = false;
bool          logSonar         = false;   // "sonar" serial command toggles this
int16_t       lastSentDistance = -1000;   // Last V6 value sent to Blynk

// =============================================================================
//  MOTOR LAYER
// =============================================================================

// Drive all six L298N inputs LOW. Called first thing in setup().
void initMotorPins() {
  const uint8_t pins[] = { PIN_IN1, PIN_IN2, PIN_IN3, PIN_IN4, PIN_ENA, PIN_ENB };
  for (uint8_t p : pins) {
    digitalWrite(p, LOW);   // Preload LOW so the pin never glitches HIGH
    pinMode(p, OUTPUT);
    digitalWrite(p, LOW);
  }
}

// dir: +1 forward, -1 backward, 0 off (both inputs LOW = coast)
void setSide(uint8_t inA, uint8_t inB, int8_t dir, bool invert) {
  if (invert) dir = -dir;
  digitalWrite(inA, dir > 0 ? HIGH : LOW);
  digitalWrite(inB, dir < 0 ? HIGH : LOW);
}

// Slider value -> PWM duty actually sent to ENA/ENB
uint8_t effectivePwm() {
  if (speedSetting == 0) return 0;
  return (uint8_t)map(speedSetting, 1, 255, MIN_DRIVE_PWM, 255);
}

// Push the current speed to ENA/ENB (0 when stopped)
void applySpeed() {
  uint8_t pwm = (currentMotion == MOTION_STOP) ? 0 : effectivePwm();
  analogWrite(PIN_ENA, pwm);
  analogWrite(PIN_ENB, pwm);
}

void stopMotors() {
  analogWrite(PIN_ENA, 0);
  analogWrite(PIN_ENB, 0);
  setSide(PIN_IN1, PIN_IN2, 0, false);
  setSide(PIN_IN3, PIN_IN4, 0, false);
  currentMotion = MOTION_STOP;
}

// Common move routine: cut power, set direction, then re-apply speed.
// Cutting power first avoids an H-bridge shoot-through spike when reversing.
void drive(Motion m, int8_t left, int8_t right) {
  analogWrite(PIN_ENA, 0);
  analogWrite(PIN_ENB, 0);
  setSide(PIN_IN1, PIN_IN2, left,  INVERT_LEFT);
  setSide(PIN_IN3, PIN_IN4, right, INVERT_RIGHT);
  currentMotion = m;
  applySpeed();
}

void moveForward()  { drive(MOTION_FORWARD,  +1, +1); }
void moveBackward() { drive(MOTION_BACKWARD, -1, -1); }
void turnLeft()     { drive(MOTION_LEFT,     -1, +1); }  // Spin in place (skid steer)
void turnRight()    { drive(MOTION_RIGHT,    +1, -1); }

// =============================================================================
//  ULTRASONIC SENSOR LAYER  (HC-SR04)
//  Each ping: a 10 µs TRIG pulse, then the sensor holds ECHO HIGH for as long
//  as the sound took to return. An interrupt times that pulse, so nothing
//  waits for the echo (pulseIn() would block for up to ~25 ms per ping).
// =============================================================================

void IRAM_ATTR sonarEchoIsr() {
  uint32_t now = micros();
  if (digitalRead(PIN_SONAR_ECHO)) {          // Rising edge: sound sent
    sonarRiseUs  = now;
    sonarInPulse = true;
  } else if (sonarInPulse) {                  // Falling edge: echo received
    sonarPulseUs  = now - sonarRiseUs;
    sonarInPulse  = false;
    sonarEchoDone = true;
  }
}

void initSonar() {
  if (!SONAR_ENABLED) return;
  digitalWrite(PIN_SONAR_TRIG, LOW);
  pinMode(PIN_SONAR_TRIG, OUTPUT);
  // Pull-up: an unplugged ECHO wire reads a steady HIGH, which gives no
  // edges, so it shows up as "not responding" and never as a fake obstacle.
  pinMode(PIN_SONAR_ECHO, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_SONAR_ECHO), sonarEchoIsr, CHANGE);
}

bool forwardBlocked() {
  if (!SONAR_ENABLED || !OBSTACLE_STOP_ENABLED) return false;
  if (obstacleAhead) return true;
  // Same idea as the re-arm lockout: a heartbeat reply already on its way
  // must not restart the car right after an obstacle stop.
  if (obstacleStopped && millis() - obstacleStopMs < REARM_LOCKOUT_MS) return true;
  obstacleStopped = false;
  return false;
}

void sendObstacleState() {
  if (SEND_DISTANCE_TO_BLYNK && Blynk.connected()) Blynk.virtualWrite(V7, obstacleAhead ? 1 : 0);
}

// Defined in COMMAND LOGIC below
int8_t firstHeldDir();
void applyActiveDirection();

// Forward was held (or running) when an obstacle appeared: drop it.
void stopForwardForObstacle() {
  if (!dirHeld[0] && currentMotion != MOTION_FORWARD) return;
  dirHeld[0] = false;
  if (activeDir == 0) activeDir = firstHeldDir();  // Keep another held button, if any
  applyActiveDirection();
  obstacleStopped = true;
  obstacleStopMs  = millis();
  Serial.printf("[SAFETY] Forward stopped: obstacle at %d cm\n", distanceCm);
  if (Blynk.connected()) Blynk.virtualWrite(V0, 0);
}

void setObstacle(bool ahead) {
  obstacleAhead = ahead;
  nearCount = farCount = 0;
  if (ahead) {
    Serial.printf("[SONAR] Obstacle at %d cm%s\n", distanceCm,
                  OBSTACLE_STOP_ENABLED ? ": forward blocked" : "");
    if (OBSTACLE_STOP_ENABLED) stopForwardForObstacle();
  } else {
    Serial.printf("[SONAR] Path clear (%d cm)%s\n", distanceCm,
                  OBSTACLE_STOP_ENABLED ? ": forward allowed" : "");
  }
  sendObstacleState();
}

void handleSonarReading(uint16_t cm) {
  if (!sonarOk) {
    sonarOk = true;
    Serial.println(F("[SONAR] HC-SR04 responding"));
  }
  distanceCm = cm;

  if (cm < OBSTACLE_STOP_CM) {
    farCount = 0;
    if (nearCount < 255) nearCount++;
  } else if (cm > OBSTACLE_CLEAR_CM) {
    nearCount = 0;
    if (farCount < 255) farCount++;
  } else {
    nearCount = farCount = 0;   // In the hysteresis band: keep the current state
  }

  if (!obstacleAhead && nearCount >= OBSTACLE_CONFIRM_READS) setObstacle(true);
  else if (obstacleAhead && farCount >= OBSTACLE_CONFIRM_READS) setObstacle(false);
}

void handleSonarMissing() {
  if (missCount < 255) missCount++;
  if (missCount != SONAR_FAIL_READS) return;   // Report once per outage

  Serial.println(F("[SONAR] No echo from HC-SR04. Check: VCC 5 V, GND, TRIG -> D0, "
                   "ECHO -> divider -> D7. Driving is NOT blocked meanwhile."));
  sonarOk    = false;
  distanceCm = -1;
  if (obstacleAhead) {
    obstacleAhead = false;      // Unknown is treated as clear, so the car stays drivable
    sendObstacleState();
  }
  nearCount = farCount = 0;
}

// Runs every SONAR_PING_INTERVAL_MS: read the last ping's result, fire the next.
void sonarTask() {
  noInterrupts();
  bool     done    = sonarEchoDone;
  uint32_t pulseUs = sonarPulseUs;
  bool     inPulse = sonarInPulse;
  uint32_t riseUs  = sonarRiseUs;
  sonarEchoDone = false;
  interrupts();

  if (inPulse) {
    // Some HC-SR04 clones hold ECHO HIGH for ~200 ms when nothing echoes back.
    // Wait for it, but give up if it is stuck.
    if (micros() - riseUs < 250000UL) return;
    noInterrupts();
    sonarInPulse = false;
    interrupts();
    missCount = 0;
    handleSonarReading(SONAR_MAX_CM);
  } else if (done) {
    missCount = 0;
    uint32_t cm = pulseUs / 58;                   // µs round trip -> cm (343 m/s)
    if (cm >= 2) handleSonarReading(cm > SONAR_MAX_CM ? SONAR_MAX_CM : (uint16_t)cm);
    // cm < 2 is below the sensor's range: treated as noise and ignored
  } else {
    handleSonarMissing();
  }

  digitalWrite(PIN_SONAR_TRIG, HIGH);             // Next ping: 10 µs trigger pulse
  delayMicroseconds(10);
  digitalWrite(PIN_SONAR_TRIG, LOW);
}

// Runs every DISTANCE_SEND_INTERVAL_MS: live log + V6 telemetry
void distanceReportTask() {
  if (logSonar) {
    if (sonarOk) Serial.printf("[SONAR] %d cm%s\n", distanceCm, obstacleAhead ? "  (obstacle)" : "");
    else         Serial.println(F("[SONAR] no reading"));
  }
  if (!SEND_DISTANCE_TO_BLYNK || !sonarOk || !Blynk.connected()) return;
  // Only send real changes: the Blynk Free plan counts every message.
  if (abs(distanceCm - lastSentDistance) >= DISTANCE_SEND_MIN_CHANGE_CM) {
    Blynk.virtualWrite(V6, distanceCm);
    lastSentDistance = distanceCm;
  }
}

// =============================================================================
//  COMMAND LOGIC
// =============================================================================

int8_t firstHeldDir() {
  for (uint8_t i = 0; i < DIR_COUNT; i++) {
    if (dirHeld[i]) return i;
  }
  return -1;
}

void clearDirections() {
  for (uint8_t i = 0; i < DIR_COUNT; i++) dirHeld[i] = false;
  activeDir = -1;
}

bool inLockout() {
  if (lockoutActive && (millis() - lockoutStartMs >= REARM_LOCKOUT_MS)) {
    lockoutActive = false;
  }
  return lockoutActive;
}

// Make the motors match activeDir
void applyActiveDirection() {
  Motion before = currentMotion;
  Motion target = (activeDir >= 0) ? (Motion)(activeDir + 1) : MOTION_STOP;
  if (target == before) return;  // Already doing this; don't blip the PWM

  switch (activeDir) {
    case 0:  moveForward();  break;
    case 1:  moveBackward(); break;
    case 2:  turnLeft();     break;
    case 3:  turnRight();    break;
    default: stopMotors();   break;
  }

  if (currentMotion != before) {
    Serial.printf("[MOTOR] %s -> %s (PWM %u)\n",
                  MOTION_NAMES[before], MOTION_NAMES[currentMotion],
                  currentMotion == MOTION_STOP ? 0 : effectivePwm());
  }
  if (currentMotion != MOTION_STOP) {
    // Make the safety task send the first heartbeat on its next tick
    lastHeartbeatSentMs = millis() - HEARTBEAT_INTERVAL_MS;
  }
}

// Stop, forget every held button, tell the cloud the buttons are released,
// and ignore presses for REARM_LOCKOUT_MS.
void safetyStop(const char *reason) {
  bool wasActive = (currentMotion != MOTION_STOP) || (firstHeldDir() >= 0);

  stopMotors();
  clearDirections();
  lockoutActive  = true;
  lockoutStartMs = millis();

  if (wasActive) {
    Serial.printf("[SAFETY] Motors stopped: %s\n", reason);
    if (Blynk.connected()) {
      for (uint8_t i = 0; i < DIR_COUNT; i++) Blynk.virtualWrite(V0 + i, 0);
    }
  }
}

// Shared handler for V0..V3
void handleDirection(uint8_t idx, int value) {
  unsigned long now = millis();
  lastLinkProofMs = now;
  bool pressed = (value != 0);

  // A "1" for a button we already treat as held is a heartbeat reply, not a new press.
  if (pressed && dirHeld[idx]) {
    if (LOG_HEARTBEAT_REPLIES) Serial.printf("[HB] V%u still held\n", idx);
    return;
  }

  lastUserCommandMs = now;
  Serial.printf("[CMD] V%u %s = %d\n", idx, DIR_NAMES[idx], value);

  if (pressed) {
    if (eStopHeld) {
      Serial.println(F("[CMD] Ignored: Emergency Stop is held"));
      return;
    }
    if (inLockout()) {
      Serial.println(F("[CMD] Ignored: safety lockout (release and press again)"));
      return;
    }
    if (idx == 0 && forwardBlocked()) {
      Serial.printf("[CMD] Ignored: obstacle ahead (%d cm). Reverse or turn.\n", distanceCm);
      return;
    }
    dirHeld[idx] = true;
    activeDir = idx;                       // Most recent press wins
  } else {
    dirHeld[idx] = false;
    if (activeDir == idx) activeDir = firstHeldDir();  // Fall back to another held button
  }

  applyActiveDirection();
}

// =============================================================================
//  BLYNK HANDLERS
// =============================================================================
BLYNK_WRITE(V0) { handleDirection(0, param.asInt()); }
BLYNK_WRITE(V1) { handleDirection(1, param.asInt()); }
BLYNK_WRITE(V2) { handleDirection(2, param.asInt()); }
BLYNK_WRITE(V3) { handleDirection(3, param.asInt()); }

BLYNK_WRITE(V4) {  // Speed slider
  lastLinkProofMs = millis();
  speedSetting = (uint8_t)constrain(param.asInt(), 0, 255);
  Serial.printf("[CMD] V4 Speed = %u (PWM %u)\n", speedSetting, effectivePwm());
  applySpeed();
}

BLYNK_WRITE(V5) {  // Emergency stop
  unsigned long now = millis();
  lastLinkProofMs   = now;
  lastUserCommandMs = now;
  int value = param.asInt();
  Serial.printf("[CMD] V5 Emergency Stop = %d\n", value);

  if (value) {
    eStopHeld = true;
    safetyStop("EMERGENCY STOP pressed");
  } else {
    eStopHeld = false;
    Serial.println(F("[E-STOP] Released. Press a direction button to drive again."));
  }
}

BLYNK_CONNECTED() {
  Serial.println(F("[BLYNK] Connected to blynk.cloud"));
  lastLinkProofMs = millis();

  // Start from a known-safe state; clear any stale "pressed" values on the server.
  stopMotors();
  clearDirections();
  eStopHeld = false;
  for (uint8_t i = 0; i < DIR_COUNT; i++) Blynk.virtualWrite(V0 + i, 0);
  Blynk.virtualWrite(V5, 0);

  // Re-send the sensor state so the dashboard is current after a reconnect
  lastSentDistance = -1000;
  sendObstacleState();

  // Restore the speed slider (direction buttons are deliberately NOT synced,
  // so a stale value can never start the car on reconnect).
  Blynk.syncVirtual(V4);
}

BLYNK_DISCONNECTED() {
  Serial.println(F("[BLYNK] Disconnected!"));
  safetyStop("Blynk connection lost");
}

// =============================================================================
//  TIMER TASKS
// =============================================================================
const char *wifiStatusText(wl_status_t s) {
  switch (s) {
    case WL_CONNECTED:      return "connected";
    case WL_NO_SSID_AVAIL:  return "SSID not found (check name / 2.4 GHz)";
    case WL_CONNECT_FAILED: return "connection failed (check password)";
    case WL_IDLE_STATUS:    return "idle";
    case WL_DISCONNECTED:   return "disconnected / connecting";
    default:                return "connecting";
  }
}

// Runs every 50 ms
void safetyTask() {
  unsigned long now = millis();

  // --- Wi-Fi state change logging ---
  bool wifiUp = (WiFi.status() == WL_CONNECTED);
  if (wifiUp != lastWifiUp) {
    lastWifiUp = wifiUp;
    if (wifiUp) {
      Serial.printf("[WIFI] Connected  IP: %s  RSSI: %d dBm\n",
                    WiFi.localIP().toString().c_str(), WiFi.RSSI());
      Serial.println(F("[BLYNK] Connecting to blynk.cloud ..."));
    } else {
      Serial.println(F("[WIFI] Connection lost, reconnecting ..."));
    }
  }

  if (currentMotion == MOTION_STOP) return;  // Nothing to guard

  // --- Layer 1: link down ---
  if (!wifiUp || !Blynk.connected()) {
    safetyStop("Wi-Fi / Blynk link down");
    return;
  }

  // --- Layer 3: held too long without any new user input ---
  if (MAX_CONTINUOUS_DRIVE_MS > 0 && (now - lastUserCommandMs > MAX_CONTINUOUS_DRIVE_MS)) {
    safetyStop("max drive time without new input");
    return;
  }

  // --- Layer 2: motion heartbeat ---
  if (ENABLE_MOTION_HEARTBEAT) {
    if (now - lastLinkProofMs > FAILSAFE_TIMEOUT_MS) {
      safetyStop("heartbeat timeout (no reply from cloud)");
      return;
    }
    if (activeDir >= 0 && (now - lastHeartbeatSentMs >= HEARTBEAT_INTERVAL_MS)) {
      lastHeartbeatSentMs = now;
      Blynk.syncVirtual(V0 + activeDir);  // Reply arrives in BLYNK_WRITE(Vx)
    }
  }
}

void printPortalHelp() {
  Serial.printf("[SETUP] Join Wi-Fi \"%s\" (password \"%s\"), then open http://192.168.4.1\n",
                SETUP_AP_NAME, SETUP_AP_PASS);
}

// Runs every 5 s; only prints while not fully connected
void statusTask() {
  wl_status_t s = WiFi.status();
  if (portalRunning) {
    printPortalHelp();
  } else if (s != WL_CONNECTED) {
    Serial.printf("[WIFI] Waiting for \"%s\": %s\n", WiFi.SSID().c_str(), wifiStatusText(s));
  } else if (!Blynk.connected()) {
    Serial.println(F("[BLYNK] Still connecting to blynk.cloud (check auth token / internet)"));
  }
}

// Runs every 100 ms: Serial Monitor commands (type a word, press Enter)
void serialCommandTask() {
  static String line;
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c != '\n') {
      if (line.length() < 32) line += c;
      continue;
    }
    line.trim();
    if (line.equalsIgnoreCase("resetwifi")) {
      stopMotors();
      Serial.println(F("[SETUP] Forgetting saved Wi-Fi and restarting ..."));
      wifiManager.resetSettings();
      ESP.restart();
    } else if (line.equalsIgnoreCase("sonar")) {
      logSonar = !logSonar;
      Serial.printf("[SONAR] Live distance log %s\n", logSonar ? "ON (type sonar again to stop)" : "OFF");
    } else if (line.length() > 0) {
      Serial.println(F("[SETUP] Unknown command. Available: resetwifi, sonar"));
    }
    line = "";
  }
}

// =============================================================================
//  SETUP & LOOP
// =============================================================================
void setup() {
  initMotorPins();                 // FIRST: motors off before anything else runs
  initSonar();

  analogWriteRange(255);           // PWM range 0..255
  analogWriteFreq(PWM_FREQ_HZ);    // 1 kHz PWM for smooth DC motor torque
  stopMotors();

  Serial.begin(115200);
  Serial.println();
  Serial.println(F("========================================"));
  Serial.println(F(" ESP8266 Wi-Fi 4WD Robot Car  (Blynk IoT)"));
  Serial.println(F("========================================"));
  WiFi.mode(WIFI_STA);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);  // Lower latency for driving
  WiFi.setAutoReconnect(true);

  // Try the saved network (motors are off during this one-time wait at boot).
  // If there is none or it fails, open the setup hotspot and keep running:
  // wifiManager.process() in loop() serves the setup page without blocking.
  wifiManager.setConfigPortalBlocking(false);
  wifiManager.setConnectTimeout(WIFI_CONNECT_TIMEOUT_S);
  wifiManager.setConfigPortalTimeout(0);   // Stay open until Wi-Fi is configured
  wifiManager.setDebugOutput(false);
  if (WiFi.SSID().length() > 0) {
    Serial.printf("[WIFI] Connecting to saved network \"%s\" ...\n", WiFi.SSID().c_str());
  } else {
    Serial.println(F("[WIFI] No saved network yet"));
  }
  if (wifiManager.autoConnect(SETUP_AP_NAME, SETUP_AP_PASS)) {
    portalRunning = false;
  } else {
    portalRunning = true;
    Serial.println(F("[SETUP] Setup hotspot started"));
    printPortalHelp();
  }

  // Non-blocking: Blynk.run() in loop() handles the connection to blynk.cloud
  Blynk.config(BLYNK_AUTH_TOKEN);

  timer.setInterval(SAFETY_CHECK_INTERVAL_MS, safetyTask);
  timer.setInterval(STATUS_LOG_INTERVAL_MS, statusTask);
  timer.setInterval(100, serialCommandTask);
  if (SONAR_ENABLED) {
    timer.setInterval(SONAR_PING_INTERVAL_MS, sonarTask);
    timer.setInterval(DISTANCE_SEND_INTERVAL_MS, distanceReportTask);
  }
}

void loop() {
  if (portalRunning && wifiManager.process()) {   // true once the new Wi-Fi works
    portalRunning = false;
    WiFi.softAPdisconnect(true);                  // Make sure the hotspot is off
    Serial.printf("[SETUP] Saved \"%s\". Setup hotspot closed.\n", WiFi.SSID().c_str());
  }
  if (WiFi.status() == WL_CONNECTED) {
    Blynk.run();
  }
  timer.run();
}
