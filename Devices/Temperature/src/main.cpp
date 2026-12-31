#include <Arduino.h>
#include <Adafruit_NeoPixel.h> //Control multicolour LED on board
#include <driver/twai.h>       //CAN Stuff
#include <esp_task_wdt.h>      //Watchdog

#define PIN_NEOPIXEL 8  // Change this to your board's NeoPixel pin (e.g., 48 on some ESP32-S3 boards)
#define NUM_PIXELS 1     // Number of LEDs

#define TX_GPIO 5   //GPIO pin connected to CAN Transciever TX Pin
#define RX_GPIO 4   //GPIO pin connected to CAN Transciever RX Pin

//Data for GM Type sensor
#define TMP 1   //Pin Thermister attached to
#define REF_VOLT 3.3  //Reference voltage
#define SER_RES 10000 //Resistance of seris resistor to gnd
#define BETA 4090   //Beta value for thermister
#define TMP_NOM 25.0  //Nominal temperature
#define RES_NOM 2796 //Resistance at Nominal temperature

//Data and includes for DS18B20 sensor
#define DS_PIN 0  //Pin sensor onewire on
#include <OneWire.h>
#include <DallasTemperature.h>

//Set constants for GM type sensors
const int thermistorPin = TMP;  // ADC Pin connected to the NTC Thermistor
const float referenceVoltage = REF_VOLT;  // Reference voltage (3.3V)
const int seriesResistor = SER_RES;  // Series resistor value (10kΩ)
const float beta = BETA;  // Beta value for the thermistor (depends on the thermistor used)
const float tempNominal = TMP_NOM;  // Nominal temperature at 25°C
const int resistanceNominal = RES_NOM;  // Nominal resistance at 25°C (10kΩ)

//Set up DS18B20 sensor
//Create onewire instance for any devices
OneWire oneWire(DS_PIN);
//Pass OneWire reference to Dallas Temp sensor
DallasTemperature sensors(&oneWire);

Adafruit_NeoPixel pixels(NUM_PIXELS, PIN_NEOPIXEL, NEO_GRB + NEO_KHZ800);


uint8_t button = BOOT_PIN;

/*Create separate task for controlling Onboard LED
  This allows delay without affecting other parts of loop()
*/
//Create handles for tasks
TaskHandle_t LED_h;

//Create handles for Queues
QueueHandle_t LRed = NULL;
QueueHandle_t LGreen = NULL;
QueueHandle_t LBlue = NULL;

//Define lookup table for GM sensor
//Degrees C, Resistance
const float LUT[][2] = {
  {47.5, 150},
  {77.5, 130},
  {100.9, 120},
  {133.1, 110},
  {178.0, 100},
  {207.1, 95},
  {241.8, 90},
  {283, 85},
  {334, 80},
  {469, 70},
  {671, 60},
  {980, 50},
  {1465, 40},
  {2240, 30},
  {2795, 25},
  {3511, 20},
  {5658, 10},
  {9399, 0},
  {16120, -10},
  {28582, -20},
  {52594, -30},
  {100865, -40}
  // {47.5, 150},
  // {180.2, 100},
  // {2830, 25},
  // {28939, -20},
  // {100865, -40}
};

const int LUT_SIZE = sizeof(LUT) / sizeof(LUT[0]);

//Function declerations:
void CAN_TX(uint8_t length, uint16_t ident, uint8_t data[]);
uint16_t OffsetTemp(float temperature);
float readGM();
float readDS();
void txAddress(void);
float lookupLinear(float input);  //Use Lookup table for linear calibration on GM sensor

void LED_Code(void * parameter) {
  //Declare variables
  uint8_t red, green, blue = 0;
  Serial.println("LED Loop initialized");

  //Make code loop
  for(;;){
    // Get updated colours if changed
    if (xQueuePeek(LRed, &red, 0)){ //Set timeout to 0 to return immediately if queue is empty. Otherwise will wait forever
      //Serial.print(red);
      //Serial.println(" LED Red Value");
    }
    if (xQueuePeek(LGreen, &green, 0)){
      //Serial.print(green);
      //Serial.println(" LED Green Value");
    }
    if (xQueuePeek(LBlue, &blue, 0)){
      //Serial.print(blue);
      //Serial.println(" LED Blue Value");
    }

    // Control the LED here
    pixels.setPixelColor(0, pixels.Color(red, green, blue)); // Set pixel to colour
    pixels.show();   // Send the updated color to the hardware
    vTaskDelay(20 / portTICK_PERIOD_MS);
    pixels.setPixelColor(0, pixels.Color(0, 0, 0)); // Turn pixel off
    pixels.show();   // Send the updated color
    vTaskDelay(20 / portTICK_PERIOD_MS); 
  }
}

//Set LED
void setLED(bool value) {
  uint8_t intensity = 0;
  if (value){ intensity = 100;}
  xQueueOverwrite(LRed, &intensity);
}


void setup() {
  // put your setup code here, to run once:
  Serial.begin(115200);

  // Initialize the digital pin as an output
  pixels.begin();
  
  //Create queues for inter task comms
  LRed = xQueueCreate(1, sizeof(uint8_t)); 
  LGreen = xQueueCreate(1, sizeof(uint8_t)); // Colour queues are only 1 long, more like global variable than FIFO queue, use peek to leave value intact
  LBlue = xQueueCreate(1, sizeof(uint8_t)); 
  if (LRed == NULL && LGreen == NULL && LBlue == NULL) {
    Serial.println("Failed to create queue!");
    while (1);
  }

  //Create task for controlling the LED
  xTaskCreatePinnedToCore(
      LED_Code, /* Function to implement the task */
      "LED", /* Name of the task */
      10000,  /* Stack size in words */
      NULL,  /* Task input parameter */
      0,  /* Priority of the task */
      &LED_h,  /* Task handle. */
      0); /* Core where the task should run */
  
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

  //Initial transmit on bootup
  txAddress();

  Serial.println("Configuring WDT...");
  esp_task_wdt_config_t wdt_config = {
    .timeout_ms = 5000,     // Timeout set to 5000 ms (5 seconds)
    .idle_core_mask = (1 << portNUM_PROCESSORS) - 1, // Monitor idle tasks on all cores
    .trigger_panic = true   // Panic/Reset the ESP32 if triggered
  };
  esp_task_wdt_init(&wdt_config); // Enable panic, ESP32 auto-restarts on WDT timeout
  esp_task_wdt_add(NULL); // Add the current thread 
  
  //Set initial LED Colour indicating setup is finished
  uint8_t colour = 10;
  xQueueOverwrite(LBlue, &colour);

  //Setup GM thermister input
  pinMode(TMP, INPUT);

  //Start onewire sensors for DS18B20 input
  sensors.begin();
  Serial.println("sensors set up");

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

  //Create variable for storing tx data
  uint8_t data[8];

  //Measure GM temperature
  float temperature = readGM();

  //Send Oil Temperature
  uint16_t temp = OffsetTemp(temperature);
  data[0] =  (temp >> 8) & 0xFF; //High byte
  data[1] =  temp & 0xFF; //Low byte
  CAN_TX(2, 0x0010, data);

  //Transmit Unique address
  static uint32_t addrTime;
  if (millis() - addrTime >= 2*60*1000){    //Only transmit address after 2min - Longer/Shorter who knows?
    addrTime = millis();
    Serial.printf("\nCHIP MAC: %X\n", ESP.getEfuseMac());
    txAddress();
  }

  //Measure DS18B20 Temperature
  temperature = readDS();
  //Send Coolant Temperature
  temp = OffsetTemp(temperature);
  data[0] =  (temp >> 8) & 0xFF; //High byte
  data[1] =  temp & 0xFF; //Low byte
  CAN_TX(2, 0x0011, data);

  
  delay(1000);
}

// put function definitions here:

//Transmit the unique address of this device onto the CAN bus
void txAddress(void){
  uint32_t addr = ESP.getEfuseMac();
  uint8_t data[4];
  data[0] =  (addr >> 24) & 0xFF; //Byte 1
  data[1] =  (addr >> 16) & 0xFF; //Byte 2
  data[2] =  (addr >> 8) & 0xFF; //Byte 3
  data[3] =  addr & 0xFF; //Byte 4
  CAN_TX(4, 0x07F0, data);
}

float lookupLinear(float input){
  // Clamp out-of-bounds inputs
  if (input <= LUT[0][0]) return LUT[0][1];
  if (input >= LUT[LUT_SIZE - 1][0]) return LUT[LUT_SIZE - 1][1];

  

  // Find the surrounding interval
  for (int i = 0; i < LUT_SIZE - 1; i++) {
    if (input >= LUT[i][0] && input <= LUT[i + 1][0]) {
      float x0 = LUT[i][0];
      float x1 = LUT[i + 1][0];
      float y0 = LUT[i][1];
      float y1 = LUT[i + 1][1];
      
      // Linear interpolation formula
      return y0 + (input - x0) * (y1 - y0) / (x1 - x0);
    }
  }
  return 0.0;
}

float readGM(){
  int adcValue = analogRead(thermistorPin);  // Read the ADC value (0-4095)
  //float voltage = adcValue * (referenceVoltage / 4095.0);  // Convert ADC value to voltage
  uint32_t milliVolt = 0;
  for (uint8_t i =0; i < 100; i++) {
    milliVolt = analogReadMilliVolts(TMP) + milliVolt;
    delay(2);
  }
  float voltage = (milliVolt / 100) / 1000.0;
  float resistance = (seriesResistor * (referenceVoltage / voltage - 1));  // Calculate the resistance of the thermistor
  float calibrated = lookupLinear(resistance);

  // Calculate temperature using the Steinhart-Hart equation or an approximation
  float temperature = 1.0 / (log(resistance / resistanceNominal) / beta + 1.0 / (tempNominal + 273.15)) - 273.15;
  //Serial.printf("Raw Res: %.2f Raw temp: %.2f Cal temp: %.2f\n", resistance, temperature, calibrated);
  //return 1.0 / (log(resistance / resistanceNominal) / beta + 1.0 / (tempNominal + 273.15)) - 273.15;
  return calibrated;
}

float readDS(){
  sensors.requestTemperatures();
  return sensors.getTempCByIndex(0);
  //return 25.8;
}

uint16_t OffsetTemp(float temperature){
  return (temperature + 50) * 100;
}

void CAN_TX(uint8_t length, uint16_t ident, uint8_t data[]){
  twai_message_t message;
  message.identifier = ident; // Standard 11-bit CAN ID
  message.data_length_code = length; // Data length (4 bytes)
  for (int i = 0; i < length; i++){
    message.data[i] = data[i];
  }

  // Queue message for transmission
  uint8_t colour = 10;
  xQueueOverwrite(LGreen, &colour);
  if (twai_transmit(&message, pdMS_TO_TICKS(1000)) == ESP_OK) {
    //Serial.println("Message queued for transmission");
  } else {
    xQueueOverwrite(LRed, &colour);
    Serial.println("Failed to queue message");
    delay(500);
    colour = 0;
    xQueueOverwrite(LRed, &colour);
  }
  delay(200);
  colour = 0;
  xQueueOverwrite(LGreen, &colour);
  
  esp_task_wdt_reset(); // Feed watchdog timer
}