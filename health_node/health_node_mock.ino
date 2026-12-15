/*
  Secure Multi-Sensor Health Monitoring - Node starter (mock sensors)

  What this does:
    - Scans the I2C bus and prints what it finds (Serial Monitor, 115200)
    - Generates realistic fake heart rate, SpO2 and skin temperature
    - Shows the values on the SSD1306 OLED
    - Flags abnormal readings with a simple threshold check (Option A)

  Libraries (Arduino IDE -> Library Manager):
    - Adafruit SSD1306
    - Adafruit GFX Library
    (accept "install all dependencies" if asked)

  Board: "ESP32 Dev Module" (or whichever matches your board)

  Demo trick: type 'a' in the Serial Monitor to force an abnormal
  reading for ~10 seconds (tests alerts / dashboard flags).

  When the real sensors arrive:
    set USE_MOCK_SENSORS to false and fill in the three read functions.
    Nothing else in the sketch needs to change.
*/

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ---------- Settings ----------
#define USE_MOCK_SENSORS true

#define SDA_PIN 8    // ESP32-S3: GPIO 8 = SDA
#define SCL_PIN 9    // ESP32-S3: GPIO 9 = SCL

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_ADDR 0x3C   // some OLEDs use 0x3D; the I2C scan will tell you

const char* NODE_ID = "Device_1";   // pseudonymous ID, not a real name

const unsigned long UPDATE_MS = 1000;
const unsigned long ANOMALY_MS = 10000;

// Alert thresholds (Option A baseline) - adjust and justify in the report
const float BPM_HIGH = 120;
const float BPM_LOW = 40;
const float SPO2_LOW = 92;
const float TEMP_HIGH = 38.0;

// ---------- Globals ----------
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

unsigned long lastUpdate = 0;
unsigned long anomalyUntil = 0;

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

// ---------- Mock sensor engine ----------
void updateMock() {
  bool anomaly = millis() < anomalyUntil;

  float targetBpm  = anomaly ? 135 : 72;
  float targetSpo2 = anomaly ? 88  : 98;
  float targetTemp = anomaly ? 38.6 : 36.6;
  float pull = anomaly ? 0.3 : 0.05;   // how fast it moves toward the target

  mockBpm  += (targetBpm  - mockBpm)  * pull + randomStep(1.5);
  mockSpo2 += (targetSpo2 - mockSpo2) * pull + randomStep(0.3);
  mockTemp += (targetTemp - mockTemp) * pull + randomStep(0.05);

  mockBpm  = constrain(mockBpm, 35, 180);
  mockSpo2 = constrain(mockSpo2, 80, 100);
  mockTemp = constrain(mockTemp, 34.0, 41.0);
}

// ---------- Sensor interface (swap internals later) ----------
float readHeartRate() {
#if USE_MOCK_SENSORS
  return mockBpm;
#else
  // TODO: MAX30102 BPM computation
  return 0;
#endif
}

float readSpO2() {
#if USE_MOCK_SENSORS
  return mockSpo2;
#else
  // TODO: MAX30102 SpO2 computation
  return 0;
#endif
}

float readTemp() {
#if USE_MOCK_SENSORS
  return mockTemp;
#else
  // TODO: MAX30205 temperature read (I2C address 0x48)
  return 0;
#endif
}

// ---------- Threshold check ----------
bool isAbnormal(float bpm, float spo2, float temp) {
  return bpm > BPM_HIGH || bpm < BPM_LOW || spo2 < SPO2_LOW || temp > TEMP_HIGH;
}

// ---------- Display ----------
void drawReadings(float bpm, float spo2, float temp, bool alert) {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print(NODE_ID);
#if USE_MOCK_SENSORS
  display.print("  [MOCK]");
#endif

  display.setTextSize(2);
  display.setCursor(0, 14);
  display.printf("HR %d", (int)round(bpm));
  display.setCursor(0, 32);
  display.printf("O2 %d%%", (int)round(spo2));

  display.setTextSize(1);
  display.setCursor(0, 54);
  display.printf("T %.1fC", temp);

  if (alert) {
    display.setCursor(76, 54);
    display.print("! ALERT");
  }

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

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("Health node");
  display.println("starting...");
  display.display();
  delay(1000);

  randomSeed(micros());
  Serial.println("timestamp_ms,node,bpm,spo2,temp_c,alert");
}

void loop() {
  // Serial command: 'a' forces an abnormal episode
  while (Serial.available()) {
    char c = Serial.read();
    if (c == 'a') {
      anomalyUntil = millis() + ANOMALY_MS;
      Serial.println("-- forced anomaly --");
    }
  }

  if (millis() - lastUpdate >= UPDATE_MS) {
    lastUpdate = millis();

#if USE_MOCK_SENSORS
    updateMock();
#endif

    float bpm = readHeartRate();
    float spo2 = readSpO2();
    float temp = readTemp();
    bool alert = isAbnormal(bpm, spo2, temp);

    drawReadings(bpm, spo2, temp, alert);

    Serial.printf("%lu,%s,%.1f,%.1f,%.2f,%d\n",
                  millis(), NODE_ID, bpm, spo2, temp, alert ? 1 : 0);
  }
}
