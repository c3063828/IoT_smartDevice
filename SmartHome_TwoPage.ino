/*
 * ============================================================
 * Smart Home Energy & Wellness System
 * TWO-PAGE TFT  +  TWO-TAB WEB  +  PIN LOGIN
 * ============================================================
 * Hardware:
 *   Arduino MKR WiFi 1010
 *   Adafruit 2.8" ILI9341 TFT (SPI) + FT6206 Capacitive Touch (I2C)
 *   SHT40 Temperature / Humidity (I2C, address 0x44)
 *   LDR on A0,  PIR on D2
 *   2x push buttons  D3=Mode  D4=Alarm
 *   1x potentiometer A1 = target temperature
 *   LED Red D5 (heating)   LED Green D6 (alarm/status)
 *
 * ── TFT Screen (320x240, landscape, rotation=1) ──────────────
 *
 *   LOGIN SCREEN
 *   ┌──────────────────────────────────────┐  y=0
 *   │  🔒  Enter PIN              ● ● ●   │  y=0..43  (44px header)
 *   │          ○  ○  ○  ○  ○  ○          │  y=44..68 (PIN dots)
 *   │       (1)    (2)    (3)             │  y=69..108 row0
 *   │       (4)    (5)    (6)             │  y=109..151 row1
 *   │       (7)    (8)    (9)             │  y=152..194 row2
 *   │       (←)   (0)    (✓)             │  y=195..238 row3
 *   └──────────────────────────────────────┘  y=240
 *   KEY_R=20, KEY_STP=43  →  all keys fit inside 240px
 *   Auto-submits when 6th digit entered.
 *
 *   PAGE 1 – MEASUREMENTS  (blue theme)
 *   ┌──────────────────────────────────────┐  y=0
 *   │  Measurements            192.168.x.x │  y=0..35  header
 *   │  Temperature        22.4 C           │  y=36..57
 *   │  Humidity           55 %             │  y=58..79
 *   │  Light              420 lx           │  y=80..101
 *   │  Motion             [CLEAR]          │  y=102..123
 *   │  Energy Used        0.30 kWh         │  y=124..145
 *   │  Energy Saved       0.10 kWh         │  y=146..167
 *   │  Cost               £0.09            │  y=168..189
 *   ├──────────────────────────────────────┤  y=208
 *   │  [ MEASUREMENTS ]    [ SETTINGS ]    │  y=208..239 tab
 *   └──────────────────────────────────────┘
 *
 *   PAGE 2 – SETTINGS  (green theme)
 *   ┌──────────────────────────────────────┐  y=0
 *   │  Settings                192.168.x.x │  y=0..35  header
 *   │  Target Temperature                  │  y=40     label
 *   │  [-]         21.0°          [+]      │  y=50..85 temp row
 *   │  Mode                                │  y=92     label
 *   │  [ECO]   [COMFORT]   [SLEEP]         │  y=102..133 mode row
 *   │  Alarm                               │  y=142    label
 *   │  [       ALARM: OFF / ARMED    ]     │  y=152..181 alarm btn
 *   │  Heating:  [ ON / OFF ]              │  y=188..203 badge
 *   ├──────────────────────────────────────┤  y=208
 *   │  [ MEASUREMENTS ]    [ SETTINGS ]    │  y=208..239 tab
 *   └──────────────────────────────────────┘
 *
 * ── Login ────────────────────────────────────────────────────
 *   Single 6-digit PIN.  3 failures → 30-second lockout.
 *   TFT and web share the same PIN and the same session token.
 *
 * ── Web server ───────────────────────────────────────────────
 *   GET  /                   → dashboard (two-tab)
 *   GET  /api/data           → JSON sensor data
 *   POST /api/mode/eco|comfort|sleep
 *   POST /api/temp/up|down
 *   POST /api/alarm
 *   POST /login              → PIN auth
 *   GET  /logout             → clear session
 *
 * ── secrets.h  (sketch folder, add to .gitignore) ────────────
 *   #pragma once
 *   #define SECRET_SSID  "YourNetwork"
 *   #define SECRET_PASS  "YourWiFiPassword"
 *   #define USER_PASS    "654321"    // 6-digit PIN
 *
 * ── Libraries (Arduino Library Manager) ─────────────────────
 *   WiFiNINA, ArduinoJson v6, Adafruit GFX, Adafruit ILI9341,
 *   Adafruit FT6206, SHT4x (Rob Tillaart)
 * ============================================================
 */

#include "secrets.h"
#include <WiFiNINA.h>
#include <ArduinoJson.h>
#include <SPI.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <Adafruit_FT6206.h>
#include <SHT4x.h>

// ============================================================
// HARDWARE PINS
// ============================================================
#define TFT_CS        0
#define TFT_DC        1
#define LDR_PIN       A0
#define POT_TEMP_PIN  A1
#define PIR_PIN       2
#define BTN_MODE_PIN  3
#define BTN_ALARM_PIN 4
#define LED_RED_PIN   5
#define LED_GREEN_PIN 6

// ============================================================
// COLOUR PALETTE  (RGB565)
// ============================================================
#define C_BLACK    0x0000
#define C_WHITE    0xFFFF
#define C_LGRAY    0xC618   // light grey  – labels / inactive
#define C_DGRAY    0x4208   // dark grey   – key fill / inactive btn
#define C_MGRAY    0x8410   // mid grey    – outlines

// Blue  – Measurements page + login header
#define C_BBLUE    0x0478   // dark navy blue
#define C_LBLUE    0x051F   // bright blue
#define C_TBLUE    0x02DF   // tab active
#define C_CBLUE    0x07FF   // cyan

// Green – Settings page
#define C_DGREEN   0x0320   // dark green
#define C_LGREEN   0x07E0   // bright green
#define C_TGREEN   0x0460   // tab active
#define C_MINT     0x3FE6   // mint

// Alerts
#define C_RED      0xF800
#define C_DRED     0x8000
#define C_AMBER    0xFD20
#define C_ORANGE   0xFC00

// Keypad
#define C_KEY_BG   0x1082   // very dark navy – digit fill
#define C_KEY_RING 0x02DF   // cyan-blue      – digit ring
#define C_KEY_DEL  0x6000   // dark red        – DEL fill
#define C_KEY_OK   0x0340   // dark green      – OK fill

// PIN dots
#define C_DOT_EMPTY 0x4208
#define C_DOT_FILL  0x051F

// ============================================================
// HARDWARE OBJECTS
// ============================================================
Adafruit_ILI9341 tft   = Adafruit_ILI9341(&SPI, TFT_DC, TFT_CS, -1);
Adafruit_FT6206  touch = Adafruit_FT6206();
SHT4x            sht40;
WiFiServer       server(80);

// ============================================================
// SCREEN GEOMETRY  (320x240, landscape, rotation=1)
// ============================================================
static constexpr int SCR_W  = 320;
static constexpr int SCR_H  = 240;
static constexpr int HDR_H  = 36;
static constexpr int TAB_H  = 32;
static constexpr int TAB_Y  = SCR_H - TAB_H;   // 208
static constexpr int BODY_Y = HDR_H;            // 36

// ============================================================
// TOUCH REGIONS
// ============================================================
struct Rect { int x, y, w, h; };

// Tab bar (bottom of dashboard pages)
const Rect tabMeasure  = {        0, TAB_Y, SCR_W/2, TAB_H };
const Rect tabSettings = { SCR_W/2, TAB_Y, SCR_W/2, TAB_H };

// Settings page buttons – ALL Y values are ABSOLUTE screen coords
// Verified: every button bottom is < TAB_Y=208
//
//  Temp row:   y=50  h=36  bottom=86   ✓
//  Mode row:   y=102 h=32  bottom=134  ✓
//  Alarm btn:  y=152 h=30  bottom=182  ✓
//  Heat badge: y=188 h=16  bottom=204  ✓
//
const Rect btnTempDown = {   8,  50,  50, 36 };   // [-] button
const Rect btnTempUp   = { 262,  50,  50, 36 };   // [+] button
const Rect btnEco      = {   8, 102,  90, 32 };
const Rect btnComfort  = { 115, 102,  90, 32 };
const Rect btnSleep    = { 222, 102,  90, 32 };
const Rect btnAlarm    = {   8, 152, 304, 30 };

// ============================================================
// KEYPAD GEOMETRY  (phone-style circular keys, login screen)
//
// Screen: 320x240, no tab bar on login screen.
// Dots row ends at y=65+7=72. Gap 4px. Keypad from y=76.
//
// Verified fit (KEY_R=20, KEY_STP=43):
//   Row 0 centre: y=89   top=69  bot=109  ✓
//   Row 1 centre: y=132  top=112 bot=152  ✓
//   Row 2 centre: y=175  top=155 bot=195  ✓
//   Row 3 centre: y=218  top=198 bot=238  ✓ (just inside 240)
//
// Cols centred at x=117, x=160, x=203  (spans 320px symmetrically)
// ============================================================
static constexpr int KEY_R   = 20;          // circle radius (px)
static constexpr int KEY_STP = 43;          // centre-to-centre step
static constexpr int KEY_X0  = SCR_W/2 - KEY_STP;   // 117  (col 0)
static constexpr int KEY_Y0  = 89;          // centre of row 0

// Hit-test:  returns 0-9 digit, 10=DEL, 11=OK, -1=miss
static int keypadHit(int tx, int ty) {
  static const int8_t lbl[4][3] = {
    {1,2,3}, {4,5,6}, {7,8,9}, {10,0,11}
  };
  const int HIT_R = KEY_R + 8;     // generous touch margin
  for (int r = 0; r < 4; r++)
    for (int c = 0; c < 3; c++) {
      int cx = KEY_X0 + c * KEY_STP;
      int cy = KEY_Y0 + r * KEY_STP;
      int dx = tx - cx, dy = ty - cy;
      if (dx*dx + dy*dy <= HIT_R*HIT_R) return lbl[r][c];
    }
  return -1;
}

// ============================================================
// LOGIN STATE
// ============================================================
static constexpr uint8_t  PIN_LEN      = 6;
static constexpr uint8_t  MAX_ATTEMPTS = 3;
static constexpr unsigned long LOCKOUT_MS = 30000UL;

enum LoginStage { STAGE_PASSWORD, STAGE_LOCKED, STAGE_OK };
LoginStage    tftStage     = STAGE_PASSWORD;
char          tftInput[PIN_LEN + 1] = {0};
uint8_t       tftInputLen  = 0;
uint8_t       tftFailCount = 0;
unsigned long tftLockUntil = 0;

// Web session  (single token, stored in RAM only)
static char   sessionToken[17] = {0};
static bool   sessionActive    = false;
static uint8_t  webFail        = 0;
static unsigned long webLockUntil = 0;

// ============================================================
// SYSTEM STATE
// ============================================================
enum SystemMode { MODE_ECO, MODE_COMFORT, MODE_SLEEP };
SystemMode currentMode = MODE_COMFORT;

float temperature    = 22.0f;
float humidity       = 50.0f;
int   lightLevel     = 300;
bool  motionDetected = false;
bool  alarmArmed     = false;
bool  heatingOn      = false;
float targetTemp     = 21.0f;

float pidIntegral   = 0.0f;
float pidLastError  = 0.0f;
float pidDerivative = 0.0f;
static constexpr float PID_ALPHA = 0.3f;

float dailyUsed  = 0.0f;
float dailySaved = 0.0f;
float dailyCost  = 0.0f;

unsigned long lastMotionTime = 0;
unsigned long lastTouchTime  = 0;
unsigned long dayStart       = 0;
bool          wifiConnected  = false;
bool          alarmTriggered = false;
unsigned long alarmBlinkLast = 0;
bool          alarmBlinkSt   = false;

enum TftPage { PAGE_MEASURE, PAGE_SETTINGS };
TftPage currentPage = PAGE_MEASURE;

unsigned long tSensor  = 0;
unsigned long tDisplay = 0;
unsigned long tPID     = 0;
unsigned long tPot     = 0;
unsigned long tEnergy  = 0;

static constexpr unsigned long T_SENSOR  = 1000UL;
static constexpr unsigned long T_DISPLAY =  500UL;
static constexpr unsigned long T_PID     = 1000UL;
static constexpr unsigned long T_POT     =  100UL;
static constexpr unsigned long T_ENERGY  = 60000UL;
static constexpr unsigned long ECO_TO    = 300000UL;
static constexpr unsigned long DAY_MS    = 86400000UL;
static constexpr unsigned long DEBOUNCE  =  200UL;

// ============================================================
// FORWARD DECLARATIONS
// ============================================================
bool        rectHit(int x, int y, const Rect& r);
const char* getModeString();
void        generateSessionToken();
bool        validatePin(const char* p);

void drawLoginScreen();
void drawPinDots();
void drawKeypad();
void showLoginError(const char* msg);
void showLockoutScreen();
void checkTouchLogin(unsigned long now);
void handleKeypadTouch(int key);

void drawPageFrame(const char* title, uint16_t hdrColor);
void drawTabBar();
void drawMeasurePage();
void drawSettingsPage();
void updateMeasurePage();
void updateSettingsPage();
void drawModeButtons();
void drawAlarmButton();
void drawTempControl();

void readSensors();
void checkTouch();
void handleTouchMode(SystemMode m);
void handleTouchAlarm();
void handleTouchTempAdjust(float d);
void checkButtons();
void handleModeButton();
void handleAlarmButton();
void readPotentiometers();
void updatePIDControl();
void updateStatusLEDs();
void checkEcoMode(unsigned long now);
void checkAlarmTrigger();
void updateEnergyTracking(unsigned long now);

void connectWiFi();
void handleWebClients();
void sendLoginPage(WiFiClient& c, const char* err);
void sendDashboardPage(WiFiClient& c);
void sendJsonResponse(WiFiClient& c);
void send302(WiFiClient& c, const char* loc);
void sendLockoutPage(WiFiClient& c);
bool checkSessionCookie(const char* hdr);

// ============================================================
// UTILITIES
// ============================================================
bool rectHit(int x, int y, const Rect& r) {
  return (x >= r.x && x < r.x + r.w &&
          y >= r.y && y < r.y + r.h);
}

const char* getModeString() {
  switch (currentMode) {
    case MODE_ECO:     return "eco";
    case MODE_COMFORT: return "comfort";
    case MODE_SLEEP:   return "sleep";
  }
  return "comfort";
}

void generateSessionToken() {
  uint32_t a = (uint32_t)millis() ^ ((uint32_t)analogRead(A3) << 16);
  uint32_t b = (uint32_t)millis() ^ ((uint32_t)analogRead(A4) <<  8);
  snprintf(sessionToken, sizeof(sessionToken), "%08X%08X",
           (unsigned int)a, (unsigned int)b);
  sessionActive = true;
}

bool validatePin(const char* p) {
  return (strncmp(p, USER_PASS, PIN_LEN) == 0);
}

// ============================================================
// SETUP
// ============================================================
void setup() {
  // Do NOT block on Serial – MKR WiFi 1010 has no native USB-CDC.
  Serial.begin(115200);

  Wire.begin();       // I2C first (FT6206 + SHT40 are both I2C)

  tft.begin();
  tft.setRotation(1);

  // Splash (short)
  tft.fillScreen(C_BBLUE);
  tft.setTextColor(C_WHITE); tft.setTextSize(3);
  tft.setCursor(18, 50);  tft.println(F("Smart Home"));
  tft.setTextSize(2);
  tft.setCursor(18, 100); tft.println(F("Energy & Wellness"));
  tft.setTextColor(C_MINT); tft.setTextSize(1);
  tft.setCursor(18, 135); tft.println(F("2-Page Dashboard  |  PIN Login"));
  delay(800);

  // FT6206 (I2C 0x38, threshold 40)
  if (!touch.begin(40)) Serial.println(F("FT6206 not found"));
  else                   Serial.println(F("FT6206 OK"));

  // SHT40 (I2C 0x44)
  Wire.beginTransmission(0x44);
  if (Wire.endTransmission() == 0) {
    bool ok = false;
    for (int i = 0; i < 3 && !ok; i++) { ok = sht40.begin(); if (!ok) delay(100); }
    Serial.println(ok ? F("SHT40 OK") : F("SHT40 init failed"));
  } else {
    Serial.println(F("SHT40 not found – using defaults"));
  }

  // GPIO
  pinMode(PIR_PIN,       INPUT);
  pinMode(BTN_MODE_PIN,  INPUT);
  pinMode(BTN_ALARM_PIN, INPUT);
  pinMode(LDR_PIN,       INPUT);
  pinMode(POT_TEMP_PIN,  INPUT);
  pinMode(LED_RED_PIN,   OUTPUT);
  pinMode(LED_GREEN_PIN, OUTPUT);
  digitalWrite(LED_RED_PIN,   LOW);
  digitalWrite(LED_GREEN_PIN, LOW);

  lastMotionTime = millis();
  dayStart       = millis();

  connectWiFi();

  tftStage    = STAGE_PASSWORD;
  tftInputLen = 0;
  memset(tftInput, 0, sizeof(tftInput));
  drawLoginScreen();

  Serial.println(F("Ready."));
}

// ============================================================
// MAIN LOOP
// ============================================================
void loop() {
  unsigned long now = millis();

  // Lockout countdown
  if (tftStage == STAGE_LOCKED) {
    if (now >= tftLockUntil) {
      tftFailCount = 0;
      tftStage     = STAGE_PASSWORD;
      tftInputLen  = 0;
      memset(tftInput, 0, sizeof(tftInput));
      drawLoginScreen();
    } else {
      static unsigned long lastCD = 0;
      if (now - lastCD >= 1000UL) { showLockoutScreen(); lastCD = now; }
    }
    if (wifiConnected) handleWebClients();
    return;
  }

  // Waiting for PIN
  if (tftStage != STAGE_OK) {
    checkTouchLogin(now);
    if (wifiConnected) handleWebClients();
    return;
  }

  // Normal dashboard operation
  if (now - tSensor  >= T_SENSOR)  { readSensors();        tSensor  = now; }
  checkTouch();
  checkButtons();
  if (now - tPot     >= T_POT)     { readPotentiometers();  tPot     = now; }
  if (now - tPID     >= T_PID)     { updatePIDControl();    tPID     = now; }
  updateStatusLEDs();
  checkEcoMode(now);
  checkAlarmTrigger();
  if (now - tDisplay >= T_DISPLAY) {
    if (currentPage == PAGE_MEASURE) updateMeasurePage();
    else                             updateSettingsPage();
    tDisplay = now;
  }
  updateEnergyTracking(now);
  if (wifiConnected) handleWebClients();
}

// ============================================================
// TFT LOGIN
// ============================================================
void checkTouchLogin(unsigned long now) {
  if (!touch.touched()) return;
  if (now - lastTouchTime < DEBOUNCE) return;
  TS_Point p = touch.getPoint();
  // Coordinate transform for rotation=1 (landscape, USB connector right)
  int tx = map(p.y, 0, 320, 320, 0);
  int ty = map(p.x, 0, 240,   0, 240);
  int key = keypadHit(tx, ty);
  if (key >= 0) handleKeypadTouch(key);
  lastTouchTime = now;
}

void handleKeypadTouch(int key) {

  if (key == 10) {          // DEL
    if (tftInputLen > 0) {
      tftInput[--tftInputLen] = '\0';
      drawPinDots();
    }
    return;
  }

  if (key == 11) {          // OK / submit
    if (tftInputLen < PIN_LEN) return;

    if (validatePin(tftInput)) {
      // ── SUCCESS ──────────────────────────────
      tftFailCount = 0;
      tftStage     = STAGE_OK;
      tftInputLen  = 0;
      memset(tftInput, 0, sizeof(tftInput));
      generateSessionToken();
      Serial.println(F("PIN OK"));
      currentPage = PAGE_MEASURE;
      drawMeasurePage();

    } else {
      // ── FAIL ─────────────────────────────────
      tftFailCount++;
      Serial.print(F("PIN fail #")); Serial.println(tftFailCount);

      // Flash all 6 dots red briefly
      const int DOT_SP = 24;
      int sx = (SCR_W - (PIN_LEN - 1) * DOT_SP) / 2;
      tft.fillRect(0, 44, SCR_W, 28, C_BLACK);
      for (int i = 0; i < PIN_LEN; i++)
        tft.fillCircle(sx + i * DOT_SP, 58, 7, C_RED);
      delay(350);

      if (tftFailCount >= MAX_ATTEMPTS) {
        tftStage     = STAGE_LOCKED;
        tftLockUntil = millis() + LOCKOUT_MS;
        showLockoutScreen();
      } else {
        char msg[34];
        snprintf(msg, sizeof(msg), "Wrong PIN! %d attempt(s) left",
                 MAX_ATTEMPTS - tftFailCount);
        showLoginError(msg);
        delay(1400);
        tftInputLen = 0;
        memset(tftInput, 0, sizeof(tftInput));
        drawLoginScreen();
      }
    }
    return;
  }

  // Digit 0-9
  if (tftInputLen < PIN_LEN) {
    tftInput[tftInputLen++] = '0' + key;
    tftInput[tftInputLen]   = '\0';
    drawPinDots();
    // Auto-submit when 6th digit is entered
    if (tftInputLen == PIN_LEN) {
      delay(120);              // brief pause so last dot is visible
      handleKeypadTouch(11);
    }
  }
}

// ── Full login screen ──────────────────────────────────────
void drawLoginScreen() {
  tft.fillScreen(C_BLACK);

  // Header bar  (44px tall on login screen, slightly taller than dashboard)
  tft.fillRect(0, 0, SCR_W, 44, C_BBLUE);

  // Padlock icon  (body 14×11 + shackle U-shape)
  const int lx = 10, ly = 9;
  tft.fillRect(lx,     ly + 9, 14, 11, C_WHITE);
  tft.fillRect(lx + 1, ly +10, 12,  9, C_BBLUE);
  tft.drawRect(lx + 4, ly + 2,  6,  9, C_WHITE);
  tft.fillRect(lx + 5, ly + 2,  4,  4, C_BLACK);
  tft.fillRect(lx + 5, ly +10,  4,  5, C_WHITE);

  // Title
  tft.setTextColor(C_WHITE); tft.setTextSize(2);
  tft.setCursor(32, 15);
  tft.print(F("Enter PIN"));

  // Attempt indicator (top-right): green = remaining, red = used
  for (uint8_t i = 0; i < MAX_ATTEMPTS; i++) {
    uint16_t col = (i < (MAX_ATTEMPTS - tftFailCount)) ? C_LGREEN : C_DRED;
    tft.fillCircle(SCR_W - 10 - (int)i * 14, 22, 4, col);
  }

  drawPinDots();
  drawKeypad();
}

// ── 6 PIN indicator dots ───────────────────────────────────
// Empty outline = not entered | Filled blue = entered
void drawPinDots() {
  tft.fillRect(0, 44, SCR_W, 26, C_BLACK);
  const int DOT_R  = 7;
  const int DOT_SP = 24;
  int sx = (SCR_W - (PIN_LEN - 1) * DOT_SP) / 2;
  const int y = 58;
  for (int i = 0; i < PIN_LEN; i++) {
    int cx = sx + i * DOT_SP;
    if (i < (int)tftInputLen) {
      tft.fillCircle(cx, y, DOT_R, C_DOT_FILL);
    } else {
      tft.fillCircle(cx, y, DOT_R,     C_BLACK);
      tft.drawCircle(cx, y, DOT_R,     C_DOT_EMPTY);
      tft.drawCircle(cx, y, DOT_R - 1, C_DOT_EMPTY);
    }
  }
}

// ── Phone-style circular keypad ───────────────────────────
// Layout:  1 2 3 / 4 5 6 / 7 8 9 / ← 0 ✓
void drawKeypad() {
  static const char digits[4][3] = {
    {'1','2','3'}, {'4','5','6'}, {'7','8','9'}, {' ','0',' '}
  };
  for (int r = 0; r < 4; r++) {
    for (int c = 0; c < 3; c++) {
      int cx = KEY_X0 + c * KEY_STP;
      int cy = KEY_Y0 + r * KEY_STP;

      const bool isDel = (r == 3 && c == 0);
      const bool isOK  = (r == 3 && c == 2);

      // Fill circle
      uint16_t fill = isDel ? C_KEY_DEL : (isOK ? C_KEY_OK : C_KEY_BG);
      tft.fillCircle(cx, cy, KEY_R, fill);

      // Ring  (2 pixels thick)
      uint16_t ring = isDel ? C_RED : (isOK ? C_LGREEN : C_KEY_RING);
      tft.drawCircle(cx, cy, KEY_R,     ring);
      tft.drawCircle(cx, cy, KEY_R - 1, ring);

      if (isDel) {
        // Back-arrow  ←
        tft.drawFastHLine(cx - 7, cy,     14, C_WHITE);
        tft.drawLine(cx - 7, cy,     cx - 3, cy - 5, C_WHITE);
        tft.drawLine(cx - 7, cy,     cx - 3, cy + 5, C_WHITE);
        // Thicken arrow
        tft.drawLine(cx - 7, cy + 1, cx - 3, cy - 4, C_WHITE);
        tft.drawLine(cx - 7, cy - 1, cx - 3, cy + 4, C_WHITE);

      } else if (isOK) {
        // Checkmark  ✓
        tft.drawLine(cx - 6, cy,     cx - 1, cy + 5, C_WHITE);
        tft.drawLine(cx - 6, cy + 1, cx - 1, cy + 6, C_WHITE);
        tft.drawLine(cx - 1, cy + 5, cx + 7, cy - 4, C_WHITE);
        tft.drawLine(cx - 1, cy + 6, cx + 7, cy - 3, C_WHITE);

      } else {
        // Digit  (size-2 char = 12×16px, centred in circle)
        tft.setTextColor(C_WHITE); tft.setTextSize(2);
        tft.setCursor(cx - 6, cy - 8);
        tft.print(digits[r][c]);
      }
    }
  }
}

// ── Login error banner ─────────────────────────────────────
void showLoginError(const char* msg) {
  tft.fillRect(0, 44, SCR_W, 26, C_BLACK);
  tft.fillRoundRect(4, 47, SCR_W - 8, 21, 4, C_DRED);
  tft.setTextColor(C_WHITE); tft.setTextSize(1);
  int cw = (int)strlen(msg) * 6;
  tft.setCursor((SCR_W - cw) / 2, 54);
  tft.print(msg);
}

// ── Lockout screen ─────────────────────────────────────────
void showLockoutScreen() {
  tft.fillScreen(C_BLACK);
  tft.fillRect(0, 0, SCR_W, 38, C_RED);
  tft.setTextColor(C_WHITE); tft.setTextSize(2);
  tft.setCursor(10, 12); tft.println(F("ACCESS LOCKED"));
  tft.setTextColor(C_AMBER); tft.setTextSize(2);
  tft.setCursor(20, 60); tft.println(F("Too many failed"));
  tft.setCursor(20, 85); tft.println(F("PIN attempts."));
  unsigned long rem = (tftLockUntil > millis())
                      ? (tftLockUntil - millis()) / 1000 + 1 : 0;
  tft.setTextColor(C_WHITE); tft.setTextSize(2);
  tft.setCursor(20, 125);
  tft.print(F("Retry in ")); tft.print(rem); tft.println(F(" s  "));
}

// ============================================================
// PAGE FRAME  (shared header + tab bar)
// ============================================================
void drawPageFrame(const char* title, uint16_t hdrColor) {
  tft.fillScreen(C_BLACK);
  tft.fillRect(0, 0, SCR_W, HDR_H, hdrColor);
  tft.setTextColor(C_WHITE); tft.setTextSize(2);
  tft.setCursor(10, 11); tft.print(title);

  // IP address in top-right corner (small)
  if (wifiConnected) {
    tft.setTextSize(1); tft.setTextColor(C_LGRAY);
    char ipStr[18];
    IPAddress ip = WiFi.localIP();
    snprintf(ipStr, sizeof(ipStr), "%d.%d.%d.%d",
             ip[0], ip[1], ip[2], ip[3]);
    tft.setCursor(SCR_W - (int)strlen(ipStr) * 6 - 4, 15);
    tft.print(ipStr);
  }
  drawTabBar();
}

void drawTabBar() {
  tft.fillRect(0, TAB_Y, SCR_W, TAB_H, C_DGRAY);
  tft.drawFastVLine(SCR_W / 2, TAB_Y, TAB_H, C_MGRAY);

  bool mA = (currentPage == PAGE_MEASURE);
  tft.fillRect(0, TAB_Y, SCR_W/2, TAB_H, mA ? C_TBLUE : C_DGRAY);
  tft.setTextColor(mA ? C_WHITE : C_LGRAY); tft.setTextSize(1);
  tft.setCursor(8, TAB_Y + 12); tft.print(F("MEASUREMENTS"));

  bool sA = (currentPage == PAGE_SETTINGS);
  tft.fillRect(SCR_W/2, TAB_Y, SCR_W/2, TAB_H, sA ? C_TGREEN : C_DGRAY);
  tft.setTextColor(sA ? C_WHITE : C_LGRAY);
  tft.setCursor(SCR_W/2 + 12, TAB_Y + 12); tft.print(F("SETTINGS"));
}

// ============================================================
// PAGE 1 – MEASUREMENTS
// ============================================================
void drawMeasurePage() {
  currentPage = PAGE_MEASURE;
  drawPageFrame("Measurements", C_BBLUE);

  // Static row labels – drawn once, not erased on update
  tft.setTextColor(C_LGRAY); tft.setTextSize(1);
  const int lx = 8;
  const int dy = 22;
  tft.setCursor(lx, BODY_Y + 4);       tft.print(F("Temperature"));
  tft.setCursor(lx, BODY_Y + 4 + dy);  tft.print(F("Humidity"));
  tft.setCursor(lx, BODY_Y + 4 + dy*2);tft.print(F("Light"));
  tft.setCursor(lx, BODY_Y + 4 + dy*3);tft.print(F("Motion"));
  tft.setCursor(lx, BODY_Y + 4 + dy*4);tft.print(F("Energy Used"));
  tft.setCursor(lx, BODY_Y + 4 + dy*5);tft.print(F("Energy Saved"));
  tft.setCursor(lx, BODY_Y + 4 + dy*6);tft.print(F("Cost"));

  // Separator line above tab bar
  tft.drawFastHLine(0, BODY_Y + 4 + dy*7, SCR_W, C_DGRAY);

  updateMeasurePage();
}

// Update only the value column (no full redraw needed)
void updateMeasurePage() {
  const int vx = 155;    // value column x
  const int dy = 22;     // row spacing (matches drawMeasurePage labels)

  // Clear only the value area
  tft.fillRect(vx, BODY_Y, SCR_W - vx, dy * 7, C_BLACK);

  tft.setTextSize(2);

  tft.setTextColor(C_LBLUE);
  tft.setCursor(vx, BODY_Y + 4);
  tft.print(temperature, 1); tft.print(F(" C"));

  tft.setTextColor(C_MINT);
  tft.setCursor(vx, BODY_Y + 4 + dy);
  tft.print((int)humidity); tft.print(F(" %"));

  tft.setTextColor(C_AMBER);
  tft.setCursor(vx, BODY_Y + 4 + dy*2);
  tft.print(lightLevel); tft.print(F(" lx"));

  // Motion badge
  tft.setTextSize(1);
  if (motionDetected) {
    tft.fillRoundRect(vx, BODY_Y + 4 + dy*3, 78, 14, 3, C_RED);
    tft.setTextColor(C_WHITE);
    tft.setCursor(vx + 6, BODY_Y + 4 + dy*3 + 3);
    tft.print(F("DETECTED"));
  } else {
    tft.fillRoundRect(vx, BODY_Y + 4 + dy*3, 58, 14, 3, C_DGRAY);
    tft.setTextColor(C_LGRAY);
    tft.setCursor(vx + 6, BODY_Y + 4 + dy*3 + 3);
    tft.print(F("CLEAR"));
  }

  tft.setTextColor(C_ORANGE); tft.setTextSize(2);
  tft.setCursor(vx, BODY_Y + 4 + dy*4);
  tft.print(dailyUsed, 2); tft.print(F(" kWh"));

  tft.setTextColor(C_LGREEN); tft.setTextSize(2);
  tft.setCursor(vx, BODY_Y + 4 + dy*5);
  tft.print(dailySaved, 2); tft.print(F(" kWh"));

  tft.setTextColor(C_AMBER); tft.setTextSize(2);
  tft.setCursor(vx, BODY_Y + 4 + dy*6);
  tft.print(F("\xA3")); tft.print(dailyCost, 2);
}

// ============================================================
// PAGE 2 – SETTINGS
// ============================================================
//
//  Row layout (absolute Y, verified all < TAB_Y=208):
//
//  y=40  "Target Temperature" label
//  y=50  [ - ] temp value [ + ]      (buttons h=36, bottom=86)
//  y=92  "Mode" label
//  y=102 [ECO] [COMFORT] [SLEEP]     (buttons h=32, bottom=134)
//  y=142 "Alarm" label
//  y=152 [    ALARM: OFF/ARMED   ]   (button  h=30, bottom=182)
//  y=188 Heating:  [ ON / OFF ]      (badge   h=16, bottom=204)
//
// ============================================================
void drawSettingsPage() {
  currentPage = PAGE_SETTINGS;
  drawPageFrame("Settings", C_DGREEN);

  // Section labels
  tft.setTextColor(C_LGRAY); tft.setTextSize(1);
  tft.setCursor(8, 40);  tft.print(F("Target Temperature"));
  tft.setCursor(8, 92);  tft.print(F("Mode"));
  tft.setCursor(8, 142); tft.print(F("Alarm"));
  tft.setCursor(8, 188); tft.print(F("Heating:"));

  drawTempControl();
  drawModeButtons();
  drawAlarmButton();
  updateSettingsPage();
}

// Update only the dynamic parts (temp value + heating badge)
void updateSettingsPage() {
  // Temperature value – clear the gap between [-] and [+], then redraw
  const int gapX = btnTempDown.x + btnTempDown.w;   // 58
  const int gapW = btnTempUp.x - gapX;              // 204
  tft.fillRect(gapX, btnTempDown.y, gapW, btnTempDown.h, C_BLACK);

  char buf[8]; snprintf(buf, sizeof(buf), "%4.1f", targetTemp);
  // Approx text width at size 2: each char ~12px + degree char ~12px
  int tw = (int)strlen(buf) * 12 + 12;
  tft.setTextColor(C_LGREEN); tft.setTextSize(2);
  tft.setCursor(gapX + (gapW - tw) / 2,
                btnTempDown.y + (btnTempDown.h - 16) / 2);
  tft.print(buf); tft.print(F("\xB0"));  // ° symbol

  // Heating badge at y=188
  const int heatBadgeX = 72;   // just after "Heating:" label (~64px wide)
  const int heatY      = 188;
  tft.fillRect(heatBadgeX, heatY, 70, 16, C_BLACK);
  if (heatingOn) {
    tft.fillRoundRect(heatBadgeX, heatY, 50, 16, 3, C_RED);
    tft.setTextColor(C_WHITE); tft.setTextSize(1);
    tft.setCursor(heatBadgeX + 14, heatY + 4); tft.print(F("ON"));
  } else {
    tft.fillRoundRect(heatBadgeX, heatY, 50, 16, 3, C_DGRAY);
    tft.setTextColor(C_LGRAY); tft.setTextSize(1);
    tft.setCursor(heatBadgeX + 10, heatY + 4); tft.print(F("OFF"));
  }
}

void drawTempControl() {
  // [ - ] left button
  tft.fillRoundRect(btnTempDown.x, btnTempDown.y,
                    btnTempDown.w, btnTempDown.h, 6, C_DGREEN);
  tft.setTextColor(C_WHITE); tft.setTextSize(2);
  tft.setCursor(btnTempDown.x + 16,
                btnTempDown.y + (btnTempDown.h - 16) / 2);
  tft.print(F("-"));

  // [ + ] right button
  tft.fillRoundRect(btnTempUp.x, btnTempUp.y,
                    btnTempUp.w, btnTempUp.h, 6, C_DGREEN);
  tft.setTextColor(C_WHITE); tft.setTextSize(2);
  tft.setCursor(btnTempUp.x + 16,
                btnTempUp.y + (btnTempUp.h - 16) / 2);
  tft.print(F("+"));
}

void drawModeButtons() {
  // Three equally-spaced buttons across the full width
  struct { const Rect* r; const char* lbl; bool active; } mb[] = {
    { &btnEco,     "ECO",     currentMode == MODE_ECO     },
    { &btnComfort, "COMFORT", currentMode == MODE_COMFORT },
    { &btnSleep,   "SLEEP",   currentMode == MODE_SLEEP   },
  };
  for (auto& b : mb) {
    uint16_t bg = b.active ? C_LGREEN : C_DGRAY;
    uint16_t fg = b.active ? C_BLACK  : C_LGRAY;
    tft.fillRoundRect(b.r->x, b.r->y, b.r->w, b.r->h, 5, bg);
    tft.setTextColor(fg); tft.setTextSize(1);
    int lw = strlen(b.lbl) * 6;
    tft.setCursor(b.r->x + (b.r->w - lw) / 2,
                  b.r->y + (b.r->h -  8) / 2);
    tft.print(b.lbl);
  }
}

void drawAlarmButton() {
  uint16_t bg = alarmArmed ? C_RED   : C_DGRAY;
  uint16_t fg = alarmArmed ? C_WHITE : C_LGRAY;
  tft.fillRoundRect(btnAlarm.x, btnAlarm.y,
                    btnAlarm.w, btnAlarm.h, 5, bg);
  tft.setTextColor(fg); tft.setTextSize(1);
  const char* lbl = alarmArmed ? "ALARM: ARMED" : "ALARM: OFF";
  int lw = strlen(lbl) * 6;
  tft.setCursor(btnAlarm.x + (btnAlarm.w - lw) / 2,
                btnAlarm.y + (btnAlarm.h -  8) / 2);
  tft.print(lbl);
}

// ============================================================
// TOUCH HANDLING (dashboard pages)
// ============================================================
void checkTouch() {
  if (!touch.touched()) return;
  unsigned long now = millis();
  if (now - lastTouchTime < DEBOUNCE) return;

  TS_Point p = touch.getPoint();
  int tx = map(p.y, 0, 320, 320, 0);
  int ty = map(p.x, 0, 240,   0, 240);

  // Tab bar
  if (rectHit(tx, ty, tabMeasure)  && currentPage != PAGE_MEASURE)  {
    drawMeasurePage();  lastTouchTime = now; return;
  }
  if (rectHit(tx, ty, tabSettings) && currentPage != PAGE_SETTINGS) {
    drawSettingsPage(); lastTouchTime = now; return;
  }

  // Settings controls (Rects hold absolute screen Y)
  if (currentPage == PAGE_SETTINGS) {
    if      (rectHit(tx, ty, btnTempDown)) handleTouchTempAdjust(-0.5f);
    else if (rectHit(tx, ty, btnTempUp))   handleTouchTempAdjust( 0.5f);
    else if (rectHit(tx, ty, btnEco))      handleTouchMode(MODE_ECO);
    else if (rectHit(tx, ty, btnComfort))  handleTouchMode(MODE_COMFORT);
    else if (rectHit(tx, ty, btnSleep))    handleTouchMode(MODE_SLEEP);
    else if (rectHit(tx, ty, btnAlarm))    handleTouchAlarm();
  }

  lastTouchTime = now;
}

void handleTouchMode(SystemMode m) {
  currentMode = m;
  if      (m == MODE_ECO)     targetTemp = 18.0f;
  else if (m == MODE_COMFORT) targetTemp = 21.0f;
  else                        targetTemp = 19.0f;
  if (currentPage == PAGE_SETTINGS) { drawModeButtons(); updateSettingsPage(); }
}

void handleTouchAlarm() {
  alarmArmed = !alarmArmed; alarmTriggered = false;
  if (currentPage == PAGE_SETTINGS) drawAlarmButton();
}

void handleTouchTempAdjust(float d) {
  targetTemp = constrain(targetTemp + d, 15.0f, 30.0f);
  if (currentPage == PAGE_SETTINGS) updateSettingsPage();
}

// ============================================================
// PHYSICAL BUTTONS  (D3=mode cycle, D4=alarm toggle)
// ============================================================
void checkButtons() {
  static bool          lastMode  = false;
  static bool          lastAlarm = false;
  static unsigned long lastDB    = 0;
  bool mBtn = (digitalRead(BTN_MODE_PIN)  == HIGH);
  bool aBtn = (digitalRead(BTN_ALARM_PIN) == HIGH);
  if (millis() - lastDB > 50UL) {
    if (mBtn && !lastMode)  { handleModeButton();  lastDB = millis(); }
    if (aBtn && !lastAlarm) { handleAlarmButton(); lastDB = millis(); }
  }
  lastMode = mBtn; lastAlarm = aBtn;
}

void handleModeButton() {
  if      (currentMode == MODE_ECO)     { currentMode = MODE_COMFORT; targetTemp = 21.0f; }
  else if (currentMode == MODE_COMFORT) { currentMode = MODE_SLEEP;   targetTemp = 19.0f; }
  else                                  { currentMode = MODE_ECO;     targetTemp = 18.0f; }
  if (currentPage == PAGE_SETTINGS) { drawModeButtons(); updateSettingsPage(); }
}

void handleAlarmButton() {
  alarmArmed = !alarmArmed; alarmTriggered = false;
  if (currentPage == PAGE_SETTINGS) drawAlarmButton();
}

// ============================================================
// POTENTIOMETER  (A1 → target temperature 15-30°C)
// ============================================================
void readPotentiometers() {
  float pt = map(analogRead(POT_TEMP_PIN), 0, 1023, 150, 300) / 10.0f;
  if (fabsf(pt - targetTemp) > 0.5f) {
    targetTemp = pt;
    if (currentPage == PAGE_SETTINGS) updateSettingsPage();
  }
}

// ============================================================
// SENSORS
// ============================================================
void readSensors() {
  static unsigned long lastSHT = 0;
  if (millis() - lastSHT > 2000) {
    Wire.beginTransmission(0x44);
    if (Wire.endTransmission() == 0) {
      sht40.read();
      float t = sht40.getTemperature();
      float h = sht40.getHumidity();
      if (!isnan(t) && t >= -40.0f && t <= 125.0f) temperature = t;
      if (!isnan(h) && h >=   0.0f && h <= 100.0f) humidity    = h;
    }
    lastSHT = millis();
  }
  lightLevel     = map(analogRead(LDR_PIN), 0, 1023, 0, 1000);
  bool prev      = motionDetected;
  motionDetected = (digitalRead(PIR_PIN) == HIGH);
  if (motionDetected && !prev) {
    lastMotionTime = millis();
    Serial.println(F("Motion!"));
  }
}

// ============================================================
// PID CONTROL  (filtered derivative to suppress sensor noise)
// ============================================================
void updatePIDControl() {
  static constexpr float Kp = 2.0f, Ki = 0.1f, Kd = 1.0f;
  float err     = targetTemp - temperature;
  pidIntegral  += err;
  pidIntegral   = constrain(pidIntegral, -50.0f, 50.0f);
  float rawD    = err - pidLastError;
  pidDerivative = PID_ALPHA * rawD + (1.0f - PID_ALPHA) * pidDerivative;
  heatingOn     = (Kp * err + Ki * pidIntegral + Kd * pidDerivative) > 0.1f;
  pidLastError  = err;
}

// ============================================================
// STATUS LEDs
// LED_RED   – solid = heating on
// LED_GREEN – solid = system OK / slow blink = alarm armed
// ============================================================
void updateStatusLEDs() {
  digitalWrite(LED_RED_PIN, heatingOn ? HIGH : LOW);
  if (alarmArmed) {
    unsigned long now = millis();
    if (now - alarmBlinkLast >= 500UL) {
      alarmBlinkSt = !alarmBlinkSt;
      digitalWrite(LED_GREEN_PIN, alarmBlinkSt ? HIGH : LOW);
      alarmBlinkLast = now;
    }
  } else {
    digitalWrite(LED_GREEN_PIN, HIGH);
    alarmBlinkSt = false;
  }
}

// ============================================================
// ECO AUTO-SWITCH  (no motion for ECO_TO ms → force ECO mode)
// ============================================================
void checkEcoMode(unsigned long now) {
  if (currentMode == MODE_ECO) return;
  if (now - lastMotionTime > ECO_TO) {
    currentMode = MODE_ECO; targetTemp = 18.0f;
    Serial.println(F("Auto ECO"));
    if (currentPage == PAGE_SETTINGS) { drawModeButtons(); updateSettingsPage(); }
  }
}

// ============================================================
// ALARM TRIGGER  (non-blocking LED blink)
// ============================================================
void checkAlarmTrigger() {
  if (!alarmArmed || !motionDetected) return;
  static uint8_t       blink = 0;
  static unsigned long lb    = 0;
  if (!alarmTriggered) {
    alarmTriggered = true; blink = 0;
    Serial.println(F("*** ALARM TRIGGERED ***"));
  }
  if (blink < 20) {
    unsigned long now = millis();
    if (now - lb >= 100UL) {
      blink++;
      digitalWrite(LED_RED_PIN, (blink % 2 == 0) ? HIGH : LOW);
      lb = now;
    }
  }
}

// ============================================================
// ENERGY TRACKING  (accumulate per minute, reset daily)
// ============================================================
void updateEnergyTracking(unsigned long now) {
  if (now - dayStart >= DAY_MS) {
    dailyUsed = dailySaved = dailyCost = 0.0f;
    dayStart = now;
    Serial.println(F("Energy counters reset"));
  }
  if (now - tEnergy >= T_ENERGY) {
    if (heatingOn) dailyUsed  += 0.1f;
    else           dailySaved += 0.05f;
    dailyCost  = dailyUsed * 0.30f;
    tEnergy = now;
  }
}

// ============================================================
// WIFI  (begin() called exactly once, then status polled)
// Calling begin() inside a loop restarts the NINA driver
// and causes the MKR WiFi 1010 to hang.
// ============================================================
void connectWiFi() {
  tft.fillScreen(C_BLACK);
  tft.setTextColor(C_LBLUE); tft.setTextSize(2);
  tft.setCursor(10, 55); tft.println(F("Connecting WiFi..."));
  tft.setTextSize(1); tft.setTextColor(C_LGRAY);
  tft.setCursor(10, 82); tft.print(SECRET_SSID);

  WiFi.begin(SECRET_SSID, SECRET_PASS);

  unsigned long t0 = millis(), tDot = millis();
  int  dotX = 10; bool connected = false;

  while (millis() - t0 < 20000UL) {
    if (WiFi.status() == WL_CONNECTED) { connected = true; break; }
    if (millis() - tDot >= 600UL) {
      tft.setTextColor(C_LBLUE); tft.setTextSize(2);
      tft.setCursor(dotX, 105); tft.print(F("."));
      dotX += 14;
      if (dotX > 290) { tft.fillRect(0, 100, SCR_W, 22, C_BLACK); dotX = 10; }
      tDot = millis();
    }
    delay(100);
  }

  if (connected) {
    wifiConnected = true;
    server.begin();
    IPAddress ip = WiFi.localIP();
    Serial.print(F("IP: ")); Serial.println(ip);

    tft.fillScreen(C_BLACK);
    tft.fillRect(0, 0, SCR_W, 36, C_DGREEN);
    tft.setTextColor(C_WHITE); tft.setTextSize(2);
    tft.setCursor(10, 11); tft.println(F("WiFi Connected!"));
    tft.setTextColor(C_LGREEN); tft.setTextSize(2);
    tft.setCursor(10, 50); tft.print(ip);
    tft.setTextColor(C_LGRAY); tft.setTextSize(1);
    tft.setCursor(10, 78); tft.println(F("Open browser and enter PIN"));
    delay(1500);
  } else {
    wifiConnected = false;
    Serial.println(F("WiFi failed – standalone mode"));
    tft.fillScreen(C_BLACK);
    tft.fillRect(0, 0, SCR_W, 36, C_DRED);
    tft.setTextColor(C_WHITE); tft.setTextSize(2);
    tft.setCursor(10, 11); tft.println(F("WiFi Failed"));
    tft.setTextColor(C_LGRAY); tft.setTextSize(2);
    tft.setCursor(10, 50); tft.println(F("Standalone mode"));
    tft.setTextSize(1);
    tft.setCursor(10, 78); tft.println(F("Touch screen still works"));
    delay(1500);
  }
}

// ============================================================
// WEB SERVER
// ============================================================
// CK: send one HTTP Transfer-Encoding: chunked fragment
#define CK(s) { \
  const char* _s = (s); \
  client.print(strlen(_s), HEX); \
  client.print(F("\r\n")); \
  client.print(_s); \
  client.print(F("\r\n")); \
}

void handleWebClients() {
  WiFiClient client = server.available();
  if (!client) return;

  // Short non-blocking wait (300 ms max)
  unsigned long t0 = millis();
  while (!client.available() && millis() - t0 < 300) delay(1);
  if (!client.available()) { client.stop(); return; }

  // Request line (capped at 127 chars)
  char req[128] = {0}; int ri = 0;
  while (client.available() && ri < 126) {
    char c = client.read(); if (c == '\n') break; req[ri++] = c;
  }
  req[ri] = '\0';

  // Headers – capture Cookie and Content-Length
  char cookie[80] = {0}, body[80] = {0}; int clen = 0;
  while (client.available()) {
    char line[128] = {0}; int li = 0;
    while (client.available() && li < 126) {
      char c = client.read(); if (c == '\n') break; line[li++] = c;
    }
    if (li > 0 && line[li-1] == '\r') line[--li] = '\0';
    if (li == 0) break;
    if (strncmp(line, "Cookie: ",         8) == 0) strncpy(cookie, line + 8,  79);
    if (strncmp(line, "Content-Length: ", 16) == 0) clen = atoi(line + 16);
  }

  // POST body
  if (clen > 0) {
    int tr = (clen < 79) ? clen : 79, br = 0; t0 = millis();
    while (br < tr && millis() - t0 < 500)
      if (client.available()) body[br++] = client.read();
    body[br] = '\0';
  }

  // ── POST /login ───────────────────────────────────────────
  if (strstr(req, "POST /login ")) {
    if (millis() < webLockUntil) { sendLockoutPage(client); client.stop(); return; }
    char pwd[PIN_LEN + 1] = {0};
    char* p = strstr(body, "pwd="); if (p) strncpy(pwd, p + 4, PIN_LEN);
    if (validatePin(pwd)) {
      webFail = 0; generateSessionToken();
      if (tftStage != STAGE_OK) { tftStage = STAGE_OK; drawMeasurePage(); }
      Serial.println(F("Web login OK"));
      send302(client, "/");
    } else {
      webFail++;
      if (webFail >= MAX_ATTEMPTS) {
        webLockUntil = millis() + LOCKOUT_MS; webFail = 0;
        sendLockoutPage(client);
      } else {
        char em[44];
        snprintf(em, sizeof(em), "Wrong PIN. %d attempt(s) left.",
                 MAX_ATTEMPTS - webFail);
        sendLoginPage(client, em);
      }
    }
    client.stop(); return;
  }

  // ── GET /logout ───────────────────────────────────────────
  if (strstr(req, "GET /logout ")) {
    sessionActive = false; memset(sessionToken, 0, sizeof(sessionToken));
    client.println(F("HTTP/1.1 302 Found"));
    client.println(F("Set-Cookie: sid=; Max-Age=0; Path=/"));
    client.println(F("Location: /"));
    client.println(F("Connection: close"));
    client.println();
    client.stop(); return;
  }

  // ── Auth check ────────────────────────────────────────────
  if (!sessionActive || !checkSessionCookie(cookie)) {
    sendLoginPage(client, ""); client.stop(); return;
  }

  // ── Authenticated routes ──────────────────────────────────
  if      (strstr(req, "GET /api/data "))          sendJsonResponse(client);
  else if (strstr(req, "POST /api/mode/eco "))      { handleTouchMode(MODE_ECO);     sendJsonResponse(client); }
  else if (strstr(req, "POST /api/mode/comfort "))  { handleTouchMode(MODE_COMFORT); sendJsonResponse(client); }
  else if (strstr(req, "POST /api/mode/sleep "))    { handleTouchMode(MODE_SLEEP);   sendJsonResponse(client); }
  else if (strstr(req, "POST /api/alarm "))         { handleTouchAlarm();            sendJsonResponse(client); }
  else if (strstr(req, "POST /api/temp/up "))       { handleTouchTempAdjust( 0.5f); sendJsonResponse(client); }
  else if (strstr(req, "POST /api/temp/down "))     { handleTouchTempAdjust(-0.5f); sendJsonResponse(client); }
  else                                               sendDashboardPage(client);

  delay(1); client.stop();
}

bool checkSessionCookie(const char* h) {
  char s[24]; snprintf(s, sizeof(s), "sid=%s", sessionToken);
  return sessionActive && (strstr(h, s) != nullptr);
}

void send302(WiFiClient& client, const char* loc) {
  client.println(F("HTTP/1.1 302 Found"));
  char cl[80];
  snprintf(cl, sizeof(cl), "Set-Cookie: sid=%s; Path=/; HttpOnly", sessionToken);
  client.println(cl);
  client.print(F("Location: ")); client.println(loc);
  client.println(F("Connection: close")); client.println();
}

// ============================================================
// JSON API
// ============================================================
void sendJsonResponse(WiFiClient& client) {
  StaticJsonDocument<256> doc;
  doc["temp"]    = serialized(String(temperature, 1));
  doc["hum"]     = serialized(String(humidity,    1));
  doc["light"]   = lightLevel;
  doc["motion"]  = motionDetected;
  doc["mode"]    = getModeString();
  doc["target"]  = serialized(String(targetTemp,  1));
  doc["heating"] = heatingOn;
  doc["alarm"]   = alarmArmed;
  doc["used"]    = serialized(String(dailyUsed,   2));
  doc["saved"]   = serialized(String(dailySaved,  2));
  doc["cost"]    = serialized(String(dailyCost,   2));
  String json; serializeJson(doc, json);
  client.println(F("HTTP/1.1 200 OK"));
  client.println(F("Content-Type: application/json"));
  client.println(F("Connection: close"));
  client.print(F("Content-Length: ")); client.println(json.length());
  client.println(); client.print(json);
}

// ============================================================
// WEB LOGIN PAGE  (PIN only, with dot indicators)
// ============================================================
void sendLoginPage(WiFiClient& client, const char* err) {
  client.println(F("HTTP/1.1 200 OK"));
  client.println(F("Content-Type: text/html; charset=utf-8"));
  client.println(F("Transfer-Encoding: chunked"));
  client.println(F("Connection: close")); client.println();

  CK("<!DOCTYPE html><html lang='en'><head><meta charset='UTF-8'>")
  CK("<meta name='viewport' content='width=device-width,initial-scale=1'>")
  CK("<title>Smart Home</title><style>")
  CK("*{margin:0;padding:0;box-sizing:border-box}")
  CK("body{font-family:system-ui,sans-serif;background:#0d1117;color:#e6edf3;"
     "min-height:100vh;display:flex;align-items:center;justify-content:center}")
  CK(".card{background:#161b22;border:1px solid #30363d;border-radius:18px;"
     "padding:36px 32px;width:320px;text-align:center}")
  CK(".icon{font-size:2.4em;margin-bottom:10px}")
  CK("h1{font-size:1.25em;font-weight:700;margin-bottom:6px}")
  CK(".sub{font-size:.82em;color:#8b949e;margin-bottom:22px}")
  CK(".dots{display:flex;justify-content:center;gap:12px;margin-bottom:20px}")
  CK(".dot{width:14px;height:14px;border-radius:50%;"
     "border:2px solid #30363d;transition:background .12s}")
  CK(".dot.on{background:#58a6ff;border-color:#58a6ff}")
  CK("input{width:100%;padding:11px;background:#0d1117;"
     "border:1px solid #30363d;border-radius:10px;color:#e6edf3;"
     "font-size:1.4em;letter-spacing:.4em;text-align:center;"
     "outline:none;margin-bottom:14px}")
  CK("input:focus{border-color:#58a6ff}")
  CK(".err{background:#3d1c1c;border:1px solid #f85149;border-radius:8px;"
     "padding:9px 12px;font-size:.82em;color:#f85149;"
     "margin-bottom:12px;display:none}")
  CK(".err.show{display:block}")
  CK("button{width:100%;padding:13px;background:#238636;border:none;"
     "border-radius:10px;color:#fff;font-size:.95em;"
     "font-weight:700;cursor:pointer}")
  CK("button:hover{background:#2ea043}")
  CK("</style></head><body><div class='card'>")
  CK("<div class='icon'>&#128274;</div>")
  CK("<h1>Smart Home</h1>")
  CK("<p class='sub'>Enter your 6-digit PIN</p>")
  {
    char eb[120];
    snprintf(eb, sizeof(eb), "<div class='err%s'>%s</div>",
             (err && err[0]) ? " show" : "",
             (err && err[0]) ? err : "");
    client.print(strlen(eb), HEX);
    client.print(F("\r\n")); client.print(eb); client.print(F("\r\n"));
  }
  CK("<div class='dots'>")
  CK("<div class='dot' id='d0'></div><div class='dot' id='d1'></div>")
  CK("<div class='dot' id='d2'></div><div class='dot' id='d3'></div>")
  CK("<div class='dot' id='d4'></div><div class='dot' id='d5'></div>")
  CK("</div>")
  CK("<form method='POST' action='/login' autocomplete='off'>")
  CK("<input type='password' name='pwd' id='pin' maxlength='6' "
     "inputmode='numeric' "
     "placeholder='&#9679;&#9679;&#9679;&#9679;&#9679;&#9679;' "
     "autofocus required>")
  CK("<button type='submit'>UNLOCK</button>")
  CK("</form>")
  CK("<script>")
  CK("var i=document.getElementById('pin');")
  CK("i.addEventListener('input',function(){")
  CK("for(var n=0;n<6;n++){")
  CK("document.getElementById('d'+n).className=")
  CK("'dot'+(n<i.value.length?' on':'');}});")
  CK("</script>")
  CK("</div></body></html>")
  client.print(F("0\r\n\r\n"));
}

// ============================================================
// WEB LOCKOUT PAGE
// ============================================================
void sendLockoutPage(WiFiClient& client) {
  unsigned long rem = (webLockUntil > millis())
                      ? (webLockUntil - millis()) / 1000 + 1 : 0;
  client.println(F("HTTP/1.1 429 Too Many Requests"));
  client.println(F("Content-Type: text/html; charset=utf-8"));
  client.println(F("Transfer-Encoding: chunked"));
  client.println(F("Connection: close")); client.println();
  CK("<!DOCTYPE html><html><head><meta charset='UTF-8'>")
  CK("<meta http-equiv='refresh' content='5'>")
  CK("<style>body{font-family:system-ui;background:#0d1117;color:#e6edf3;"
     "display:flex;align-items:center;justify-content:center;min-height:100vh}")
  CK(".b{background:#3d1c1c;border:2px solid #f85149;"
     "border-radius:14px;padding:36px;text-align:center;max-width:300px}")
  CK("h1{color:#f85149;font-size:1.5em}p{margin-top:8px}</style></head>")
  CK("<body><div class='b'><h1>&#128274; Locked</h1>")
  CK("<p>Too many failed PIN attempts.</p>")
  {
    char ln[50];
    snprintf(ln, sizeof(ln), "<p>Retry in %u seconds.</p>", (unsigned)rem);
    client.print(strlen(ln), HEX);
    client.print(F("\r\n")); client.print(ln); client.print(F("\r\n"));
  }
  CK("<p style='font-size:.8em;color:#8b949e;margin-top:14px'>"
     "Page auto-refreshes.</p>")
  CK("</div></body></html>")
  client.print(F("0\r\n\r\n"));
}

// ============================================================
// WEB DASHBOARD  (two tabs: Measurements + Settings)
// ============================================================
void sendDashboardPage(WiFiClient& client) {
  client.println(F("HTTP/1.1 200 OK"));
  client.println(F("Content-Type: text/html; charset=utf-8"));
  client.println(F("Transfer-Encoding: chunked"));
  client.println(F("Connection: close")); client.println();

  CK("<!DOCTYPE html><html lang='en'><head><meta charset='UTF-8'>")
  CK("<meta name='viewport' content='width=device-width,initial-scale=1'>")
  CK("<title>Smart Home</title><style>")
  CK("*{margin:0;padding:0;box-sizing:border-box}")
  CK("body{font-family:system-ui,sans-serif;"
     "background:#0d1117;color:#e6edf3;min-height:100vh}")
  CK(".hdr{background:#161b22;border-bottom:1px solid #30363d;"
     "padding:14px 20px;display:flex;"
     "justify-content:space-between;align-items:center}")
  CK(".ht{font-size:1.2em;font-weight:700;color:#58a6ff}")
  CK(".lo{font-size:.78em;color:#8b949e;text-decoration:none;"
     "border:1px solid #30363d;padding:5px 12px;border-radius:6px}")
  CK(".lo:hover{color:#e6edf3}")
  CK(".tabs{display:flex;border-bottom:2px solid #30363d;background:#161b22}")
  CK(".tab{flex:1;padding:12px;text-align:center;font-size:.88em;"
     "font-weight:600;cursor:pointer;color:#8b949e;border:none;background:none}")
  CK(".tab.am{color:#58a6ff;border-bottom:3px solid #58a6ff}")
  CK(".tab.as{color:#3fb950;border-bottom:3px solid #3fb950}")
  CK(".page{display:none;padding:18px 20px;max-width:680px;margin:0 auto}")
  CK(".page.show{display:block}")
  // Measurement rows
  CK(".row{display:flex;justify-content:space-between;align-items:center;"
     "padding:10px 0;border-bottom:1px solid #21262d}")
  CK(".rl{font-size:.85em;color:#8b949e}")
  CK(".rv{font-size:1.2em;font-weight:700;font-variant-numeric:tabular-nums}")
  CK(".cb{color:#58a6ff}.cg{color:#3fb950}.ca{color:#d29922}"
     ".cr{color:#f85149}.ct{color:#39d353}")
  CK(".badge{display:inline-block;padding:3px 10px;"
     "border-radius:12px;font-size:.78em;font-weight:600}")
  CK(".bon{background:#1f4d21;color:#3fb950}"
     ".boff{background:#1c2128;color:#6e7681}")
  CK(".balm{background:#3d1c1c;color:#f85149;animation:pulse 1.5s infinite}")
  CK("@keyframes pulse{0%,100%{opacity:1}50%{opacity:.4}}")
  // Settings
  CK(".ss{margin-top:20px}")
  CK(".sl{font-size:.75em;color:#8b949e;text-transform:uppercase;"
     "letter-spacing:.08em;margin-bottom:8px}")
  CK(".tc{display:flex;align-items:center;gap:14px;margin-top:6px}")
  CK(".tb{width:44px;height:44px;border-radius:10px;"
     "border:1px solid #30363d;background:#21262d;"
     "color:#e6edf3;font-size:1.4em;cursor:pointer}")
  CK(".tb:hover{background:#30363d}")
  CK(".tv{font-size:2em;font-weight:700;color:#3fb950;"
     "min-width:90px;text-align:center;font-variant-numeric:tabular-nums}")
  CK(".mb{display:flex;gap:8px;margin-top:8px}")
  CK(".mb div{flex:1;padding:10px;border:1px solid #30363d;"
     "border-radius:8px;background:#21262d;color:#8b949e;"
     "font-size:.85em;font-weight:600;cursor:pointer;text-align:center}")
  CK(".mb div.eco.active{background:#1f4d21;"
     "border-color:#3fb950;color:#3fb950}")
  CK(".mb div.comfort.active{background:#3d2f0d;"
     "border-color:#d29922;color:#d29922}")
  CK(".mb div.sleep.active{background:#1c2650;"
     "border-color:#58a6ff;color:#58a6ff}")
  CK(".ab{width:100%;margin-top:10px;padding:12px;border-radius:8px;"
     "border:1px solid #30363d;background:#21262d;"
     "color:#8b949e;font-size:.9em;font-weight:600;cursor:pointer}")
  CK(".ab.armed{background:#3d1c1c;border-color:#f85149;"
     "color:#f85149;animation:pulse 1.5s infinite}")
  CK(".footer{text-align:center;padding:14px;color:#6e7681;"
     "font-size:.72em;font-family:monospace;"
     "border-top:1px solid #21262d;margin-top:16px}")
  CK("</style></head><body>")

  CK("<div class='hdr'>")
  CK("<span class='ht'>&#9889; Smart Home</span>")
  CK("<a href='/logout' class='lo'>Logout</a></div>")

  CK("<div class='tabs'>")
  CK("<button class='tab am' id='tab-m' onclick=\"showTab('m')\">"
     "&#128202; Measurements</button>")
  CK("<button class='tab' id='tab-s' onclick=\"showTab('s')\">"
     "&#9881; Settings</button>")
  CK("</div>")

  // Measurements page
  CK("<div class='page show' id='page-m'>")
  CK("<div class='row'><span class='rl'>Temperature</span>"
     "<span class='rv cb' id='temp'>--</span></div>")
  CK("<div class='row'><span class='rl'>Humidity</span>"
     "<span class='rv ct' id='hum'>--</span></div>")
  CK("<div class='row'><span class='rl'>Light</span>"
     "<span class='rv ca' id='light'>--</span></div>")
  CK("<div class='row'><span class='rl'>Motion</span>"
     "<span id='motion' class='badge boff'>--</span></div>")
  CK("<div class='row'><span class='rl'>Energy Used</span>"
     "<span class='rv cr' id='used'>--</span></div>")
  CK("<div class='row'><span class='rl'>Energy Saved</span>"
     "<span class='rv cg' id='saved'>--</span></div>")
  CK("<div class='row'><span class='rl'>Cost</span>"
     "<span class='rv ca' id='cost'>--</span></div>")
  CK("<div class='row'><span class='rl'>Heating</span>"
     "<span id='heating' class='badge boff'>--</span></div>")
  CK("</div>")

  // Settings page
  CK("<div class='page' id='page-s'>")
  CK("<div class='ss'><div class='sl'>Target Temperature</div>")
  CK("<div class='tc'>")
  CK("<button class='tb' onclick=\"adjTemp('down')\">&minus;</button>")
  CK("<div class='tv' id='target'>--</div>")
  CK("<button class='tb' onclick=\"adjTemp('up')\">&plus;</button>")
  CK("</div></div>")
  CK("<div class='ss'><div class='sl'>Mode</div><div class='mb'>")
  CK("<div class='eco'     id='btn-eco'     onclick=\"setMode('eco')\">ECO</div>")
  CK("<div class='comfort' id='btn-comfort' onclick=\"setMode('comfort')\">COMFORT</div>")
  CK("<div class='sleep'   id='btn-sleep'   onclick=\"setMode('sleep')\">SLEEP</div>")
  CK("</div></div>")
  CK("<div class='ss'>")
  CK("<button class='ab' id='alarm-btn' onclick='toggleAlarm()'>--</button>")
  CK("</div></div>")

  // Footer
  {
    IPAddress ip = WiFi.localIP(); char ft[80];
    snprintf(ft, sizeof(ft),
             "<div class='footer'>%d.%d.%d.%d &bull; 2s refresh"
             " &bull; <a href='/logout' style='color:#475569'>logout</a></div>",
             ip[0], ip[1], ip[2], ip[3]);
    client.print(strlen(ft), HEX);
    client.print(F("\r\n")); client.print(ft); client.print(F("\r\n"));
  }

  // JavaScript
  CK("<script>")
  CK("function showTab(t){"
     "document.getElementById('page-m').className='page'+(t==='m'?' show':'');"
     "document.getElementById('page-s').className='page'+(t==='s'?' show':'');"
     "document.getElementById('tab-m').className='tab'+(t==='m'?' am':'');"
     "document.getElementById('tab-s').className='tab'+(t==='s'?' as':'');}")
  CK("function poll(){"
     "fetch('/api/data').then(function(r){"
     "if(!r.ok){location.href='/';return}"
     "return r.json()}).then(function(d){if(!d)return;")
  CK("document.getElementById('temp').textContent=d.temp+' \u00b0C';")
  CK("document.getElementById('hum').textContent=d.hum+' %';")
  CK("document.getElementById('light').textContent=d.light+' lx';")
  CK("var mo=document.getElementById('motion');"
     "mo.textContent=d.motion?'DETECTED':'CLEAR';"
     "mo.className='badge '+(d.motion?'balm':'boff');")
  CK("document.getElementById('used').textContent=d.used+' kWh';")
  CK("document.getElementById('saved').textContent=d.saved+' kWh';")
  CK("document.getElementById('cost').textContent='\u00a3'+d.cost;")
  CK("var ht=document.getElementById('heating');"
     "ht.textContent=d.heating?'ON':'OFF';"
     "ht.className='badge '+(d.heating?'bon':'boff');")
  CK("document.getElementById('target').textContent=d.target+'\u00b0';")
  CK("['eco','comfort','sleep'].forEach(function(x){"
     "var b=document.getElementById('btn-'+x);"
     "b.className=x+(d.mode===x?' active':'');});")
  CK("var ab=document.getElementById('alarm-btn');"
     "ab.textContent='ALARM: '+(d.alarm?'ARMED':'OFF');"
     "ab.className='ab'+(d.alarm?' armed':'');")
  CK("}).catch(function(e){console.warn(e)})}")
  CK("function setMode(m){fetch('/api/mode/'+m,{method:'POST'}).then(poll)}")
  CK("function adjTemp(d){fetch('/api/temp/'+d,{method:'POST'}).then(poll)}")
  CK("function toggleAlarm(){fetch('/api/alarm',{method:'POST'}).then(poll)}")
  CK("poll(); setInterval(poll,2000);")
  CK("</script></body></html>")
  client.print(F("0\r\n\r\n"));
}

#undef CK

/*
 * ============================================================
 * secrets.h  (create in sketch folder, add to .gitignore)
 * ============================================================
 * #pragma once
 * #define SECRET_SSID  "YourNetworkName"
 * #define SECRET_PASS  "YourWiFiPassword"
 * #define USER_PASS    "654321"    // 6-digit PIN
 * ============================================================
 */
