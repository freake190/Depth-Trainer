// =====================================================================
//  Depth Trainer - firmware v1.1.4 (Public)
//  Copyright 2026 Depth Trainer project. Noncommercial use only: PolyForm Noncommercial 1.0.0, see LICENSE.md
//  ESP32-C3 Super Mini + VL53L0X + 0.91" OLED + 8x WS2812 + 3 buttons + buzzer
//
//  Arduino IDE:  Board "ESP32C3 Dev Module", USB CDC On Boot: Enabled
//                Partition Scheme: "Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)"  <- needed for WiFi updates
//  WiFi update:  Sketch > Export Compiled Binary, then open http://depthtrainer.local/update
//                (blocked while a session is running)
//  Libraries:    Adafruit SSD1306, Adafruit GFX, VL53L0X (Pololu), Adafruit NeoPixel,
//                WebSockets (Markus Sattler), NimBLE-Arduino 2.x (h2zero),
//                ToyTuning (our own, in Arduino\\libraries; it carries a linker flag the toy needs)
//  Phone page / hotspot / update: user "admin", password = the 8-digit code under Menu > Remote
//
//  Buttons:  LEFT / RIGHT = move or change a value
//            MIDDLE short = select / pause      MIDDLE long (1 s) = back / stop
//
//  Modes:    Freeform    - counts strokes, depth, best depth, pace
//            Repetition  - reach the target depth N times (optional time limit)
//            Endurance   - collect N seconds at the target depth; every single
//                          hold is capped (default 10 s) and you are told to breathe
//            Pace        - follow a metronome; strokes on the beat are scored
//
//  Penalty: after requestPenalty() the 3 s warning starts at once, at any depth.
//  Misses in the 30 s after a penalty are ignored.
//  Vibrate, sound and a very mild shock (power 1-5) then fire at any depth. A STRONGER shock also waits until the user is off the
//  toy for 0.7 s: a shock makes the body jerk, which must never happen with the toy deep
//  inside, and the internet delay (up to ~1 s) needs that margin. Cooldown and per-session cap always apply.
//  During the warning, holding MIDDLE is the safeword: it cancels the penalty and
//  ends the session. With OpenShock set up (menu "Remote setup") the penalty is sent
//  to your shocker over WiFi; intensity and length are capped in firmware.
// =====================================================================

#include <Arduino.h>
#include <Wire.h>
#include <ToyTuning.h>
#include <esp_coexist.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <VL53L0X.h>
#include <Adafruit_NeoPixel.h>
#include <Preferences.h>
#include "driver/gpio.h"
#include "esp_ota_ops.h"
#include "esp_wifi.h"
#include "esp_task_wdt.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Update.h>
#include <WebSocketsClient.h>   // library "WebSockets" by Markus Sattler (Library Manager)
#include <lwip/sockets.h>
#include <lwip/etharp.h>
#include <lwip/tcpip.h>
#include <ping/ping_sock.h>
#include <NimBLEDevice.h>       // library "NimBLE-Arduino" by h2zero (Library Manager) - direct toys

#if __has_include("names.h")
#define FW_VERSION "v1.1.4"
#else
#define FW_VERSION "v1.1.4 (Public)"   // without own names, see playerName
#endif
#define WIFI_TXPWR (wifiLow ? WIFI_POWER_5dBm : WIFI_POWER_8_5dBm)   // 5 dBm was too weak at range
static bool wifiLow = false;           // set at boot if the last reset was a brown-out: use less power
#define CPU_MHZ    160                 // lower clock = lower current peaks (plenty for this sketch)
// Never switch the brown-out detector off in software: on the C3 that itself caused an endless "E BOD" restart loop.
#define VBAT_SLEEP   3.35f             // the firmware powers itself down below this (3 readings in a row)
uint32_t ledQuietUntil = 0;            // LED bar kept dark while the radio starts
void wifiPrep();
#define OLED_ROTATION 2      // 2 = picture turned 180 degrees (0 = original)
#define WEB_USER "admin"       // phone page, hotspot and firmware update all use the device password (cfgPin)

// types first (the Arduino IDE puts its own function prototypes above the first function)
enum Screen { MENU, SESSION, RESULT, CALIB, SETTINGS, REMOTE };
enum Mode { FREEFORM, REPETITION, ENDURANCE, PACE };

// ---------------- pins (match the wiring guide) ----------------
#define PIN_SDA    5
#define PIN_SCL    6
#define PIN_VBAT   0   // 1M/1M divider (+100nF to GND) from the battery side of the switch (TP4056 OUT+)
#define PIN_BTN_L  1
#define PIN_BTN_M  20
#define PIN_BTN_R  4
#define PIN_BUZZ   3
#define PIN_LED    10
#define NUM_LEDS   8

// ---------------- tuning ----------------
#define ENTER_PCT        15     // a stroke starts above this depth (%)
#define EXIT_PCT         8      // ...and ends when depth falls back below this
#define REST_MS          2000   // "at rest" = below EXIT_PCT for this long
#define SHOCK_ANY_DEPTH  5      // a shock up to this power may fire at any depth (tested by the users at the lowest setting)
#define CLEAR_MS         700    // a stronger shock needs the user off the toy for this long
#define PENALTY_WARN_MS  3000   // warning time before a penalty fires
#define PENALTY_COOLDOWN 30000  // min ms between penalties
#define PENALTY_MAX      5      // max penalties per session
// Power (v0.4.2): battery -> switch -> ESP 5V pin directly (no diode). The VBAT divider sits on the
// BATTERY side of the switch, so it reads the real cell even with the switch off.
#define VBAT_LOW         3.50f
#define VBAT_EMPTY       3.40f
#define VBAT_SAVE_MIN    3.40f  // never write flash below this
#define VBAT_DUAL        4.40f  // above this the "battery" is really USB 5 V: switch ON with USB plugged into the ESP
#define SENSOR_HOLD_MS   500    // a missing reading keeps the last depth this long, then depth is "unknown"

// ---------------- hardware objects ----------------
Adafruit_SSD1306 oled(128, 32, &Wire, -1);
VL53L0X tof;
Adafruit_NeoPixel bar(NUM_LEDS, PIN_LED, NEO_GRB + NEO_KHZ800);
Preferences prefs;
bool oledOk = false, tofOk = false;

// ---------------- settings (saved in flash) ----------------
struct Settings {
  uint16_t dTip   = 220;  // mm from sensor to face with lips at the tip
  uint16_t dBase  = 100;  // mm from sensor to face at full depth
  uint8_t  target = 80;   // % depth that counts as "good"
  uint8_t  reps   = 20;   // Repetition goal
  uint8_t  limit  = 0;    // Repetition time limit, minutes (0 = none)
  uint8_t  holdGoal = 30; // Endurance: total seconds at target
  uint8_t  maxHold  = 10; // Endurance: one hold never counts past this (s)
  uint8_t  bpm    = 40;   // Pace metronome
  uint8_t  bright = 15;   // LED brightness %
  uint8_t  sound  = 1;    // beeps on/off
  uint8_t  penalty = 1;   // 0 off, 1 on fail, 2 on each miss
  uint8_t  calibrated = 0;
  uint8_t  zapType  = 0;  // 0 Vibrate, 1 Sound, 2 Shock
  uint8_t  zapPower = 20; // OpenShock intensity 1..ZAP_POWER_CAP
  uint8_t  zapLen   = 5;  // in 100 ms steps (3..ZAP_LEN_CAP)
} S;

// rewards - saved separately so old settings survive
struct Rewards {
  uint8_t mode  = 0;   // 0 off, 1 every good stroke, 2 every N in a row, 3 goal only
  uint8_t every = 5;   // N for mode 2
  uint8_t power = 40;  // % (1..REWARD_POWER_CAP)
  uint8_t len   = 10;  // x100 ms per reward (goal reward = 3x, max 15 s)
  uint8_t toy   = 0;   // OLD (before v0.7.0), only read once to fill the output settings below; stays so the saved bytes keep their size. 0 phone (Intiface), 1 Love Spouse (direct Bluetooth), 2 both, 3 xToys (over the internet)
} R;
#define REWARD_POWER_CAP 100
#define REWARD_LEN_CAP   50     // x100 ms = 5 s per reward
// Reward outputs. Every one that is on gets the same level, 0..100 %.
uint8_t minStroke = 30;                // % depth: a movement that stays under this is no stroke, so no miss either. Saved as "ms"
uint8_t outX = 0, outI = 0;            // xToys, Intiface: 0 off, 1 on (saved as "ox", "oi")
uint8_t direct = 0;                    // toy driven by our own Bluetooth: 0 none, 1 Love Spouse, 2 Satisfyer (saved as "od"). One at a time on purpose.
#define DIRECT_MAX 2
uint8_t directBoot = 0;                // the direct toy since the start; a new choice works after a restart
#define LS_OFFSET_KHZ (-300)           // Love Spouse toys listen tuned low; any value from 0 to -500 worked on this board
extern volatile uint16_t sfEvery, sfAsked; extern volatile uint8_t sfRhythm; extern uint16_t deafN; extern uint8_t deafFix;
volatile int sfBat = -1; volatile bool sfPair = false;     // Satisfyer battery %, and "pair now"
volatile bool lsErr = false;
uint8_t lsSig = 5;                     // Love Spouse: send a level for N x 100 ms, then stay silent while the toy goes on by itself; 0 = nonstop. Saved as "lsg"
void otaMarkGood(); void giveReward(uint8_t pct, uint32_t ms); void rewardStop(); void rewardOnGood(); bool anyOutputReady(); int xStatus(); int iStatus(); int dStatus(); void toyStopWait(); bool rewardOn(); bool sfSearchAgain(); bool sfReady();
int streak = 0;

// hard limits the settings can never exceed
#define ZAP_POWER_CAP 60      // OpenShock intensity (1-100 scale)
#define ZAP_LEN_CAP   15      // x100 ms = 1.5 s

// OpenShock / WiFi config (strings, saved separately)
String cfgSsid, cfgPass, cfgToken, cfgShocker, cfgToy, cfgX;   // cfgX = xToys private webhook ID; cfgToy = Intiface address "ip" or "ip:port"
String sfId1, sfId2;                                      // the paired Satisfyer: address it advertises, and its fixed address (often the same)
String cfgPin;                                            // device password: 8+ chars, random on first boot
bool remoteReady() { return cfgSsid.length() && cfgToken.length() && cfgShocker.length() == 36; }

float vbat = 0;
#define VBAT_PRESENT 2.50f   // below this there is no battery (USB only, or GPIO0 floating on a bare board)
bool batPresent() { return vbat > VBAT_PRESENT; }
bool canSave() { return !(batPresent() && vbat < VBAT_SAVE_MIN); }   // USB only: saving is fine
// Two players. Each has an own calibration, goals, penalty and reward settings (S, R and minStroke).
// Player 0 uses the names of the saved values from before there were profiles, player 1 the same names with a 1.
// Beeps and light bar (in S) are the same for both. Connections are not part of a profile.
#define PLAYERS 2
// Own names: make a file names.h next to this one with the line   #define PLAYER_NAMES {"Name 1", "Name 2"}   (git ignores it)
#if __has_include("names.h")
#include "names.h"
#else
#define PLAYER_NAMES {"Player 1", "Player 2"}
#endif
const char* const playerName[PLAYERS] = PLAYER_NAMES;
uint8_t who = 0;                       // saved as "pf"
uint16_t setRev = 0;                   // +1 whenever settings change, so the phone knows when to read them again
static String pk(const char* name) { return who ? String(name) + String(who) : String(name); }
bool saveSettings() {
  setRev++;
  if (!canSave()) { Serial.println("save refused: battery low"); return false; }
  prefs.putBytes(pk("s").c_str(), &S, sizeof(S)); prefs.putBytes(pk("r").c_str(), &R, sizeof(R)); prefs.putUChar(pk("ms").c_str(), minStroke); prefs.putUChar("lsg", lsSig);
  prefs.putUChar("ox", outX); prefs.putUChar("oi", outI); prefs.putUChar("od", direct); return true;
}
void readPlayer() {                    // fills S, R and minStroke for player "who"
  bool own = who == 0 || prefs.getBytesLength(pk("s").c_str()) == sizeof(S);
  uint8_t w = who; if (!own) who = 0;  // a new player starts with a copy of the first one's settings...
  S = Settings(); R = Rewards();
  if (prefs.getBytesLength(pk("s").c_str()) == sizeof(S)) prefs.getBytes(pk("s").c_str(), &S, sizeof(S));
  if (prefs.getBytesLength(pk("r").c_str()) == sizeof(R)) prefs.getBytes(pk("r").c_str(), &R, sizeof(R));
  minStroke = constrain((int)prefs.getUChar(pk("ms").c_str(), 30), 15, 60);
  who = w;
  if (!own) { S.calibrated = 0; S.zapPower = 1; }          // ...but must calibrate, and shocks start at the lowest strength
  if (S.zapPower > ZAP_POWER_CAP) S.zapPower = ZAP_POWER_CAP;
  if (S.zapLen > ZAP_LEN_CAP) S.zapLen = ZAP_LEN_CAP;
  if (R.power > REWARD_POWER_CAP) R.power = REWARD_POWER_CAP;
  if (R.len > REWARD_LEN_CAP) R.len = REWARD_LEN_CAP;
}
void setPlayer(uint8_t n) {
  if (n >= PLAYERS || n == who) return;
  uint8_t b = S.bright, d = S.sound;
  who = n; readPlayer(); S.bright = b; S.sound = d; setRev++;
  if (canSave()) prefs.putUChar("pf", who);
}
void loadSettings() {
  who = min((int)prefs.getUChar("pf", 0), PLAYERS - 1);
  readPlayer();
  // first start after an older version: R.toy 0 Intiface, 1 Love Spouse, 2 both, 3 xToys
  outX = prefs.getUChar("ox", R.toy == 3) ? 1 : 0; outI = prefs.getUChar("oi", R.toy == 0 || R.toy == 2) ? 1 : 0;
  direct = min((int)prefs.getUChar("od", R.toy == 1 || R.toy == 2), DIRECT_MAX);
  lsSig = constrain((int)prefs.getUChar("lsg", 5), 0, 20);
  if (canSave()) for (const char* k : {"lsm", "lsr", "lst", "ltn", "rtres"}) if (prefs.isKey(k)) prefs.remove(k);   // left by old test versions
  sfRhythm = min((int)prefs.getUChar("lk", 0), 4);
  sfId1 = prefs.getString("sf1", ""); sfId2 = prefs.getString("sf2", "");
  directBoot = direct; toyTuneKHz = directBoot == 1 ? LS_OFFSET_KHZ : 0;       // before the radio starts
  cfgSsid = prefs.getString("ssid", ""); cfgPass = prefs.getString("pass", "");
  cfgToken = prefs.getString("tok", ""); cfgShocker = prefs.getString("sid", "");
  cfgToy = prefs.getString("toy", ""); cfgX = prefs.getString("xid", "");
  cfgPin = prefs.getString("pin", "");
  if (cfgPin.length() < 8) {                                  // first boot: make a random 8-digit password
    char b[12]; snprintf(b, sizeof b, "%08lu", (unsigned long)(esp_random() % 100000000UL));
    cfgPin = b; prefs.putString("pin", cfgPin);
  }
}

void ledFlash(uint32_t col, uint16_t ms);

// ---------------- buzzer (non-blocking patterns) ----------------
uint16_t bzPat[12]; uint8_t bzLen = 0, bzIdx = 0; uint32_t bzT = 0; bool bzOn = false;
void buzz(std::initializer_list<uint16_t> p, bool force = false) {
  if (!S.sound && !force) return;
  bzLen = 0;
  for (uint16_t v : p) if (bzLen < 12) bzPat[bzLen++] = v;   // on, off, on, off...
  bzIdx = 0; bzOn = true; bzT = millis(); digitalWrite(PIN_BUZZ, HIGH);
}
void buzzTick() {
  if (bzIdx >= bzLen) { digitalWrite(PIN_BUZZ, LOW); return; }
  if (millis() - bzT >= bzPat[bzIdx]) {
    bzT = millis(); bzIdx++; bzOn = !bzOn;
    digitalWrite(PIN_BUZZ, (bzOn && bzIdx < bzLen) ? HIGH : LOW);
  }
}
void beepGood()  { buzz({60, 60, 60}); }
void beepDone()  { buzz({120, 80, 120, 80, 400}); }
void beepWarn()  { buzz({300, 200, 300, 200, 300}, true); }

// ---------------- buttons ----------------
struct Btn {
  uint8_t pin; bool down = false; uint32_t t0 = 0; bool longFired = false;
  bool shortEv = false, longEv = false;
  void init(uint8_t p) { pin = p; pinMode(p, INPUT_PULLUP); }
  void update() {
    bool d = !digitalRead(pin);
    if (d && !down) { down = true; t0 = millis(); longFired = false; }
    else if (d && down && !longFired && millis() - t0 > 900) { longFired = true; longEv = true; }
    else if (!d && down) { down = false; if (!longFired && millis() - t0 > 30) shortEv = true; }
  }
  bool pressed()  { bool e = shortEv; shortEv = false; return e; }
  bool held()     { bool e = longEv;  longEv  = false; return e; }
  uint32_t lastRep = 0;
  bool repeat()   { // short press, or auto-repeat while held (for value editing)
    if (pressed()) return true;
    if (down && millis() - t0 > 500 && millis() - lastRep > 120) { lastRep = millis(); longEv = false; return true; }
    return false;
  }
} bL, bM, bR;

// ---------------- sensing ----------------
float distF = -1;          // filtered distance, mm (-1 = nothing seen)
int   depth = 0;           // 0..100 % (0 = at the tip or away)
uint32_t lastVbat = 0;

float readVbat() {
  uint32_t mv = 0;
  for (int i = 0; i < 8; i++) mv += analogReadMilliVolts(PIN_VBAT);
  return (mv / 8.0f) * 2.0f / 1000.0f;
}

// The sensor can lose its set-up (loose wire, supply dip). Then it stops answering: start it again, every 3 s until it works.
uint8_t tofFails = 0; uint32_t tofRetry = 0; uint32_t sampleN = 0;
bool tofStart() {
  tof.setTimeout(100);
  if (!tof.init()) return false;
  tof.setMeasurementTimingBudget(33000); tof.startContinuous(); tofFails = 0; return true;
}
void tofRevive() {
  if (millis() - tofRetry < 3000) return;
  Wire.end(); Wire.begin(PIN_SDA, PIN_SCL); Wire.setClock(400000);
  tof.writeReg(VL53L0X::SOFT_RESET_GO2_SOFT_RESET_N, 0); delay(5); tof.writeReg(VL53L0X::SOFT_RESET_GO2_SOFT_RESET_N, 1); delay(5);
  if (tofStart()) { tofOk = true; Serial.println("sensor: back"); }
  tofRetry = millis();
}
bool sensorHasData() { return tofOk && (tof.readReg(VL53L0X::RESULT_INTERRUPT_STATUS) & 0x07) != 0; }
bool rawFar = false;             // last reading was a real answer meaning "nothing within 1.2 m" (not a fault)
int readDistanceRaw() {
  rawFar = false;
  if (!tofOk) return -1;
  int mm = tof.readRangeContinuousMillimeters();
  if (tof.timeoutOccurred() || mm == 65535) {
    if (++tofFails >= 5) { tofOk = false; tofFails = 0; tofRetry = millis() - 3000; Serial.println("sensor: no answer"); }
    return -1;
  }
  tofFails = 0; sampleN++;
  if (mm <= 0) return -1;
  if (mm > 1200) { rawFar = true; return -1; }
  return mm;
}

bool sensValid = false;          // false = no trustworthy reading: never counts as "at rest"
uint32_t lastGood = 0, lastSample = 0;
bool seenValid = false;          // a real distance was measured since the session started
bool leftFar = false;            // the last real depth before the target vanished was "away from the toy"
uint32_t farSince = 0;           // unbroken "nothing in range" since (0 = no)
void updateDepth() {
  if (!tofOk) tofRevive();
  if (millis() - lastSample < 25) return;                              // it measures every 33 ms
  if (!sensorHasData() && millis() - lastSample < 120) return;   // no new reading yet: do not block the loop
  lastSample = millis();
  int mm = readDistanceRaw();
  if (rawFar) { if (!farSince) farSince = max(1UL, (unsigned long)millis()); } else farSince = 0;
  if (mm < 0) {
    if (sensValid && millis() - lastGood < SENSOR_HOLD_MS) return;   // brief dropout: keep the last depth
    sensValid = false; distF = -1; depth = 0; return;
  }
  static bool jumped = false;                                         // nobody moves 45 mm between two readings (33 ms): ignore one such reading, believe the second
  if (distF >= 0 && fabsf(mm - distF) > 45 && !jumped) { jumped = true; lastGood = millis(); return; }
  jumped = false; sensValid = true; lastGood = millis();
  distF = (distF < 0) ? mm : distF * 0.2f + mm * 0.8f;                 // light smoothing only: more made fast strokes look too shallow (a real 85 % read as 79 % at 90 a minute)
  float span = (float)S.dTip - (float)S.dBase;
  if (span < 20) span = 20;
  float p = ((float)S.dTip - distF) / span * 100.0f;
  depth = constrain((int)(p + 0.5f), 0, 110);
  seenValid = true; leftFar = depth < EXIT_PCT;
}
// The person walked out of the sensor's range: only if they were already away from the toy when last
// seen, and the sensor keeps answering "nothing there". A sensor fault never counts.
bool goneAway() { return !sensValid && seenValid && leftFar && farSince && millis() - farSince >= 400; }

// ---------------- stroke detection ----------------
struct Stroke {
  bool in = false; int peak = 0; uint32_t start = 0; uint32_t peakT = 0;
  uint32_t restSince = 0;
  bool ended = false; int lastPeak = 0; uint32_t lastPeakT = 0; uint32_t lastDur = 0;
  void reset() { in = false; peak = 0; ended = false; restSince = millis(); }
  void update() {
    ended = false;
    if (!sensValid) { if (in || !goneAway()) restSince = millis(); return; }   // unknown depth: no stroke ends, no rest builds up
    if (!in && depth >= ENTER_PCT) { in = true; peak = depth; start = millis(); peakT = millis(); }
    if (in) {
      if (depth > peak) { peak = depth; peakT = millis(); }
      if (depth < EXIT_PCT) {
        in = false; ended = true; lastPeak = peak; lastPeakT = peakT; lastDur = millis() - start;
      }
    }
    if (depth >= EXIT_PCT) restSince = millis();
  }
  bool clear() { return (sensValid || goneAway()) && !in && millis() - restSince >= CLEAR_MS; }      // off the toy, enough for a shock
  bool atRest() { return (sensValid || goneAway()) && !in && millis() - restSince >= REST_MS; }
} st;

// ---------------- penalty hook ----------------
uint8_t penaltyPending = 0, penaltiesThisSession = 0;
uint32_t lastPenalty = 0, warnStart = 0, lastWarnBeep = 0; bool warning = false;

bool inCooldown() { return lastPenalty && millis() - lastPenalty < PENALTY_COOLDOWN; }
void requestPenalty() {
  if (S.penalty == 0) return;
  if (penaltiesThisSession >= PENALTY_MAX) return;
  if (inCooldown()) return;                       // just had one: this miss is let go, not saved up for later
  if (penaltyPending < 1) penaltyPending = 1;     // never stack penalties
}
// ---- OpenShock sender (runs in its own task so the screen never freezes) ----
volatile int osState = 0;       // 0 idle, 1 sending, 2 ok, 3 failed
volatile int osCode = 0;         // HTTP code; <0 = HTTPClient error; -101 no WiFi, -102 could not start
int osLast = 0; uint32_t osLastAt = 0;   // last result, shown on the phone page (0 = nothing sent yet)
uint8_t osType = 0, osPower = 0; uint16_t osMs = 0;
extern bool apMode;
const char* zapTypeNames[] = {"Vibrate", "Sound", "Shock"};

#define OS_LATE_MS 6000          // a zap that could not leave within this time is dropped: a late one would come out of nowhere
volatile bool osCancel = false;  // Stop or safeword while a zap is still on its way out
uint32_t osOrdered = 0;
// osState 4 = getting ready: at the start of a warning the secure connection (1-2 s) is opened already and kept waiting,
// so the zap goes out right when the warning ends. Nothing is sent before osGo.
volatile bool osGo = false; uint32_t osPrepT = 0;
portMUX_TYPE osMux = portMUX_INITIALIZER_UNLOCKED;
#define OS_READY_MS 30000        // longest wait with an open connection
static bool osLetGo() {          // still not needed: true = the task may end quietly
  bool quit = false;
  portENTER_CRITICAL(&osMux); if (!osGo) { osState = 0; quit = true; } portEXIT_CRITICAL(&osMux);
  return quit;
}
static bool osSend() {           // own function, so its memory is given back before the task ends. false = was never needed
  WiFiClientSecure cli; cli.setInsecure();       // TLS without certificate check (see guide)
  struct Closer { WiFiClientSecure& c; ~Closer() { c.stop(); } } closer{cli};   // on every way out: the library does not do it, and that costs about 40 KB each time
  cli.setHandshakeTimeout(4);                    // the standard is 120 s
  for (;;) {
    if (!osGo && (osCancel || millis() - osPrepT > OS_READY_MS) && osLetGo()) return false;
    if (osGo && osCancel) { osCode = -105; return true; }
    if (cli.connected()) { if (osGo) break; vTaskDelay(pdMS_TO_TICKS(10)); continue; }
    bool net = WiFi.status() == WL_CONNECTED;                          // it reconnects by itself
    if (net && cli.connect("api.openshock.app", 443, 3000)) continue;
    if (osGo && millis() - osOrdered > 3000) { osCode = net ? -1 : -101; return true; }
    vTaskDelay(pdMS_TO_TICKS(200));
  }
  HTTPClient http;
  http.setTimeout(6000);
  if (!http.begin(cli, "https://api.openshock.app/2/shockers/control")) { osCode = -102; return true; }   // uses the open connection
  http.addHeader("Content-Type", "application/json");
  http.addHeader("OpenShockToken", cfgToken); http.addHeader("Open-Shock-Token", cfgToken);   // the docs use both spellings
  http.addHeader("User-Agent", "DepthTrainer/" FW_VERSION "");
  char body[220];
  snprintf(body, sizeof body,
    "{\"shocks\":[{\"id\":\"%s\",\"type\":\"%s\",\"intensity\":%u,\"duration\":%u,\"exclusive\":true}],\"customName\":\"DepthTrainer\"}",
    cfgShocker.c_str(), zapTypeNames[osType], osPower, osMs);
  if (osCancel) { osCode = -105; return true; }
  if (millis() - osOrdered > OS_LATE_MS) { osCode = -104; return true; }
  osCode = http.POST((uint8_t*)body, strlen(body));
  http.end();
  Serial.printf("OpenShock %s %u%% %ums -> HTTP %d\n", zapTypeNames[osType], osPower, osMs, osCode);
  return true;
}
void osTask(void*) {
  if (osSend()) osState = osCode >= 200 && osCode < 300 ? 2 : 3;
  vTaskDelete(NULL);
}
static bool osStart(int state) {
  osCancel = false; osGo = state == 1; osState = state;
  if (xTaskCreate(osTask, "openshock", 12288, nullptr, 1, nullptr) == pdPASS) return true;
  return false;
}
void osPrepare() {               // called all through a warning; starts once
  if (osState != 0 || !remoteReady() || WiFi.status() != WL_CONNECTED || millis() - osPrepT < 500) return;
  osPrepT = millis(); if (!osStart(4)) osState = 0;
}
void osDrop() { if (osState == 4) osCancel = true; }     // the warning ended without a zap
bool sendRemote(uint8_t type, uint8_t power, uint16_t ms) {
  if (!remoteReady() || osState == 1) return false;
  osType = type > 2 ? 0 : type;
  osPower = constrain(power, 1, ZAP_POWER_CAP);
  osMs = constrain(ms, 300, ZAP_LEN_CAP * 100);
  osOrdered = millis();
  bool ready = false;
  portENTER_CRITICAL(&osMux); if (osState == 4 && !osCancel) { osState = 1; osGo = true; ready = true; } portEXIT_CRITICAL(&osMux);
  if (ready) return true;
  if (osState == 4) return false;                        // is just closing a connection that was not needed
  if (!osStart(1)) { osCode = -103; osState = 3; }       // else it would say "sending" forever
  return true;
}

void doPenalty() {
  ledFlash(Adafruit_NeoPixel::Color(255, 0, 0), 800);
  if (!sendRemote(S.zapType, S.zapPower, S.zapLen * 100)) buzz({800}, true);   // no remote: long buzz
  Serial.println("PENALTY");
}
bool safeword = false;
extern Screen screen; extern bool paused; extern volatile uint16_t wifiDrops; extern volatile uint8_t wifiWhy; bool wifiFirst();
const char* penaltyStatus() {            // why a queued penalty has not fired yet
  if (!penaltyPending) return S.penalty == 0 ? "OFF in settings" : inCooldown() ? "30 s break after a penalty: misses are ignored" : "none queued";
  if (warning) return millis() - warnStart < PENALTY_WARN_MS ? "WARNING running" : "fires once off the toy";
  if (screen == SESSION && paused) return "queued: session is paused";
  return "queued";
}
const char* osResultText() {
  if (osState == 1) return "sending...";
  if (osLastAt == 0) return "nothing sent yet";
  if (osLast >= 200 && osLast < 300) return "accepted by OpenShock";
  switch (osLast) {
    case -101: return "FAILED: no internet (the hotspot has none; use your home WiFi)";
    case -103: return "FAILED: the box is short of memory";
    case -104: return "dropped: the internet was too slow, it would have come too late";
    case -105: return "cancelled in time";
    case 400: return "FAILED: OpenShock refused the request (400)";
    case 401: return "FAILED: API token is wrong or expired (401)";
    case 403: return "FAILED: token has no permission for this shocker (403)";
    case 404: return "FAILED: shocker ID not found on this account (404)";
    case 412: return "FAILED: shocker is paused in OpenShock (412)";
    default: return osLast < 0 ? "FAILED: could not reach OpenShock" : "FAILED: OpenShock error";
  }
}
bool mustBeOff() { return S.zapType == 2 && S.zapPower > SHOCK_ANY_DEPTH; }
void penaltyTick() {
  static uint32_t lastTick = 0; bool stalled = millis() - lastTick > 500; lastTick = millis();
  if (!penaltyPending) { warning = false; osDrop(); return; }
  if (screen == SESSION && paused) { warning = false; osDrop(); return; }   // paused: a pending penalty waits
  if (warning && safeword) { osCancel = true; penaltyPending = 0; warning = false; buzz({60, 60, 60}, true); return; }
  if (inCooldown()) return;
  if (warning && stalled) warning = false;                   // the box was busy and could not see the buttons: the full warning starts again
  if (!warning) { warning = true; warnStart = lastWarnBeep = millis(); beepWarn(); rewardStop(); osPrepare(); return; }
  osPrepare();
  if (millis() - warnStart < PENALTY_WARN_MS || bM.down) return;   // MIDDLE is down: this may become a safeword, wait for it
  if (mustBeOff() && !st.clear()) {                          // stronger shock: only off the toy (see the top of this file); keep reminding
    if (millis() - lastWarnBeep >= 3000) { lastWarnBeep = millis(); beepWarn(); }
    return;
  }
  doPenalty();
  penaltiesThisSession++; lastPenalty = millis();
  penaltyPending = 0; warning = false;
}

// ---------------- LED bar ----------------
uint32_t flashUntil = 0; uint32_t flashCol = 0;
void ledFlash(uint32_t col, uint16_t ms) { flashCol = col; flashUntil = millis() + ms; }
void barShow() {                       // same for the light bar: once a second if nothing changed
  static uint8_t was[NUM_LEDS * 3]; static uint32_t at = 0;
  if (!memcmp(was, bar.getPixels(), sizeof was) && millis() - at < 1000) return;
  memcpy(was, bar.getPixels(), sizeof was); at = millis(); bar.show();
}
void showLeds() {
  bar.setBrightness(map(S.bright, 0, 100, 0, 255));
  if (millis() < flashUntil || warning) {
    uint32_t c = warning ? bar.Color(255, 0, 0) : flashCol;
    bool on = warning ? ((millis() / 250) % 2) : true;
    for (int i = 0; i < NUM_LEDS; i++) bar.setPixelColor(i, on ? c : 0);
    barShow(); return;
  }
  int lit = (min(depth, 100) * NUM_LEDS + 50) / 100;
  int tgt = (S.target * NUM_LEDS + 50) / 100 - 1;          // LED index of the target
  for (int i = 0; i < NUM_LEDS; i++) {
    uint32_t c = 0;
    if (i < lit) c = (depth >= S.target) ? bar.Color(0, 255, 60) : bar.Color(0, 90, 255);
    else if (i == tgt) c = bar.Color(40, 40, 40);          // dim marker at the target
    bar.setPixelColor(i, c);
  }
  barShow();
}

// ---------------- display helpers ----------------
void oledShow() {                      // a picture that did not change is not sent again (12 ms each); once in 5 s anyway, in case of a glitch
  static uint8_t was[512]; static uint32_t at = 0;
  if (!memcmp(was, oled.getBuffer(), sizeof was) && millis() - at < 5000) return;
  memcpy(was, oled.getBuffer(), sizeof was); at = millis(); oled.display();
}
void oledStart() { oled.clearDisplay(); oled.setTextColor(SSD1306_WHITE); oled.setTextSize(1); oled.setCursor(0, 0); }
void rightText(const char* t, int y, int size = 1) {   // right-aligned text, never runs off the edge
  oled.setTextSize(size); oled.setCursor(max(0, 128 - (int)strlen(t) * 6 * size), y); oled.print(t); oled.setTextSize(1);
}
void drawBattery(int x, int y) {
  int lvl = constrain((int)((vbat - 3.3f) / 0.9f * 10), 0, 10);
  oled.drawRect(x, y, 13, 7, SSD1306_WHITE); oled.fillRect(x + 13, y + 2, 2, 3, SSD1306_WHITE);
  oled.fillRect(x + 2, y + 2, lvl, 3, SSD1306_WHITE);
}
void drawDepthBar(int y) {
  oled.drawRect(0, y, 128, 6, SSD1306_WHITE);
  oled.fillRect(1, y + 1, min(depth, 100) * 126 / 100, 4, SSD1306_WHITE);
  int tx = S.target * 126 / 100;
  oled.drawFastVLine(tx, y - 2, 10, SSD1306_WHITE);
}
String mmss(uint32_t ms) { char b[8]; uint32_t s = ms / 1000; snprintf(b, sizeof b, "%02lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60)); return String(b); }

// ---------------- app state ----------------
const char* modeNames[] = {"Freeform", "Repetition", "Endurance", "Pace"};
const char* menuItems[] = {"Freeform", "Reps", "Endurance", "Pace", "Calibrate", "Settings", "Remote", "Test zap", "Player"};
const int MENU_N = 9;

Screen screen = MENU; int menuSel = 0; Mode mode = FREEFORM;

// session data
uint32_t sesStart = 0, pausedAt = 0, pausedTotal = 0; bool paused = false;
int strokes = 0, good = 0, best = 0;
uint32_t holdTotal = 0, holdStart = 0; bool holding = false, breathe = false;
uint32_t beatT0 = 0, lastBeat = 0; int onBeat = 0;
bool success = false; bool stoppedByUser = false;

uint32_t sesEnd = 0;                 // the clock stops here once the session is over
uint32_t sesElapsed() { return (paused ? pausedAt : screen == SESSION ? millis() : sesEnd) - sesStart - pausedTotal; }

uint32_t noSensorUntil = 0;
bool startSession(int mi) {          // int, not Mode: the IDE puts its auto-prototype above the enum
  Mode m = (Mode)mi;
  if (!tofOk) { noSensorUntil = millis() + 2000; buzz({500}, true); return false; }
  if (!S.calibrated) { buzz({500}, true); return false; }              // the menu says "calibrate first!"
  mode = m; screen = SESSION;
  sesStart = millis(); pausedTotal = 0; paused = false;
  strokes = good = best = onBeat = 0; streak = 0; holdTotal = 0; holding = false; breathe = false;
  penaltyPending = 0; penaltiesThisSession = 0; warning = false; success = false;
  beatT0 = millis(); lastBeat = 0;
  sfSearchAgain();
  seenValid = false; st.reset(); buzz({60, 60, 60, 60, 200});
  return true;
}
void endSession(bool ok, bool manual = false) {
  if (holding) { holdTotal += min((uint32_t)(millis() - holdStart), (uint32_t)S.maxHold * 1000); }
  success = ok; stoppedByUser = manual; screen = RESULT; holding = false; sesEnd = millis();
  if (manual || ok) {                                    // Stop, or goal reached: nothing that was still queued may fire later
    if (warning) buzz({60, 60, 60}, true);
    if (manual || warning) osCancel = true;
    penaltyPending = 0; warning = false;
  }
  if (ok) { beepDone(); ledFlash(bar.Color(0, 255, 0), 1500); }
  else if (!manual && mode == REPETITION && S.penalty >= 1) requestPenalty();
  if (ok && !manual && R.mode >= 1) giveReward(min(100, R.power + 20), min((uint32_t)R.len * 300, (uint32_t)15000));   // goal reward
  else rewardStop();
}

void sessionLogic() {
  if (paused) return;
  st.update();
  if (st.ended && st.lastPeak >= min(minStroke, S.target)) {      // a wobble at the tip is not a stroke
    strokes++;
    if (st.lastPeak > best) best = st.lastPeak;
    bool hit = st.lastPeak >= S.target;
    if (mode == PACE) {
      uint32_t period = 60000UL / (S.bpm < 10 ? 10 : S.bpm);
      uint32_t ph = (st.lastPeakT - beatT0) % period;
      bool inTime = (ph < period / 4 || ph > period * 3 / 4);
      if (inTime) onBeat++;
      hit = hit && inTime;
    }
    if (hit) { good++; streak++; if (mode != PACE) beepGood(); ledFlash(bar.Color(0, 255, 0), 150); rewardOnGood(); }
    else { streak = 0; if (S.penalty == 2 && mode != FREEFORM) requestPenalty(); }
  }
  // endurance: time at or past the target, one hold capped at maxHold
  if (mode == ENDURANCE) {
    // The reading wobbles a little. A hold ends only when clearly shallower (6 %) for 0.15 s: otherwise every wobble at the target
    // would start the time limit again and "come up and breathe" would never come.
    static uint32_t lowSince = 0;
    bool deep = depth >= S.target - (holding ? 6 : 0);
    if (deep) lowSince = 0; else if (!lowSince) lowSince = max(1UL, (unsigned long)millis());
    if (holding && !deep && millis() - lowSince < 150) deep = true;
    if (deep && !holding && !breathe) { holding = true; holdStart = millis(); lowSince = 0; }
    if (holding) {
      uint32_t h = millis() - holdStart;
      if (!deep) { holdTotal += h; holding = false; }
      else if (h >= (uint32_t)S.maxHold * 1000) {
        holdTotal += (uint32_t)S.maxHold * 1000; holding = false; breathe = true;
        streak++; rewardOnGood();                            // a full hold counts as a good one
        buzz({150, 100, 150, 100, 150, 100, 600}, true);    // "come up and breathe"
      }
    }
    if (breathe && st.atRest()) breathe = false;           // must come off fully first
    uint32_t tot = holdTotal + (holding ? millis() - holdStart : 0);
    if (tot >= (uint32_t)S.holdGoal * 1000) { holdTotal = tot; holding = false; endSession(true); return; }
  }
  if (mode == REPETITION && good >= S.reps) { endSession(true); return; }
  if (mode == REPETITION && S.limit && sesElapsed() >= (uint32_t)S.limit * 60000UL) { endSession(false); return; }
  if (mode == PACE) {
    uint32_t period = 60000UL / (S.bpm < 10 ? 10 : S.bpm);
    uint32_t n = (millis() - beatT0) / period;
    if (n != lastBeat) { lastBeat = n; buzz({30}, true); }   // the metronome is the mode: beeps even with Sound OFF
  }
}

void drawSession() {
  oledStart();
  oled.print(!tofOk ? "SENSOR LOST" : paused ? "PAUSED" : modeNames[mode]);
  rightText(mmss(sesElapsed()).c_str(), 0);
  oled.setTextSize(2); oled.setCursor(0, 10);
  switch (mode) {
    case FREEFORM:   oled.printf("%d", strokes); oled.setTextSize(1); oled.setCursor(64, 10); oled.printf("good %d", good); oled.setCursor(64, 18); oled.printf("best %d%%", min(best, 100)); break;
    case REPETITION: oled.printf("%d/%d", good, S.reps); oled.setTextSize(1); oled.setCursor(84, 10); oled.printf("%d%%", min(depth, 100)); oled.setCursor(84, 18); oled.printf("tot %d", strokes); break;
    case ENDURANCE: {
      uint32_t tot = holdTotal + (holding ? millis() - holdStart : 0);
      oled.printf("%lu", (unsigned long)(tot / 1000)); oled.setTextSize(1); oled.setCursor(64, 10); oled.printf("of %ds", S.holdGoal);
      oled.setCursor(64, 18); if (breathe) oled.print("BREATHE"); else if (holding) oled.printf("hold %lu", (unsigned long)((millis() - holdStart) / 1000));
      break; }
    case PACE:       oled.printf("%d/%d", onBeat, strokes); oled.setTextSize(1); oled.setCursor(84, 10); oled.printf("%dbpm", S.bpm); oled.setCursor(84, 18); oled.print("on beat"); break;
  }
  oled.setTextSize(1);
  drawDepthBar(26);
  if (warning) { oled.fillRect(0, 0, 128, 9, SSD1306_BLACK); oled.setCursor(0, 0); oled.print(millis() - warnStart < PENALTY_WARN_MS ? "!! PENALTY COMING" : "!! COME OFF NOW"); }
  oledShow();
}

void drawResult() {
  oledStart();
  oled.print(success && !stoppedByUser ? "DONE! " : stoppedByUser ? "STOPPED " : "TIME UP "); oled.print(modeNames[mode]);
  oled.setCursor(0, 11);
  if (mode == ENDURANCE) oled.printf("held %lus in %s", (unsigned long)(holdTotal / 1000), mmss(sesElapsed()).c_str());
  else oled.printf("good %d / %d strokes", good, strokes);
  oled.setCursor(0, 22);
  if (mode == PACE) oled.printf("on beat %d  best %d%%", onBeat, min(best, 100));
  else oled.printf("best %d%%  %s", min(best, 100), mmss(sesElapsed()).c_str());
  oledShow();
}

void drawMenu() {
  oledStart();
  oled.print(millis() < noSensorUntil || !tofOk ? "SENSOR MISSING" : (batPresent() && vbat < VBAT_LOW) ? "LOW BATTERY" : !S.calibrated ? "calibrate first!" : "Player:");
  if (tofOk && S.calibrated && !(batPresent() && vbat < VBAT_LOW)) { oled.print(" "); oled.print(playerName[who]); }
  drawBattery(112, 0);
  const char* t = menuItems[menuSel];
  int w = strlen(t) * 12;                          // size-2 width; all items fit between the arrows
  oled.setCursor(0, 16); oled.print("<"); oled.setCursor(122, 16); oled.print(">");
  oled.setTextSize(2); oled.setCursor((128 - w) / 2, 12); oled.print(t); oled.setTextSize(1);
  oledShow();
}

// ---------------- calibration ----------------
int calStep = 0, lastSec = -1; uint32_t calT = 0; uint32_t calSum = 0; int calN = 0;
int calTip = 0, calBase = 0;     // new values; S is only changed when calibration succeeds
// steps: 0 show "tip" prompt, 1 countdown+sample tip, 2 "base" prompt, 3 sample base, 4 done/err
int calMeasure() {   // returns averaged mm after sampling, or -1 while running
  static uint32_t seen = 0;
  if (distF > 0 && sampleN != seen) { calSum += (uint32_t)distF; calN++; }
  seen = sampleN;
  if (millis() - calT > 4000) {                             // 3 s countdown, then 1 s sampling
    if (calN < 8) return -2;                             // of about 28 real measurements in that second
    return calSum / calN;
  }
  if (millis() - calT < 3000) { calSum = 0; calN = 0; }      // only keep the last second
  return -1;
}
void calNext() {                    // MIDDLE on the box, or the button on the phone
  if (calStep == 0 || calStep == 2) { calStep++; calT = millis(); calSum = 0; calN = 0; lastSec = -1; buzz({30}); }
  else if (calStep >= 4) screen = MENU;
}
void calibLogic() {
  if (bM.held()) { screen = MENU; return; }
  if (bM.pressed()) calNext();
  if (calStep == 1 || calStep == 3) {
    int sec = (millis() - calT) / 1000;
    if (sec != lastSec && sec < 3) { lastSec = sec; buzz({30}); }
    int r = calMeasure();
    if (r == -2) { calStep = 6; buzz({500}, true); }
    else if (r > 0) {
      if (calStep == 1) { calTip = r; calStep = 2; buzz({80}); }
      else { calBase = r; buzz({80, 60, 200});
        if (calTip - calBase >= 30) { S.dTip = calTip; S.dBase = calBase; S.calibrated = 1; saveSettings(); calStep = 4; }
        else calStep = 5; }
    }
  }
}
void drawCalib() {
  oledStart();
  int mm = (int)distF;
  switch (calStep) {
    case 0: oled.printf("%s 1/2\n", playerName[who]); oled.println("Lips touching the TIP"); oled.print("press MIDDLE  "); break;
    case 2: oled.printf("%s 2/2\n", playerName[who]); oled.println("Take it to your FULL"); oled.print("depth, press MIDDLE "); break;
    case 1: case 3: { int left = 3 - (int)((millis() - calT) / 1000);
      oled.println(calStep == 1 ? "TIP: hold still..." : "DEPTH: hold still...");
      if (left > 0) { oled.setTextSize(2); oled.print(left); } else oled.print("measuring"); break; }
    case 4: oled.println("Calibrated!"); oled.printf("tip %dmm base %dmm\n", S.dTip, S.dBase); if (!canSave()) { oled.print("LOW BAT: not saved"); break; } oled.print("MIDDLE = menu"); break;
    case 6: oled.println("Calibration failed"); oled.println("sensor saw nothing"); oled.print("MIDDLE = menu"); break;
    case 5: oled.println("Calibration failed"); oled.println("need 3cm+ difference"); oled.print("MIDDLE = menu"); break;
  }
  if (calStep == 0 || calStep == 2) { oled.setCursor(0, 24); oled.printf("now: %d mm", mm); }
  oledShow();
}

// ---------------- settings ----------------
struct Item { const char* key; const char* name; uint8_t* v; int lo, hi, step; const char* unit; };
Item items[] = {
  {"target", "Target depth", &S.target,   20, 100, 5, "%"},
  {"minSt", "Ignore under", &minStroke, 15, 60, 5, "%"},
  {"reps", "Reps goal",    &S.reps,      1, 200, 1, ""},
  {"limit", "Rep limit",    &S.limit,     0,  30, 1, "min"},
  {"holdGoal", "Hold goal",    &S.holdGoal,  5, 255, 5, "s"},
  {"maxHold", "Max 1 hold",   &S.maxHold,   2,  20, 1, "s"},
  {"bpm", "Pace",         &S.bpm,      10, 120, 2, "bpm"},
  {"bright", "LED bright",   &S.bright,    5, 100, 5, "%"},
  {"sound", "Sound",        &S.sound,     0,   1, 1, ""},
  {"penalty", "Penalty",      &S.penalty,   0,   2, 1, ""},
  {"zapType", "Zap type",     &S.zapType,   0,   2, 1, ""},
  {"zapPower", "Zap power",    &S.zapPower,  1, ZAP_POWER_CAP, 1, ""},
  {"zapLen", "Zap length",   &S.zapLen,    3, ZAP_LEN_CAP, 1, "00ms"},
  {"rwMode", "Reward",       &R.mode,      0,   3, 1, ""},
  {"rwEvery", "Reward every", &R.every,     2,  20, 1, ""},
  {"rwPower", "Reward power", &R.power,     5, REWARD_POWER_CAP, 5, "%"},
  {"rwLen", "Reward len",   &R.len,       3, REWARD_LEN_CAP, 1, "00ms"},
  {"outX", "xToys",        &outX,        0,   1, 1, ""},
  {"outI", "Intiface",     &outI,        0,   1, 1, ""},
  {"direct", "Direct toy",   &direct,      0, DIRECT_MAX, 1, ""},
  {"rwSig", "Toy signal",   &lsSig,       0,  20, 1, "00ms"},
};
const int ITEMS_N = sizeof(items) / sizeof(items[0]);
int setSel = 0; bool editing = false;

void settingsLogic() {
  if (bM.held()) { if (saveSettings()) { buzz({30, 40, 30}); if (direct != directBoot) { toyStopWait(); ESP.restart(); } } else buzz({500}, true); screen = MENU; return; }
  if (bM.pressed()) { editing = !editing; buzz({20}); }
  Item& it = items[setSel];
  if (editing) {
    if (bL.repeat()) *it.v = max(it.lo, (int)*it.v - it.step);
    if (bR.repeat()) *it.v = min(it.hi, (int)*it.v + it.step);
  } else {
    if (bL.pressed()) setSel = (setSel + ITEMS_N - 1) % ITEMS_N;
    if (bR.pressed()) setSel = (setSel + 1) % ITEMS_N;
  }
}
void drawSettings() {
  oledStart();
  oled.printf("SET %d/%d", setSel + 1, ITEMS_N);
  rightText("hold=save", 0);
  Item& it = items[setSel];
  char val[14];
  if (it.v == &S.sound) snprintf(val, sizeof val, "%s", *it.v ? "ON" : "OFF");
  else if (it.v == &S.penalty) snprintf(val, sizeof val, "%s", *it.v == 0 ? "OFF" : *it.v == 1 ? "FAIL" : "MISS");
  else if (it.v == &S.zapType) snprintf(val, sizeof val, "%s", zapTypeNames[*it.v]);
  else if (it.v == &outX || it.v == &outI) snprintf(val, sizeof val, "%s", *it.v ? "ON" : "OFF");
  else if (it.v == &direct) snprintf(val, sizeof val, "%s", *it.v == 0 ? "NONE" : *it.v == 1 ? "LOVESP" : "SATISF");
  else if (it.v == &R.mode) snprintf(val, sizeof val, "%s", *it.v == 0 ? "OFF" : *it.v == 1 ? "EACH" : *it.v == 2 ? "STREAK" : "GOAL");
  else snprintf(val, sizeof val, "%d%s", *it.v, it.unit);
  oled.setCursor(0, 13); oled.print(it.name);
  int room = 128 - (int)strlen(it.name) * 6 - 4;   // space right of the name
  bool big = (int)strlen(val) * 12 <= room;
  rightText(val, big ? 9 : 13, big ? 2 : 1);
  if (editing) { int vw = strlen(val) * 6 * (big ? 2 : 1); oled.drawFastHLine(128 - vw, big ? 24 : 21, vw, SSD1306_WHITE); }
  oled.setCursor(0, 25); oled.print(editing ? "<   -   edit   +   >" : "<  move  MID=edit  >");
  oledShow();
}


// ---------------- phone remote (web app) ----------------
// On your WiFi:  http://depthtrainer.local  (or the IP shown under Remote)
// No WiFi set yet: Menu > Remote starts a hotspot "DepthTrainer" (password = device password shown there),
// then open http://192.168.4.1 to enter WiFi + OpenShock details.
// Phone browsers open spare connections that send nothing; the stock server waits 5 s on each and ignores
// everybody else meanwhile. This one drops a silent connection after 400 ms if somebody else is waiting, else after 3 s:
// browsers do not repeat an upload whose connection was dropped.
class QuickWeb : public WebServer {
 public:
  QuickWeb(int port) : WebServer(port) {}
  void service() {
    for (int i = 0; i < 4; i++) {
      handleClient();
      if (_currentStatus == HC_NONE) continue;
      if (_currentStatus == HC_WAIT_READ && millis() - _statusChange > (_server.hasClient() ? 400u : 3000u) && !client().available()) { client().stop(); _currentStatus = HC_NONE; continue; }
      break;
    }
  }
};
QuickWeb web(80);
bool apMode = false, webStarted = false;
bool webAuth() {
  if (web.authenticate(WEB_USER, cfgPin.c_str())) return true;
  web.requestAuthentication(BASIC_AUTH, "DepthTrainer"); return false;
}
void used();
bool webCmdOk() {                       // password + same-page header
  if (!webAuth()) return false;
  if (web.header("X-DT") != "1") { web.send(403, "text/plain", "forbidden"); return false; }
  used(); return true;
}
#define AP_SSID "DepthTrainer"
// Every page and command needs the device password (HTTP basic auth, user "admin").
// Commands also need the header X-DT: 1, which other web sites cannot send (blocks drive-by requests).

// The page itself is app.html, packed into page.h (10 KB instead of 26). The phone keeps a copy and only asks if it is still the same.
#include "page.h"
void webPage() {
  if (!webAuth()) return;
  web.sendHeader("ETag", PAGE_TAG); web.sendHeader("Cache-Control", "no-cache");
  if (web.header("If-None-Match") == PAGE_TAG) { web.send(304); return; }
  web.sendHeader("Content-Encoding", "gzip"); web.send_P(200, "text/html", (PGM_P)PAGE_GZ, sizeof PAGE_GZ);
}

const char* screenName() {
  switch (screen) { case SESSION: return "session"; case RESULT: return "result"; case CALIB: return "calib"; case SETTINGS: return "settings"; case REMOTE: return "remote"; default: return "menu"; }
}
String jstr(const String& v) {           // text inside JSON quotes
  String o; for (unsigned k = 0; k < v.length(); k++) { char c = v[k]; if (c == '"' || c == '\\') o += '\\'; if ((uint8_t)c >= 32) o += c; } return o;
}
const char* lastRestart() {
  switch (esp_reset_reason()) {
    case ESP_RST_PANIC: return "crash";
    case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: return "the program was stuck";
    case ESP_RST_BROWNOUT: return "power dip";
    default: return "";
  }
}
int warnLeft() { return warning ? max(0, PENALTY_WARN_MS - (int)(millis() - warnStart)) : 0; }
int coolLeft() { return inCooldown() ? (int)((PENALTY_COOLDOWN - (millis() - lastPenalty)) / 1000 + 1) : 0; }
int stateJson(char* b, size_t size) {
  uint32_t hold = holdTotal + (holding ? millis() - holdStart : 0);
  return snprintf(b, size,
    "{\"screen\":\"%s\",\"mode\":%d,\"depth\":%d,\"strokes\":%d,\"good\":%d,\"best\":%d,\"onBeat\":%d,\"elapsed\":%lu,"
    "\"hold\":%lu,\"breathe\":%d,\"paused\":%d,\"warning\":%d,\"target\":%d,\"reps\":%d,\"holdGoal\":%d,\"bpm\":%d,"
    "\"calibrated\":%d,\"zap\":%d,\"ox\":%d,\"oi\":%d,\"od\":%d,\"pen\":\"%s\",\"os\":\"%s\",\"osc\":%d,\"rdy\":%d,\"be\":%d,\"lp\":%d,\"sb\":%d,\"so\":%d,\"cs\":%d,\"cl\":%d,\"mm\":%d,\"tp\":%d,\"bs\":%d,\"cv\":%d,\"rv\":%u,\"wl\":%d,\"cd\":%d,\"rwo\":%d,\"win\":%d,\"stp\":%d,\"wd\":%u,\"wr\":%u,\"ti\":%u,\"ta\":%u,\"dn\":%u,\"df\":%u,\"lk\":%u,\"vbat\":%.2f,\"mem\":%u,\"rs\":%d}",
    screenName(), (int)mode, depth, strokes, good, best, onBeat,
    (unsigned long)((screen == SESSION || screen == RESULT) ? sesElapsed() : 0), (unsigned long)hold,
    breathe, paused, warning, S.target, S.reps, S.holdGoal, S.bpm, S.calibrated, osState, xStatus(), iStatus(), dStatus(), penaltyStatus(), osResultText(), osLast, remoteReady(), lsErr, wifiLow, (int)sfBat, tofOk,
    screen == CALIB ? calStep : -1, max(0, 3 - (int)((millis() - calT) / 1000)), screen == CALIB ? (int)distF : -1, S.dTip, S.dBase, canSave(),
    setRev, warnLeft(), coolLeft(),
    rewardOn(), success, stoppedByUser, wifiDrops, wifiWhy, sfEvery, sfAsked, deafN, deafFix, sfRhythm,
    vbat, (unsigned)(ESP.getMinFreeHeap() / 1024), WiFi.status() == WL_CONNECTED ? (int)WiFi.RSSI() : 0);
}
void webState() { char b[1300]; stateJson(b, sizeof b); web.send(200, "application/json", b); }
// ---- live data ----
// The page opens /live once and keeps it open; the box then sends by itself (Server-Sent Events): 12 short messages a second
// while something is going on, else only when something changed. Nothing here ever waits for a phone: if it cannot take the
// next message, that one is skipped, because newer data follows anyway. After 6 s without progress the connection is dropped.
#define LIVE_MAX 3
struct Live { NetworkClient c; bool on = false, full = false; uint32_t since = 0, okAt = 0; } live[LIVE_MAX];
bool liveOpen() { for (Live& l : live) if (l.on) return true; return false; }
static void liveDrop(Live& l) { l.on = false; l.c.stop(); }
static bool liveSend(Live& l, const char* b, size_t n) {
  int fd = l.c.fd(); char x;
  if (fd < 0) { liveDrop(l); return false; }
  int k = recv(fd, &x, 1, MSG_PEEK | MSG_DONTWAIT);
  if (k == 0 || (k < 0 && errno != EAGAIN && errno != EWOULDBLOCK)) { liveDrop(l); return false; }     // the page was closed
  fd_set w; FD_ZERO(&w); FD_SET(fd, &w); timeval t = {0, 0};
  if (select(fd + 1, NULL, &w, NULL, &t) <= 0) { if (millis() - l.okAt > 6000) liveDrop(l); return false; }
  if (send(fd, b, n, MSG_DONTWAIT) != (int)n) { liveDrop(l); return false; }                            // half a message is worse than none
  l.okAt = millis(); return true;
}
void webLive() {
  if (!webAuth()) return;
  Live* p = &live[0];
  for (Live& l : live) { if (!l.on) { p = &l; break; } if ((int32_t)(l.since - p->since) < 0) p = &l; }    // a free place, else the oldest one
  if (p->on) liveDrop(*p);
  p->c = web.client(); p->on = true; p->full = true; p->since = p->okAt = millis();
  p->c.print("HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nCache-Control: no-store\r\nConnection: keep-alive\r\n\r\nretry: 1000\n\n");
}
void liveTick() {
  static uint32_t fastAt = 0, fullAt = 0, sentAt = 0; static uint32_t lastSum = 0; static char b[1320];
  if (!liveOpen()) return;
  uint32_t now = millis(); bool fresh = false; for (Live& l : live) if (l.on && l.full) fresh = true;
  bool busy = screen == SESSION || screen == CALIB || warning || rewardOn() || osState == 1;
  static uint32_t lastKey = 0;                                          // a new screen, mode, warning or setting goes out complete and at once
  uint32_t key = screen | mode << 4 | warning << 8 | dStatus() << 12 | (uint32_t)setRev << 16; bool news = key != lastKey;
  if (fresh || news || now - fullAt >= 250) {                                   // everything, if anything changed
    fullAt = now; memcpy(b, "data: ", 6); int n = 6 + stateJson(b + 6, sizeof b - 10); if (n > (int)sizeof b - 4) return;
    b[n] = '\n'; b[n + 1] = '\n'; b[n + 2] = 0;
    char* e = strstr(b, "\"vbat\""); uint32_t sum = 2166136261u; for (char* p = b; p < e; p++) sum = (sum ^ (uint8_t)*p) * 16777619u;
    bool all = news || (busy ? now - sentAt >= 1000 : sum != lastSum || now - sentAt >= 2000);
    bool sent = false; for (Live& l : live) if (l.on && (all || l.full)) if (liveSend(l, b, n + 2)) { l.full = false; sent = true; }
    if (all && sent) { sentAt = fastAt = now; lastSum = sum; lastKey = key; return; }
  }
  if (busy && now - fastAt >= 80) {
    fastAt = now; uint32_t hold = holdTotal + (holding ? now - holdStart : 0);
    int n = snprintf(b, sizeof b, "data: {\"screen\":\"%s\",\"depth\":%d,\"strokes\":%d,\"good\":%d,\"best\":%d,\"onBeat\":%d,\"elapsed\":%lu,\"hold\":%lu,\"breathe\":%d,\"paused\":%d,"
      "\"warning\":%d,\"wl\":%d,\"cd\":%d,\"rwo\":%d,\"cs\":%d,\"cl\":%d,\"mm\":%d}\n\n",
      screenName(), depth, strokes, good, best, onBeat, (unsigned long)((screen == SESSION || screen == RESULT) ? sesElapsed() : 0), (unsigned long)hold, breathe, paused,
      warning, warnLeft(), coolLeft(), rewardOn(), screen == CALIB ? calStep : -1, max(0, 3 - (int)((now - calT) / 1000)), (int)distF);
    for (Live& l : live) if (l.on && !l.full) liveSend(l, b, n);
  }
}
void webSettingsGet() {
  String j = "{";
  for (int i = 0; i < ITEMS_N; i++) {
    j += "\""; j += items[i].key; j += "\":"; j += *items[i].v; j += ",";
  }
  j += "\"ssid\":\""; j += jstr(cfgSsid);
  j += "\",\"toy\":\""; j += jstr(cfgToy); j += "\",\"sid\":\""; j += jstr(cfgShocker); j += "\",\"remote\":"; j += remoteReady() ? "true" : "false"; j += ",\"who\":" + String(who) + ",\"rv\":" + String(setRev) + ",\"names\":["; for (int i = 0; i < PLAYERS; i++) { j += i ? ",\"" : "\""; j += playerName[i]; j += "\""; }
  j += "],\"fw\":\"" FW_VERSION "\",\"rr\":\""; j += lastRestart(); j += "\"}";
  web.send(200, "application/json", j);
}
void webSettingsPost() {
  for (int i = 0; i < ITEMS_N; i++) if (web.hasArg(items[i].key)) {
    int v = web.arg(items[i].key).toInt();
    *items[i].v = constrain(v, items[i].lo, items[i].hi);
  }
  bool ok = saveSettings();
  if (ok && direct != directBoot && screen != SESSION) {                // the radio is set up for one kind of toy at the start
    web.send(200, "text/plain", "Saved. Restarting for the new direct toy, back in about 15 s"); delay(300); toyStopWait(); ESP.restart();
  }
  web.send(200, "text/plain", ok ? (direct != directBoot ? "Saved. The new direct toy works after the next restart" : "Saved") : "Applied, but NOT saved: battery too low");
}
void webConfigPost() {
  if (screen == SESSION || warning || penaltyPending) { web.send(409, "text/plain", "Not saved: this restarts the box. Stop the session first"); return; }
  if (web.hasArg("pin") && web.arg("pin").length()) {
    if (web.arg("pin").length() < 8 || web.arg("pin").length() > 32) { web.send(400, "text/plain", "Device password: 8 to 32 characters"); return; }
  }
  String tok = web.arg("tok"), sid = web.arg("sid"); tok.trim(); sid.trim();
  if (sid.length() && sid.length() != 36) { web.send(400, "text/plain", "Nothing saved: the shocker ID must be the full 36-character ID from OpenShock"); return; }
  if (!canSave()) { web.send(409, "text/plain", "Not saved: battery too low"); return; }
  if (web.hasArg("pin") && web.arg("pin").length()) { cfgPin = web.arg("pin"); prefs.putString("pin", cfgPin); }
  if (web.hasArg("ssid") && web.arg("ssid").length() && web.arg("ssid").length() < 33) { cfgSsid = web.arg("ssid"); prefs.putString("ssid", cfgSsid); }
  if (web.hasArg("pass") && web.arg("pass").length() && web.arg("pass").length() < 65) { cfgPass = web.arg("pass"); prefs.putString("pass", cfgPass); }
  if (tok.length() && tok.length() < 120) { cfgToken = tok; prefs.putString("tok", cfgToken); }
  if (sid.length() == 36) { cfgShocker = sid; prefs.putString("sid", cfgShocker); }
  if (web.hasArg("xid") && web.arg("xid").length()) {
    String x = web.arg("xid"); x.trim(); int k = x.lastIndexOf('/'); if (k >= 0) x = x.substring(k + 1);   // a pasted full link works too
    k = x.indexOf('?'); if (k >= 0) x = x.substring(0, k);
    bool good = x.length() >= 6 && x.length() <= 64; for (unsigned i = 0; i < x.length(); i++) if (!isalnum(x[i]) && x[i] != '-' && x[i] != '_') good = false;
    if (good) { cfgX = x; prefs.putString("xid", cfgX); }
  }
  if (web.hasArg("toy") && web.arg("toy").length() < 40) { cfgToy = web.arg("toy"); cfgToy.trim(); prefs.putString("toy", cfgToy); }
  web.send(200, "text/plain", "saved");
  delay(400); toyStopWait(); ESP.restart();
}
void webCmd() {
  String c = web.arg("c");
  if (c == "start") {
    if (!tofOk) { web.send(200, "text/plain", "Sensor missing - check its wiring"); return; }
    if (!S.calibrated) { web.send(200, "text/plain", "Calibrate first"); return; }
    if (screen == MENU || screen == RESULT) { penaltyPending = 0; startSession(constrain(web.arg("m").toInt(), 0, 3)); }
  }
  else if (c == "stop") {
    rewardStop(); osCancel = true;                          // Stop always ends a reward at once, and a zap that is still on its way out
    if (warning) { safeword = true; }                       // Stop during a warning = safeword
    if (screen == SESSION) endSession(mode == FREEFORM, true);
    else penaltyPending = warning ? penaltyPending : 0;     // the page repeats Stop if it hears nothing: the second one must not close the result
  }
  else if (c == "done") { if (screen == RESULT && !warning) { screen = MENU; penaltyPending = 0; } }
  else if (c == "pause" && screen == SESSION) {
    paused = !paused;
    if (paused) { pausedAt = millis(); if (holding) { uint32_t h = millis() - holdStart, cap = (uint32_t)S.maxHold * 1000; holdTotal += (h < cap ? h : cap); holding = false; } }
    else pausedTotal += millis() - pausedAt;
  }
  else if (c == "penalty") {
    if (S.penalty == 0) { web.send(200, "text/plain", "Penalty is OFF in the settings"); return; }
    if (screen != SESSION && screen != RESULT) { web.send(200, "text/plain", "No session running"); return; }
    if (penaltiesThisSession >= PENALTY_MAX) { web.send(200, "text/plain", "Penalty limit for this session reached"); return; }
    if (inCooldown()) { web.send(200, "text/plain", "Too soon after the last one. Try again in " + String((PENALTY_COOLDOWN - (millis() - lastPenalty)) / 1000 + 1) + " s"); return; }
    requestPenalty();
  }
  else if (c == "cal") {                                  // start, or start again
    if (!tofOk) { web.send(200, "text/plain", "The sensor does not answer"); return; }
    if (screen == SESSION || warning || penaltyPending) { web.send(200, "text/plain", "Stop the session first"); return; }
    rewardStop(); screen = CALIB; calStep = 0; buzz({30});
  }
  else if (c == "calnext") { if (screen == CALIB) calNext(); }
  else if (c == "calstop") { if (screen == CALIB) screen = MENU; }
  else if (c == "who") {
    if (screen == SESSION || warning || penaltyPending) { web.send(200, "text/plain", "Stop the session first"); return; }
    int n = web.arg("m").toInt(); if (n < 0 || n >= PLAYERS) { web.send(400, "text/plain", "No such player"); return; }
    rewardStop(); screen = MENU; editing = false; setPlayer(n);
  }
  else if (c == "mercy") {                                // let this one go, the session goes on
    osCancel = true; if (warning) safeword = true; else penaltyPending = 0;
  }
  else if (c == "reward") {
    if (screen != SESSION) { web.send(200, "text/plain", "No session running"); return; }
    if (warning || penaltyPending) { web.send(200, "text/plain", "Not during a penalty warning"); return; }
    if (!anyOutputReady()) { web.send(200, "text/plain", sfSearchAgain() ? "The toy is not connected. Searching for it now" : "No toy is ready. See Connect"); return; }
    giveReward(R.power, (uint32_t)R.len * 100);
  }
  else if (c == "beep") buzz({100, 80, 100}, true);
  else if (c == "test") {                                 // vibrate only
    if (!remoteReady()) { web.send(200, "text/plain", "OpenShock is not set up: WiFi name, API token and shocker ID are all needed"); return; }
    if (WiFi.status() != WL_CONNECTED) { web.send(200, "text/plain", "No internet. The hotspot has none: connect the trainer to your home WiFi, then open http://depthtrainer.local"); return; }
    if (!sendRemote(0, 10, 300)) { web.send(200, "text/plain", "Still sending the last one, try again"); return; }
  }
  else if (c == "sfpair") {
    if (directBoot != 2) { web.send(200, "text/plain", "Choose Satisfyer as reward toy first"); return; }
    if (screen == SESSION || warning || penaltyPending) { web.send(200, "text/plain", "Stop the session first"); return; }
    rewardStop(); sfPair = true;
  }
  else if (c == "sfsearch") { if (!sfSearchAgain() && !sfReady()) { web.send(200, "text/plain", "No Satisfyer is paired yet"); return; } }
  else if (c == "rtest" && !anyOutputReady()) { web.send(200, "text/plain", sfSearchAgain() ? "The toy is not connected. Searching for it now" : "No toy is ready yet. See Connect"); return; }
  else if (c == "rtest") giveReward(50, 2000);                      // 2 s, medium
  web.send(200, "text/plain", "ok");
}
// ---------------- reward outputs over the network: Intiface and xToys ----------------
// Each has its own socket in its own task, so a slow or missing phone never freezes the screen or holds up the other one.
// Rules for both: a level is only sent while a reward runs; after any (re)connection the first thing sent is 0;
// a stop that could not be sent is tried again until it is out, and then repeated twice.
struct NetOut {
  WebSocketsClient ws; volatile bool server = false; volatile int idx = -1;      // idx: Intiface device number; xToys uses 0
  volatile int want = 0; volatile bool dirty = false;
  bool ready() { return server && idx >= 0; }
  void set(int pct) { if (pct > 0 && !ready()) return; want = pct; dirty = true; }
  void lost() { server = false; idx = -1; want = 0; }
};
NetOut inti, xto;
volatile uint32_t xAck = 0; volatile bool xToy = false;   // last answer from the xToys script, and whether it has a toy
uint32_t rewardUntil = 0;  uint32_t toyPingMs = 0;
extern volatile bool xPause;
int xStatus() { return !outX ? 0 : xPause ? 6 : cfgX.length() == 0 ? 1 : !xto.server ? 2 : !xAck || millis() - xAck > 45000 ? 3 : xToy ? 5 : 4; }
int iStatus() { return !outI ? 0 : cfgToy.length() == 0 ? 1 : !inti.server ? 2 : inti.idx < 0 ? 3 : 4; }
bool lsOn() { return directBoot == 1 && direct == 1; }
bool sfReady();
bool anyOutputReady() { return (outX && xto.ready()) || (outI && inti.ready()) || lsOn() || sfReady(); }
static int jsonInt(const String& m, const char* key, int from = 0) {   // first "key":<int> at or after from
  int i = m.indexOf(key, from); if (i < 0) return -1;
  i = m.indexOf(':', i); if (i < 0) return -1;
  return m.substring(i + 1).toInt();
}
// Intiface Central on the phone (Buttplug protocol v3): server on, "listen on all interfaces", the toy is paired there.
// If the link drops, Intiface stops the toy itself.
void intiEvent(WStype_t t, uint8_t* p, size_t l) {
  if (t == WStype_CONNECTED) {
    inti.lost();
    inti.ws.sendTXT("[{\"RequestServerInfo\":{\"Id\":1,\"ClientName\":\"DepthTrainer\",\"MessageVersion\":3}}]");
  } else if (t == WStype_DISCONNECTED) {
    inti.lost();
  } else if (t == WStype_TEXT) {
    String m((const char*)p, l);
    if (m.indexOf("\"ServerInfo\"") >= 0) {
      inti.server = true; int pt = jsonInt(m, "\"MaxPingTime\""); toyPingMs = pt > 0 ? pt : 0;
      inti.ws.sendTXT("[{\"RequestDeviceList\":{\"Id\":2}}]");
    } else if (m.indexOf("\"DeviceList\"") >= 0 || m.indexOf("\"DeviceAdded\"") >= 0) {
      int k = m.indexOf("\"DeviceIndex\""); if (k >= 0 && inti.idx < 0) { inti.want = 0; inti.dirty = true; inti.idx = jsonInt(m, "\"DeviceIndex\""); }
    } else if (m.indexOf("\"DeviceRemoved\"") >= 0) {
      if (jsonInt(m, "\"DeviceIndex\"") == inti.idx) { inti.idx = -1; inti.want = 0; }
    }
  }
}
// xToys: the public script "VisualStimEdger" listens to the account's Private Webhook for {"action":"setintensity","intensity":0..100}
// (all lowercase) and answers getToys with its list of toys. The server says OK even when no script runs, so only that answer counts.
void xtoEvent(WStype_t t, uint8_t* p, size_t l) {
  if (t == WStype_CONNECTED) { xto.want = 0; xto.dirty = true; xto.idx = 0; xto.server = true; }
  else if (t == WStype_DISCONNECTED) { xto.lost(); xAck = 0; }
  else if (t == WStype_TEXT) {
    String m((const char*)p, l); int k = m.indexOf("\"toys\"");
    if (k >= 0) { int a = m.indexOf('[', k); xToy = a >= 0 && m.indexOf(']', a) > a + 1; xAck = max(1UL, (unsigned long)millis()); }
  }
}
// safety net in every output: a reward that should have ended 1 s ago means the main program hangs
bool rewardOn() { return rewardUntil != 0; }
bool rewardOverdue() { uint32_t u = rewardUntil; return u && (int32_t)(millis() - u) > 1000; }
// The secure connection to xToys takes about 45 KB for as long as it is open, its task another 14. Next to a Satisfyer that can leave
// too little for WiFi itself, which then goes deaf. So xToys is paused if memory gets short, and a task that is not needed ends.
volatile bool xPause = false, intiRun = false, xtoRun = false;
static bool netWanted(bool isX) { return isX ? outX && cfgX.length() && !xPause : outI && cfgToy.length(); }
static void netOutTask(NetOut& o, bool isX) {
  bool open = false; uint32_t lastPing = 0, id = 10, zeroAt = 0; int zeroLeft = 0;
  o.ws.onEvent(isX ? xtoEvent : intiEvent);
  for (;;) {
    bool home = WiFi.status() == WL_CONNECTED, net = home || (apMode && !isX);          // the hotspot has no internet for xToys
    bool on = netWanted(isX);
    if (!on && !open) return;
    if (on && !open && net) {
      open = true; lastPing = 0; o.lost();
      if (isX) {
        String path = "/" + cfgX;
        o.ws.beginSSL("webhook.xtoys.app", 443, path.c_str(), "", ""); o.ws.setExtraHeaders("Origin: https://xtoys.app"); o.ws.enableHeartbeat(20000, 5000, 2); o.ws.setReconnectInterval(3000);
      } else {
        String host = cfgToy; uint16_t port = 12345; toyPingMs = 0;
        int c = host.indexOf(':'); if (c > 0) { port = host.substring(c + 1).toInt(); host = host.substring(0, c); }
        o.ws.begin(host.c_str(), port, "/"); o.ws.disableHeartbeat(); o.ws.setReconnectInterval(5000);
      }
    }
    if (o.want > 0 && rewardOverdue()) o.set(0);
    if (open && !on && o.want > 0) o.set(0);                          // switched off during a reward: stop first
    if (open && !on && !o.dirty && !zeroLeft) { o.ws.disconnect(); o.lost(); open = false; }
    if (open && !on && !o.ready()) { o.ws.disconnect(); o.lost(); o.dirty = false; zeroLeft = 0; open = false; }
    if (open && net) {
      o.ws.loop();
      if (zeroLeft && o.want == 0 && !o.dirty && millis() - zeroAt > 400) { zeroLeft--; zeroAt = millis(); o.dirty = true; }   // repeat "stop" twice
      if (o.dirty && o.ready()) {
        char b[160]; o.dirty = false; int w = constrain((int)o.want, 0, REWARD_POWER_CAP);
        if (isX) snprintf(b, sizeof b, "{\"action\":\"setintensity\",\"intensity\":%d}", w);
        else snprintf(b, sizeof b, "[{\"ScalarCmd\":{\"Id\":%lu,\"DeviceIndex\":%d,\"Scalars\":[{\"Index\":0,\"Scalar\":%.2f,\"ActuatorType\":\"Vibrate\"}]}}]",
                 (unsigned long)id++, (int)o.idx, w / 100.0f);
        if (!o.ws.sendTXT(b)) o.dirty = true;                         // not sent: try again, never lose a stop
        else { zeroAt = millis(); if (w > 0) zeroLeft = 2; }
      }
      if (isX && o.ready() && o.want == 0 && !zeroLeft && (!lastPing || millis() - lastPing > 15000)) {   // is the script there?
        o.ws.sendTXT("{\"action\":\"getToys\"}"); lastPing = max(1UL, (unsigned long)millis());
      }
      if (!isX && o.server && toyPingMs && millis() - lastPing > toyPingMs / 2) {
        char b[48]; snprintf(b, sizeof b, "[{\"Ping\":{\"Id\":%lu}}]", (unsigned long)id++); o.ws.sendTXT(b); lastPing = millis();
      }
      if (id > 4000000000UL) id = 10;
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}
void intiTask(void*) { netOutTask(inti, false); intiRun = false; vTaskDelete(NULL); }
void xtoTask(void*) { netOutTask(xto, true); xtoRun = false; vTaskDelete(NULL); }
void netOutputs() {                                                   // starts a task when its output is wanted
  if (!intiRun && netWanted(false)) { intiRun = true; if (xTaskCreate(intiTask, "intiface", 8192, nullptr, 1, nullptr) != pdPASS) intiRun = false; }
  if (!xtoRun && netWanted(true)) { xtoRun = true; if (xTaskCreate(xtoTask, "xtoys", 14336, nullptr, 1, nullptr) != pdPASS) xtoRun = false; }
  static uint32_t at = 0; static uint8_t low = 0;
  if (millis() - at < 500) return;
  at = millis(); low = !xPause && outX && directBoot == 2 && ESP.getFreeHeap() < 30000 ? low + 1 : 0;
  if (low >= 3) { xPause = true; Serial.println("memory short: xToys paused"); }
}
// Love Spouse / MuSe toys: no connection, the toy just listens for Bluetooth broadcasts.
// Each broadcast, 18 bytes = flags 02 01 02 + manufacturer data (company 0x00FF, scrambled address "wbMSE", scrambled command, checksum).
// Every byte must stay in its place: the toy reads the raw radio bits, not the Bluetooth fields.
// Commands: 00 stop, 01-03 low/medium/high. The toy holds the last one until it hears another, so stop is always repeated.
// One-way: the ESP cannot know if the toy is on or in range, and every Love Spouse toy nearby obeys.
// Needs the frequency shift in the ToyTuning library: without it toy 5881 does not hear this board.
volatile int lsWant = 0;                          // 0 = stop, else 1..100 %
volatile uint32_t lsKick = 0;                     // +1 for every new reward: send the level again even if it is the same
volatile bool lsBusy = false;                     // still sending something (a stop included)
static int lsFrame(uint8_t* f, uint8_t cmd) {
  static const uint8_t head[15] = {2, 0x01, 0x02, 14, 0xFF, 0xFF, 0x00, 0x6D, 0xB6, 0x43, 0xCE, 0x97, 0xFE, 0x42, 0x7C};
  memcpy(f, head, 15);
  uint16_t c = 0x088F ^ cmd;                                        // CRC-16 reflected 0x8408, state after "wbMSE" = 0x088F
  for (int k = 0; k < 8; k++) c = (c & 1) ? (c >> 1) ^ 0x8408 : c >> 1;
  c = ~c;
  f[15] = cmd ^ 0xE5; f[16] = (c & 0xFF) ^ 0x1D; f[17] = (c >> 8) ^ 0xFE;
  return 18;
}
static int lsLevel(int pct) { return pct <= 33 ? 1 : pct <= 66 ? 2 : 3; }
static int lsGapCb(struct ble_gap_event*, void*) { return 0; }
static void lsQuiet() { ble_gap_adv_stop(); esp_coex_preference_set(ESP_COEX_PREFER_BALANCE); }
static void lsSend(uint8_t cmd) {                                   // on air until the next lsSend or lsQuiet
  static bool ready = false;
  if (!ready) {
    NimBLEDevice::init(""); NimBLEDevice::setPower(9);
    uint8_t m[6]; esp_fill_random(m, 6); m[5] |= 0xC0; ble_hs_id_set_rnd(m); ready = true;      // random address, like a phone
  }
  uint8_t f[31]; int len = lsFrame(f, cmd);
  lsQuiet();
  ble_gap_adv_params q; memset(&q, 0, sizeof q);
  q.conn_mode = BLE_GAP_CONN_MODE_UND; q.disc_mode = BLE_GAP_DISC_MODE_GEN; q.itvl_min = q.itvl_max = 64;   // every 40 ms
  esp_coex_preference_set(ESP_COEX_PREFER_BT);                      // one radio for both: the toy goes first while we send
  int e = ble_gap_adv_set_data(f, len);
  if (!e) e = ble_gap_adv_start(BLE_OWN_ADDR_RANDOM, NULL, BLE_HS_FOREVER, &q, lsGapCb, NULL);
  if (e) Serial.printf("love spouse: bluetooth send failed, code %d\n", e);
  lsErr = e != 0;
}
#define LS_STOP_MS 2400                           // how long a stop is repeated
void lsTask(void*) {
  int lastCmd = -1, level = 0; uint32_t stopFrom = 0, stopT = 0, sigFrom = 0, kick = 0; bool active = false, silent = false;
  bool bootStop = true;                           // the box may have died in the middle of a reward: say stop once after every start
  for (;;) {
    int want = lsWant, cmd = -1;
    if (want > 0 && rewardOverdue()) want = 0;
    if (want > 0) {
      active = true; bootStop = false; stopT = 0; cmd = lsLevel(want);
      if (cmd != level || kick != lsKick || lsErr) { level = cmd; kick = lsKick; sigFrom = millis(); silent = false; }
      if (lsSig && !silent && millis() - sigFrom >= lsSig * 100UL) { lsQuiet(); silent = true; lastCmd = -1; }
      if (silent) cmd = -1;                                         // the toy holds the level; hearing it again makes the buzz flicker
    }
    else {
      level = 0; silent = false;
      if (bootStop && millis() > 6000) { bootStop = false; if (lsOn()) active = true; }          // after the WiFi start, to spare the battery
      if (active) {
        if (!stopT) { stopFrom = millis(); stopT = 1; }
        if (millis() - stopFrom < LS_STOP_MS) cmd = 0;
        else { lsQuiet(); active = false; stopT = 0; lastCmd = -1; }
      }
    }
    lsBusy = active;
    if (cmd >= 0 && (cmd != lastCmd || lsErr)) { lsSend(cmd); lastCmd = cmd; if (lsErr) vTaskDelay(pdMS_TO_TICKS(200)); }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}
// ---------------- Satisfyer toys: a normal Bluetooth connection, this box is the client ----------------
// Taken from satisfyer_test_v1, which worked on a bare board. No frequency shift. All of it runs in its own task, because
// a scan takes 3 s and a connection up to 8 s. The box only ever connects to the toy it was paired with.
// Service 51361500: ..01 command (01 = start), ..02 speed, 4 equal bytes per motor, 0..100. The toy leaves start mode after
// a few seconds at 0, so every reward begins with start, and it wants the speed repeated all the time (every 100 ms here).
#define SF_SEARCH_MS 120000                                   // a toy that is off is searched for this long, then the radio is left alone
volatile bool sfWake = false;                                // search again: a session starts, or somebody asks for it
volatile bool otaBusy = false;                                // an update is coming in: no toy search, the radio is needed
volatile int sfWant = 0; volatile bool sfBusy = false;        // wanted level 0..100 %; still sending something (a stop included)
enum { SF_UNPAIRED = 3, SF_PAIRING, SF_SEARCH, SF_NOTFOUND, SF_CONNECTING, SF_READY, SF_PAIRFAIL = 10, SF_IDLE = 11 };   // same numbers as on the phone page
volatile int sfState = SF_SEARCH;
bool sfSearchAgain() { if (directBoot != 2 || direct != 2 || sfState == SF_READY || sfState == SF_PAIRING || !sfId1.length()) return false; sfWake = true; return true; }
bool sfReady() { return directBoot == 2 && direct == 2 && sfState == SF_READY; }
int dStatus() { return direct != directBoot ? 9 : direct == 0 ? 0 : direct == 1 ? (toyTuneCount ? 1 : 2) : (int)sfState; }
static const NimBLEUUID SF_SERVICE("51361500-c5e7-47c7-8a6e-47ebc99d80e8"), SF_CMD("51361501-c5e7-47c7-8a6e-47ebc99d80e8"), SF_SPEED("51361502-c5e7-47c7-8a6e-47ebc99d80e8");
static NimBLEClient* sfCli = nullptr; static NimBLERemoteCharacteristic *sfCmdC = nullptr, *sfSpeedC = nullptr;
static int sfMotors = 1;
static bool sfHitOk = false, sfAnyToy = false; static NimBLEAddress sfHitAddr; static int sfHitRssi = -127; static uint32_t sfHitModel = 0;
static int sfMotorCount(uint32_t m) {                          // model number -> motors (list from the Buttplug project; Little Secret = 10072 = 1)
  static const uint16_t two[][2] = {{10006, 10006}, {10009, 10009}, {10011, 10011}, {10013, 10015}, {10024, 10025}, {10027, 10028}, {10030, 10031},
    {10046, 10055}, {10059, 10064}, {10069, 10071}, {10079, 10082}, {10100, 10104}, {10109, 10109}, {10111, 10111}, {10140, 10140}, {10142, 10145},
    {10160, 10166}, {10169, 10174}, {10177, 10181}, {10186, 10188}, {10190, 10191}, {10196, 10198}, {10203, 10204}, {10241, 10242}, {10307, 10309}};
  if (m >= 10065 && m <= 10068) return 3;
  for (auto& x : two) if (m >= x[0] && m <= x[1]) return 2;
  return 1;
}
static uint32_t sfModelOf(const uint8_t* p) {                  // 4 bytes, high byte first; 0 = not a model number
  uint32_t m = ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
  return m >= 10000 && m <= 10495 ? m : 0;
}
class SfScan : public NimBLEScanCallbacks {
  void look(const NimBLEAdvertisedDevice* d) {
    std::string md = d->getManufacturerData(); uint32_t model = 0;
    if (md.size() >= 6 && md[0] == 93 && md[1] == 0) model = sfModelOf((const uint8_t*)md.data() + 2);    // company 93 = Satisfyer
    String a = d->getAddress().toString().c_str();
    if (sfAnyToy) {                                             // pairing: any Satisfyer close to the box, the nearest wins
      if (!model && d->getName().rfind("SF ", 0) != 0 && !d->isAdvertisingService(SF_SERVICE)) return;
      if (d->getRSSI() < -70) return;
    } else if (a != sfId1 && a != sfId2) return;                // otherwise only our own toy
    bool same = sfHitOk && sfHitAddr == d->getAddress();
    if (sfHitOk && !same && d->getRSSI() <= sfHitRssi) return;
    if (!same || model) sfHitModel = model;
    sfHitOk = true; sfHitAddr = d->getAddress(); sfHitRssi = d->getRSSI();
  }
  void onDiscovered(const NimBLEAdvertisedDevice* d) override { look(d); }
  void onResult(const NimBLEAdvertisedDevice* d) override { look(d); }
} sfScan;
static bool sfStart() { uint8_t one = 1; return sfCmdC->writeValue(&one, 1, true); }
static bool sfSpeed(int pct) { uint8_t b[12]; memset(b, constrain(pct, 0, 100), sizeof b); return sfSpeedC->writeValue(b, sfMotors * 4, false); }
static void sfReadBattery() {
  NimBLERemoteService* s = sfCli->getService(NimBLEUUID((uint16_t)0x180F)); NimBLERemoteCharacteristic* c = s ? s->getCharacteristic(NimBLEUUID((uint16_t)0x2A19)) : nullptr;
  if (!c) return;
  NimBLEAttValue v = c->readValue(); if (v.size()) sfBat = min(100, (int)v.data()[0]);
}
// How often box and toy talk. 0 = as in v1.0.1, which worked: 30-50 ms at the start, then whatever the toy asks for.
// The others are remedies: netWatch() goes through them when WiFi goes quiet while the toy is connected, and keeps the one that helped ("lk").
struct Rhythm { uint16_t lo, hi, timeout; };                     // x1.25 ms, x1.25 ms, x10 ms
static const Rhythm RHYTHM[] = {{24, 40, 256}, {48, 60, 400}, {80, 100, 500}, {160, 160, 600}, {24, 32, 400}};
#define RHYTHMS 5
volatile uint8_t sfRhythm = 0; volatile bool sfLetGo = false;    // wanted rhythm; "disconnect the toy now"
volatile uint16_t sfEvery = 0, sfAsked = 0;                      // ms: rhythm now, and the last one the toy asked for (0 = never)
class SfLink : public NimBLEClientCallbacks {
  bool onConnParamsUpdateRequest(NimBLEClient*, const ble_gap_upd_params* p) override { sfAsked = p->itvl_max * 5 / 4; return sfRhythm == 0 || p->itvl_min >= RHYTHM[sfRhythm].lo; }
} sfLink;
static bool sfConnect(bool pairing) {
  static int refused = 0;
  if (!sfCli) { sfCli = NimBLEDevice::createClient(); if (!sfCli) return false; sfCli->setConnectTimeout(8000); sfCli->setClientCallbacks(&sfLink, false); }
  sfCli->setConnectionParams(RHYTHM[sfRhythm].lo, RHYTHM[sfRhythm].hi, 0, RHYTHM[sfRhythm].timeout, 240, 88);   // a third of the radio time while connecting
  if (!sfCli->connect(sfHitAddr)) { Serial.printf("satisfyer: connect failed (%d)\n", sfCli->getLastError()); return false; }
  if (sfCli->secureConnection()) refused = 0;
  else {
    Serial.printf("satisfyer: pairing failed (%d)\n", sfCli->getLastError());
    if (pairing || sfCli->isConnected() || ++refused >= 2) { NimBLEDevice::deleteBond(sfHitAddr); refused = 0; }   // old key no longer valid
    if (!sfCli->isConnected()) return false;                    // else go on: some toys work without pairing
  }
  uint32_t model = sfHitModel;
  if (!model) {
    NimBLERemoteService* s = sfCli->getService(NimBLEUUID((uint16_t)0x180A)); NimBLERemoteCharacteristic* c = s ? s->getCharacteristic(NimBLEUUID((uint16_t)0x2A24)) : nullptr;
    if (c) { NimBLEAttValue v = c->readValue(); if (v.size() == 4) model = sfModelOf(v.data()); }
  }
  sfMotors = sfMotorCount(model);
  NimBLERemoteService* s = sfCli->getService(SF_SERVICE);
  sfCmdC = s ? s->getCharacteristic(SF_CMD) : nullptr; sfSpeedC = s ? s->getCharacteristic(SF_SPEED) : nullptr;
  if (!sfCmdC || !sfSpeedC || !sfStart() || !sfSpeed(0)) { Serial.println("satisfyer: the toy refused the commands"); sfCli->disconnect(); return false; }
  sfReadBattery();
  Serial.printf("satisfyer: ready, model %lu, motors %d, battery %d %%\n", (unsigned long)model, sfMotors, (int)sfBat);
  if (pairing) {
    sfId1 = sfHitAddr.toString().c_str(); sfId2 = sfCli->getConnInfo().getIdAddress().toString().c_str();
    if (canSave()) { prefs.putString("sf1", sfId1); prefs.putString("sf2", sfId2); }
  }
  return true;
}
#define SF_ZEROS 8                                              // how often a stop is sent, every 100 ms
#define SF_REST_MS 900000                                      // 15 min without a session or a reward: let go of the toy, so it can switch itself off
struct SfDrive {                                               // what is sent while connected
  int last = 0, zeros = 0; uint32_t sentAt = 0, usedAt = 0;
  void fresh() { usedAt = millis(); last = 0; zeros = SF_ZEROS; sentAt = 0; sfWant = 0; }   // after every connection: 0 first, never the old level
  void tick() {
    int want = sfWant; if (want > 0 && rewardOverdue()) want = 0;
    bool due = millis() - sentAt >= (last > 0 ? 250 : 100);        // the Buttplug project repeats every 500 ms
    if (want > 0 || screen == SESSION) usedAt = millis();
    if (want > 0) {
      zeros = 0;
      if (last == 0) { if (due) { sentAt = millis(); if (sfStart()) { last = 1; sentAt = 0; } } }      // the level follows on the next tick, if it is still wanted
      else if ((want != last || due) && sfSpeed(want)) { last = want; sentAt = millis(); }
    } else {
      if (last > 0) { last = 0; zeros = SF_ZEROS; due = true; }                       // stop: at once, then repeated
      if (zeros && due && sfSpeed(0)) { zeros--; sentAt = millis(); }                 // not sent: tried again on the next tick
    }
    sfBusy = want > 0 || last > 0 || zeros > SF_ZEROS - 4;
  }
} sfDrive;
void sfTask(void*) {
  while (millis() < 6000) vTaskDelay(pdMS_TO_TICKS(50));        // after the WiFi start, to spare the battery
  NimBLEDevice::init(""); NimBLEDevice::setPower(9);
  NimBLEDevice::setSecurityAuth(true, false, true); NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
  NimBLEScan* sc = NimBLEDevice::getScan();
  sc->setScanCallbacks(&sfScan, false); sc->setActiveScan(true); sc->setMaxResults(0);
  uint32_t pairFrom = 0, lostAt = millis(), batAt = 0; bool pairFailed = false; uint32_t linkAt = 0, lookAt = 0; int sfMode = -1;
  for (;;) {
    if (sfPair) {
      sfPair = false; pairFailed = false; pairFrom = max(1UL, (unsigned long)millis());
      if (sfCli && sfCli->isConnected()) { sfState = SF_PAIRING; sfSpeed(0); vTaskDelay(pdMS_TO_TICKS(150)); sfSpeed(0); vTaskDelay(pdMS_TO_TICKS(150)); sfCli->disconnect(); vTaskDelay(pdMS_TO_TICKS(500)); }
    }
    if (sfState != SF_READY || !sfCli->isConnected()) {
      if (sfState == SF_READY) { lostAt = millis(); Serial.println("satisfyer: connection lost"); }
      sfWant = 0; sfBusy = false; sfBat = -1; sfEvery = 0;
      if (sfWake) { sfWake = false; pairFailed = false; lostAt = millis(); }
      if (pairFrom && millis() - pairFrom > 60000) { pairFrom = 0; pairFailed = true; }
      if (!pairFrom && !sfId1.length()) { sfState = pairFailed ? SF_PAIRFAIL : SF_UNPAIRED; vTaskDelay(pdMS_TO_TICKS(100)); continue; }
      if (!pairFrom && millis() - lostAt > SF_SEARCH_MS) { sfState = pairFailed ? SF_PAIRFAIL : SF_IDLE; vTaskDelay(pdMS_TO_TICKS(100)); continue; }
      sfState = pairFrom ? SF_PAIRING : millis() - lostAt > 20000 ? SF_NOTFOUND : SF_SEARCH;
      if (otaBusy || (!pairFrom && (warning || osState != 0))) { vTaskDelay(pdMS_TO_TICKS(100)); continue; }
      if (wifiFirst()) { if (pairFrom) pairFrom += 100; lostAt += 100; vTaskDelay(pdMS_TO_TICKS(100)); continue; }     // this wait does not count
      sfAnyToy = pairFrom != 0; sfHitOk = false; sfHitModel = 0; sfHitRssi = -127;
      // WiFi uses the same radio: listen 30 % of the time (20 % while the box is a hotspot) for 1.5 s, then a break. Not 100 ms, the
      // rhythm of the router's own signals (102 ms), or the same ones would be missed again and again.
      sc->setInterval(150); sc->setWindow(apMode ? 30 : 45); sc->getResults(1500, false);
      if (sfHitOk) {
        sfState = SF_CONNECTING;
        if (sfConnect(pairFrom != 0)) { sfDrive.fresh(); sfMode = sfRhythm; sfLetGo = false; pairFrom = 0; pairFailed = false; batAt = millis(); sfState = SF_READY; continue; }
        sfState = SF_SEARCH;
      }
      int rest = pairFrom ? 1000 : 2000;
      for (int t = 0; t < rest && !sfPair; t += 100) vTaskDelay(pdMS_TO_TICKS(100));
      continue;
    }
    sfDrive.tick();
    if (millis() - lookAt > 1000) { lookAt = millis(); sfEvery = sfCli->getConnInfo().getConnInterval() * 5 / 4; }
    if (sfRhythm != sfMode && millis() - linkAt > 1000) {
      linkAt = millis(); const Rhythm& x = RHYTHM[sfRhythm]; int m = sfRhythm;
      if (sfCli->updateConnParams(x.lo, x.hi, 0, x.timeout)) sfMode = m;
    }
    if (sfLetGo) { sfLetGo = false; sfWant = 0; sfSpeed(0); vTaskDelay(pdMS_TO_TICKS(150)); sfSpeed(0); vTaskDelay(pdMS_TO_TICKS(150)); sfCli->disconnect(); sfState = SF_IDLE; lostAt = millis() - SF_SEARCH_MS - 1; continue; }
    if (!sfBusy && !sfDrive.zeros && millis() - sfDrive.usedAt > SF_REST_MS) {
      Serial.println("satisfyer: not used, disconnecting"); sfCli->disconnect(); sfState = SF_IDLE; lostAt = millis() - SF_SEARCH_MS - 1; continue;
    }
    if (!sfBusy && !sfDrive.zeros && millis() - batAt > 600000) { batAt = millis(); sfReadBattery(); }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}
void toySet(int pct) {                                                // the one place where a level goes out, to every output that is on
  if (pct == 0 || outX) xto.set(pct);
  if (pct == 0 || outI) inti.set(pct);
  lsWant = lsOn() ? pct : 0;
  sfWant = sfReady() ? pct : 0;
}
void giveReward(uint8_t pct, uint32_t ms) {
  if (!anyOutputReady() || warning || penaltyPending) return;        // never mixed with a penalty
  if (lsOn()) ms = max(ms, (uint32_t)max(600, lsSig * 100 + 100));    // long enough for the toy to hear it
  toySet(min((int)pct, REWARD_POWER_CAP)); rewardUntil = millis() + ms; lsKick = lsKick + 1;
  ledFlash(bar.Color(160, 0, 255), 300);                              // purple = reward
}
void rewardStop() { if (rewardUntil || xto.want || inti.want || lsWant || sfWant) { toySet(0); rewardUntil = 0; } }
void rewardOnGood() {
  if (R.mode == 1) giveReward(R.power, (uint32_t)R.len * 100);
  else if (R.mode == 2 && streak > 0 && streak % max(2, (int)R.every) == 0) giveReward(R.power, (uint32_t)R.len * 100);
}
void toyStopWait() {                                               // before a restart: stop the toy and let the stop get out
  otaMarkGood();                                                   // a restart on purpose is not a failed update
  rewardStop(); uint32_t t = millis();
  while (millis() - t < 3200 && (lsBusy || sfBusy || (xto.dirty && xto.ready()) || (inti.dirty && inti.ready()) || millis() - t < 150)) delay(20);
}
void rewardTick() { netOutputs(); if (rewardUntil && (int32_t)(millis() - rewardUntil) >= 0) { toySet(0); rewardUntil = 0; } }

// ---------------- WiFi firmware update (OTA) ----------------
// Refused while a session runs or a penalty is pending, so an update can never
// interrupt a session. Password protected. After a good upload the trainer restarts.
static bool otaWrong = false;                  // not a depth trainer file
static bool otaRejected = false, otaFits = false; static uint8_t otaTail = 0;
static bool otaOkMarked = false;
extern "C" bool verifyRollbackLater() { return true; }     // called by the Arduino core: we decide ourselves when a new version is good
void otaMarkGood() {                            // until this runs, any restart brings the old version back
  if (otaOkMarked) return;
  otaOkMarked = true; esp_ota_mark_app_valid_cancel_rollback();
}
static void otaLook(const uint8_t* b, size_t n) {   // is this name anywhere in the file? (every version has it)
  static const char NAME[] = "DepthTrainer" "/v";
  for (size_t i = 0; i < n && !otaFits; i++) {
    otaTail = b[i] == (uint8_t)NAME[otaTail] ? otaTail + 1 : b[i] == (uint8_t)NAME[0] ? 1 : 0;
    if (!NAME[otaTail]) otaFits = true;
  }
}
const char OTA_PAGE[] PROGMEM = R"HTML(<!doctype html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Firmware update</title>
<style>body{font-family:sans-serif;background:#111;color:#eee;padding:16px;max-width:480px;margin:auto}
button,input{font-size:16px;margin:8px 0}#p{width:100%;height:18px}</style></head><body>
<h2>Depth Trainer firmware update</h2>
<p>Pick the <b>.bin</b> file of the new version (not a .merged.bin).</p>
<input type="file" id="f" accept=".bin"><br><button onclick="up()">Upload</button>
<progress id="p" value="0" max="100"></progress><p id="m"></p>
<p><a href="/" style="color:#8cf">back</a></p>
<script>
const m=document.getElementById('m'),p=document.getElementById('p');let data=null,busy=0;
async function up(){const f=document.getElementById('f').files[0];if(busy)return;if(!f){m.textContent='choose a .bin first';return}
try{data=await f.arrayBuffer()}catch(e){m.textContent='The phone could not read the file. Choose it again.';return}
busy=1;send(1)}
function send(n){const x=new XMLHttpRequest();x.open('POST','/update');x.setRequestHeader('X-DT','1');x.upload.onprogress=e=>{p.value=e.loaded/e.total*100;m.textContent=(n>1?'Try '+n+': ':'')+'uploading '+Math.floor(e.loaded/e.total*100)+'%... do not switch off'};
x.onload=()=>{busy=0;m.textContent=x.responseText};
x.onerror=()=>{if(n<4){m.textContent='The connection dropped at '+Math.floor(p.value)+'%. Trying again in 6 s...';setTimeout(()=>send(n+1),6000)}else{busy=0;m.textContent='Upload failed 4 times. Nothing changed. Go closer to the router, switch the box off and on, and try again.'}};
const d=new FormData();d.append('fw',new Blob([data]),'fw.bin');x.send(d);m.textContent=(n>1?'Try '+n+': ':'')+'uploading... do not switch off'}
</script></body></html>)HTML";

bool otaAuth() {
  return webAuth();
}
void otaPage() { if (!otaAuth()) return; web.send_P(200, "text/html", OTA_PAGE); }
void otaDone() {
  if (!otaAuth()) return;
  if (otaRejected) { web.send(409, "text/plain", "Refused: stop the session (and any penalty warning) first, then try again."); return; }
  if (otaWrong) { web.send(415, "text/plain", "Refused, nothing changed: this is not a Depth Trainer .bin (or it is a .merged.bin)"); return; }
  if (Update.hasError()) { web.send(500, "text/plain", String("Update failed: ") + Update.errorString()); return; }
  web.send(200, "text/plain", "Update OK - restarting. Leave the box on for 30 s: if the new version does not run, the old one comes back by itself.");
  delay(500); toyStopWait(); ESP.restart();
}
static void otaOver() { otaBusy = false; esp_coex_preference_set(ESP_COEX_PREFER_BALANCE); enableLoopWDT(); }
void otaUpload() {
  HTTPUpload &u = web.upload();
  if (u.status == UPLOAD_FILE_START) {
    otaRejected = (screen == SESSION) || penaltyPending || warning || !web.authenticate(WEB_USER, cfgPin.c_str()) || web.header("X-DT") != "1";
    if (otaRejected) return;
    used(); rewardStop(); disableLoopWDT(); for (Live& l : live) if (l.on) liveDrop(l); otaBusy = true; esp_coex_preference_set(ESP_COEX_PREFER_WIFI); otaWrong = false; otaFits = false; otaTail = 0; digitalWrite(PIN_BUZZ, LOW);
    bar.clear(); bar.show();
    if (oledOk) { oledStart(); oled.println("FIRMWARE UPDATE"); oled.print("do not switch off"); oledShow(); }
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) Update.printError(Serial);
  } else if (otaRejected) {
    return;
  } else if (otaWrong) {
    if (u.status == UPLOAD_FILE_END || u.status == UPLOAD_FILE_ABORTED) otaOver();
  } else if (u.status == UPLOAD_FILE_WRITE) {
    // a program file has this mark at byte 32; a .merged.bin or a bootloader does not
    if (u.totalSize == 0 && (u.currentSize < 36 || memcmp(u.buf + 32, "\x32\x54\xCD\xAB", 4))) { otaWrong = true; Update.abort(); return; }
    otaLook(u.buf, u.currentSize);
    if (Update.write(u.buf, u.currentSize) != u.currentSize) Update.printError(Serial);
  } else if (u.status == UPLOAD_FILE_END) {
    if (!otaFits) { otaWrong = true; Update.abort(); }
    else if (!Update.end(true)) Update.printError(Serial);
    otaOver();
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    Update.abort(); otaOver();
  }
}

void startWeb() {
  if (webStarted) return;
  web.on("/update", HTTP_GET, otaPage);
  web.on("/update", HTTP_POST, otaDone, otaUpload);
  web.on("/", HTTP_GET, webPage);
  web.on("/live", HTTP_GET, webLive);
  web.on("/state", HTTP_GET, [] { if (webAuth()) webState(); });
  web.on("/settings", HTTP_GET, [] { if (webAuth()) webSettingsGet(); });
  web.on("/settings", HTTP_POST, [] { if (webCmdOk()) webSettingsPost(); });
  web.on("/config", HTTP_POST, [] { if (webCmdOk()) webConfigPost(); });
  web.on("/cmd", HTTP_POST, [] { if (webCmdOk()) webCmd(); });
  const char* hdrs[] = {"X-DT", "If-None-Match"}; web.collectHeaders(hdrs, 2);
  web.begin(); webStarted = true;
}
void wifiPrep() {                       // dark LED bar + a moment for the capacitors before the radio starts
  bar.clear(); bar.show(); ledQuietUntil = millis() + 4000; delay(30);
}
void startWifi() {
  if (cfgSsid.length()) {
    wifiPrep(); WiFi.mode(WIFI_STA); WiFi.setTxPower(WIFI_TXPWR); WiFi.setHostname("depthtrainer"); WiFi.begin(cfgSsid.c_str(), cfgPass.c_str()); WiFi.setTxPower(WIFI_TXPWR);
    startWeb();
  }
}
void startSetupAP() {
  apMode = true; wifiPrep();
  WiFi.mode(WiFi.status() == WL_CONNECTED ? WIFI_AP_STA : WIFI_AP);      // not while searching for home WiFi: that makes the hotspot come and go
  WiFi.setTxPower(WIFI_TXPWR);
  WiFi.softAP(AP_SSID, cfgPin.c_str()); WiFi.setTxPower(WIFI_TXPWR); startWeb();
}
// ---- keep home WiFi ----
// The library tries again after most errors, but not after all of them (a failed login, for example, which is easy to get while
// Bluetooth is busy on the same radio). Then the box would stay offline until a restart. So: look after it here.
volatile uint16_t wifiDrops = 0; volatile uint8_t wifiWhy = 0; volatile bool wifiWas = false; volatile uint32_t wifiLostAt = 0;
void wifiEvent(arduino_event_id_t e, arduino_event_info_t i) {
  if (e == ARDUINO_EVENT_WIFI_STA_GOT_IP) wifiWas = true;
  else if (e == ARDUINO_EVENT_WIFI_STA_DISCONNECTED && wifiWas) { wifiWas = false; wifiDrops = wifiDrops + 1; wifiWhy = i.wifi_sta_disconnected.reason; }
}
bool wifiFirst() {                     // home WiFi is just coming back: the toy search waits for it, but not longer than 20 s
  uint32_t l = wifiLostAt; return l && millis() - l < 20000;
}
void wifiWatch() {
  static uint32_t tryAt = 0, wait = 15000; static bool patient = false;
  if (!cfgSsid.length() || apMode) { wifiLostAt = 0; patient = false; return; }
  uint32_t now = max(1UL, (unsigned long)millis());
  if (WiFi.status() == WL_CONNECTED) {
    if (!patient) patient = esp_wifi_set_inactive_time(WIFI_IF_STA, 20) == ESP_OK;    // give up on the router after 20 s of silence, not 6
    wifiLostAt = 0; wait = 15000; return;
  }
  patient = false;
  if (!wifiLostAt) { wifiLostAt = now; tryAt = now; return; }
  if (now - tryAt < wait) return;
  tryAt = now; wait = min(wait * 2, (uint32_t)60000);                 // 15 s, 30 s, then every minute
  Serial.println("wifi: connecting again");
  WiFi.disconnect(); WiFi.begin(cfgSsid.c_str(), cfgPass.c_str()); WiFi.setTxPower(WIFI_TXPWR);
}
// ---- is WiFi really working? ----
// It can happen that the box is connected but hears nothing any more: no error, no drop, the page is just gone. So ask the router
// every 3 s (ping). No answer for 12 s: try the remedies below, one every 8 s, until it answers. Only if the router ever answered.
// 1 = power saving set again, 2-5 = another rhythm with the toy, 6 = WiFi connected again, 7 = toy let go, and searched again after it.
volatile uint32_t netOkAt = 0; volatile uint16_t netReplies = 0; uint16_t deafN = 0; uint8_t deafFix = 0;    // how often it was deaf, what helped last
static void pingOk(esp_ping_handle_t, void*) { netOkAt = max(1UL, (unsigned long)millis()); if (netReplies < 60000) netReplies = netReplies + 1; }
void netWatch() {
  static esp_ping_handle_t ping = nullptr; static uint32_t pingTo = 0, at = 0, stepAt = 0, newAt = 0; static uint8_t step = 0, firstRhythm = 0; static bool letGo = false;
  if (millis() - at < 500) return;
  at = millis();
  bool up = WiFi.status() == WL_CONNECTED; uint32_t gw = up ? (uint32_t)WiFi.gatewayIP() : 0;
  if (ping && gw != pingTo) { esp_ping_stop(ping); esp_ping_delete_session(ping); ping = nullptr; }
  if (!ping && gw) {
    esp_ping_config_t c = ESP_PING_DEFAULT_CONFIG();
    c.count = ESP_PING_COUNT_INFINITE; c.interval_ms = 3000; c.timeout_ms = 1500; c.data_size = 16; c.task_prio = 1;
    c.target_addr.type = IPADDR_TYPE_V4; c.target_addr.u_addr.ip4.addr = gw;
    esp_ping_callbacks_t k = {}; k.on_ping_success = pingOk;
    if (esp_ping_new_session(&c, &k, &ping) == ESP_OK) { esp_ping_start(ping); pingTo = gw; } else ping = nullptr;
    newAt = millis();
  }
  if (!up) return;                                                 // wifiWatch() takes care of that
  if (!step) {
    if (!ping || netReplies < 2 || millis() - newAt < 12000 || millis() - netOkAt < 12000) return;
  } else if ((int32_t)(netOkAt - stepAt) > 0) {                    // a real answer after the last remedy
    deafFix = step; Serial.printf("network: back after remedy %d\n", step);
    if (step >= 2 && step <= 5 && canSave()) prefs.putUChar("lk", sfRhythm);          // this rhythm helped: keep it
    if (step > 5) sfRhythm = firstRhythm;
    if (letGo) { letGo = false; sfSearchAgain(); }
    step = 0; return;
  }
  if (step && millis() - stepAt < (step == 7 ? 60000 : step == 6 ? 20000 : 8000)) return;
  bool toy = directBoot == 2 && sfState == SF_READY;
  if (!step) { deafN++; firstRhythm = sfRhythm; step = 1; } else step = step >= 7 ? 1 : step + 1;
  if (!toy && step > 1 && step != 6) step = step < 6 ? 6 : 1;
  stepAt = millis(); Serial.printf("network: the router does not answer, remedy %d, free memory %u\n", step, (unsigned)ESP.getFreeHeap());
  if (step == 1) esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
  else if (step <= 5) sfRhythm = (firstRhythm + step - 1) % RHYTHMS;
  else if (step == 6) { WiFi.disconnect(); WiFi.begin(cfgSsid.c_str(), cfgPass.c_str()); WiFi.setTxPower(WIFI_TXPWR); }
  else { letGo = true; sfLetGo = true; }
}
void remoteLogic() {
  if (bM.held()) { if (apMode) { WiFi.softAPdisconnect(true); apMode = false; startWifi(); } screen = MENU; }
  if (bM.pressed() && !apMode) startSetupAP();
}
void drawRemote() {
  oledStart();
  if (apMode) { oled.println("Hotspot: " AP_SSID); oled.printf("Pass: %s\n", cfgPin.c_str()); oled.print("open 192.168.4.1"); }
  else if (WiFi.status() == WL_CONNECTED) { oled.println("depthtrainer.local"); oled.print(WiFi.localIP()); oled.printf(" %ddB\n", (int)WiFi.RSSI()); oled.printf("admin / %s", cfgPin.c_str()); }
  else { oled.println(cfgSsid.length() ? "WiFi connecting..." : "No WiFi set up"); oled.print("MID = start hotspot"); }
  oled.setCursor(0, 24);
  int page = apMode ? 0 : (millis() / 3000) % 3;
  if (page == 1) oled.printf("drops %u/%u toy %u/%u", wifiDrops, wifiWhy, sfEvery, sfAsked);                      // WiFi drops/last reason, toy rhythm now/asked (ms)
  else if (page == 2) oled.printf("deaf %u/%u mem %u/%u", deafN, deafFix, (unsigned)(ESP.getFreeHeap() / 1024), (unsigned)(ESP.getMinFreeHeap() / 1024));   // times quiet/what helped, free memory now/lowest (KB)
  else oled.print("hold MIDDLE = back");
  oledShow();
}
static bool mdnsUp = false;

// ---------------- dual power alarm ----------------
// USB in the ESP while the switch is ON pushes 5 V straight into the LiPo (no diode any more).
// The firmware cannot cut it, so it stops everything and nags until the switch is off or USB is out.
bool dualPower = false;
void dualPowerAlarm() {
  static uint32_t lastBeep = 0, lastDraw = 0;
  if (screen == SESSION) endSession(false, true);
  rewardStop(); penaltyPending = 0; warning = false;
  if (millis() - lastBeep > 1500) { lastBeep = millis(); buzz({150, 80, 150, 80, 150}, true); }
  bool on = (millis() / 250) % 2;
  bar.setBrightness(60);
  for (int i = 0; i < NUM_LEDS; i++) bar.setPixelColor(i, on ? bar.Color(255, 0, 0) : 0);
  bar.show();
  if (oledOk && millis() - lastDraw > 250) {
    lastDraw = millis(); oledStart();
    oled.println(on ? "!! DUAL POWER !!" : "");
    oled.println("Switch OFF or unplug");
    oled.println("the USB cable now");
    oled.printf("battery side %.2f V", vbat);
    oledShow();
  }
}

// ---------------- rest and power off ----------------
// Not used for 2 min outside a session: sensor (19 mA), screen and light bar off. Any button or a tap on the page wakes them; a button press only wakes.
// Not used for 30 min and no page open: deep sleep. LEFT or RIGHT switches the box on again, so does the switch.
#define REST_MS_IDLE 120000
#define OFF_MS_IDLE  1800000
#define LEFT_MS      900000                      // a session without a stroke for this long was forgotten
uint32_t lastUse = 0; bool resting = false, swallow = false;
void used() {
  lastUse = millis(); if (!resting) return;
  resting = false;
  if (oledOk) oled.ssd1306_command(SSD1306_DISPLAYON);
  if (tofOk) { tof.startContinuous(); tofFails = 0; } lastSample = millis(); distF = -1; sensValid = false;
}
void powerOff(const char* big, const char* small, bool wake) {
  bar.clear(); bar.show(); toyStopWait(); WiFi.mode(WIFI_OFF);      // stop the toys first, some need WiFi for it
  if (tofOk) tof.stopContinuous();                 // the sensor alone draws ~19 mA while ranging
  digitalWrite(PIN_BUZZ, LOW);
  if (oledOk) { oled.ssd1306_command(SSD1306_DISPLAYON); oledStart(); oled.setTextSize(2); oled.println(big); oled.setTextSize(1); oled.print(small); oled.display(); }
  delay(3000);
  if (oledOk) { oled.clearDisplay(); oled.display(); oled.ssd1306_command(SSD1306_DISPLAYOFF); }
  if (wake) esp_deep_sleep_enable_gpio_wakeup((1ULL << PIN_BTN_L) | (1ULL << PIN_BTN_R), ESP_GPIO_WAKEUP_GPIO_LOW);
  esp_deep_sleep_start();
}
void restTick() {
  if (warning || penaltyPending || rewardOn() || osState == 1 || screen == CALIB || otaBusy || (screen == SESSION && st.in)) used();
  uint32_t idle = millis() - lastUse;
  if (screen == SESSION) { if (idle > LEFT_MS) endSession(false, true); return; }
  if (!resting && idle > REST_MS_IDLE) {
    resting = true; if (tofOk) tof.stopContinuous(); sensValid = false; distF = -1; depth = 0;
    bar.clear(); bar.show(); if (oledOk) oled.ssd1306_command(SSD1306_DISPLAYOFF);
  }
  static uint32_t pageAt = 0; if (liveOpen() || apMode) pageAt = millis();       // an open page counts too, but only for this
  if (idle > OFF_MS_IDLE && millis() - pageAt > OFF_MS_IDLE && batPresent()) powerOff("RESTING", "LEFT or RIGHT = on", true);
}

// ---------------- setup / loop ----------------
void setup() {
  setCpuFrequencyMhz(CPU_MHZ);
  Serial.begin(115200);
  Serial.println("\n[boot] " FW_VERSION " setup start");
  pinMode(PIN_BUZZ, OUTPUT); digitalWrite(PIN_BUZZ, LOW);
  gpio_set_drive_capability((gpio_num_t)PIN_BUZZ, GPIO_DRIVE_CAP_3);
  analogSetPinAttenuation(PIN_VBAT, ADC_11db);
  bL.init(PIN_BTN_L); bM.init(PIN_BTN_M); bR.init(PIN_BTN_R);

  wifiLow = esp_reset_reason() == ESP_RST_BROWNOUT;
  if (wifiLow) Serial.println("brown-out reset: WiFi power lowered to 5 dBm");
  prefs.begin("dtrainer", false);
  loadSettings();

  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);
  oledOk = oled.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  if (oledOk) oled.setRotation(OLED_ROTATION);
  tofOk = tofStart();

  bar.begin(); bar.clear(); bar.show();
  WiFi.onEvent(wifiEvent);
  startWifi();
  if (directBoot == 1) xTaskCreate(lsTask, "lovespouse", 6144, nullptr, 1, nullptr);
  if (directBoot == 2) xTaskCreate(sfTask, "satisfyer", 8192, nullptr, 1, nullptr);
  vbat = readVbat();
  Serial.printf("Depth Trainer " FW_VERSION "  oled=%d sensor=%d vbat=%.2f\n", oledOk, tofOk, vbat);
  if (oledOk) {
    oledStart(); oled.setTextSize(2); oled.println("DEPTH"); oled.setTextSize(1);
    oled.print(tofOk ? FW_VERSION : "SENSOR NOT FOUND"); oledShow();
  }
  buzz({60, 60, 120});
  delay(900);
  used();
  esp_task_wdt_config_t w = {.timeout_ms = 30000, .idle_core_mask = 1, .trigger_panic = true};
  esp_task_wdt_reconfigure(&w); enableLoopWDT();              // main program stuck for 30 s: restart instead of staying frozen
}

int emptyCount = 0;                                // empty readings in a row: one dip must not end a session
void loop() {
  static uint32_t lastFrame = 0;
  if (!otaOkMarked && millis() > 20000) otaMarkGood();
  bL.update(); bM.update(); bR.update();
  if (bL.down || bM.down || bR.down) { if (resting) swallow = true; used(); }
  if (swallow) { for (Btn* b : {&bL, &bM, &bR}) b->shortEv = b->longEv = false; if (!bL.down && !bM.down && !bR.down) swallow = false; }
  buzzTick();
  if (!resting) updateDepth();                                   // ~30 Hz (sensor budget 33 ms)

  if (millis() - lastVbat > 1000) {
    lastVbat = millis(); vbat = readVbat();
    emptyCount = (batPresent() && vbat < VBAT_EMPTY) ? min(emptyCount + 1, 10) : 0;
    static uint8_t dualHi = 0, dualLo = 0;          // 2 readings in a row to switch the alarm on or off
    dualHi = vbat > VBAT_DUAL ? dualHi + 1 : 0;
    dualLo = vbat < VBAT_DUAL - 0.05f ? dualLo + 1 : 0;
    if (!dualPower && dualHi >= 2) { dualPower = true; Serial.printf("DUAL POWER: %.2f V on the battery side\n", vbat); }
    if (dualPower && dualLo >= 2) { dualPower = false; buzz({60}, true); }
    static uint8_t lowCount = 0;                   // shut down cleanly before the battery gets too low
    lowCount = (batPresent() && vbat < VBAT_SLEEP) ? lowCount + 1 : 0;
    if (lowCount >= 3 && screen != SESSION) {
      powerOff("BATTERY", "empty - charge me", false);   // stays off until the switch is cycled
    }
  }
  if (webStarted) { web.service(); liveTick(); }
  wifiWatch(); netWatch();
  if (dualPower) { used(); dualPowerAlarm(); return; }     // nothing else runs until it is fixed
  if (!mdnsUp && WiFi.status() == WL_CONNECTED) { mdnsUp = MDNS.begin("depthtrainer"); if (mdnsUp) MDNS.addService("http", "tcp", 80); }
  static uint32_t helloAt = 0;                      // phones look for the box with calls to everybody, and those get lost easily while Bluetooth is busy: say hello every 20 s
  if (mdnsUp && WiFi.status() == WL_CONNECTED && millis() - helloAt > 20000) {
    helloAt = millis();
    mdns_netif_action(esp_netif_get_handle_from_ifkey("WIFI_STA_DEF"), MDNS_EVENT_ANNOUNCE_IP4);
    tcpip_callback([](void*) { if (netif_default) etharp_gratuitous(netif_default); }, NULL);
  }
  if (osState == 2 || osState == 3) {                    // remote result feedback
    if (osState == 3 && osCode != -105) buzz({800}, true);                 // send failed: long buzz as fallback
    Serial.printf("remote result %d (HTTP %d)\n", osState, osCode); osLast = osCode; osLastAt = millis(); osState = 0;
  }

  switch (screen) {
    case MENU:
      if (bL.pressed()) { menuSel = (menuSel + MENU_N - 1) % MENU_N; buzz({15}); }
      if (bR.pressed()) { menuSel = (menuSel + 1) % MENU_N; buzz({15}); }
      if (bM.pressed()) {
        if (menuSel < 4) startSession(menuSel);   // refused (with a buzz) if the sensor is missing
        else if (menuSel == 4) { screen = CALIB; calStep = 0; }
        else if (menuSel == 5) { screen = SETTINGS; setSel = 0; editing = false; }
        else if (menuSel == 6) { screen = REMOTE; }
        else if (menuSel == 7) { if (!sendRemote(0, 10, 300)) buzz({500}, true); }   // Test zap: gentle vibrate
        else { setPlayer((who + 1) % PLAYERS); buzz({30, 40, 30}); }
      }
      bM.held();
      break;
    case SESSION:
      if (bM.held()) { rewardStop(); if (warning) safeword = true; endSession(mode == FREEFORM, true); break; }
      if (emptyCount >= 3) { endSession(false, true); break; }
      if (bM.pressed()) {
        paused = !paused;
        if (paused) { pausedAt = millis(); if (holding) { uint32_t h = millis() - holdStart, cap = (uint32_t)S.maxHold * 1000; holdTotal += (h < cap ? h : cap); holding = false; } }
        else pausedTotal += millis() - pausedAt;
        buzz({40});
      }
      sessionLogic();
      penaltyTick();
      break;
    case RESULT:
      if (warning && bM.held()) safeword = true;   // safeword during the warning
      st.update(); penaltyTick();
      if ((bM.pressed() || bM.held()) && !warning) { screen = MENU; penaltyPending = 0; }
      break;
    case CALIB: calibLogic(); break;
    case SETTINGS: settingsLogic(); break;
    case REMOTE: remoteLogic(); break;
  }
  if (!penaltyPending) safeword = false;
  rewardTick();
  restTick();
  if (resting) { delay(12); return; }             // nothing to show
  // stop LEDs and sessions when the battery is empty
  static uint32_t lastLed = 0;
  if (millis() - lastLed >= 20) {
    lastLed = millis();
    if (emptyCount >= 3 || millis() < ledQuietUntil) { bar.clear(); bar.show(); }
    else showLeds();
  }
  delay(2);                                        // gives the radio time; the loop no longer waits on the sensor

  if (oledOk && millis() - lastFrame > 66) {       // ~15 fps
    lastFrame = millis();
    switch (screen) {
      case MENU: drawMenu(); break;
      case SESSION: drawSession(); break;
      case RESULT: drawResult(); break;
      case CALIB: drawCalib(); break;
      case SETTINGS: drawSettings(); break;
      case REMOTE: drawRemote(); break;
    }
  }
}
