// MTG flick sorter: ESP32 + DRV8833 + N20 gear motor
// Listens on MQTT for "L" / "R", spins the wheel that way, replies "done".
//
// Wiring
//   ESP32 GPIO25 -> DRV8833 AIN1      DRV8833 AOUT1/AOUT2 -> motor
//   ESP32 GPIO26 -> DRV8833 AIN2      DRV8833 VM  -> 5V (ESP32 "VIN"/"5V" pin when powered by USB)
//   ESP32 GND    -> DRV8833 GND       DRV8833 nSLEEP/EEP -> 3.3V (if your board has that pin)
//
// Arduino IDE: install "esp32" boards (Espressif) and the "PubSubClient" library (Nick O'Leary).

#include <WiFi.h>
#include <PubSubClient.h>

// ---- edit these ----
const char* WIFI_SSID   = "your-wifi";
const char* WIFI_PASS   = "your-password";
const char* DEVICE_ID   = "sorter-yourname-1234";   // same as "Device ID" on the web page; make it hard to guess
const char* BROKER      = "broker.hivemq.com";
const int   BROKER_PORT = 1883;
// --------------------

const int PIN_A = 25, PIN_B = 26;
int flickMs = 200;      // the page can change this ("ms=200")
int speed   = 255;      // 0-255 ("speed=200")

WiFiClient net;
PubSubClient mq(net);
String base = String("mtgsorter/") + DEVICE_ID;

void motor(int dir) {             // dir: +1, -1, 0 = brake
  if (dir > 0)      { analogWrite(PIN_A, speed); digitalWrite(PIN_B, LOW); }
  else if (dir < 0) { digitalWrite(PIN_A, LOW);  analogWrite(PIN_B, speed); }
  else              { digitalWrite(PIN_A, HIGH); digitalWrite(PIN_B, HIGH); }   // DRV8833 brake
}

void flick(int dir) {
  motor(dir);
  delay(flickMs);
  motor(0);
  delay(60);
  digitalWrite(PIN_A, LOW); digitalWrite(PIN_B, LOW);   // coast / idle
  mq.publish((base + "/status").c_str(), "done");
}

void onMsg(char* topic, byte* payload, unsigned int len) {
  String m; for (unsigned int i = 0; i < len; i++) m += (char)payload[i];
  m.trim();
  if (m == "L") flick(-1);
  else if (m == "R") flick(+1);
  else if (m.startsWith("ms="))    { flickMs = constrain(m.substring(3).toInt(), 20, 2000); }
  else if (m.startsWith("speed=")) { speed = constrain(m.substring(6).toInt(), 0, 255); }
  else if (m == "ping") mq.publish((base + "/status").c_str(), "pong");
}

void connectAll() {
  while (WiFi.status() != WL_CONNECTED) { delay(300); Serial.print("."); }
  while (!mq.connected()) {
    String id = String("esp32-") + String((uint32_t)ESP.getEfuseMac(), HEX);
    if (mq.connect(id.c_str(), (base + "/online").c_str(), 0, true, "offline")) {
      mq.publish((base + "/online").c_str(), "online", true);
      mq.subscribe((base + "/cmd").c_str());
      Serial.println("\nMQTT connected as " + base);
    } else { delay(2000); }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_A, OUTPUT); pinMode(PIN_B, OUTPUT);
  digitalWrite(PIN_A, LOW); digitalWrite(PIN_B, LOW);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  mq.setServer(BROKER, BROKER_PORT);
  mq.setCallback(onMsg);
  mq.setKeepAlive(15);
}

void loop() {
  if (!mq.connected()) connectAll();
  mq.loop();
}
