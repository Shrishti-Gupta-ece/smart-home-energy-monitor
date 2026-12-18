// Optional Step 9 - PZEM-004T v3 (TTL Modbus-RTU) -> MQTT. Mains wiring of the module must be done by a qualified electrician.
// Wiring: PZEM TX -> ESP32 GPIO16 (RX2), PZEM RX -> GPIO17 (TX2), 5 V + GND from module's TTL header. Verify levels for your module.
#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <ModbusMaster.h>
#include "config.h"

static WiFiClient wifi; static PubSubClient mqtt(wifi); static ModbusMaster node;

void setup() {
  Serial.begin(115200);
  Serial2.begin(9600, SERIAL_8N1, 16, 17);
  node.begin(0xF8, Serial2);                 // 0xF8 = PZEM default address
  WiFi.mode(WIFI_STA); WiFi.begin(WIFI_SSID, WIFI_PASS);
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) { delay(500); return; }
  if (!mqtt.connected()) { mqtt.connect("energy-main", TOPIC_STATUS "-main", 1, true, "offline") ; }
  mqtt.loop();

  uint8_t rc = node.readInputRegisters(0x0000, 10);
  if (rc == node.ku8MBSuccess) {
    float v   = node.getResponseBuffer(0) / 10.0f;
    float a   = (node.getResponseBuffer(1) | ((uint32_t)node.getResponseBuffer(2) << 16)) / 1000.0f;
    float w   = (node.getResponseBuffer(3) | ((uint32_t)node.getResponseBuffer(4) << 16)) / 10.0f;
    float wh  = (float)(node.getResponseBuffer(5) | ((uint32_t)node.getResponseBuffer(6) << 16));
    float hz  = node.getResponseBuffer(7) / 10.0f;
    float pf  = node.getResponseBuffer(8) / 100.0f;
    char p[200];
    snprintf(p, sizeof p, "{\"Vrms\":%.1f,\"Irms\":%.3f,\"power_w\":%.1f,\"wh_total\":%.0f,\"freq_hz\":%.1f,\"pf\":%.2f}", v, a, w, wh, hz, pf);
    mqtt.publish("home/energy/main/c1", p);
  }
  delay(1000);
}
