/*
  Secure Multi-Sensor Health Monitoring - Node v2 (mock sensors + WiFi + MQTT)

  What this adds to v1:
    - Joins WiFi (2.4 GHz only) using the details in secrets.h
    - Gets real time over NTP, so "ts" is a proper Unix timestamp
    - Publishes each reading as JSON to the MQTT broker, in the format
      defined in the team's data contract:
        topic:   health/<device_id>/readings
        payload: {"device_id":"Device_1","ts":1730000000,"bpm":72.0,
                  "spo2":98.0,"temp_c":36.60,"alert":0}

  !! PLAINTEXT FOR NOW !!
  This version sends readings unencrypted. That is fine ONLY because the
  data is mock data on a broker you control. The security teammate adds
  AES + HMAC around this payload next. Never send real readings this way.

  Libraries (Arduino IDE -> Library Manager):
    - Adafruit SSD1306, Adafruit GFX Library   
    - PubSubClient by Nick O'Leary   
    --  DFRobot_RTU by Arya
    -- DFRobot_BloodOxygen by DFrobot          
  WiFi and time come with the ESP32 board package.

  Setup: edit secrets.h (WiFi name/password, broker address).
  Do NOT commit secrets.h to GitHub.

  Demo trick: type 'a' in the Serial Monitor to force an abnormal
  reading for ~10 seconds.
*/

#include <Wire.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WiFiClientSecure.h>
#include "secrets.h"
#include "mbedtls/md.h"
#include "DFRobot_BloodOxygen_S.h"

// ---------- Settings ----------
#define USE_MOCK_SENSORS False

#define SDA_PIN 8    // ESP32-S3: GPIO 8 = SDA
#define SCL_PIN 9    // ESP32-S3: GPIO 9 = SCL

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_ADDR 0x3C
#define MAX30205_ADDR 0x48
#define USE_REAL_TEMP true
#define HR_ADDR 0x57
#define USE_REAL_HEART true
DFRobot_BloodOxygen_S_I2C heartSensor(&Wire, HR_ADDR);
float lastBpm = 0, lastSpo2 = 0;

const char* NODE_ID = "Device_1";   // pseudonymous ID, not a real name. Use Device_2 on the second node.

const unsigned long UPDATE_MS = 1000;
const unsigned long ANOMALY_MS = 10000;
const unsigned long WIFI_RETRY_MS = 10000;
const unsigned long MQTT_RETRY_MS = 5000;

// Alert thresholds (Option A baseline)
const float BPM_HIGH = 120;
const float BPM_LOW = 40;
const float SPO2_LOW = 92;
const float TEMP_HIGH = 38.0;

// ---------- Globals ----------
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
WiFiClientSecure wifiClient;
PubSubClient mqtt(wifiClient);

char topic[48];

unsigned long lastUpdate = 0;
unsigned long anomalyUntil = 0;
unsigned long lastWifiTry = 0;
unsigned long lastMqttTry = 0;
bool ntpStarted = false;

// Mock signal state
float mockBpm = 72;
float mockSpo2 = 98;
float mockTemp = 36.6;

// ---------- Helpers ----------
float randomStep(float range) {
  return ((float)random(-100, 101) / 100.0f) * range;
}

void i2cScan() {
  Serial.println("I2C scan:");
  int found = 0;
  for (byte addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.printf("  device at 0x%02X\n", addr);
      found++;
    }
  }
  if (found == 0) Serial.println("  nothing found - check wiring");
}

// Unix time in seconds, or 0 if NTP has not synced yet
unsigned long unixTime() {
  time_t now = time(nullptr);
  if (now < 1700000000) return 0;   // clock not set yet
  return (unsigned long)now;
}

// ---------- Mock sensor engine ----------
void updateMock() {
  bool anomaly = millis() < anomalyUntil;

  float targetBpm  = anomaly ? 135 : 72;
  float targetSpo2 = anomaly ? 88  : 98;
  float targetTemp = anomaly ? 38.6 : 36.6;
  float pull = anomaly ? 0.3 : 0.05;

  mockBpm  += (targetBpm  - mockBpm)  * pull + randomStep(1.5);
  mockSpo2 += (targetSpo2 - mockSpo2) * pull + randomStep(0.3);
  mockTemp += (targetTemp - mockTemp) * pull + randomStep(0.05);

  mockBpm  = constrain(mockBpm, 35, 180);
  mockSpo2 = constrain(mockSpo2, 80, 100);
  mockTemp = constrain(mockTemp, 34.0, 41.0);
}

// ---------- Sensor interface (swap internals later) ----------
void updateHeart() {
#if USE_REAL_HEART
  heartSensor.getHeartbeatSPO2();
  int s = heartSensor._sHeartbeatSPO2.SPO2;
  int h = heartSensor._sHeartbeatSPO2.Heartbeat;
  bool ok = (s > 0 && h > 0);      // the module reports 0 or -1 when there is no valid pulse
  lastSpo2 = ok ? s : 0;
  lastBpm  = ok ? h : 0;
#endif
}

float readHeartRate() {
#if USE_REAL_HEART
  return lastBpm;
#elif USE_MOCK_SENSORS
  return mockBpm;
#else
  return 0;
#endif
}

float readSpO2() {
#if USE_REAL_HEART
  return lastSpo2;
#elif USE_MOCK_SENSORS
  return mockSpo2;
#else
  return 0;
#endif
}
float lastTemp = 0;   // keeps the last good value if one read fails

float readTemp() {
#if USE_REAL_TEMP
  Wire.beginTransmission(MAX30205_ADDR);
  Wire.write(0x00);                                  // temperature register
  if (Wire.endTransmission(false) == 0 &&
      Wire.requestFrom((uint8_t)MAX30205_ADDR, (uint8_t)2) == 2) {
    int16_t raw = (Wire.read() << 8) | Wire.read();
    lastTemp = raw * 0.00390625f;                    // 1/256 °C per step
  }
  return lastTemp;
#elif USE_MOCK_SENSORS
  return mockTemp;
#else
  return 0;
#endif
}

bool isAbnormal(float bpm, float spo2, float temp) {
  bool hrOk = bpm > 0 && spo2 > 0;
  return (hrOk && (bpm > BPM_HIGH || bpm < BPM_LOW || spo2 < SPO2_LOW)) || temp > TEMP_HIGH;
}

// ---------- Network ----------
void maintainConnections() {
  unsigned long now = millis();

  if (WiFi.status() != WL_CONNECTED) {
    if (now - lastWifiTry > WIFI_RETRY_MS) {
      lastWifiTry = now;
      Serial.println("WiFi: connecting...");
      WiFi.disconnect();
      WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    }
    return;
  }

  if (!ntpStarted) {
    Serial.print("WiFi connected, IP: ");
    Serial.println(WiFi.localIP());
    configTime(0, 0, "pool.ntp.org", "time.google.com");   // UTC
    ntpStarted = true;
  }

  if (!mqtt.connected() && unixTime() != 0 && now - lastMqttTry > MQTT_RETRY_MS) {
    lastMqttTry = now;
    Serial.print("MQTT: connecting to ");
    Serial.println(MQTT_HOST);
    if (mqtt.connect(NODE_ID, MQTT_USER, MQTT_PASS)) {
      Serial.println("MQTT: connected");
    } else {
      Serial.printf("MQTT: failed, state=%d\n", mqtt.state());
    }
  }
}
// HMAC-SHA256 built from plain SHA-256. outHex needs 65 bytes.
static_assert(sizeof(HMAC_KEY) - 1 <= 64, "HMAC_KEY must be at most 64 characters");

void hmacHex(const char* msg, char* outHex) {
  uint8_t k[64] = {0}, ipad[64], opad[64], inner[32], digest[32];
  memcpy(k, HMAC_KEY, strlen(HMAC_KEY));
  for (int i = 0; i < 64; i++) { ipad[i] = k[i] ^ 0x36; opad[i] = k[i] ^ 0x5c; }

  mbedtls_md_context_t ctx;
  mbedtls_md_init(&ctx);
  mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 0);

  mbedtls_md_starts(&ctx);                       // inner hash
  mbedtls_md_update(&ctx, ipad, 64);
  mbedtls_md_update(&ctx, (const unsigned char*)msg, strlen(msg));
  mbedtls_md_finish(&ctx, inner);

  mbedtls_md_starts(&ctx);                       // outer hash
  mbedtls_md_update(&ctx, opad, 64);
  mbedtls_md_update(&ctx, inner, 32);
  mbedtls_md_finish(&ctx, digest);
  mbedtls_md_free(&ctx);

  for (int i = 0; i < 32; i++) sprintf(outHex + i * 2, "%02x", digest[i]);
}

bool publishReading(float bpm, float spo2, float temp, bool alert) {
  unsigned long ts = unixTime();
  if (!mqtt.connected() || ts == 0) return false;

  char payload[256];
  int n = snprintf(payload, sizeof(payload),
           "{\"device_id\":\"%s\",\"ts\":%lu,\"bpm\":%.1f,\"spo2\":%.1f,\"temp_c\":%.2f,\"alert\":%d}",
           NODE_ID, ts, bpm, spo2, temp, alert ? 1 : 0);

  char sig[65];
  hmacHex(payload, sig);

  // Swap the closing brace for ,"sig":"..."}
  snprintf(payload + n - 1, sizeof(payload) - (n - 1), ",\"sig\":\"%s\"}", sig);
  return mqtt.publish(topic, payload);
}
// ---------- Display ----------
void drawReadings(float bpm, float spo2, float temp, bool alert) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);

  display.setCursor(0, 0);
  display.print(NODE_ID);
#if USE_MOCK_SENSORS
  display.setCursor(54, 0);
  display.print("DEMO");
#endif
  const char* status = alert ? "ALERT!"
                             : ((WiFi.status() == WL_CONNECTED && mqtt.connected()) ? "Online" : "Offline");
  display.setCursor(128 - 6 * strlen(status), 0);
  display.print(status);

  display.setTextSize(2);
  display.setCursor(0, 11);
  if (bpm > 0) display.printf("Pulse %d", (int)round(bpm)); else display.print("Pulse --");
  display.setCursor(0, 28);
  if (spo2 > 0) display.printf("Oxygen %d%%", (int)round(spo2)); else display.print("Oxygen --");
  display.setCursor(0, 45);
  display.printf("Temp %.1fC", temp);

  display.invertDisplay(alert);
  display.display();
}

// ---------- Arduino ----------
void setup() {
  Serial.begin(115200);
  delay(500);

    Wire.begin(SDA_PIN, SCL_PIN);
  i2cScan();

  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("OLED not found - check wiring and OLED_ADDR");
    while (true) delay(1000);
  }

#if USE_REAL_HEART
  if (heartSensor.begin()) heartSensor.sensorStartCollect();
  else Serial.println("Heart sensor init failed");
#endif

  display.clearDisplay();
  
  snprintf(topic, sizeof(topic), "health/%s/readings", NODE_ID);
    wifiClient.setCACert(CA_CERT);
    mqtt.setBufferSize(512);
    mqtt.setServer(MQTT_HOST, MQTT_PORT);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  lastWifiTry = millis();

  randomSeed(micros());
  Serial.println("timestamp_ms,node,bpm,spo2,temp_c,alert,sent");
}

void loop() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == 'a') {
      anomalyUntil = millis() + ANOMALY_MS;
      Serial.println("-- forced anomaly --");
    }
  }

  maintainConnections();
  if (mqtt.connected()) mqtt.loop();

  if (millis() - lastUpdate >= UPDATE_MS) {
    lastUpdate = millis();

#if USE_MOCK_SENSORS
    updateMock();
#endif
    updateHeart();

    float bpm = readHeartRate();
    float spo2 = readSpO2();
    float temp = readTemp();
    bool alert = isAbnormal(bpm, spo2, temp);

    drawReadings(bpm, spo2, temp, alert);
    drawReadings(bpm, spo2, temp, alert);

    drawReadings(bpm, spo2, temp, alert);
    bool sent = publishReading(bpm, spo2, temp, alert);

    Serial.printf("%lu,%s,%.1f,%.1f,%.2f,%d,%d\n",
                  millis(), NODE_ID, bpm, spo2, temp, alert ? 1 : 0, sent ? 1 : 0);
  }
}
