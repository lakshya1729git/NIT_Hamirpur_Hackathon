#include <WiFi.h>
#include <Firebase_ESP_Client.h>
#include "esp_sleep.h"
#include <addons/TokenHelper.h>
#include <addons/RTDBHelper.h>

// ---------- WiFi ----------
#define WIFI_SSID "CCLab 1 R2"
#define WIFI_PASSWORD "nith@123"

// ---------- Firebase ----------
#define API_KEY "AIzaSyAari4Vnpyo1DjEgSFz5Z9UYT8yWSRfIAY"
#define DATABASE_URL "https://urban-pulse-pavements-default-rtdb.asia-southeast1.firebasedatabase.app/"
#define DATABASE_SECRET "lGaxG6yuGN7gOdQkK6wMvnLdBvZEBKxR20iZYKBx"

FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

// ---------- Pins ----------
#define PIEZO_PIN 33

// ---------- LED Pins ----------
#define RED_LED 25
// #define BLUE_LED 26
#define GREEN_LED 27

// ---------- Thresholds ----------
#define PIEZO_THRESHOLD 350
#define OVERSPEED_RISE_MS 30

int vehicleCount = 0;
unsigned long trafficWindowStart = 0;
int vehiclesInWindow = 0;

int RED_TIME = 5000;
// int BLUE_TIME = 5000;
int GREEN_TIME = 5000;

void setup() {

  Serial.begin(115200);

  pinMode(RED_LED, OUTPUT);
  // pinMode(BLUE_LED, OUTPUT);
  pinMode(GREEN_LED, OUTPUT);

  digitalWrite(RED_LED, LOW);
  // digitalWrite(BLUE_LED, LOW);
  digitalWrite(GREEN_LED, LOW);

  // ---------- WiFi ----------
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("Connecting to WiFi");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWiFi Connected");

  // ---------- Firebase ----------
  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;
  config.signer.tokens.legacy_token = DATABASE_SECRET;

  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);

  trafficWindowStart = millis();
}

void loop() {

  Serial.println("Waiting for Tile Press...");

  unsigned long riseStart = 0;
  unsigned long riseEnd = 0;
  int peakValue = 0;

  unsigned long timeout = millis();

  while (true) {

    int val = analogRead(PIEZO_PIN);

    if (val > PIEZO_THRESHOLD && riseStart == 0) {
      riseStart = millis();
    }

    if (riseStart != 0 && val > peakValue) {
      peakValue = val;
      riseEnd = millis();
    }

    if (riseStart != 0 && millis() - riseEnd > 150) {
      break;
    }

    if (millis() - timeout > 3000) {
      Serial.println("Timeout: No valid press detected.");
      break;
    }
  }

  int riseTime = 0;

  if (riseEnd > riseStart) {
    riseTime = riseEnd - riseStart;
  }

  // ---------- Vehicle Classification ----------
  String type = "Unknown";

  if (peakValue > 0) {

    if (peakValue < 800) type = "Human";
    else if (peakValue < 1500) type = "Cycle";
    else if (peakValue < 2600) type = "Car";
    else type = "Truck";
  }

  // ---------- Speed Detection ----------
  String speedStatus = "Normal";

  if (riseTime > 0 && riseTime < OVERSPEED_RISE_MS) {
    speedStatus = "Overspeed";
  }

  bool danger = (speedStatus == "Overspeed" &&
                (type == "Car" || type == "Truck"));

  // ---------- Firebase Upload ----------
  if (Firebase.ready() && peakValue > PIEZO_THRESHOLD) {

    vehicleCount++;
    vehiclesInWindow++;

    if (millis() - trafficWindowStart > 120000) {

    if (vehiclesInWindow > 5) {
        RED_TIME = 2000;
        // BLUE_TIME = 3000;
        GREEN_TIME = 10000;
    } else {
        RED_TIME = 5000;
        // BLUE_TIME = 5000;
        GREEN_TIME = 5000;
    }

    vehiclesInWindow = 0;
    trafficWindowStart = millis();
}

    // ---------- LED Logic ----------
    digitalWrite(RED_LED, LOW);
    // digitalWrite(BLUE_LED, LOW);
    digitalWrite(GREEN_LED, LOW);

    // RED
    digitalWrite(RED_LED, HIGH);
    // digitalWrite(BLUE_LED, LOW);
    digitalWrite(GREEN_LED, LOW);
    Serial.println("Traffic Light: RED");
    delay(RED_TIME);

    // BLUE
    // digitalWrite(RED_LED, LOW);
    // // digitalWrite(BLUE_LED, HIGH);
    // digitalWrite(GREEN_LED, LOW);
    // Serial.println("Traffic Light: BLUE");
    // delay(BLUE_TIME);

    // GREEN
    digitalWrite(RED_LED, LOW);
    // digitalWrite(BLUE_LED, LOW);
    digitalWrite(GREEN_LED, HIGH);
    Serial.println("Traffic Light: GREEN");
    delay(GREEN_TIME);

    FirebaseJson json;

    json.set("peakADC", peakValue);
    json.set("type", type);
    json.set("speedStatus", speedStatus);
    json.set("danger", danger);
    json.set("vehicleCount", vehicleCount);
    json.set("timestamp/.sv", "timestamp");

    Serial.println("Uploading Data...");

    if (Firebase.RTDB.pushJSON(&fbdo, "/urbanPulse/history", &json)) {

      Serial.println("[FIREBASE] History record stored");
    }

    else {

      Serial.print("History Error: ");
      Serial.println(fbdo.errorReason());
    }

    if (Firebase.RTDB.setJSON(&fbdo, "/urbanPulse/LiveFeed", &json)) {

      Serial.println("[FIREBASE] LiveFeed updated");
      Serial.print("[FIREBASE] Path: ");
      Serial.println(fbdo.dataPath());
    }

    else {

      Serial.print("LiveFeed Error: ");
      Serial.println(fbdo.errorReason());
    }
  }

  delay(1000);
}
