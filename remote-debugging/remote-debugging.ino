/*
 * Remote debugging: serial output and SinricPro debug messages in the browser.
 * Device: SinricPro Switch driving the built-in LED.
 * Open http://<HOSTNAME>.local/ or the IP printed at boot. See README.md.
 */

#define ENABLE_DEBUG

#ifdef ENABLE_DEBUG
  #define DEBUG_ESP_PORT Log   // SinricPro debug output goes through RemoteLog
  #define NODEBUG_WEBSOCKETS
  #define NDEBUG
#endif

#include <Arduino.h>
#if defined(ESP8266)
  #include <ESP8266WiFi.h>
  #include <ESP8266mDNS.h>
#elif defined(ESP32)
  #include <WiFi.h>
  #include <ESPmDNS.h>
#endif
#include "RemoteLog.h"       // must precede SinricPro.h, which uses DEBUG_ESP_PORT
#include "SinricPro.h"
#include "SinricProSwitch.h"

#define WIFI_SSID   "YOUR-WIFI-SSID"
#define WIFI_PASS   "YOUR-WIFI-PASSWORD"
#define APP_KEY     "YOUR-APP-KEY"
#define APP_SECRET  "YOUR-APP-SECRET"
#define SWITCH_ID   "YOUR-DEVICE-ID"

#define HOSTNAME          "sinric-debug"
#define BAUD_RATE         115200
#define STATUS_INTERVAL   10000UL

#if defined(ESP8266)
  #define LED_PIN LED_BUILTIN
  #define LED_ON  LOW
#else
  #define LED_PIN 2
  #define LED_ON  HIGH
#endif

bool onPowerState(const String &deviceId, bool &state) {
  Log.printf("[Switch]: %s turned %s\r\n", deviceId.c_str(), state ? "on" : "off");
  digitalWrite(LED_PIN, state ? LED_ON : !LED_ON);
  return true;
}

void setupWiFi() {
  Log.printf("\r\n[WiFi]: Connecting");
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    Log.printf(".");
    delay(250);
  }
  Log.printf("\r\n[WiFi]: IP address is %s\r\n", WiFi.localIP().toString().c_str());
}

void setupRemoteLog() {
  Log.begin();
  if (MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);
  Log.printf("[Monitor]: http://%s.local/\r\n", HOSTNAME);
}

void setupSinricPro() {
  SinricProSwitch &mySwitch = SinricPro[SWITCH_ID];
  mySwitch.onPowerState(onPowerState);
  SinricPro.onConnected([]() { Log.printf("Connected to SinricPro\r\n"); });
  SinricPro.onDisconnected([]() { Log.printf("Disconnected from SinricPro\r\n"); });
  SinricPro.begin(APP_KEY, APP_SECRET);
}

// Heap and signal strength help diagnose resets and disconnects.
void printStatus() {
  static unsigned long lastStatus = 0;
  if (millis() - lastStatus < STATUS_INTERVAL) return;
  lastStatus = millis();
  Log.printf("[Status]: uptime %lu s | free heap %u | RSSI %d dBm\r\n",
             millis() / 1000UL, (unsigned)ESP.getFreeHeap(), (int)WiFi.RSSI());
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, !LED_ON);
  Serial.begin(BAUD_RATE);
  setupWiFi();
  setupRemoteLog();
  setupSinricPro();
}

void loop() {
  SinricPro.handle();
  Log.handle();
#if defined(ESP8266)
  MDNS.update();
#endif
  printStatus();
}
