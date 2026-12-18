// Smart Home Energy Monitor - ESP32 firmware (Steps 2-4, 7, 10)
// Samples biased SCT clamps, computes Irms/apparent power/energy, publishes JSON over MQTT.
#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <Preferences.h>
#include <ArduinoOTA.h>
#include "config.h"

static WiFiClient   wifi;
static PubSubClient mqtt(wifi);
static Preferences  prefs;

static float  calK[NUM_CHANNELS];       // amps per mV(rms), calibrated, stored in NVS
static double whTotal[NUM_CHANNELS];
static uint32_t lastT[NUM_CHANNELS];
static uint32_t lastSave = 0, lastMqttTry = 0;

// Returns RMS (mV) of the AC component. DC bias is removed by subtracting the window mean.
static float measureRmsMv(uint8_t pin) {
  const uint32_t windowUs = (uint32_t)MEASURE_CYCLES * (1000000UL / MAINS_HZ);
  double sum = 0, sumSq = 0; uint32_t n = 0;
  const uint32_t t0 = micros();
  uint32_t next = t0;
  while ((uint32_t)(micros() - t0) < windowUs) {
    float mv = (float)analogReadMilliVolts(pin);
    sum += mv; sumSq += (double)mv * mv; n++;
    next += SAMPLE_PERIOD_US;
    while ((int32_t)(micros() - next) < 0) { }
  }
  if (n < 10) return 0;
  double mean = sum / n;
  double var = sumSq / n - mean * mean;
  return var > 0 ? (float)sqrt(var) : 0;
}

static void loadCal() {
  prefs.begin("energy", false);
  char key[8];
  for (int i = 0; i < NUM_CHANNELS; i++) {
    snprintf(key, sizeof key, "k%d", i);   calK[i]    = prefs.getFloat(key, DEFAULT_CAL_A_PER_MV);
    snprintf(key, sizeof key, "wh%d", i);  whTotal[i] = prefs.getDouble(key, 0.0);
  }
}
static void saveEnergy() {
  char key[8];
  for (int i = 0; i < NUM_CHANNELS; i++) { snprintf(key, sizeof key, "wh%d", i); prefs.putDouble(key, whTotal[i]); }
  lastSave = millis();
}

// Serial: "cal <channel 1-4> <known_amps>"  -> calibrates against a known resistive load
//         "show"                             -> print calibration constants
static void handleSerial() {
  if (!Serial.available()) return;
  String line = Serial.readStringUntil('\n'); line.trim();
  if (line.startsWith("cal ")) {
    int ch = 0; float amps = 0;
    if (sscanf(line.c_str(), "cal %d %f", &ch, &amps) == 2 && ch >= 1 && ch <= NUM_CHANNELS && amps > 0.1f) {
      float acc = 0; for (int k = 0; k < 5; k++) acc += measureRmsMv(ADC_PINS[ch - 1]);
      float mv = acc / 5;
      if (mv < 1) { Serial.println("No signal - check clamp/load"); return; }
      calK[ch - 1] = amps / mv;
      char key[8]; snprintf(key, sizeof key, "k%d", ch - 1); prefs.putFloat(key, calK[ch - 1]);
      Serial.printf("c%d: %.2f mV rms -> %.6f A/mV saved\n", ch, mv, calK[ch - 1]);
    } else Serial.println("usage: cal <1-4> <amps>   e.g. cal 1 4.35");
  } else if (line == "show") {
    for (int i = 0; i < NUM_CHANNELS; i++) Serial.printf("c%d k=%.6f A/mV  wh=%.2f\n", i + 1, calK[i], whTotal[i]);
  }
}

static void ensureWifi() {
  if (WiFi.status() == WL_CONNECTED) return;
  static uint32_t lastTry = 0;
  if (millis() - lastTry < 5000) return;
  lastTry = millis();
  WiFi.disconnect(); WiFi.begin(WIFI_SSID, WIFI_PASS);
}
static void ensureMqtt() {
  if (WiFi.status() != WL_CONNECTED || mqtt.connected()) return;
  if (millis() - lastMqttTry < 5000) return;
  lastMqttTry = millis();
  bool ok = strlen(MQTT_USER)
    ? mqtt.connect(NODE_ID, MQTT_USER, MQTT_PASS, TOPIC_STATUS, 1, true, "offline")
    : mqtt.connect(NODE_ID, nullptr, nullptr, TOPIC_STATUS, 1, true, "offline");
  if (ok) { mqtt.publish(TOPIC_STATUS, "online", true); Serial.println("MQTT connected"); }
}

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
  for (auto p : ADC_PINS) pinMode(p, INPUT);
  loadCal();
  WiFi.mode(WIFI_STA); WiFi.setAutoReconnect(true); WiFi.begin(WIFI_SSID, WIFI_PASS);
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  ArduinoOTA.setHostname(NODE_ID); ArduinoOTA.begin();
  Serial.printf("Energy node %s fw %s ready\n", NODE_ID, FW_VERSION);
}

void loop() {
  ensureWifi(); ensureMqtt(); mqtt.loop(); ArduinoOTA.handle(); handleSerial();

  for (int c = 0; c < NUM_CHANNELS; c++) {
    float irms = calK[c] * measureRmsMv(ADC_PINS[c]);
    if (irms < NOISE_FLOOR_A) irms = 0;
    float va = irms * V_NOMINAL;

    uint32_t now = millis();
    if (lastT[c]) whTotal[c] += (double)va * ((now - lastT[c]) / 3600000.0);  // real elapsed time
    lastT[c] = now;

    char topic[40], payload[160];
    snprintf(topic, sizeof topic, TOPIC_FMT, c + 1);
    snprintf(payload, sizeof payload,
             "{\"Irms\":%.3f,\"apparent_va\":%.1f,\"wh_total\":%.3f,\"uptime_s\":%lu}",
             irms, va, whTotal[c], (unsigned long)(now / 1000));
    if (mqtt.connected()) mqtt.publish(topic, payload);
    mqtt.loop();
  }
  if (millis() - lastSave > SAVE_ENERGY_MS) saveEnergy();   // survive reboots
}
