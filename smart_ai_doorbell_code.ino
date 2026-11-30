#include <WiFi.h>
#include <HTTPClient.h>

// Wi-Fi details
const char* ssid = "wifi_name";
const char* password = "wifi_password";


// Your Smart AI Doorbell website
const char* serverURL = "http://ip_address/doorbell";

// ESP32 DevKit connections
#define PIR_PIN 27
#define BUZZER_PIN 26
#define JOYSTICK_SW 25

// Alert settings
unsigned long lastAlert = 0;
const unsigned long alertCooldown = 3000;

bool buzzerActive = false;
unsigned long buzzerStart = 0;

int lastPIRState = LOW;
int lastJoystickState = HIGH;

void setup() {
  Serial.begin(115200);

  pinMode(PIR_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(JOYSTICK_SW, INPUT_PULLUP);

  digitalWrite(BUZZER_PIN, LOW);

  Serial.println("SMART AI DOORBELL");
  Serial.println("Connecting to Wi-Fi...");

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\nWi-Fi connected!");
  Serial.print("DevKit IP: ");
  Serial.println(WiFi.localIP());

  Serial.println("Doorbell Ready!");
}

void startBuzzer() {
  digitalWrite(BUZZER_PIN, HIGH);
  buzzerActive = true;
  buzzerStart = millis();

  Serial.println("BUZZER ON");
}

void updateBuzzer() {
  if (buzzerActive && millis() - buzzerStart >= 1000) {
    digitalWrite(BUZZER_PIN, LOW);
    buzzerActive = false;

    Serial.println("BUZZER OFF");
  }
}

void sendVisitorAlert() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Wi-Fi disconnected!");
    return;
  }

  HTTPClient http;
  http.setTimeout(5000);

  http.begin(serverURL);

  int response = http.GET();

  Serial.print("Website response: ");
  Serial.println(response);

  if (response >= 200 && response < 300) {
    Serial.println("Visitor alert request sent!");
  } else {
    Serial.println("Website alert request failed!");
  }

  http.end();
}

void visitorEvent() {
  if (lastAlert != 0 &&
      millis() - lastAlert < alertCooldown) {
    return;
  }

  lastAlert = millis();

  Serial.println("VISITOR DETECTED!");

  startBuzzer();
  sendVisitorAlert();
}

void loop() {

  // PIR detection
  int pirState = digitalRead(PIR_PIN);

  if (pirState == HIGH && lastPIRState == LOW) {
    Serial.println("PERSON DETECTED!");
    visitorEvent();
  }

  lastPIRState = pirState;

  // Joystick centre press
  int joystickState = digitalRead(JOYSTICK_SW);

  if (joystickState == LOW &&
      lastJoystickState == HIGH) {
    Serial.println("DOORBELL PRESSED!");
    visitorEvent();
  }

  lastJoystickState = joystickState;

  // Buzzer control
  updateBuzzer();

  delay(10);
}
