#include <Arduino.h>
#include <WiFi.h>

#include <PZEM004Tv30.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include "DHT.h"
#include <Wire.h>

#include <PubSubClient.h>
#include <ArduinoJson.h>

// ---------------- USER SETTINGS ----------------
#define WIFI_SSID      "iPhone"
#define WIFI_PASSWORD  "1234567890"

// 🔹 ThingsBoard (demo)
#define TB_HOST  "demo.thingsboard.io"
#define TB_PORT  1883
#define TB_TOKEN "z40jZgvmGBwhQnScZrzc"   // device access token

// 🔹 DISCO BILL RATE — Change here
#define TARIFF_TK_PER_KWH 8.25f

// ---------------- ThingsBoard MQTT ----------------
WiFiClient espClient;
PubSubClient tbClient(espClient);
bool tbReady = false;

// ---------------- PZEM Pins ----------------
// PZEM TX -> ESP32 RX2 (16), PZEM RX <- ESP32 TX2 (17)
#define PZEM_RX 16
#define PZEM_TX 17
HardwareSerial PZEMSerial(2);
PZEM004Tv30 pzem(&PZEMSerial, PZEM_RX, PZEM_TX);

// ---------------- DHT ----------------
#define DHTPIN 4
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// ---------------- OLED (SH1106 1.3") ----------------
#define OLED_W 128
#define OLED_H 64
Adafruit_SH1106G display(OLED_W, OLED_H, &Wire, -1);

// ---------------- Relay + Buzzer + LEDs ----------------
#define RELAY_PIN     26
#define BUZZER_PIN    27
#define GREEN_LED_PIN 32
#define RED_LED_PIN   33

// IMPORTANT: If relay works inverted, flip 1 <-> 0
#define RELAY_ACTIVE_LOW 1

// ✅ Voltage trip UPDATED
const float V_TRIP   = 245.0f;
const float V_RESET  = 243.0f;

// Temp dependency
const float T_TRIP   = 32.0f;
const float T_RESET  = 31.0f;

// Over-current dependency
const float I_TRIP   = 15.0f;
const float I_RESET  = 14.5f;

// Voltage availability threshold (mains present)
// NOTE: Voltage availability is DISABLED in logic to prevent relay OFF due to glitches.
const float V_AVAILABLE = 20.0f;

// Load-ON detection threshold (so if you turn OFF load physically, L:OFF)
const float I_LOAD_ON_MIN_A = 0.02f; // 20mA
const float P_LOAD_ON_MIN_W = 2.0f;  // 2W

// ✅ Frequency sanity limits (Bangladesh mains ~50Hz)
const float F_MIN_OK = 45.0f;
const float F_MAX_OK = 65.0f;

// Relay command state (requested)
bool loadEnabledCmd = true;

// ---------------- Timers ----------------
unsigned long lastDisplay   = 0;
unsigned long lastTB        = 0;
unsigned long lastSerialLog = 0;

const unsigned long displayInterval  = 700;
const unsigned long tbInterval       = 2000;
const unsigned long serialInterval   = 1000;

// ---------- Relay control ----------
void setRelay(bool enableLoad) {
  loadEnabledCmd = enableLoad;
#if RELAY_ACTIVE_LOW
  digitalWrite(RELAY_PIN, enableLoad ? LOW : HIGH);   // LOW = relay ON
#else
  digitalWrite(RELAY_PIN, enableLoad ? HIGH : LOW);   // HIGH = relay ON
#endif
}

// ---------- Relay anti-flicker ----------
static bool relayAppliedState = false;
static bool lastDesiredState  = false;
static unsigned long desiredSinceMs = 0;
static unsigned long lastRelaySwitchMs = 0;

const unsigned long RELAY_DECISION_DEBOUNCE_MS = 350;
const unsigned long RELAY_MIN_SWITCH_MS        = 1200;

void applyRelayAntiFlicker(bool desiredOn) {
  unsigned long now = millis();

  if (desiredOn != lastDesiredState) {
    lastDesiredState = desiredOn;
    desiredSinceMs = now;
  }

  if (now - desiredSinceMs < RELAY_DECISION_DEBOUNCE_MS) return;
  if (now - lastRelaySwitchMs < RELAY_MIN_SWITCH_MS) return;

  if (desiredOn != relayAppliedState) {
    setRelay(desiredOn);
    relayAppliedState = desiredOn;
    lastRelaySwitchMs = now;
  }
}

// ---------- LEDs ----------
void setLEDs(bool voltageAvailable, bool faultActive) {
  // voltageAvailable is forced TRUE in loop, so this behaves normally.
  if (!voltageAvailable) {
    digitalWrite(GREEN_LED_PIN, LOW);
    digitalWrite(RED_LED_PIN, LOW);
    return;
  }
  if (faultActive) {
    digitalWrite(GREEN_LED_PIN, LOW);
    digitalWrite(RED_LED_PIN, HIGH);
  } else {
    digitalWrite(GREEN_LED_PIN, HIGH);
    digitalWrite(RED_LED_PIN, LOW);
  }
}

// ---------- Buzzer (beep only during FAULT) ----------
void buzzerAlarm(bool faultActive, bool voltageAvailable) {
  static unsigned long lastToggle = 0;
  static bool buzzState = false;

  if (!faultActive || !voltageAvailable) {
    digitalWrite(BUZZER_PIN, LOW);
    buzzState = false;
    return;
  }

  if (millis() - lastToggle >= 200) {
    lastToggle = millis();
    buzzState = !buzzState;
    digitalWrite(BUZZER_PIN, buzzState ? HIGH : LOW);
  }
}

// ---------- Current helper ----------
float getCurrentInAmps(float v, float p, float rawI) {
  float iA = rawI;
  if ((isnan(iA) || iA == 0.0f) && !isnan(v) && !isnan(p) && v > 1.0f && p > 0.0f) {
    iA = p / v;
  }
  return iA;
}

// ---------- Frequency helper ----------
float getStableFrequency(float rawF, bool voltageAvailable) {
  static float lastGoodF = 50.0f;
  if (!voltageAvailable) return lastGoodF;
  if (!isnan(rawF) && rawF >= F_MIN_OK && rawF <= F_MAX_OK) {
    lastGoodF = rawF;
  }
  return lastGoodF;
}

// ---------- Determine whether LOAD is actually drawing power ----------
bool isLoadActuallyOn(bool voltageAvailable, bool relayOn, float iA, float pW) {
  if (!voltageAvailable) return false;
  if (!relayOn) return false;

  bool iOk = (!isnan(iA) && iA >= I_LOAD_ON_MIN_A);
  bool pOk = (!isnan(pW) && pW >= P_LOAD_ON_MIN_W);
  return (iOk || pOk);
}

// ---------- WARNING screen ----------
void showWarningScreen(bool latchedOverV, bool latchedOverT, bool latchedOverI) {
  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  display.setTextSize(2);
  display.setCursor(0, 6);

  if (latchedOverV) {
    display.println("OVER");
    display.println("VOLTAGE");
  } else if (latchedOverT) {
    display.println("OVER");
    display.println("TEMP");
  } else if (latchedOverI) {
    display.println("OVER");
    display.println("CURRENT");
  } else {
    display.println("FAULT");
    display.println("ACTIVE");
  }

  display.display();
}

// ---------- Normal screen ----------
void updateNormalDisplay(float v, float iA, float p, float e, float fShow, float pf, float t, float h,
                         bool loadActuallyOn) {
  float bill = (isnan(e) ? 0 : e) * TARIFF_TK_PER_KWH;

  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  display.setTextSize(1);

  display.setCursor(0, 0);
  display.println(" Smart Energy Meter");
  display.drawLine(0, 10, 128, 10, SH110X_WHITE);

  display.setCursor(0, 14);
  display.print("V:");
  if (!isnan(v)) display.print(v, 1); else display.print("--");
  display.print("  F:");
  if (!isnan(fShow)) display.print(fShow, 1); else display.print("--");

  display.setCursor(0, 24);
  display.print("I:");
  if (!isnan(iA)) display.print(iA * 1000.0f, 0); else display.print("--");
  display.print("mA PF:");
  if (!isnan(pf)) display.print(pf, 2); else display.print("--");

  display.setCursor(0, 34);
  display.print("P:");
  if (!isnan(p)) display.print(p, 1); else display.print("--");
  display.print("W E:");
  if (!isnan(e)) display.print(e, 2); else display.print("--");
  display.print("kWh");

  display.setCursor(0, 44);
  display.print("T:");
  if (!isnan(t)) display.print(t, 1); else display.print("--");
  display.print("C H:");
  if (!isnan(h)) display.print(h, 0); else display.print("--");
  display.print("%");

  display.setCursor(0, 54);
  display.print("Bill:");
  display.print(bill, 1);
  display.print("Tk ");

  display.print("L:");
  display.print(loadActuallyOn ? "ON" : "OFF");

  display.display();
}

// ---------- WiFi connect ----------
void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting WiFi");

  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
    if (millis() - t0 > 20000) break;
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("WiFi OK");
    Serial.print("IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("WiFi FAILED (offline mode).");
  }
}

// ---------- ThingsBoard connect ----------
bool tbConnect() {
  if (WiFi.status() != WL_CONNECTED) return false;

  tbClient.setServer(TB_HOST, TB_PORT);
  if (tbClient.connected()) return true;

  Serial.print("Connecting to ThingsBoard MQTT...");
  bool ok = tbClient.connect("ESP32_SMART_METER", TB_TOKEN, nullptr);

  if (ok) {
    Serial.println("OK");
    tbReady = true;
  } else {
    Serial.print("FAILED, rc=");
    Serial.println(tbClient.state());
    tbReady = false;
  }
  return ok;
}

// ---------- ThingsBoard send telemetry ----------
void sendToThingsBoard(float v, float iA, float p, float e, float fSend, float pf, float t, float h,
                       bool voltageAvailable, bool faultActive, bool loadActuallyOn) {
  if (!tbClient.connected()) {
    if (!tbConnect()) return;
  }

  float bill = (isnan(e) ? 0 : e) * TARIFF_TK_PER_KWH;

  StaticJsonDocument<512> doc;
  doc["voltage"]          = isnan(v) ? 0 : v;
  doc["current_A"]        = isnan(iA) ? 0 : iA;
  doc["power"]            = isnan(p) ? 0 : p;
  doc["energy"]           = isnan(e) ? 0 : e;
  doc["frequency"]        = isnan(fSend) ? 0 : fSend;
  doc["powerFactor"]      = isnan(pf) ? 0 : pf;
  doc["temperature"]      = isnan(t) ? 0 : t;
  doc["humidity"]         = isnan(h) ? 0 : h;
  doc["bill"]             = bill;
  doc["tariff"]           = TARIFF_TK_PER_KWH;
  doc["voltageAvailable"] = voltageAvailable ? 1 : 0;
  doc["faultActive"]      = faultActive ? 1 : 0;
  doc["loadOn"]           = loadActuallyOn ? 1 : 0;
  doc["timestamp_s"]      = (int)(millis() / 1000);

  char payload[512];
  size_t n = serializeJson(doc, payload, sizeof(payload));

  bool ok = tbClient.publish("v1/devices/me/telemetry", payload, n);
  if (!ok) Serial.println("TB publish failed");
}

void setup() {
  Serial.begin(115200);
  delay(300);

  pinMode(RELAY_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(GREEN_LED_PIN, OUTPUT);
  pinMode(RED_LED_PIN, OUTPUT);

  digitalWrite(BUZZER_PIN, LOW);
  digitalWrite(GREEN_LED_PIN, LOW);
  digitalWrite(RED_LED_PIN, LOW);

  // OLED
  Wire.begin(21, 22);
  display.begin(0x3C, true);
  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("Booting...");
  display.display();

  // Sensors
  dht.begin();
  PZEMSerial.begin(9600, SERIAL_8N1, PZEM_RX, PZEM_TX);

  // Start relay ON
  setRelay(true);
  relayAppliedState = true;
  lastRelaySwitchMs = millis();

  // WiFi + ThingsBoard
  connectWiFi();
  tbConnect();
}

void loop() {
  unsigned long now = millis();

  // Keep MQTT alive
  if (WiFi.status() == WL_CONNECTED) {
    if (!tbClient.connected()) tbConnect();
    tbClient.loop();
  }

  // Read sensors
  float v    = pzem.voltage();
  float rawI = pzem.current();
  float p    = pzem.power();
  float e    = pzem.energy();
  float rawF = pzem.frequency();
  float pf   = pzem.pf();

  float t    = dht.readTemperature();
  float h    = dht.readHumidity();

  float iA = getCurrentInAmps(v, p, rawI);

  // ✅ DISABLE voltage-availability effect:
  // This prevents relay OFF due to PZEM low/glitch values at startup.
  bool voltageAvailable = true;

  float fFiltered = getStableFrequency(rawF, voltageAvailable);

  // Fault conditions
  bool overV_now = (voltageAvailable && !isnan(v) && v > V_TRIP);
  bool overT_now = (!isnan(t) && t > T_TRIP);
  bool overI_now = (!isnan(iA) && iA > I_TRIP);

  // Latch behavior
  static bool faultLatched = false;
  static bool latchedOverV = false;
  static bool latchedOverT = false;
  static bool latchedOverI = false;

  // Decide desired relay state
  bool desiredRelayOn = false;

  if (!voltageAvailable) {
    faultLatched = false;
    latchedOverV = latchedOverT = latchedOverI = false;
    desiredRelayOn = false;
  } else {
    if (!faultLatched) {
      if (overV_now || overT_now || overI_now) {
        faultLatched = true;
        latchedOverV = overV_now;
        latchedOverT = overT_now;
        latchedOverI = overI_now;
        desiredRelayOn = false;
      } else {
        desiredRelayOn = true;
      }
    } else {
      // Reset only when safe (NaN treated as NOT safe to avoid chatter)
      bool vSafe = (!isnan(v)  && v  < V_RESET);
      bool tSafe = (!isnan(t)  && t  < T_RESET);
      bool iSafe = (!isnan(iA) && iA < I_RESET);

      if (vSafe && tSafe && iSafe) {
        faultLatched = false;
        latchedOverV = latchedOverT = latchedOverI = false;
        desiredRelayOn = true;
      } else {
        desiredRelayOn = false;
      }
    }
  }

  // Apply relay
  applyRelayAntiFlicker(desiredRelayOn);

  bool faultActive = faultLatched;
  bool relayOn     = relayAppliedState;

  bool loadActuallyOn = isLoadActuallyOn(voltageAvailable, relayOn, iA, p);

  float fToShow = fFiltered;
  if (!loadActuallyOn) fToShow = NAN;

  // LEDs + buzzer
  setLEDs(voltageAvailable, faultActive);
  buzzerAlarm(faultActive, voltageAvailable);

  // OLED
  if (now - lastDisplay > displayInterval) {
    lastDisplay = now;

    if (faultActive) {
      showWarningScreen(latchedOverV, latchedOverT, latchedOverI);
    } else {
      updateNormalDisplay(v, iA, p, e, fToShow, pf, t, h, loadActuallyOn);
    }
  }

  // Serial log
  if (now - lastSerialLog > serialInterval) {
    lastSerialLog = now;

    int pinLevel = digitalRead(RELAY_PIN);

    Serial.printf(
      "V=%.1f F(raw)=%.1f F(filt)=%.1f PF=%.2f I=%.3fA P=%.1fW T=%.1f H=%.0f  Fault=%d  VAvail=%d  Relay=%d  Pin=%d  Load=%d\n",
      v, rawF, fFiltered, pf, iA, p, t, h,
      faultActive,
      voltageAvailable,
      relayOn,
      pinLevel,
      loadActuallyOn
    );
  }

  // ThingsBoard upload
  if (now - lastTB > tbInterval) {
    lastTB = now;
    sendToThingsBoard(v, iA, p, e, fFiltered, pf, t, h,
                      voltageAvailable, faultActive, loadActuallyOn);
  }
}