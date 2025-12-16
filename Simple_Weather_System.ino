#include <Wire.h>
#include <SPI.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BME280.h>
#include <ESP8266WiFi.h>
#include <Firebase_ESP_Client.h>

//Provide the token generation process info.
#include "addons/TokenHelper.h"
//Provide the RTDB payload printing info and other helper functions.
#include "addons/RTDBHelper.h"

// Firebase configuration
// Network credentials
// Fill in your wifi name
const char* ssid = "WiFi_SSID";
// Fill in your wifi password
const char* password = "wifi_password";
WiFiClient client;

// Firebase project API Key
#define API_KEY "Your_API_KEY"
// RTDB URL */
#define DATABASE_URL "firebase_URL" 

//Define Firebase Data object
FirebaseData fbdo;

FirebaseAuth auth;
FirebaseConfig config;

// variables to used timing the data send
unsigned long sendDataPrevMillis = 0;
int count = 0;
bool signupOK = false;

// for pressure sensor
#define SEALEVELPRESSURE_HPA (1013.25)

Adafruit_BME280 bme; // I2C
//Adafruit_BME280 bme(BME_CS); // hardware SPI
//Adafruit_BME280 bme(BME_CS, BME_MOSI, BME_MISO, BME_SCK); // software SPI

unsigned long delayTime;
// variables to store bme_sensors data
float bme_temp, bme_hum, bme_alt, bme_press;

// Rain Sensor Configuration
int sensorPin = A0;    // Input for LDR and rain sensor
int enable2 = 13;      // Enable reading Rain sensor
int sensorValue2 = 0;  // Variable to store the rain sensor value
String RainStatus = "Not Detected";

// Infrared RPM sensor configuration
float rev = 0;
int rpm;
int oldtime = 0;
int time_rpm = 0;
#define RPM_SENSOR_PIN 14 // GPIO pin for RPM sensor

void IRAM_ATTR isr() { // Interrupt service routine for infrared RPM sensor
  rev++;
}

// Initialize once
void setup() {
  Serial.begin(9600);
  pinMode(RPM_SENSOR_PIN, INPUT);
  while(!Serial);    // Time to get serial running
  Serial.println(F("BME280 test"));

  unsigned status;
  
  // Default settings
  status = bme.begin(0x76);
  if (!status) {
        Serial.println("Could not find a valid BME280 sensor, check wiring, address, sensor ID!");
        Serial.print("SensorID was: 0x"); Serial.println(bme.sensorID(),16);
        Serial.print("        ID of 0xFF probably means a bad address, a BMP 180 or BMP 085\n");
        Serial.print("   ID of 0x56-0x58 represents a BMP 280,\n");
        Serial.print("        ID of 0x60 represents a BME 280.\n");
        Serial.print("        ID of 0x61 represents a BME 680.\n");
        while (1) delay(10);
    }

  // Declare the enable and ledPin as an OUTPUT:
  pinMode(enable2, OUTPUT);

  // Infrared RPM sensor setup
  attachInterrupt(digitalPinToInterrupt(RPM_SENSOR_PIN), isr, RISING);

  delay(10);
  WiFi.begin(ssid, password);
  Serial.println();
  Serial.println();
  Serial.print("Connecting to ");
  Serial.println(ssid);
  Serial.print("..........");
  Serial.println();
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
  delay(500);

  }
  Serial.println("WiFi connected");
  Serial.println();

  /* Assign the api key (required) */
  config.api_key = API_KEY;
  /* Assign the RTDB URL (required) */
  config.database_url = DATABASE_URL;

  /* Sign up */
  if (Firebase.signUp(&config, &auth, "", "")){
    Serial.println("ok");
    signupOK = true;
  }
  else{
    Serial.printf("%s\n", config.signer.signupError.message.c_str());
  }

  /* Assign the callback function for the long running token generation task */
  config.token_status_callback = tokenStatusCallback; // See addons/TokenHelper.h
  
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);
}

void loop() {
  // Run repeatedly:

  // Read and store bme data
  bme_temp = bme.readTemperature(); // in Celsius
  bme_hum = bme.readHumidity();
  bme_press = bme.readPressure() / 100.0F;
  bme_alt = bme.readAltitude(SEALEVELPRESSURE_HPA);

  // Rain sensor readings
  sensorValue2 = analogRead(sensorPin);
  sensorValue2 = constrain(sensorValue2, 150, 440);
  sensorValue2 = map(sensorValue2, 150, 440, 1023, 0);

  if (sensorValue2 >= 20) {
    Serial.println("Rain detected.");
    digitalWrite(enable2, HIGH);
    RainStatus = "Rain Detected";
  } else {
    Serial.println("No rain detected.");
    digitalWrite(enable2, LOW);
    RainStatus = "No Rain Detected";
  }


  delay(150);

  // Calculate IR data
  detachInterrupt(14);
  time_rpm = millis() - oldtime;
  rpm = (rev / time_rpm) * 60000 * 3;
  oldtime = millis();
  rev = 0;

  Serial.print("RPM: ");
  Serial.println(rpm);

  attachInterrupt(digitalPinToInterrupt(RPM_SENSOR_PIN), isr, RISING);
  
  // For data sending to firebase
  if (Firebase.ready() && signupOK && (millis() - sendDataPrevMillis > 1500 || sendDataPrevMillis == 0)){
    sendDataPrevMillis = millis();
    // Write data to BME_sensor/Temperature
    if (Firebase.RTDB.setInt(&fbdo, "BME_sensor/Temperature", bme_temp)){

    }
    else {
      Serial.println("FAILED");
      Serial.println("REASON: " + fbdo.errorReason());
    }
    // Write data to BME_sensor/Humidity
    if (Firebase.RTDB.setString(&fbdo, "BME_sensor/Humidity", bme_hum)){

    }
    else {
      Serial.println("FAILED");
      Serial.println("REASON: " + fbdo.errorReason());
    }
    // Write data to BME_sensor/Pressure
    if (Firebase.RTDB.setString(&fbdo, "BME_sensor/Pressure", bme_press)){

    }
    else {
      Serial.println("FAILED");
      Serial.println("REASON: " + fbdo.errorReason());
    }
    // Write data to BME_sensor/Altitude
    if (Firebase.RTDB.setString(&fbdo, "BME_sensor/Altitude", bme_alt)){

    }
    else {
      Serial.println("FAILED");
      Serial.println("REASON: " + fbdo.errorReason());
    }
    // Write data to Rain_sensor/Rain_gauge
    if (Firebase.RTDB.setString(&fbdo, "Rain_sensor/Rain_gauge", RainStatus)){

    }
    else {
      Serial.println("FAILED");
      Serial.println("REASON: " + fbdo.errorReason());
    }
    // Write data to WindVane/WindSpeed
    if (Firebase.RTDB.setString(&fbdo, "WindVane/WindSpeed", rpm)){

    }
    else {
      Serial.println("FAILED");
      Serial.println("REASON: " + fbdo.errorReason());
    }
    // End of code sending data to firebase

  }
  delay(300);
}
