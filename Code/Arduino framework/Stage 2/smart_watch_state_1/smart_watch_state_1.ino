//STATE 1 Time and Date

#include <Wire.h>
#include <TFT_eSPI.h>
#include <SPI.h>
#include <NTPClient.h>
#include <WiFiUdp.h>
#include <WiFi.h>
#include "string.h"

TFT_eSPI tft = TFT_eSPI();

constexpr int SCREEN_W = 240;
constexpr int SCREEN_H = 240;
constexpr int CENTER_X = SCREEN_W / 2;

const char* ssid     = "UEH-N1";
const char* password = "tuibinhthuong";

String weekDays[7]={"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
String months[12]={"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};

#define NTP_OFFSET  25200 // In seconds (Vietnam UTC+7)
#define NTP_INTERVAL 60 * 1000    // In miliseconds
#define NTP_ADDRESS  "time.google.com"

WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, NTP_ADDRESS, NTP_OFFSET, NTP_INTERVAL);

void setup() {
  Serial.begin(115200); 

  Serial.print("Connecting to ");
  Serial.println(ssid);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED)
  {
    delay(500);
    Serial.print(".");
  }
  Serial.println("");
  Serial.println("WiFi connected.");
  Serial.println("IP address: ");
  Serial.println(WiFi.localIP());
  timeClient.begin();

  tft.init();
  tft.setRotation(0);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.fillRectVGradient(0, 0, SCREEN_W, SCREEN_H, TFT_BLACK, TFT_RED);

}

void loop() {
  timeClient.update();
  time_t epochTime = timeClient.getEpochTime();
  String formattedTime = timeClient.getFormattedTime();
  struct tm *ptm = gmtime ((time_t *)&epochTime); 

  int monthDay = ptm->tm_mday;
  int currentMonth = ptm->tm_mon+1;
  String currentMonthName = months[currentMonth-1];
  int currentYear = ptm->tm_year+1900;
  String weekDay = weekDays[timeClient.getDay()];

  tft.fillRectVGradient(0, 0, SCREEN_W, SCREEN_H, TFT_BLACK, TFT_RED);
  tft.drawString(formattedTime, CENTER_X, 82, 7);
  String currentDate = String(monthDay) + "/" + String(currentMonth) + "/" + String(currentYear);
  tft.drawString(currentDate, CENTER_X, 145, 4);
  tft.drawString(weekDay, CENTER_X, 182, 4);
  delay(1000);
  Serial.println(formattedTime);
}
