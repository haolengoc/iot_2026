//Master Version

#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Wire.h>
#include <TFT_eSPI.h>
#include <SPI.h>
#include "MAX30105.h"
#include "heartRate.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <TFT_eWidget.h>
#include "string.h"
#include <math.h>
#include <time.h>

int state = 1;
constexpr uint8_t I2C_SDA_PIN = 21;
constexpr uint8_t I2C_SCL_PIN = 22;
constexpr int SCREEN_W = 240;
constexpr int SCREEN_H = 240;
constexpr int CENTER_X = SCREEN_W / 2;
constexpr unsigned long WIFI_CONNECT_TIMEOUT_MS = 10000;
constexpr unsigned long WIFI_RETRY_STEP_MS = 250;
constexpr unsigned long BUTTON_DEBOUNCE_MS = 50;
constexpr unsigned long LONG_PRESS_MS = 5000;
constexpr unsigned long DISPLAY_UPDATE_MS = 1000;
constexpr unsigned long HEART_SAMPLE_MS = 20;
constexpr unsigned long HEART_DISPLAY_MS = 200;
constexpr unsigned long STEP_SAMPLE_MS = 20;
constexpr unsigned long STEP_MIN_INTERVAL_MS = 350;
constexpr float STEP_THRESHOLD = 1.20f;
constexpr float STEP_RELEASE_THRESHOLD = 0.45f;
constexpr float STEP_BASELINE_ALPHA = 0.92f;
constexpr int MIN_VALID_BPM = 45;
constexpr int MAX_VALID_BPM = 180;
constexpr long FINGER_IR_THRESHOLD = 50000;
constexpr float DISTANCE_KM_PER_STEP = 0.0009f;
constexpr float CALORIES_PER_STEP = 0.042985f;

MAX30105 particleSensor;
TFT_eSPI tft = TFT_eSPI();  
Adafruit_MPU6050 mpu;

const byte RATE_SIZE = 8;
byte rates[RATE_SIZE]; 
byte rateSpot = 0;
byte validRateCount = 0;
long lastBeat = 0; 

float beatsPerMinute;
int beatAvg;

int steps = 0;
int angle = 0;
int calories = 0;

const char* ssid     = "UEH-N1";
const char* password = "tuibinhthuong";
const char* localDashboardUrl = "http://192.168.1.248:8080/api/upload";

String weekDays[7]={"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
String months[12]={"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};

#define NTP_OFFSET  25200 // In seconds (Vietnam UTC+7)
#define NTP_ADDRESS  "time.google.com"

GraphWidget gr = GraphWidget(&tft);
TraceWidget tr = TraceWidget(&gr);

const float gxLow  = 0.0;
const float gxHigh = 100.0;
const float gyLow  = 0.0;
const float gyHigh = 100.0;

float irBaseline = 0.0f;
float graphX = 0.0f;
float graphY = 0.0f;

int state2init = 0; //0 means watch state yet to be init
int buttonState = HIGH; //debounced state of the button
int lastButtonState = HIGH;
unsigned long lastButtonChange = 0;
unsigned long buttonPressStart = 0;
bool longPressHandled = false;
const int stateChange = 13;
const int BUTTON_PRESSED = LOW;
const int BUTTON_RELEASED = HIGH;
bool timeSynced = false;
bool heartSensorReady = false;
bool mpuReady = false;
unsigned long lastDisplayUpdate = 0;
unsigned long lastHeartSample = 0;
unsigned long lastHeartDisplay = 0;
unsigned long lastStepSample = 0;
unsigned long lastStepTime = 0;
float stepBaseline = 9.81f;
bool stepAboveThreshold = false;

bool connectWiFi(unsigned long timeoutMs);
bool syncTimeFromNetwork();
void handleButton();
void handleLongPressUpload();
void showStatus(const String &line1, const String &line2 = "");
void renderTimeScreen();
void updateHeartRate();
void renderStepScreen();
void updateStepCounter();
bool uploadLocalDashboardSnapshot();
String formattedLocalTime();
String formattedLocalDate();
String formattedLocalWeekday();

void setup() {
  Serial.begin(115200); 

  //state change button init

  pinMode(stateChange, INPUT_PULLUP);

  //tft_init for displaying initial sensor status

  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  tft.init();
  tft.setRotation(0);
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(0, 0);
  tft.setTextWrap(true, true);

  //Wifi_NTP_Client_init

  WiFi.mode(WIFI_STA);
  showStatus("WiFi...", ssid);
  if (connectWiFi(WIFI_CONNECT_TIMEOUT_MS)) {
    syncTimeFromNetwork();
    showStatus("WiFi connected", WiFi.localIP().toString());
  } else {
    WiFi.disconnect(true);
    showStatus("Offline mode", "Time not synced");
  }
  delay(800);

  //oxy_init

  showStatus("Initializing", "MAX30105");
  if (particleSensor.begin(Wire, I2C_SPEED_FAST)) {
    heartSensorReady = true;
    particleSensor.setup(); 
    particleSensor.setPulseAmplitudeRed(0x0A); 
    particleSensor.setPulseAmplitudeGreen(0);
  } else {
    showStatus("MAX30105 missing", "Check wiring");
    delay(800);
  }

  //graph_init

  gr.createGraph(210, 80, 0x9fd4);
  gr.setGraphScale(gxLow, gxHigh, gyLow, gyHigh);
  tr.startTrace(TFT_BLACK);
  gr.setGraphGrid(gxLow, 101.0, gyLow, 101.0, TFT_BLACK); 

  //accelerometer_init

  showStatus("Initializing", "MPU6050");
  if (mpu.begin(0x68, &Wire)) {
    mpuReady = true;
    mpu.setAccelerometerRange(MPU6050_RANGE_8_G);
    mpu.setGyroRange(MPU6050_RANGE_500_DEG);
    mpu.setFilterBandwidth(MPU6050_BAND_5_HZ);
  } else {
    showStatus("MPU missing", "Check wiring");
    delay(800);
  }

  //Startup_init
  static uint32_t index = 0;
  for(int j = 160; j >= 0; j=j-5) {
    uint16_t fg_color = rainbow(index);
    uint16_t xcen = tft.width() / 2; 
    uint16_t ycen = tft.height() / 2;
    tft.drawSmoothCircle(xcen, ycen, j, fg_color, TFT_BLACK);
    index += 5;
    delay(100);
  }

  //state_1_bg_init

  tft.fillRectVGradient(0, 0, SCREEN_W, SCREEN_H, TFT_BLACK, TFT_RED);
  tft.setTextColor(TFT_WHITE);
}

void loop() {
  handleButton();
  updateStepCounter();

  if (state == 1) {
    if (millis() - lastDisplayUpdate >= DISPLAY_UPDATE_MS) {
      lastDisplayUpdate = millis();
      renderTimeScreen();
    }
  }

  if (state == 2) {
    if(state2init == 0) {
      tft.fillScreen(0x9fd4);
      gr.drawGraph(15, 115);
      tr.startTrace(TFT_BLACK);
      state2init = 1;
    }
    updateHeartRate();
  }

  if (state == 3) {
    if (millis() - lastDisplayUpdate >= DISPLAY_UPDATE_MS) {
      lastDisplayUpdate = millis();
      renderStepScreen();
    }
  }
}

bool connectWiFi(unsigned long timeoutMs) {
  if (WiFi.status() == WL_CONNECTED) {
    return true;
  }

  WiFi.disconnect();
  WiFi.begin(ssid, password);
  unsigned long startAttempt = millis();

  while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < timeoutMs) {
    delay(WIFI_RETRY_STEP_MS);
  }

  return WiFi.status() == WL_CONNECTED;
}

bool syncTimeFromNetwork() {
  if (WiFi.status() != WL_CONNECTED) {
    return false;
  }

  configTime(NTP_OFFSET, 0, NTP_ADDRESS, "pool.ntp.org", "time.nist.gov");

  struct tm timeInfo;
  if (getLocalTime(&timeInfo, 10000)) {
    timeSynced = true;
    return true;
  }

  return false;
}

void handleButton() {
  int reading = digitalRead(stateChange);

  if (reading != lastButtonState) {
    lastButtonChange = millis();
    lastButtonState = reading;
  }

  if (millis() - lastButtonChange < BUTTON_DEBOUNCE_MS) {
    return;
  }

  if (buttonState == BUTTON_RELEASED && reading == BUTTON_PRESSED) {
    buttonState = BUTTON_PRESSED;
    buttonPressStart = millis();
    longPressHandled = false;
    Serial.println("Button pressed");
    return;
  }

  if (buttonState == BUTTON_PRESSED && reading == BUTTON_RELEASED) {
    unsigned long pressDuration = millis() - buttonPressStart;
    buttonState = BUTTON_RELEASED;
    buttonPressStart = 0;
    Serial.println("Button released");

    if (!longPressHandled && pressDuration >= BUTTON_DEBOUNCE_MS && pressDuration < LONG_PRESS_MS) {
      state++;
      state2init = 0;
      lastDisplayUpdate = 0;
      if (state > 3) {
        state = 1;
      }
      Serial.print("State changed to ");
      Serial.println(state);
    }
    return;
  }

  if (buttonState == BUTTON_PRESSED &&
      !longPressHandled &&
      buttonPressStart != 0 &&
      millis() - buttonPressStart >= LONG_PRESS_MS) {
    longPressHandled = true;
    handleLongPressUpload();
  }
}

void handleLongPressUpload() {
  int previousState = state;

  showStatus("WiFi...", "Hold sync");
  if (!connectWiFi(WIFI_CONNECT_TIMEOUT_MS)) {
    showStatus("WiFi failed", "Snapshot not sent");
    delay(1200);
    state = previousState;
    lastDisplayUpdate = 0;
    state2init = 0;
    return;
  }

  showStatus("Sync time...", WiFi.localIP().toString());
  syncTimeFromNetwork();

  showStatus("Uploading...", "Local dashboard");
  if (uploadLocalDashboardSnapshot()) {
    showStatus("Upload OK", formattedLocalTime());
  } else {
    showStatus("Upload failed", "Check dashboard");
  }

  delay(1200);
  state = previousState;
  lastDisplayUpdate = 0;
  state2init = 0;
}

void showStatus(const String &line1, const String &line2) {
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(line1, CENTER_X, 96, 4);
  if (line2.length() > 0) {
    tft.drawString(line2, CENTER_X, 136, 2);
  }
}

void renderTimeScreen() {
  tft.fillRectVGradient(0, 0, SCREEN_W, SCREEN_H, TFT_BLACK, TFT_RED);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);

  if (!timeSynced) {
    tft.drawString("Time not", CENTER_X, 82, 4);
    tft.drawString("synced", CENTER_X, 120, 4);
    tft.drawString("Hold 5s near WiFi", CENTER_X, 170, 2);
    return;
  }

  tft.drawString(formattedLocalTime(), CENTER_X, 82, 7);
  tft.drawString(formattedLocalDate(), CENTER_X, 145, 4);
  tft.drawString(formattedLocalWeekday(), CENTER_X, 182, 4);
}

void updateHeartRate() {
  if (millis() - lastHeartSample < HEART_SAMPLE_MS) {
    return;
  }
  lastHeartSample = millis();

  if (!heartSensorReady) {
    if (millis() - lastHeartDisplay < HEART_DISPLAY_MS) {
      return;
    }
    lastHeartDisplay = millis();
    tft.fillRect(0, 0, SCREEN_W, 90, 0x9fd4);
    tft.setTextDatum(MC_DATUM);
    tft.setTextColor(TFT_WHITE, 0x9fd4);
    tft.drawString("MAX missing", CENTER_X, 34, 4);
    tft.drawString("Heart Rate", CENTER_X, 76, 4);
    return;
  }

  long irValue = particleSensor.getIR();

  if (irValue < FINGER_IR_THRESHOLD) {
    validRateCount = 0;
    rateSpot = 0;
    beatAvg = 0;
    lastBeat = 0;
    irBaseline = 0.0f;
  } else if (checkForBeat(irValue)) {
    long now = millis();
    if (lastBeat > 0) {
      long delta = now - lastBeat;
      beatsPerMinute = 60000.0f / delta;

      if (beatsPerMinute >= MIN_VALID_BPM && beatsPerMinute <= MAX_VALID_BPM) {
        rates[rateSpot++] = (byte)beatsPerMinute;
        rateSpot %= RATE_SIZE;
        if (validRateCount < RATE_SIZE) {
          validRateCount++;
        }

        int total = 0;
        for (byte x = 0; x < validRateCount; x++) {
          total += rates[x];
        }
        beatAvg = total / validRateCount;
      }
    }
    lastBeat = now;
  }

  if (irValue >= FINGER_IR_THRESHOLD) {
    if (irBaseline <= 0.0f) {
      irBaseline = irValue;
    } else {
      irBaseline = irBaseline * 0.95f + irValue * 0.05f;
    }

    graphY = constrain(((float)irValue - irBaseline + 800.0f) / 16.0f, gyLow, gyHigh);
    tr.addPoint(graphX, graphY);
    graphX += 1.0f;
    if (graphX > gxHigh) {
      graphX = 0.0f;
      gr.drawGraph(15, 115);
      tr.startTrace(TFT_BLACK);
    }
  }

  if (millis() - lastHeartDisplay < HEART_DISPLAY_MS) {
    return;
  }
  lastHeartDisplay = millis();

  tft.fillRect(0, 0, SCREEN_W, 90, 0x9fd4);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, 0x9fd4);

  if (irValue < FINGER_IR_THRESHOLD) {
    tft.drawString("No finger?", CENTER_X, 34, 4);
  } else if (validRateCount < RATE_SIZE) {
    tft.drawString("Measuring...", CENTER_X, 34, 4);
  } else {
    tft.drawString(String(beatAvg), CENTER_X, 32, 7);
  }
  tft.drawString("Heart Rate", CENTER_X, 76, 4);
}

void updateStepCounter() {
  if (!mpuReady || millis() - lastStepSample < STEP_SAMPLE_MS) {
    return;
  }
  lastStepSample = millis();

  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);

  float accelMagnitude = sqrt(
    a.acceleration.x * a.acceleration.x +
    a.acceleration.y * a.acceleration.y +
    a.acceleration.z * a.acceleration.z
  );

  stepBaseline = stepBaseline * STEP_BASELINE_ALPHA + accelMagnitude * (1.0f - STEP_BASELINE_ALPHA);
  float motionSignal = accelMagnitude - stepBaseline;

  if (!stepAboveThreshold &&
      motionSignal > STEP_THRESHOLD &&
      millis() - lastStepTime > STEP_MIN_INTERVAL_MS) {
    steps++;
    lastStepTime = millis();
    stepAboveThreshold = true;
  }

  if (motionSignal < STEP_RELEASE_THRESHOLD) {
    stepAboveThreshold = false;
  }
}

void renderStepScreen() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);

  angle = min(360, (int)((steps / 10000.0f) * 360.0f));
  calories = (int)(CALORIES_PER_STEP * steps);

  tft.drawSmoothArc(CENTER_X, 88, 78, 68, 0, 360, TFT_WHITE, TFT_WHITE, true);
  tft.drawSmoothArc(CENTER_X, 88, 77, 69, 0, angle, TFT_BLUE, TFT_BLUE, true);
  tft.drawString(String(steps), CENTER_X, 78, 7);
  tft.drawString(mpuReady ? "Steps" : "MPU missing", CENTER_X, 118, 4);

  String cal = "Calories: " + String(calories) + " kcal";
  String distance = "Distance: " + String(steps * DISTANCE_KM_PER_STEP, 2) + " km";
  tft.drawString(cal, CENTER_X, 170, 2);
  tft.drawString(distance, CENTER_X, 195, 2);
}

bool uploadLocalDashboardSnapshot() {
  if (WiFi.status() != WL_CONNECTED) {
    return false;
  }

  time_t now;
  time(&now);
  float distance = steps * DISTANCE_KM_PER_STEP;
  calories = (int)(CALORIES_PER_STEP * steps);

  String payload = "{";
  payload += "\"steps\":" + String(steps) + ",";
  payload += "\"bpm\":" + String(beatAvg) + ",";
  payload += "\"calories\":" + String(calories) + ",";
  payload += "\"distance\":" + String(distance, 2) + ",";
  payload += "\"device_time\":" + String(timeSynced ? (long)now : 0);
  payload += "}";

  HTTPClient http;
  http.begin(localDashboardUrl);
  http.addHeader("Content-Type", "application/json");
  int httpCode = http.POST(payload);
  http.end();

  return httpCode == HTTP_CODE_OK;
}

String formattedLocalTime() {
  struct tm timeInfo;
  if (!getLocalTime(&timeInfo, 10)) {
    return "--:--:--";
  }

  char buffer[12];
  strftime(buffer, sizeof(buffer), "%H:%M:%S", &timeInfo);
  return String(buffer);
}

String formattedLocalDate() {
  struct tm timeInfo;
  if (!getLocalTime(&timeInfo, 10)) {
    return "--/--/----";
  }

  char buffer[16];
  strftime(buffer, sizeof(buffer), "%d/%m/%Y", &timeInfo);
  return String(buffer);
}

String formattedLocalWeekday() {
  struct tm timeInfo;
  if (!getLocalTime(&timeInfo, 10)) {
    return "Offline";
  }

  return weekDays[timeInfo.tm_wday];
}

unsigned int rainbow(byte value)
{

  value = value%192;
  
  byte red   = 0; // Red is the top 5 bits of a 16 bit colour value
  byte green = 0; // Green is the middle 6 bits, but only top 5 bits used here
  byte blue  = 0; // Blue is the bottom 5 bits

  byte sector = value >> 5;
  byte amplit = value & 0x1F;

  switch (sector)
  {
    case 0:
      red   = 0x1F;
      green = amplit; // Green ramps up
      blue  = 0;
      break;
    case 1:
      red   = 0x1F - amplit; // Red ramps down
      green = 0x1F;
      blue  = 0;
      break;
    case 2:
      red   = 0;
      green = 0x1F;
      blue  = amplit; // Blue ramps up
      break;
    case 3:
      red   = 0;
      green = 0x1F - amplit; // Green ramps down
      blue  = 0x1F;
      break;
    case 4:
      red   = amplit; // Red ramps up
      green = 0;
      blue  = 0x1F;
      break;
    case 5:
      red   = 0x1F;
      green = 0;
      blue  = 0x1F - amplit; // Blue ramps down
      break;
  }
  return red << 11 | green << 6 | blue;
}
