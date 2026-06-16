#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <TinyGPS++.h>
#include <Wire.h>
#include <MPU6050.h>

// ================= WIFI =================
const char* ssid = "cargo";
const char* password = "12345678";

// ================= TELEGRAM =================
#define BOTtoken "8796760712:AAHlM9epLM38alFK16dz-e6E5alUXGBmc48"
#define CHAT_ID "1557873190"

WiFiClientSecure client;
UniversalTelegramBot bot(BOTtoken, client);

// ================= GPS =================
TinyGPSPlus gps;
HardwareSerial gpsSerial(1);

// ================= MPU6050 =================
MPU6050 mpu;
int16_t ax, ay, az;

// ================= ULTRASONIC =================
#define trig 5
#define echo 18

// ================= BUZZER =================
#define buzzer 4

// ================= CONTROL =================
unsigned long lastFallTime = 0;
bool fallSent = false;

unsigned long lastTelegramCheck = 0;

// ================= ACCELERATION =================
float prevA = 1.0;

// =================================================
//                     SETUP
// =================================================
void setup() {

  Serial.begin(115200);

  // Ultrasonic
  pinMode(trig, OUTPUT);
  pinMode(echo, INPUT);

  // Buzzer
  pinMode(buzzer, OUTPUT);

  // MPU6050
  Wire.begin(21, 22);

  mpu.initialize();

  // GPS
  // RX = 16
  // TX = 17

  gpsSerial.begin(9600, SERIAL_8N1, 16, 17);

  // WiFi
  Serial.println("\nConnecting WiFi...");

  WiFi.mode(WIFI_STA);

  WiFi.begin(ssid, password);

  int count = 0;

  while (WiFi.status() != WL_CONNECTED) {

    delay(500);

    Serial.print(".");

    count++;

    if (count > 20) {

      Serial.println("\nWiFi Failed!");

      return;
    }
  }

  Serial.println("\nWiFi Connected!");

  Serial.print("IP Address: ");

  Serial.println(WiFi.localIP());

  // Telegram
  client.setInsecure();

  bot.sendMessage(CHAT_ID,
                  " Smart Blind System Started",
                  "");

  Serial.println("Telegram Connected");
}

// =================================================
//                     LOOP
// =================================================
void loop() {

  readGPS();

  obstacleCheck();

  fallDetection();

  // Telegram commands every 2 sec
  if (millis() - lastTelegramCheck > 2000) {

    handleTelegram();

    lastTelegramCheck = millis();
  }
}

// =================================================
//                   GPS READ
// =================================================
void readGPS() {

  while (gpsSerial.available()) {

    gps.encode(gpsSerial.read());
  }
}

// =================================================
//                SEND LOCATION
// =================================================
void sendLocation(String msg) {

  Serial.println("Sending GPS Location...");

  if (gps.location.isValid()) {

    String message = msg;

    message += "\nhttps://maps.google.com/?q=";

    message += String(gps.location.lat(), 6);

    message += ",";

    message += String(gps.location.lng(), 6);

    bot.sendMessage(CHAT_ID, message, "");

    Serial.println("Location Sent");

    Serial.print("Latitude: ");

    Serial.println(gps.location.lat(), 6);

    Serial.print("Longitude: ");

    Serial.println(gps.location.lng(), 6);

  } else {

    bot.sendMessage(CHAT_ID,
                    "⚠ GPS not ready",
                    "");

    Serial.println("GPS not ready");
  }
}

// =================================================
//              OBSTACLE DETECTION
// =================================================
void obstacleCheck() {

  digitalWrite(trig, LOW);

  delayMicroseconds(2);

  digitalWrite(trig, HIGH);

  delayMicroseconds(10);

  digitalWrite(trig, LOW);

  long duration = pulseIn(echo, HIGH, 30000);

  int distance = duration * 0.034 / 2;

  Serial.print("Distance: ");

  Serial.println(distance);

  // Invalid reading
  if (distance <= 0 || distance > 100) {

    digitalWrite(buzzer, LOW);

    return;
  }

  // VERY CLOSE
  if (distance < 20) {

    digitalWrite(buzzer, HIGH);

    Serial.println("Obstacle VERY CLOSE");
  }

  // MEDIUM DISTANCE
  else if (distance < 40) {

    digitalWrite(buzzer, HIGH);

    delay(50);

    digitalWrite(buzzer, LOW);

    delay(50);

    Serial.println("Obstacle NEAR");
  }

  // FAR
  else {

    digitalWrite(buzzer, LOW);

    Serial.println("Obstacle FAR");
  }
}

// =================================================
//            MOVEMENT / FALL DETECTION
// =================================================
void fallDetection() {

  mpu.getAcceleration(&ax, &ay, &az);

  float A = sqrt(ax * ax + ay * ay + az * az) / 16384.0;

  float change = abs(A - prevA);

  Serial.print("A: ");

  Serial.print(A);

  Serial.print("  Change: ");

  Serial.println(change);

  // Sudden movement detection
  if (change > 0.5 && !fallSent) {

    Serial.println("⚠ MOVEMENT DETECTED!");

    bot.sendMessage(CHAT_ID,
                    "⚠ MOVEMENT DETECTED!",
                    "");

    sendLocation(" User Location:");

    fallSent = true;

    lastFallTime = millis();
  }

  prevA = A;

  // Reset after 5 sec
  if (fallSent && millis() - lastFallTime > 5000) {

    fallSent = false;
  }
}

// =================================================
//               TELEGRAM COMMANDS
// =================================================
void handleTelegram() {

  int newMsg =
    bot.getUpdates(bot.last_message_received + 1);

  while (newMsg) {

    for (int i = 0; i < newMsg; i++) {

      String text = bot.messages[i].text;

      Serial.print("Received Command: ");

      Serial.println(text);

      // Location command
      if (text == "/location") {

        sendLocation( "Current Location:");
      }

      // Start command
      if (text == "/start") {

        String welcome =
          "🤖 Smart Blind Assistance System\n\n";

        welcome += "/location - Get GPS Location\n";

        bot.sendMessage(CHAT_ID,
                        welcome,
                        "");
      }
    }

    newMsg =
      bot.getUpdates(bot.last_message_received + 1);
  }
}