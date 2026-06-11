//STATE 3 Steps and calories

#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Wire.h>
#include <TFT_eSPI.h>
#include <SPI.h>
#include <TFT_eWidget.h>
#include "string.h"



TFT_eSPI tft = TFT_eSPI();  
Adafruit_MPU6050 mpu;

constexpr int SCREEN_W = 240;
constexpr int SCREEN_H = 240;
constexpr int CENTER_X = SCREEN_W / 2;


int steps = 4000;
int angle = 0;
int calories = 0;
constexpr uint8_t I2C_SDA_PIN = 21;
constexpr uint8_t I2C_SCL_PIN = 22;

void setup() {
  Serial.begin(115200);
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);

  tft.init();
  tft.setRotation(0);
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(0, 0);

  if (!mpu.begin(0x68, &Wire)) {
  Serial.println("Sensor init failed");
  while (1)
    yield();
  }
  mpu.setAccelerometerRange(MPU6050_RANGE_8_G);
  mpu.setGyroRange(MPU6050_RANGE_500_DEG);
  mpu.setFilterBandwidth(MPU6050_BAND_5_HZ);
}

void loop() {
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);
  if((a.acceleration.x > 6) || (a.acceleration.x < -6)) {
    steps++;
  }
  tft.fillScreen(TFT_BLACK);
  tft.drawSmoothArc(CENTER_X, 88, 78, 68, 0, 360, TFT_WHITE, TFT_WHITE, true);
  angle = (steps / 10000.0) * 360;
  calories = 0.042985 * steps; //for average age of 22 Male, 77kg and 177 cm height
  tft.drawSmoothArc(CENTER_X, 88, 77, 69, 0, angle, TFT_BLUE, TFT_BLUE, true);
  tft.drawString(String(steps), CENTER_X, 78, 7);
  tft.drawString("Steps", CENTER_X, 118, 4);
  String cal = "Calories: " + String(calories) + " kcal";
  tft.drawString(cal, CENTER_X, 170, 2);
  String distance = "Distance: " + String(steps * 0.0009) + " km";
  tft.drawString(distance, CENTER_X, 195, 2);
  delay(1000);
}
