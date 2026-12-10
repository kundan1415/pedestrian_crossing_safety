#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>
#include <math.h>
#include <string.h>

// Configure these values before uploading. The laptop and NodeMCU must share Wi-Fi.
const char WIFI_SSID[] = "YOUR_WIFI_SSID";
const char WIFI_PASSWORD[] = "YOUR_WIFI_PASSWORD";
const char SERVER_IP[] = "YOUR_LAPTOP_IPV4";
const uint16_t SERVER_PORT = 5000;

// Exact NodeMCU pin assignments from the hardware plan.
const uint8_t TRIG_PIN = D1;
const uint8_t ECHO_PIN = D2;
const uint8_t RED_LED_PIN = D5;
const uint8_t BLUE_LED_PIN = D6;
const uint8_t GREEN_LED_PIN = D7;
const uint8_t BUZZER_PIN = D0;

const float DETECTION_THRESHOLD_CM = 10.0;  // Keep the prototype threshold at 10 cm.
const unsigned long SENSOR_TIMEOUT_US = 25000UL;
const unsigned long SAMPLE_INTERVAL_MS = 250UL;
const unsigned long WIFI_RETRY_INTERVAL_MS = 15000UL;
const unsigned long WIFI_CONNECT_TIMEOUT_MS = 12000UL;
const unsigned long HTTP_TIMEOUT_MS = 1500UL;

// Assumes LEDs are wired active-high: GPIO -> 220 ohm resistor -> LED anode,
// LED cathode -> GND. Set LOW/HIGH oppositely if your wiring is active-low.
const bool LED_ON_LEVEL = HIGH;
const bool LED_OFF_LEVEL = LOW;
// The buzzer output is a logic signal. Use a suitable transistor driver if the
// buzzer current exceeds the safe GPIO rating; do not connect a high-current
// buzzer directly to D0. This default assumes an active-high driver/input.
const bool BUZZER_ON_LEVEL = HIGH;
const bool BUZZER_OFF_LEVEL = LOW;

WiFiClient wifiClient;
unsigned long lastSampleMs = 0;
unsigned long lastWifiAttemptMs = 0;
bool wifiAttemptStarted = false;

struct Reading {
  bool valid;
  float distanceCm;
};

void setOutputs(bool red, bool blue, bool green, bool buzzer) {
  digitalWrite(RED_LED_PIN, red ? LED_ON_LEVEL : LED_OFF_LEVEL);
  digitalWrite(BLUE_LED_PIN, blue ? LED_ON_LEVEL : LED_OFF_LEVEL);
  digitalWrite(GREEN_LED_PIN, green ? LED_ON_LEVEL : LED_OFF_LEVEL);
  digitalWrite(BUZZER_PIN, buzzer ? BUZZER_ON_LEVEL : BUZZER_OFF_LEVEL);
}

float medianOfThree(float a, float b, float c) {
  if (a > b) { float t = a; a = b; b = t; }
  if (b > c) { float t = b; b = c; c = t; }
  if (a > b) { float t = a; a = b; b = t; }
  return b;
}

Reading readFilteredDistance() {
  float samples[3];
  uint8_t count = 0;
  for (uint8_t i = 0; i < 3; i++) {
    digitalWrite(TRIG_PIN, LOW);
    delayMicroseconds(3);
    digitalWrite(TRIG_PIN, HIGH);
    delayMicroseconds(10);
    digitalWrite(TRIG_PIN, LOW);
    unsigned long duration = pulseIn(ECHO_PIN, HIGH, SENSOR_TIMEOUT_US);
    if (duration > 0) {
      float cm = (duration * 0.0343f) / 2.0f;
      if (cm >= 2.0f && cm <= 400.0f) {
        samples[count++] = cm;
      }
    }
    if (i < 2) delay(25);
  }

  // A timeout or out-of-range reading is an error, never a safe distance.
  if (count != 3) {
    Reading invalid = {false, 0.0f};
    return invalid;
  }
  Reading filtered = {true, medianOfThree(samples[0], samples[1], samples[2])};
  return filtered;
}

void connectToWiFi() {
  unsigned long now = millis();
  if (WiFi.status() == WL_CONNECTED) return;
  if (wifiAttemptStarted && now - lastWifiAttemptMs < WIFI_RETRY_INTERVAL_MS) return;

  wifiAttemptStarted = true;
  lastWifiAttemptMs = now;
  if (strlen(WIFI_SSID) == 0 || strcmp(WIFI_SSID, "YOUR_WIFI_SSID") == 0) {
    Serial.println("{\"info\":\"Set WIFI_SSID and WIFI_PASSWORD in firmware\"}");
    return;
  }

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  unsigned long started = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - started < WIFI_CONNECT_TIMEOUT_MS) {
    delay(100);
    yield();
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("{\"info\":\"Wi-Fi connected\",\"ip\":\"");
    Serial.print(WiFi.localIP());
    Serial.println("\"}");
  } else {
    Serial.println("{\"info\":\"Wi-Fi unavailable; USB serial remains active\"}");
  }
}

String makeJson(const Reading &reading, bool pedestrian, const char *signal,
                bool red, bool blue, bool green, bool buzzer) {
  String json = "{\"distance\":";
  if (reading.valid) json += String(reading.distanceCm, 1);
  else json += "null";
  json += ",\"pedestrian\":";
  json += pedestrian ? "true" : "false";
  json += ",\"signal\":\"";
  json += signal;
  json += "\",\"buzzer\":";
  json += buzzer ? "true" : "false";
  json += ",\"red_led\":";
  json += red ? "true" : "false";
  json += ",\"blue_led\":";
  json += blue ? "true" : "false";
  json += ",\"green_led\":";
  json += green ? "true" : "false";
  json += "}";
  return json;
}

void postToServer(const String &json) {
  if (WiFi.status() != WL_CONNECTED) return;
  String url = String("http://") + SERVER_IP + ":" + String(SERVER_PORT) + "/api/data";
  HTTPClient http;
  http.setTimeout(HTTP_TIMEOUT_MS);
  if (!http.begin(wifiClient, url)) return;
  http.addHeader("Content-Type", "application/json");
  int result = http.POST(json);
  if (result < 0) {
    Serial.print("{\"info\":\"HTTP POST failed\",\"code\":");
    Serial.print(result);
    Serial.println("}");
  }
  http.end();
}

void setup() {
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(RED_LED_PIN, OUTPUT);
  pinMode(BLUE_LED_PIN, OUTPUT);
  pinMode(GREEN_LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  setOutputs(false, true, false, false);  // Warn until first valid sensor sample.
  Serial.begin(115200);
  Serial.println();
  Serial.println("{\"info\":\"ESP8266 crossing monitor started\"}");
  WiFi.setAutoReconnect(true);
  connectToWiFi();
}

void loop() {
  connectToWiFi();
  unsigned long now = millis();
  if (now - lastSampleMs < SAMPLE_INTERVAL_MS) {
    delay(2);
    return;
  }
  lastSampleMs = now;

  Reading reading = readFilteredDistance();
  bool pedestrian = reading.valid && reading.distanceCm <= DETECTION_THRESHOLD_CM;
  bool red = reading.valid && pedestrian;
  bool green = reading.valid && !pedestrian;
  bool blue = !reading.valid;
  bool buzzer = red;
  const char *signal = red ? "RED" : (green ? "GREEN" : "WARNING");
  setOutputs(red, blue, green, buzzer);

  String json = makeJson(reading, pedestrian, signal, red, blue, green, buzzer);
  Serial.println(json);  // USB source: exactly one JSON object on each data line.
  postToServer(json);   // Wi-Fi source runs independently; dashboard selection is server-side.
  yield();
}
