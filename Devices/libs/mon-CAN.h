#ifndef mon_CAN
#define mon_CAN

#include <driver/twai.h>       //CAN Stuff
#include <esp_task_wdt.h>      //Watchdog

//Create handles for tasks
TaskHandle_t CAN_h;

//Create handles for queues
QueueHandle_t PacTime = NULL;
QueueHandle_t PacID = NULL;
QueueHandle_t PacLength = NULL;
QueueHandle_t CoolTemp = NULL;
QueueHandle_t OilTemp = NULL;

//Create array for recieved data
uint8_t states[4095][8];

// Declare your function here
void canRecieve(void * parameter);

//Define Functions here - To be moved to separate file
void canRecieve(void * parameter){
  twai_message_t response;
  uint8_t length;
  uint16_t ident;
  ulong pacmillis;
  Serial.println("Starting WDT on CAN task");
  esp_task_wdt_add(NULL); // Add Watchdog to the current thread

  //Set up CAN Bus
  // Configure TWAI driver for 500 kbps (standard automotive)
  twai_general_config_t g_config =
    TWAI_GENERAL_CONFIG_DEFAULT((gpio_num_t)TX_GPIO,
                                (gpio_num_t)RX_GPIO,
                                TWAI_MODE_NORMAL); //MODE_NO_ACK for testing, rather than MODE_NORMAL
  twai_timing_config_t t_config = TWAI_TIMING_CONFIG_500KBITS();
  twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();

  if (twai_driver_install(&g_config, &t_config, &f_config) == ESP_OK) {
    Serial.println("TWAI driver installed");
  }
  if (twai_start() == ESP_OK) {
    Serial.println("TWAI driver started");
  }

  //Set up Queues
  PacTime = xQueueCreate(5, sizeof(ulong));
  PacID = xQueueCreate(5, sizeof(uint16_t));
  PacLength = xQueueCreate(5, sizeof(uint8_t));
  CoolTemp = xQueueCreate(5, sizeof(uint16_t));
  OilTemp = xQueueCreate(5, sizeof(uint16_t));
  //Add test to confirm all created correctly

  Serial.println("CAN Queues initialized");

  Serial.println("CAN Loop initialized");

  //Make code loop
  for(;;){
    esp_task_wdt_reset(); // Feed watchdog timer
    if (twai_receive(&response, pdMS_TO_TICKS(100)) == ESP_OK) {
        //Process packet from CAN bus
        ident = response.identifier;
        length = response.data_length_code;
        pacmillis = millis();
//        Serial.printf("Packet id: 0x%X, and Length: %u Data: ", ident, length);
        // Update GUI labels
        //TODO - add error handling when queue is full
        //lv_label_set_text_fmt(ui_VPacketTime, "%li ms", millis());
        uint16_t CoolantCombine, OilCombine;
        switch (response.identifier){
          case 0x10:
            CoolantCombine = ((uint16_t)response.data[0] << 8) | response.data[1];
            xQueueSend(CoolTemp, &CoolantCombine, 0);
            //Serial.printf("Coolant Data: 0x%X, 0x%X, 0x%X\n", response.data[0],response.data[1], CoolantCombine);
            break;
          case 0x11:
            OilCombine = ((uint16_t)response.data[0] << 8) | response.data[1];
            xQueueSend(OilTemp, &OilCombine, 0);
            //Serial.printf("Oil Data: 0x%X, 0x%X, 0x%X\n", response.data[0],response.data[1], CoolantCombine);
            break;
          case 0x540:
            xQueueSend(PacTime, &pacmillis, 0);
            //lv_label_set_text_fmt(ui_VPacketID, "0x%X ms", ident);
            xQueueSend(PacID, &ident, 0);
            //lv_label_set_text_fmt(ui_VPacketLength, "%u", length);
            xQueueSend(PacLength, &length, 0);
            for (int i = 0; i < length; i++) {
              states[ident][i] = response.data[i];
              //Serial.printf("0x%X, ", states[ident][i]);
            }
            //Serial.println();
            break;
          default:
            xQueueSend(PacTime, &pacmillis, 0);
            //lv_label_set_text_fmt(ui_VPacketID, "0x%X ms", ident);
            xQueueSend(PacID, &ident, 0);
            //lv_label_set_text_fmt(ui_VPacketLength, "%u", length);
            xQueueSend(PacLength, &length, 0);
            Serial.printf("Unhandled packet, 0x%X, data: ", ident);
            for (int i = 0; i < length; i++) {
              states[ident][i] = response.data[i];
              Serial.printf("0x%X, ", states[ident][i]);
            }
            Serial.println();
            break;
        }
    }
  }
}

#endif