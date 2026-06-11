#include <WiFi.h>
#include "time.h"

const char* ssid       = "UEH-N1";
const char* password   = "tuibinhthuong";

const char* ntpServer = "asia.pool.ntp.org";
const long  gmtOffset_sec = 25200;
const int   daylightOffset_sec = 0;


TaskHandle_t Timefetch;

void printLocalTime()
{
  struct tm timeinfo;
  if(!getLocalTime(&timeinfo)){
    Serial.println("Failed to obtain time");
    return;
  }
  Serial.println(&timeinfo, "%A, %B %d %Y %H:%M:%S");
}

void printTime(void *Paramerter)
{
  while(1)
  {
    printLocalTime();
    vTaskDelay(1000/portTICK_RATE_MS);
  }
}

void setup() {
  // put your setup code here, to run once:
 Serial.begin(115200);
  
  //connect to WiFi
  Serial.printf("Connecting to %s ", ssid);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
      // delay(500);
      Serial.print(".");
  }
  Serial.println(" CONNECTED");
  
  //init and get the time
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);

  xTaskCreatePinnedToCore(printTime, "Time Display", 4096, NULL, 1, &Timefetch, 1);
  // vTaskDelete(Timefetch);

}

void loop() {
  // put your main code here, to run repeatedly:

}
