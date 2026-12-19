#include "pins_config.h"
#include "LovyanGFX_Driver.h"
//External Libraries
#include <Arduino.h>
#include <esp_task_wdt.h>      //Watchdog
//Display stuff - all in local library
#include "graphics.h"
#include "ui.h"

#define TX_GPIO 8   //GPIO pin connected to CAN Transciever TX Pin
#define RX_GPIO 2   //GPIO pin connected to CAN Transciever RX Pin

// Project libs
#include "mon-OTA.h"          //OTA Functions
#include "mon-CAN.h"          //CAN Functions   -- MUST be after TX_GPIO and RX_GPIO are defined

uint8_t button = BOOT_PIN;

uint32_t loopTime, loopAverage, printTime;
uint16_t loopCount = 0;

// put function declarations here:
void updateAddress(void);

void setup() {
  // put your setup code here, to run once:
  Serial.begin(115200);

  //Set up display stuff
  GraphicsSetup();
  
  //Create task for Listening to CAN
  xTaskCreatePinnedToCore(
      canRecieve, /* Function to implement the task */
      "CAN", /* Name of the task */
      10000,  /* Stack size in words */
      NULL,  /* Task input parameter */
      0,  /* Priority of the task */
      &CAN_h,  /* Task handle. */
      0); /* Core where the task should run */

  //Connect to WiFi and start OTA if available
  WiFiSetup();

  //Get unique MAC address
  Serial.printf("\nCHIP MAC: %X\n", ESP.getEfuseMac());
  lv_label_set_text_fmt(ui_VMAddress, "%X", ESP.getEfuseMac());

  //Prefill Buss addresses
  updateAddress();

  Serial.println("Starting WDT on Main task");
  esp_task_wdt_add(NULL); // Add Watchdog to the current thread 

  Serial.println("setup() finished");
}

void loop() {
  // put your main code here, to run repeatedly:

  // Checking button for factory reset and reporting
  if (digitalRead(button) == LOW) {  // Push button pressed
    // Key debounce handling
    delay(100);
    int startTime = millis();
    while (digitalRead(button) == LOW) {
      delay(50);
      if ((millis() - startTime) > 3000) {
        // If key pressed for more than 3secs, factory reset Zigbee and reboot
        Serial.println("Resetting factory and rebooting in 1s.");
        delay(1000);
        //Reset code here
      }
    }
  }

  // Check how long to run loop, less is better
  loopAverage = loopAverage + (millis() - loopTime);
  loopCount += 1;
  //Serial.println(loopAverage);
  if (loopCount == 500) {
    loopAverage = loopAverage / loopCount;
    lv_label_set_text_fmt(ui_VLoopTime, "%li ms", loopAverage);
    //Serial.printf("Average time to run loop %lums at %lums\n", loopAverage, millis());
    loopCount = 0;
    loopAverage = 0;
  }
  
  loopTime = millis();

  //Look for OTA
  ArduinoOTA.handle();

  //Update labels in GUI
  uint32_t pactime;
  uint16_t pacid;
  uint8_t paclength;
  uint16_t coolTemp, oilTemp;
  float coolTempf, oilTempf;
  // PacTime
  if (xQueueReceive(PacTime, &pactime, 10)){
    //There's something in the queue to work with
    lv_label_set_text_fmt(ui_VPacketTime, "%li ms", pactime);
  }
  // PacTime
  if (xQueueReceive(PacID, &pacid, 10)){
    //There's something in the queue to work with
    lv_label_set_text_fmt(ui_VPacketID, "0x%X", pacid);
  }
  // PacTime
  if (xQueueReceive(PacLength, &paclength, 10)){
    //There's something in the queue to work with
    lv_label_set_text_fmt(ui_VPacketLength, "%u", paclength);
  }
  // coolTemp
  if (xQueueReceive(CoolTemp, &coolTemp, 10)){
    //There's something in the queue to work with
    coolTempf = (coolTemp / 100.0) - 50.0;
    //Serial.printf("Coolant Temperature: %u %.2f C\n", coolTemp, coolTempf);
    lv_label_set_text_fmt(ui_VCoolTemp, "%.2f C", coolTempf);
    lv_bar_set_value(ui_BCoolTemp, coolTempf, LV_ANIM_ON);
  }
  // oilTemp
  if (xQueueReceive(OilTemp, &oilTemp, 10)){
    //There's something in the queue to work with
    oilTempf = (oilTemp / 100.0) - 50.0;
    //Serial.printf("Coolant Temperature: %u %.2f C\n", coolTemp, coolTempf);
    lv_label_set_text_fmt(ui_VOilTemp, "%.2f C", oilTempf);
    lv_bar_set_value(ui_BOilTemp, oilTempf, LV_ANIM_ON);
  }

  updateAddress(); //Update address list to current table
  lv_timer_handler(); /* let the GUI do its work */

  delay(1);

  esp_task_wdt_reset(); // Feed watchdog timer
}

// put function definitions here:
void updateAddress(void){
  //Update text in address table
  String dataAddress, dataTime;
  char buffer[50];  //Bufer for formatting sprintf

  //Add header to table
  dataAddress = "Address:\n";
  dataTime = "Last Heard:\n";

  //Read from the global list of attached devices
  //This needs to be made threadsafe
  for (uint8_t i = 0; i < ADD_ARRAY; i++){
    if (attached[i][0] != 0){
      //Row in array not empty, append to table
      sprintf(buffer, "%X\n", attached[i][0]);
      dataAddress += buffer;
      sprintf(buffer, "%.2f\n", (millis() - attached[i][1])/100.0);
      dataTime += buffer;
    }
  }

  lv_label_set_text_fmt(ui_VBaddress, dataAddress.c_str());
  lv_label_set_text_fmt(ui_VBaddressTime, dataTime.c_str());

}
