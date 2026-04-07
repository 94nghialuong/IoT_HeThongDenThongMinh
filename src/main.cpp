#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>

/* ===== PIN ===== */
#define LED 14
#define PIR 19
#define LDR 35
#define DHTPIN 4
#define DHTTYPE DHT22

DHT dht(DHTPIN, DHTTYPE);

/* ===== WIFI (WOKWI) ===== */
const char *ssid = "Wokwi-GUEST";
const char *password = "";

/* ===== MQTT ===== */
const char *mqtt_server = "broker.hivemq.com";
WiFiClient espClient;
PubSubClient client(espClient);

#define PUB_TOPIC "nghia/esp32/data"
#define SUB_TOPIC "nghia/esp32/control"

/* ===== BIẾN ===== */
bool autoMode = true;
bool ledState = false;
int lightThreshold = 1000;

unsigned long lastSend = 0;
unsigned long lastReconnect = 0;

/* ===== WIFI ===== */
void setup_wifi()
{
  Serial.println("Connecting WiFi...");
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED)
  {
    delay(300);
    Serial.print(".");
  }

  Serial.println("\nWiFi OK");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());
}

/* ===== CALLBACK ===== */
void callback(char *topic, byte *payload, unsigned int length)
{

  char msg[100];
  memcpy(msg, payload, length);
  msg[length] = '\0';

  Serial.print("Topic: ");
  Serial.println(msg);

  /* MODE */
  if (strstr(msg, "MODE:AUTO"))
    autoMode = true;
  if (strstr(msg, "MODE:MANUAL"))
    autoMode = false;

  /* LED */
  if (!autoMode)
  {
    if (strstr(msg, "LED:ON"))
      ledState = true;
    if (strstr(msg, "LED:OFF"))
      ledState = false;
  }

  /* THRESHOLD */
  char *p = strstr(msg, "Ngưỡng ánh sáng: ");
  if (p)
  {
    int val = atoi(p + 10);
    if (val > 0)
      lightThreshold = val;
  }
}

/* ===== MQTT reconnect ===== */
void reconnect()
{
  if (client.connected())
    return;

  if (millis() - lastReconnect < 3000)
    return;
  lastReconnect = millis();

  Serial.println("Connecting MQTT...");

  if (client.connect("ESP32_WOKWI"))
  {
    Serial.println("MQTT connected");
    client.subscribe(SUB_TOPIC);
  }
  else
  {
    Serial.println("MQTT failed");
  }
}

/* ===== SETUP ===== */
void setup()
{
  Serial.begin(115200);

  pinMode(LED, OUTPUT);
  pinMode(PIR, INPUT);
  pinMode(LDR, INPUT);

  dht.begin();

  setup_wifi();

  client.setServer(mqtt_server, 1883);
  client.setCallback(callback);
}

/* ===== LOOP ===== */
void loop()
{

  /* WiFi reconnect */
  if (WiFi.status() != WL_CONNECTED)
  {
    WiFi.reconnect();
  }

  reconnect();
  client.loop();

  /* Đọc cảm biến */
  float temp = dht.readTemperature();
  float hum = dht.readHumidity();
  int motion = digitalRead(PIR);
  int light = analogRead(LDR);

  if (isnan(temp))
    temp = 0;
  if (isnan(hum))
    hum = 0;

  /* AUTO LOGIC */
  int onT = lightThreshold - 100;
  int offT = lightThreshold + 100;

  if (autoMode)
  {
    if (motion == 1)
      ledState = true;
    else
    {
      if (light < onT)
        ledState = true;
      else if (light > offT)
        ledState = false;
    }
  }

  digitalWrite(LED, ledState);

  /* GỬI DATA */
  if (millis() - lastSend > 2000)
  {
    lastSend = millis();

    char data[150];
    sprintf(data, "T:%.1f|H:%.1f|L:%d|M:%d|LED:%s|MODE:%s",
            temp, hum, light, motion,
            ledState ? "ON" : "OFF",
            autoMode ? "AUTO" : "MANUAL");

    client.publish(PUB_TOPIC, data);

    Serial.println(data);
  }
}