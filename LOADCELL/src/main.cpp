#include <WiFi.h>
#include <Firebase_ESP_Client.h>
#include <HX711_ADC.h>
#include <EEPROM.h>

// Firebase helper headers
#include "addons/TokenHelper.h"
#include "addons/RTDBHelper.h"

// -------- WiFi Credentials --------
#define WIFI_SSID "Wokwi-GUEST"
#define WIFI_PASSWORD ""

// -------- Firebase Credentials --------
#define API_KEY "AIzaSyA4ZaVn2iho6pnCjpzhUHFRhtDo8pBysMc"
#define DATABASE_URL "https://epp32-f8673-default-rtdb.firebaseio.com/"

// -------- HX711 Pins --------
#define DOUT 21
#define SCK 22

HX711_ADC LoadCell(DOUT, SCK);

// -------- Firebase Objects --------
FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

bool signupOK = false;

void setup() {
  Serial.begin(115200);

  // WiFi connection
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(300);
  }
  Serial.println();
  // Serial.println("Connected! IP: " + WiFi.localIP().toString());

  // Firebase configuration
  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;

  // Sign up anonymously
  if (Firebase.signUp(&config, &auth, "", "")) {
    Serial.println("Firebase sign-up successful!");
    signupOK = true;
  } else {
    Serial.printf("Signup failed: %s\n", config.signer.signupError.message.c_str());
  }

  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);

  // EEPROM + HX711 setup
  EEPROM.begin(512);
  float calValue;
  EEPROM.get(0, calValue);
  if (isnan(calValue) || calValue <= 0 || calValue > 100000)
    calValue = 1000.0; // Default calibration factor

  LoadCell.begin();
  LoadCell.start(2000, true);
  LoadCell.setCalFactor(calValue);

  Serial.println("System ready! Type 't' to tare (zero weight).");
}

void loop() {
  LoadCell.update();

  static unsigned long lastSend = 0;
  if (millis() - lastSend > 2000) { // send every 2 seconds
    float weight = LoadCell.getData();
    if (weight < 0) weight = 0;

    if (Firebase.ready() && signupOK) {
      // ✅ Correct new syntax for RTDB write
      if (Firebase.RTDB.setFloat(&fbdo, "/trolleyweight_7/value", weight)) {
        Serial.print("Weight sent to Firebase: ");
        Serial.println(weight);
      } else {
        Serial.print("Firebase Error: ");
        Serial.println(fbdo.errorReason());
      }
    }

    lastSend = millis();
  }

  // Manual tare using serial
  if (Serial.available() > 0) {
    String input = Serial.readStringUntil('\n');
    input.trim();
    if (input.equalsIgnoreCase("t")) {
      Serial.println("Taring... please wait.");
      LoadCell.tareNoDelay();
      while (LoadCell.update()) delay(1);
      float calValue = LoadCell.getCalFactor();
      EEPROM.put(0, calValue);
      EEPROM.commit();
      Serial.println("Tare done & calibration saved!");
    }
  }
}
