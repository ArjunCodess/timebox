#include <WiFi.h>
#include <Wire.h>
#include <time.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>
#include "config.h"  // WiFi credentials (create from config.example.h)

/* ===================== CONFIG ===================== */

// Timezone (IST)
#define IST_OFFSET 19800

// OLED
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_SDA 21
#define OLED_SCL 22

// Encoder
#define ENC_CLK 16
#define ENC_DT 17
#define ENC_SW 18

// Sensors
#define DHT_PIN 4
#define DHT_TYPE DHT11
#define MQ_PIN 34

// Buzzer (ACTIVE)
#define BUZZER_PIN 27

// UI timeout (not applied on Pomodoro)
#define UI_TIMEOUT_MS 10000

// Long-press threshold (ms)
#define LONG_PRESS_MS 1500

/* ===================== DURATIONS ===================== */

// Current code used short durations for quick testing; change them for real use:
// FOCUS_DURATION  - default focus (25 minutes by default)
// BREAK_DURATION  - short break (5 minutes default)
// DEEP_FOCUS_DURATION - long deep focus (50 minutes by default)
// LONG_BREAK_DURATION - long break after 4 cycles (15 minutes default)

// NOTE: These are intentional defaults. Do not tweak casually.
// Changing them alters user expectations and Pomodoro semantics.

const unsigned long FOCUS_DURATION = 25UL * 60UL * 1000UL;       // keep as-is for testing (1 min)
const unsigned long BREAK_DURATION = 5UL * 60UL * 1000UL;        // keep as-is for testing (1 min)
const unsigned long DEEP_FOCUS_DURATION = 50UL * 60UL * 1000UL;  // 50 min (change to smaller for testing)
const unsigned long LONG_BREAK_DURATION = 15UL * 60UL * 1000UL;  // 15 min

/* ===================== OBJECTS ===================== */

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
DHT dht(DHT_PIN, DHT_TYPE);

/* ===================== UI ===================== */

enum Screen { HOME,
              ENV,
              AIR,
              POMODORO,
              MENU };
Screen screen = HOME;

/* ===================== ENCODER / BUTTON ===================== */

volatile int encoderDelta = 0;
unsigned long lastInteraction = 0;

/* Button state helpers */
static bool btnDown = false;
static unsigned long btnDownAt = 0;

/* ===================== MQ-135 ===================== */

const int MQ_SAMPLES = 25;
int mqBuf[MQ_SAMPLES];
int mqIdx = 0;
long mqSum = 0;
int mqAvg = 0;
unsigned long lastMQRead = 0;

/* ===================== DHT ===================== */

float avgTemp = NAN, avgHum = NAN;
float tSum = 0, hSum = 0;
int dhtCount = 0;
unsigned long lastDHTRead = 0;

/* ===================== POMODORO ===================== */

enum PomodoroState {
  READY,
  FOCUS_RUNNING,
  FOCUS_DONE,
  FOCUS_PAUSED,
  BREAK_RUNNING,
  BREAK_DONE
};

PomodoroState pomoState = READY;

unsigned long pomoStart = 0;
unsigned long pomoElapsed = 0;
unsigned long currentDuration = FOCUS_DURATION;

/* cycle counting */
int focusCycleCount = 0;  // 0..3; when reaches 4 -> long break

/* deep focus request / message */
bool deepFocusOneShot = false;
unsigned long showMessageUntil = 0;

/* ===================== MENU ===================== */

int menuIndex = 0;
const char* menuItems[] = {
  "Go to Pomodoro",
  "Deep Focus",
  "Reset Pomodoro",
  "Back"
};
const int MENU_COUNT = 4;

/* ===================== ISR ===================== */

void IRAM_ATTR encoderISR() {
  static int lastA = HIGH;
  int A = digitalRead(ENC_CLK);
  if (A != lastA) {
    encoderDelta += (digitalRead(ENC_DT) != A) ? 1 : -1;
  }
  lastA = A;
}

/* ===================== TIME SYNC ===================== */

bool trySyncTime(unsigned long timeoutMs = 15000) {
  struct tm t;
  unsigned long start = millis();
  while (millis() - start < timeoutMs) {
    if (getLocalTime(&t)) return true;
    delay(200);
  }
  return false;
}

/* ===================== HELPERS: start sessions ===================== */

void startFocus(unsigned long dur) {
  currentDuration = dur;
  pomoStart = millis();
  pomoElapsed = 0;
  pomoState = FOCUS_RUNNING;
  digitalWrite(BUZZER_PIN, LOW);
  // focus lock becomes active automatically because pomoState==FOCUS_RUNNING
}

void startBreak(unsigned long dur) {
  currentDuration = dur;
  pomoStart = millis();
  pomoElapsed = 0;
  pomoState = BREAK_RUNNING;
  digitalWrite(BUZZER_PIN, LOW);
}

/* ===================== SETUP ===================== */

void setup() {
  Serial.begin(115200);

  pinMode(ENC_CLK, INPUT_PULLUP);
  pinMode(ENC_DT, INPUT_PULLUP);
  pinMode(ENC_SW, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(ENC_CLK), encoderISR, CHANGE);

  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  Wire.begin(OLED_SDA, OLED_SCL);
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("ERROR: OLED initialization failed!");
    while (1) {
      // Blink buzzer to indicate error
      digitalWrite(BUZZER_PIN, HIGH);
      delay(100);
      digitalWrite(BUZZER_PIN, LOW);
      delay(900);
    }
  }
  display.clearDisplay();
  display.display();

  dht.begin();

  int v = analogRead(MQ_PIN);
  for (int i = 0; i < MQ_SAMPLES; i++) {
    mqBuf[i] = v;
    mqSum += v;
  }
  mqAvg = v;

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  if (WiFi.waitForConnectResult() == WL_CONNECTED) {
    configTime(IST_OFFSET, 0, "time.google.com");
    trySyncTime();
  }

  lastInteraction = millis();
}

/* ===================== SHORT / LONG PRESS HANDLERS ===================== */

void handleShortPress() {
  // Short press behaviour depends on screen and pomoState
  if (screen == POMODORO) {
    if (pomoState == READY) {
      // start a normal focus
      deepFocusOneShot = false;
      startFocus(FOCUS_DURATION);
    } else if (pomoState == FOCUS_RUNNING) {
      // pause (focus lock allows pause)
      pomoElapsed = millis() - pomoStart;
      pomoState = FOCUS_PAUSED;
    } else if (pomoState == FOCUS_PAUSED) {
      // resume
      pomoStart = millis() - pomoElapsed;
      pomoState = FOCUS_RUNNING;
    } else if (pomoState == FOCUS_DONE) {
      // user acknowledges end of focus -> stop buzzer, increment cycle count and start short/long break
      digitalWrite(BUZZER_PIN, LOW);
      focusCycleCount++;
      if (focusCycleCount >= 4) {
        focusCycleCount = 0;  // reset cycles after long break
        startBreak(LONG_BREAK_DURATION);
      } else {
        startBreak(BREAK_DURATION);
      }
    } else if (pomoState == BREAK_RUNNING) {
      // Short press during break: allow skip? we keep behavior: short press does nothing special; require acknowledge when break done
      // We'll allow short press to do nothing (maintain discipline).
      // Optionally, you could pause break here; spec allowed only pause during focus.
    } else if (pomoState == BREAK_DONE) {
      // user acknowledges end of break -> stop buzzer and return to READY
      digitalWrite(BUZZER_PIN, LOW);
      pomoState = READY;
      pomoElapsed = 0;
    }
    return;
  }

  // Menu interactions
  if (screen == MENU) {
    if (menuIndex == 0) {
      screen = POMODORO;
      // do not auto-start; preserve current state (READY etc.)
    } else if (menuIndex == 1) {
      // Deep Focus selected: show context and start deep focus
      deepFocusOneShot = true;
      showMessageUntil = millis() + 3000;  // show 3s message
      screen = POMODORO;
      startFocus(DEEP_FOCUS_DURATION);
    } else if (menuIndex == 2) {
      // Reset Pomodoro
      pomoState = READY;
      pomoElapsed = 0;
      focusCycleCount = 0;
      digitalWrite(BUZZER_PIN, LOW);
      screen = HOME;
    } else {
      screen = HOME;
    }
    return;
  }

  // If on any other screen, short press enters menu
  screen = MENU;
  menuIndex = 0;
}

void handleLongPress() {
  // Long-press is used to forcibly exit focus/break when locked
  if (screen == POMODORO) {
    if (pomoState == FOCUS_RUNNING || pomoState == FOCUS_PAUSED || pomoState == FOCUS_DONE) {
      // Abort focus early: stop buzzer and go to READY
      digitalWrite(BUZZER_PIN, LOW);
      pomoState = READY;
      pomoElapsed = 0;
      return;
    }
    if (pomoState == BREAK_RUNNING || pomoState == BREAK_DONE) {
      // Abort break early: stop buzzer and go to READY
      digitalWrite(BUZZER_PIN, LOW);
      pomoState = READY;
      pomoElapsed = 0;
      return;
    }
  }

  // Otherwise long-press opens menu as well
  screen = MENU;
  menuIndex = 0;
}

/* ===================== LOOP ===================== */

void loop() {
  unsigned long now = millis();

  /* ---------- Auto-timeout (NOT on Pomodoro) ---------- */
  if (screen != HOME && screen != POMODORO && now - lastInteraction > UI_TIMEOUT_MS) {
    screen = HOME;
  }

  /* ---------- Encoder rotation ---------- */
  if (encoderDelta != 0) {
    lastInteraction = now;

    // Focus lock: if currently in a focus running/paused state, ignore navigation (only allow pause/resume via button)
    if (screen == MENU) {
      menuIndex = (menuIndex + encoderDelta + MENU_COUNT) % MENU_COUNT;
    } else if (screen == POMODORO && (pomoState == FOCUS_RUNNING || pomoState == FOCUS_PAUSED)) {
      // ignore rotation while focus locked
    } else {
      screen = (Screen)((screen + encoderDelta + 5) % 5);
    }
    encoderDelta = 0;
  }

  /* ---------- Button short / long detection ---------- */
  static bool lastBtn = HIGH;
  bool btn = digitalRead(ENC_SW);

  if (lastBtn == HIGH && btn == LOW) {
    // pressed down
    btnDown = true;
    btnDownAt = now;
  } else if (lastBtn == LOW && btn == HIGH) {
    // released
    if (btnDown) {
      unsigned long held = now - btnDownAt;
      if (held >= LONG_PRESS_MS) handleLongPress();
      else handleShortPress();
      btnDown = false;
    }
  }
  lastBtn = btn;

  /* update lastInteraction on any button activity (press or release) */
  if (btnDown) lastInteraction = now;

  /* ---------- Pomodoro timing ---------- */
  if (pomoState == FOCUS_RUNNING || pomoState == BREAK_RUNNING) {
    pomoElapsed = now - pomoStart;
    unsigned long duration = currentDuration;  // set on startFocus/startBreak

    if (pomoElapsed >= duration) {
      digitalWrite(BUZZER_PIN, HIGH);  // alert and wait for user acknowledgement
      pomoElapsed = duration;
      if (pomoState == FOCUS_RUNNING) {
        pomoState = FOCUS_DONE;
      } else {
        pomoState = BREAK_DONE;
      }
    }
  }

  /* ---------- MQ-135 ---------- */
  if (now - lastMQRead >= 1000) {
    lastMQRead = now;
    int v = analogRead(MQ_PIN);
    mqSum -= mqBuf[mqIdx];
    mqBuf[mqIdx] = v;
    mqSum += v;
    mqIdx = (mqIdx + 1) % MQ_SAMPLES;
    mqAvg = mqSum / MQ_SAMPLES;
  }

  /* ---------- DHT ---------- */
  if (now - lastDHTRead >= 2000) {
    lastDHTRead = now;
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    if (!isnan(t) && !isnan(h)) {
      tSum += t;
      hSum += h;
      dhtCount++;
      if (dhtCount >= 5) {
        avgTemp = tSum / dhtCount;
        avgHum = hSum / dhtCount;
        tSum = hSum = 0;
        dhtCount = 0;
      }
    }
  }

  drawUI();
}

/* ===================== UI DRAW ===================== */

void drawUI() {
  display.clearDisplay();
  display.setTextColor(WHITE);

  if (screen == HOME) {
    display.setTextSize(2);
    display.setCursor(14, 20);

    struct tm t;
    if (getLocalTime(&t)) {
      char buf[9];
      sprintf(buf, "%02d:%02d:%02d", t.tm_hour, t.tm_min, t.tm_sec);
      display.println(buf);
    } else {
      display.println("--:--:--");
    }

    display.setTextSize(1);
    display.setCursor(0, 54);
    display.print("WiFi: ");
    display.print(WiFi.status() == WL_CONNECTED ? "Online" : "Offline");
  }

  else if (screen == ENV) {
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("Environment");
    display.setCursor(0, 18);
    display.print("Temp: ");
    display.print(avgTemp, 1);
    display.println(" C");
    display.setCursor(0, 30);
    display.print("Hum : ");
    display.print(avgHum, 0);
    display.println(" %");
  }

  else if (screen == AIR) {
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("Air Quality");
    display.setCursor(0, 18);
    display.println(mqAvg < 1200 ? "Status: GOOD" : mqAvg < 2000 ? "Status: MODERATE"
                                                                 : "Status: POOR");
    display.setCursor(0, 30);
    display.print("Avg: ");
    display.println(mqAvg);
  }

  else if (screen == POMODORO) {
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("Pomodoro");

    // If we are temporarily showing deep-focus context message, show it
    if (showMessageUntil > millis()) {
      display.setTextSize(1);
      display.setCursor(0, 14);
      display.println("Deep Focus: 50 min");
      display.setCursor(0, 26);
      display.println("Locked mode. Long-press to abort.");
      // still draw timer below
    }

    unsigned long duration = currentDuration;

    unsigned long remain;
    if (pomoState == READY) {
      remain = duration;
    } else if (pomoElapsed >= duration) {
      remain = 0;  // Prevent underflow
    } else {
      remain = duration - pomoElapsed;
    }

    int m = remain / 60000;
    int s = (remain % 60000) / 1000;

    display.setTextSize(2);
    display.setCursor(20, 20);
    char buf[6];
    sprintf(buf, "%02d:%02d", m, s);
    display.println(buf);

    // show cycle count (if in focus show current cycle)
    display.setTextSize(1);
    display.setCursor(0, 48);
    int displayCycle = focusCycleCount;
    if (pomoState == FOCUS_RUNNING || pomoState == FOCUS_DONE || pomoState == FOCUS_PAUSED) displayCycle = focusCycleCount + 1;
    display.print("Cycle: ");
    display.print(displayCycle);
    display.print("/4");

    display.setCursor(80, 48);
    if (pomoState == READY) display.println("READY");
    else if (pomoState == FOCUS_RUNNING) display.println("FOCUS");
    else if (pomoState == FOCUS_PAUSED) display.println("PAUSED");
    else if (pomoState == FOCUS_DONE) display.println("FOCUS DONE");
    else if (pomoState == BREAK_RUNNING) display.println("BREAK");
    else display.println("BREAK DONE");
  }

  else if (screen == MENU) {
    display.setTextSize(1);
    display.setCursor(0, 0);
    display.println("Menu");
    for (int i = 0; i < MENU_COUNT; i++) {
      display.setCursor(0, 14 + i * 10);
      display.print(i == menuIndex ? "> " : "  ");
      display.println(menuItems[i]);
    }
  }

  display.display();
}
