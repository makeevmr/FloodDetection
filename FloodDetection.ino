#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClient.h>

enum class EWaterLevel {
  LOW_WATER_LEVEL = 0,
  MEDIUM_WATER_LEVEL = 1,
  HIGH_WATER_LEVEL = 2
};

EWaterLevel currentWaterLevel = EWaterLevel::LOW_WATER_LEVEL;

// External device connection data
const char* WIFI_SSID = "iPhone(Artem)";
const char* WIFI_PASSWORD = "11511411";
const char* NTFY_TOPIC = "flood-detection";

// Constants
const double SOUND_SPEED = 0.034;
const double MAX_DIST = 1000000.0;

// Water thresholds (distance in cm — smaller = higher water)
const double HIGH_WATER_LEVEL_THRESHOLD = 10.0;
const double MEDIUM_WATER_LEVEL_THRESHOLD = 20.0;

// Notification cooldown
const unsigned long NOTIFY_COOLDOWN = 10000; // 10 seconds
unsigned long lastHighNotifyTime = 0;
unsigned long lastMediumNotifyTime = 0;

// Buzzer state (non-blocking)
unsigned long lastBuzzerToggleTime = 0;
unsigned long buzzerInterval = 0;
bool buzzerOn = false;

// Pins
const int GREEN_LED_PIN = D1;
const int YELLOW_LED_PIN = D2;
const int RED_LED_PIN = D3;
const int ECHO_PIN = D5;
const int TRIGGER_PIN = D6;
const int BUZZER_PIN = D7;


// -------------------------------------------------------

void updateBuzzer() {
  if (currentWaterLevel == EWaterLevel::LOW_WATER_LEVEL) {
    digitalWrite(BUZZER_PIN, LOW);
    buzzerOn = false;
    return;
  }

  unsigned long now = millis();
  if (now - lastBuzzerToggleTime >= buzzerInterval) {
    lastBuzzerToggleTime = now;
    buzzerOn = !buzzerOn;
    digitalWrite(BUZZER_PIN, buzzerOn);
  }
}

void sendNotification(const char* title, const char* message) {
  WiFiClient httpClient;
  HTTPClient http;

  String url = String("http://ntfy.sh/") + NTFY_TOPIC;
  http.begin(httpClient, url);
  http.addHeader("Title", title);
  http.addHeader("Priority", "urgent");
  http.addHeader("Tags", "warning,droplet");

  int httpCode = http.POST(message);

  if (httpCode > 0) {
    Serial.print("ntfy response: ");
    Serial.println(httpCode); // 200 = success
  } else {
    Serial.print("ntfy error: ");
    Serial.println(http.errorToString(httpCode));
  }

  http.end();
}

// -------------------------------------------------------

void setup() {
  Serial.begin(115200);
  Serial.println("Run setup");

  pinMode(GREEN_LED_PIN, OUTPUT);
  pinMode(YELLOW_LED_PIN, OUTPUT);
  pinMode(RED_LED_PIN, OUTPUT);
  pinMode(ECHO_PIN,    INPUT);
  pinMode(TRIGGER_PIN, OUTPUT);
  pinMode(BUZZER_PIN,  OUTPUT);

  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.println("Connecting...");
  }

  Serial.println("\nConnected!");
  Serial.println(WiFi.localIP());

  sendNotification("Flood Detector", "Device is online!");
}

void loop() {
  digitalWrite(TRIGGER_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIGGER_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIGGER_PIN, LOW);

  double distanceCm = MAX_DIST;
  int duration = pulseIn(ECHO_PIN, HIGH, 30000);
  if (duration > 0) {
    distanceCm = duration * SOUND_SPEED / 2;
  }

  if (distanceCm < HIGH_WATER_LEVEL_THRESHOLD) {
    currentWaterLevel = EWaterLevel::HIGH_WATER_LEVEL;
    buzzerInterval = 250;

    digitalWrite(GREEN_LED_PIN, LOW);
    digitalWrite(YELLOW_LED_PIN, LOW);
    digitalWrite(RED_LED_PIN, HIGH);

    unsigned long now = millis();
    if (now - lastHighNotifyTime >= NOTIFY_COOLDOWN) {
      lastHighNotifyTime = now;
      sendNotification("Flood Detector", "HIGH WATER LEVEL");
    }
  } else if (distanceCm < MEDIUM_WATER_LEVEL_THRESHOLD) {
    currentWaterLevel = EWaterLevel::MEDIUM_WATER_LEVEL;
    buzzerInterval = 500;

    digitalWrite(GREEN_LED_PIN, LOW);
    digitalWrite(YELLOW_LED_PIN, HIGH);
    digitalWrite(RED_LED_PIN, LOW);

    unsigned long now = millis();
    if (now - lastMediumNotifyTime >= NOTIFY_COOLDOWN) {
      lastMediumNotifyTime = now;
      sendNotification("Flood Detector", "MEDIUM WATER LEVEL");
    }
  } else {
    digitalWrite(GREEN_LED_PIN, HIGH);
    digitalWrite(YELLOW_LED_PIN, LOW);
    digitalWrite(RED_LED_PIN, LOW);

    currentWaterLevel = EWaterLevel::LOW_WATER_LEVEL;
    buzzerInterval = 0;
  }

  updateBuzzer();
}
