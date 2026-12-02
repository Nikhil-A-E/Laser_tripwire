/*
  Laser Tripwire Alarm  -  BlinkNBuild
  ------------------------------------
  A laser beam crosses a doorway, bounces off a small mirror and lands on a light-dependent
  resistor (LDR) next to the laser. Break the beam and the ESP32 sounds a siren, flashes an LED
  and sends a push notification to your phone through ntfy (free, no account).

  Board package : "esp32" by Espressif Systems, version 3.x   (tested with 3.3.10)
  Board         : "ESP32 Dev Module"  (ESP32 DevKit V1, 30 pins)
  Setup         : copy secrets_example.h to secrets.h and fill in your Wi-Fi and ntfy topic.

  Wiring (see README.md for the full table)
    GPIO25 -> 1 kOhm -> 2N2222 base  (collector = laser black wire, emitter = GND, laser red wire = 5 V)
    GPIO34 <- LDR / 10 kOhm divider  (3.3 V -> LDR -> GPIO34 -> 10 kOhm -> GND)
    GPIO26 -> 100 Ohm -> piezo buzzer + ,  piezo - -> GND
    GPIO33 -> 220 Ohm -> red LED anode (long leg),  cathode -> GND
    GPIO27 -> push button -> GND   (internal pull-up, no resistor needed)

  Button: press to ARM (it calibrates first), press again to DISARM or to silence the alarm.
    2 short beeps  = armed
    3 low beeps    = the beam is not reaching the sensor: adjust the mirror and try again
*/
#include <WiFi.h>
#include <NetworkClientSecure.h>
#include <HTTPClient.h>
#include <time.h>
#include "secrets.h"   // WIFI_SSID, WIFI_PASS, NTFY_TOPIC, TIMEZONE

// ---------------------------------------------------------------- pins
const int PIN_LASER  = 25;   // drives the transistor that switches the laser
const int PIN_LDR    = 34;   // ADC1 pin. ADC2 pins can't be read while Wi-Fi is on
const int PIN_PIEZO  = 26;
const int PIN_LED    = 33;
const int PIN_BUTTON = 27;

// ---------------------------------------------------------------- tuning
const int      MIN_CONTRAST  = 400;     // the beam must raise the reading by at least this (0..4095)
const uint32_t TRIP_MS       = 30;      // the beam must stay broken this long (ignores flicker)
const uint32_t SETTLE_MS     = 3000;    // after arming: time to step away before it starts watching
const uint32_t ALARM_MS      = 15000;   // siren length, then it re-arms itself
const uint32_t NOTIFY_GAP_MS = 60000;   // at most one phone alert per minute

// ESP-IDF's built-in root certificate bundle, so the HTTPS connection to ntfy.sh is verified
extern const uint8_t crt_bundle_start[] asm("_binary_x509_crt_bundle_start");
extern const uint8_t crt_bundle_end[]   asm("_binary_x509_crt_bundle_end");

enum State { DISARMED, SETTLING, ARMED, ALARM };
State    state      = DISARMED;
uint32_t stateSince = 0;
uint32_t brokenSince = 0;
uint32_t lastAlert  = 0;
bool     everAlerted = false;
int      threshold  = 0;

volatile bool alertPending = false;     // set by loop(), cleared by the notify task
char alertText[80];

// ---------------------------------------------------------------- helpers
int readLight() {                       // average 16 samples to smooth out noise
  long sum = 0;
  for (int i = 0; i < 16; i++) sum += analogRead(PIN_LDR);
  return sum / 16;
}

void beep(int freq, int ms) {
  ledcWriteTone(PIN_PIEZO, freq);
  delay(ms);
  ledcWriteTone(PIN_PIEZO, 0);
}

void setState(State s) {
  state = s;
  stateSince = millis();
}

bool buttonPressed() {                  // true once per press, debounced
  static bool lastStable = HIGH, lastRead = HIGH;
  static uint32_t changedAt = 0;
  bool r = digitalRead(PIN_BUTTON);
  if (r != lastRead) { lastRead = r; changedAt = millis(); }
  if (millis() - changedAt > 40 && r != lastStable) {
    lastStable = r;
    return r == LOW;                    // pressed = pulled to GND
  }
  return false;
}

// Measure the room with the laser off, then the beam with it on, and put the trip point halfway.
bool calibrate() {
  digitalWrite(PIN_LASER, LOW);
  delay(300);
  int dark = readLight();
  digitalWrite(PIN_LASER, HIGH);
  delay(300);
  int lit = readLight();
  Serial.printf("Calibrate: beam off %d, beam on %d", dark, lit);
  if (lit - dark < MIN_CONTRAST) {
    Serial.println("  -> beam not reaching the sensor");
    return false;
  }
  threshold = (dark + lit) / 2;
  Serial.printf("  -> trip point %d\n", threshold);
  return true;
}

void queueAlert() {
  if (alertPending) return;
  if (everAlerted && millis() - lastAlert < NOTIFY_GAP_MS) return;
  struct tm t;
  if (getLocalTime(&t, 10)) strftime(alertText, sizeof(alertText), "Beam broken at %H:%M:%S", &t);
  else snprintf(alertText, sizeof(alertText), "Beam broken");
  lastAlert = millis();
  everAlerted = true;
  alertPending = true;
}

// Runs on its own, so the siren never waits for the internet.
void notifyTask(void *) {
  for (;;) {
    if (alertPending && WiFi.status() == WL_CONNECTED) {
      NetworkClientSecure tls;
      tls.setCACertBundle(crt_bundle_start, crt_bundle_end - crt_bundle_start);
      HTTPClient http;
      if (http.begin(tls, String("https://ntfy.sh/") + NTFY_TOPIC)) {
        http.addHeader("Title", "Tripwire alarm");
        http.addHeader("Priority", "urgent");
        http.addHeader("Tags", "rotating_light");
        int code = http.POST(alertText);
        Serial.printf("Phone alert sent: HTTP %d\n", code);
        http.end();
      }
      alertPending = false;
    }
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

// ---------------------------------------------------------------- setup
void setup() {
  Serial.begin(115200);
  pinMode(PIN_LASER, OUTPUT);
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_LDR, ADC_11db);   // full 0 to ~3.1 V range
  ledcAttach(PIN_PIEZO, 2000, 10);

  digitalWrite(PIN_LASER, HIGH);      // laser on while disarmed, so you can aim the mirror
  Serial.println("\nLaser Tripwire Alarm");

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Connecting to Wi-Fi");
  for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) {
    delay(250);
    Serial.print(".");
  }
  if (WiFi.status() == WL_CONNECTED) Serial.printf(" connected, IP %s\n", WiFi.localIP().toString().c_str());
  else Serial.println(" not connected yet (it keeps trying; the alarm works without it)");
  configTzTime(TIMEZONE, "pool.ntp.org");

  xTaskCreate(notifyTask, "notify", 12288, nullptr, 1, nullptr);   // HTTPS needs a roomy stack
  beep(2600, 80);
  Serial.println("Ready. Press the button to arm.");
}

// ---------------------------------------------------------------- loop
void loop() {
  uint32_t now = millis();
  bool pressed = buttonPressed();

  switch (state) {
    case DISARMED:
      if (pressed) {
        if (calibrate()) {
          beep(2600, 80); delay(80); beep(2600, 80);
          setState(SETTLING);
        } else {
          for (int i = 0; i < 3; i++) { beep(600, 150); delay(100); }
        }
      }
      break;

    case SETTLING:                       // LED blinks while you step away
      digitalWrite(PIN_LED, (now / 250) % 2);
      if (pressed) { digitalWrite(PIN_LED, LOW); beep(600, 150); setState(DISARMED); }
      else if (now - stateSince > SETTLE_MS) {
        digitalWrite(PIN_LED, LOW);
        brokenSince = 0;
        Serial.println("ARMED");
        setState(ARMED);
      }
      break;

    case ARMED:
      digitalWrite(PIN_LED, (now % 2000) < 30);     // short heartbeat blink: it's watching
      if (pressed) { digitalWrite(PIN_LED, LOW); beep(600, 150); Serial.println("Disarmed"); setState(DISARMED); break; }
      if (readLight() < threshold) {
        if (brokenSince == 0) brokenSince = now;
        if (now - brokenSince >= TRIP_MS) {
          Serial.println("BEAM BROKEN!");
          queueAlert();
          setState(ALARM);
        }
      } else {
        brokenSince = 0;
      }
      break;

    case ALARM: {
      // siren: sweep 1.2 kHz -> 2.6 kHz -> 1.2 kHz every 1.2 s, LED flashing 4 times a second
      uint32_t p = (now - stateSince) % 1200;
      int freq = 1200 + (p < 600 ? p : 1200 - p) * 1400 / 600;
      static int lastFreq = 0;
      if (abs(freq - lastFreq) >= 20) { ledcWriteTone(PIN_PIEZO, freq); lastFreq = freq; }
      digitalWrite(PIN_LED, (now / 125) % 2);
      bool over = now - stateSince > ALARM_MS;
      if (pressed || over) {
        ledcWriteTone(PIN_PIEZO, 0);
        lastFreq = 0;
        digitalWrite(PIN_LED, LOW);
        if (pressed) { Serial.println("Disarmed"); setState(DISARMED); }
        else { Serial.println("Re-armed"); brokenSince = 0; setState(ARMED); }
      }
      break;
    }
  }
}
