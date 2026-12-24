#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// -------- WI-FI SETTINGS --------
const char* WIFI_SSID = "POCO M6 5G";
const char* WIFI_PASSWORD = "00000000";

// -------- GOOGLE APPS SCRIPT --------
// Paste the deployed URL ending in /exec.
const char* SCRIPT_URL =
  "https://script.google.com/macros/s/AKfycbyaqOmmZuA9Kpa2cQS_qLKvwJ9cNyKtxtGr1ccbYOpN9eryFKF5YSUi6cBRUGi-OasJbQ/exec";

const char* SECRET_TOKEN =
  "saranrajsanthoshyuvarajsivasanjai";

// -------- RFID PINS --------
#define RFID_SS    5
#define RFID_RST   27
#define RFID_SCK   18
#define RFID_MISO  19
#define RFID_MOSI  23

// -------- OLED PINS --------
#define OLED_SDA   21
#define OLED_SCL   22

// -------- OUTPUT PINS --------
#define GREEN_LED  26
#define RED_LED    25
#define BUZZER     33

#define SCREEN_WIDTH  128
#define SCREEN_HEIGHT 64

MFRC522 rfid(RFID_SS, RFID_RST);

Adafruit_SSD1306 display(
  SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1
);

void showMessage(const char* line1, const char* line2) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 12);
  display.println(line1);
  display.setCursor(0, 32);
  display.println(line2);
  display.display();
}

void beep(int durationMs) {
  digitalWrite(BUZZER, HIGH);
  delay(durationMs);
  digitalWrite(BUZZER, LOW);
}

// Convert UID bytes into uppercase hex without spaces.
String getUID() {
  String uid = "";

  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) {
      uid += "0";
    }

    uid += String(rfid.uid.uidByte[i], HEX);
  }

  uid.toUpperCase();
  return uid;
}

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  showMessage("Connecting WiFi", "Please wait...");

  Serial.print("Connecting to Wi-Fi");

  unsigned long start = millis();

  while (WiFi.status() != WL_CONNECTED &&
         millis() - start < 20000) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("Wi-Fi connected");
    Serial.println(WiFi.localIP());
    showMessage("WiFi Connected", "Scan your card");
  } else {
    Serial.println("Wi-Fi connection failed");
    showMessage("WiFi Failed", "Check credentials");
  }

  delay(1500);
}

void processCard(String uid) {
  Serial.print("Card UID: ");
  Serial.println(uid);

  if (WiFi.status() != WL_CONNECTED) {
    showMessage("WiFi Disconnected", "Reconnecting...");
    connectWiFi();

    if (WiFi.status() != WL_CONNECTED) {
      showMessage("Attendance Failed", "No WiFi");
      digitalWrite(RED_LED, HIGH);
      beep(500);
      delay(1200);
      digitalWrite(RED_LED, LOW);
      return;
    }
  }

  showMessage("Card Detected", "Checking...");

  // UID contains hexadecimal characters only.
  String url = String(SCRIPT_URL) +
               "?token=" + String(SECRET_TOKEN) +
               "&uid=" + uid;

  WiFiClientSecure client;

  // Prototype setting: encrypts HTTPS traffic but does not
  // validate the server certificate. Use certificate
  // validation for a production deployment.
  client.setInsecure();

  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setTimeout(15000);

  if (!http.begin(client, url)) {
    showMessage("Connection Error", "Try again");
    digitalWrite(RED_LED, HIGH);
    beep(500);
    delay(1200);
    digitalWrite(RED_LED, LOW);
    return;
  }

  int httpCode = http.GET();
  String response = "";

  if (httpCode > 0) {
    response = http.getString();
    Serial.print("Server response: ");
    Serial.println(response);
  } else {
    Serial.print("HTTP error: ");
    Serial.println(http.errorToString(httpCode));
  }

  http.end();

  digitalWrite(GREEN_LED, LOW);
  digitalWrite(RED_LED, LOW);

  if (httpCode >= 200 && httpCode < 300 &&
      response.indexOf("\"status\":\"OK\"") >= 0) {

    digitalWrite(GREEN_LED, HIGH);
    showMessage("Attendance Saved", "Google Sheets");
    beep(150);

  } else if (httpCode >= 200 && httpCode < 300 &&
             response.indexOf("\"status\":\"DUPLICATE\"") >= 0) {

    digitalWrite(RED_LED, HIGH);
    showMessage("Already Marked", "Today");
    beep(500);

  } else if (httpCode >= 200 && httpCode < 300 &&
             response.indexOf("\"status\":\"UNKNOWN\"") >= 0) {

    digitalWrite(RED_LED, HIGH);
    showMessage("Unknown Card", "Not registered");
    beep(500);

  } else {
    digitalWrite(RED_LED, HIGH);
    showMessage("Attendance Failed", "Check Serial");
    beep(500);
  }

  delay(1500);

  digitalWrite(GREEN_LED, LOW);
  digitalWrite(RED_LED, LOW);
  digitalWrite(BUZZER, LOW);

  showMessage("SMART ATTENDANCE", "Scan your card");
}

void setup() {
  Serial.begin(115200);

  pinMode(GREEN_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);
  pinMode(BUZZER, OUTPUT);

  digitalWrite(GREEN_LED, LOW);
  digitalWrite(RED_LED, LOW);
  digitalWrite(BUZZER, LOW);

  Wire.begin(OLED_SDA, OLED_SCL);

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED initialization failed");
    while (true) {
      delay(100);
    }
  }

  showMessage("SMART ATTENDANCE", "Starting...");

  SPI.begin(RFID_SCK, RFID_MISO, RFID_MOSI, RFID_SS);
  rfid.PCD_Init();

  connectWiFi();

  showMessage("SMART ATTENDANCE", "Scan your card");

  Serial.println("System ready");
}

void loop() {
  if (!rfid.PICC_IsNewCardPresent()) {
    delay(50);
    return;
  }

  if (!rfid.PICC_ReadCardSerial()) {
    delay(50);
    return;
  }

  String uid = getUID();

  // Stop the RFID communication before processing the request.
  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();

  processCard(uid);

  delay(300);
}