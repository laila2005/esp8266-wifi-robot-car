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
    } else if (line.length() > 0) {
      Serial.println(F("[SETUP] Unknown command. Available: resetwifi"));
    }
    line = "";
  }
}

// =============================================================================
//  SETUP & LOOP
// =============================================================================
void setup() {
  initMotorPins();                 // FIRST: motors off before anything else runs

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
