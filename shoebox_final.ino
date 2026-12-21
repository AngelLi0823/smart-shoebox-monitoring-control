
#include "DHT.h"
#include <Wire.h>
#include "Adafruit_OLED_libraries/Adafruit_GFX.h"
#include "Adafruit_OLED_libraries/Adafruit_SSD1306.h"
#include <WiFi.h>
#include <PubSubClient.h>

// ===== Wi-Fi 設定 =====
char ssid[] = "lee536(2.4G)";
char password[] = "angel536";

// ===== MQTT 設定 =====
const char* mqtt_server = "192.168.2.83";
const int mqtt_port = 1883;
const char* mqtt_client_id = "shoebox_amb82";
const char* mqtt_topic = "shoebox/status";

WiFiClient wifiClient;
PubSubClient mqttClient(wifiClient);

// ===== DHT22 =====
#define DHTPIN 8
#define DHTTYPE DHT22
DHT dht(DHTPIN, DHTTYPE);

// ===== IR 紅外線避障感測器 =====
#define IR_PIN 9

// ===== Relay 繼電器 =====
#define RELAY_PIN 4
#define HUMIDITY_THRESHOLD 70.0

// 高電位觸發
#define RELAY_ON HIGH
#define RELAY_OFF LOW

// ===== OLED =====
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &Wire,
  OLED_RESET
);

// ===== 時間控制 =====
unsigned long lastSensorTime = 0;
unsigned long lastWiFiAttempt = 0;
unsigned long lastMQTTAttempt = 0;

const unsigned long sensorInterval = 2000;
const unsigned long wifiRetryInterval = 10000;
const unsigned long mqttRetryInterval = 5000;


// ===== Wi-Fi 連線 =====
void connectWiFi() {

  Serial.println("===== WiFi Debug =====");

  Serial.print("Connecting to WiFi: ");
  Serial.println(ssid);

  Serial.print("SSID Length: ");
  Serial.println(strlen(ssid));

  int status = WiFi.begin(ssid, password);

  Serial.print("WiFi.begin result: ");
  Serial.println(status);

  Serial.print("WiFi.status: ");
  Serial.println(WiFi.status());

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println("WiFi Connected!");

    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());

  }
  else {

    Serial.println("WiFi Connection Failed!");

  }

  Serial.println("======================");

}


// ===== Wi-Fi 與 MQTT 連線管理 =====

void maintainConnection() {

  unsigned long now = millis();

  // ===== Wi-Fi 連線檢查 =====
  if (WiFi.status() != WL_CONNECTED) {

    if (now - lastWiFiAttempt >= wifiRetryInterval) {
      lastWiFiAttempt = now;
      connectWiFi();
    }

    return;
  }

  // ===== MQTT 連線檢查 =====
  if (!mqttClient.connected()) {

    if (now - lastMQTTAttempt >= mqttRetryInterval) {

      lastMQTTAttempt = now;

      wifiClient.stop();
      delay(100);

      Serial.println("Connecting to MQTT...");

      if (mqttClient.connect(mqtt_client_id)) {

        Serial.println("MQTT Connected!");

      } else {

        Serial.print("MQTT Failed, rc=");
        Serial.println(mqttClient.state());

      }
    }

    return;
  }

  // ===== 維持 MQTT 連線 =====
  if (!mqttClient.loop()) {

    Serial.print("MQTT Loop Failed, State: ");
    Serial.println(mqttClient.state());

  }
}



// ===== MQTT 資料發布 =====
void publishSensorData(
  float temperature,
  float humidity,
  bool objectDetected,
  bool fanOn
) {

  if (!mqttClient.connected()) {

  Serial.println("MQTT not connected.");

  Serial.print("MQTT State: ");
  Serial.println(mqttClient.state());

  Serial.print("WiFi Status: ");
  Serial.println(WiFi.status());

  Serial.print("TCP Connected: ");
  Serial.println(wifiClient.connected());

  return;
}

  char tempStr[20];
  char humStr[20];
  char payload[200];

  // 溫度讀取失敗時使用 JSON null
  if (isnan(temperature)) {
    snprintf(tempStr, sizeof(tempStr), "null");
  }
  else {
    snprintf(tempStr, sizeof(tempStr),
             "%.1f", temperature);
  }

  // 濕度讀取失敗時使用 JSON null
  if (isnan(humidity)) {
    snprintf(humStr, sizeof(humStr), "null");
  }
  else {
    snprintf(humStr, sizeof(humStr),
             "%.1f", humidity);
  }

  // 封裝 JSON 資料
  snprintf(
    payload,
    sizeof(payload),
    "{\"temperature\":%s,"
    "\"humidity\":%s,"
    "\"object_detected\":%s,"
    "\"fan_status\":%s}",
    tempStr,
    humStr,
    objectDetected ? "true" : "false",
    fanOn ? "true" : "false"
  );

  // 發布 MQTT 訊息
  if (mqttClient.publish(mqtt_topic, payload)) {

    Serial.println("MQTT Publish Success!");
    Serial.print("Topic: ");
    Serial.println(mqtt_topic);
    Serial.print("Payload: ");
    Serial.println(payload);

  }

  else {

    Serial.println("MQTT Publish Failed!");

  }
}


void setup() {

  Serial.begin(115200);
  delay(2000);

  Serial.println("========================");
  Serial.println("Smart Shoe Box V2");
  Serial.println("NEW FIRMWARE TEST");
  Serial.print("Configured SSID: ");
  Serial.println(ssid);
  Serial.println("========================");

  // DHT22 初始化
  dht.begin();

  // IR 初始化
  pinMode(IR_PIN, INPUT);

  // Relay 初始化
  digitalWrite(RELAY_PIN, RELAY_OFF);
  pinMode(RELAY_PIN, OUTPUT);

  // OLED 初始化
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {

    Serial.println("OLED initialization failed!");

    while (1);
  }

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);

  display.println("Smart Shoe Box");
  display.println("----------------");
  display.println("System Starting...");
  display.display();

  Serial.println("========================");
  Serial.println("   Smart Shoe Box");
  Serial.println("   System Start");
  Serial.println("========================");

// 啟動 Wi-Fi 連線
lastWiFiAttempt = millis();
connectWiFi();

// 設定非阻塞模式
wifiClient.setNonBlockingMode();

// MQTT Broker 設定
mqttClient.setServer(mqtt_server, mqtt_port);
mqttClient.setKeepAlive(60);
mqttClient.setSocketTimeout(10);

delay(1500);

}
void loop() {

  // ===== 讀取時間 =====
  unsigned long now = millis();

  // 每 2 秒執行一次感測
  if (now - lastSensorTime >= sensorInterval) {

    lastSensorTime = now;

    // ===== 讀取感測器 =====
    float humidity = dht.readHumidity();
    float temperature = dht.readTemperature();

    int sensorValue = digitalRead(IR_PIN);

    bool objectDetected = (sensorValue == LOW);

    // ===== 風扇控制 =====
    bool fanOn = false;

    // 必須偵測到鞋子，且濕度高於70%，才啟動風扇
    if (!isnan(humidity) &&
    objectDetected &&
    humidity > HUMIDITY_THRESHOLD) {

    fanOn = true;

    }
    else {

      fanOn = false;

    }

    // 控制繼電器
    digitalWrite(
      RELAY_PIN,
      fanOn ? RELAY_ON : RELAY_OFF
    );

    // ===== OLED 顯示 =====
    display.clearDisplay();
    display.setCursor(0, 0);

    display.println("Smart Shoe Box");
    display.println("----------------");

    // ===== 溫度與濕度 =====
    if (!isnan(temperature) && !isnan(humidity)) {

      display.print("Temp: ");
      display.print(temperature, 1);
      display.println(" C");

      display.print("Humidity: ");
      display.print(humidity, 1);
      display.println(" %");

      Serial.print("Temperature: ");
      Serial.print(temperature, 1);
      Serial.println(" C");

      Serial.print("Humidity: ");
      Serial.print(humidity, 1);
      Serial.println(" %");

    }

    else {

      display.println("DHT22 Error!");
      Serial.println("DHT22 Error!");

    }

    // ===== IR 紅外線感測 =====
    display.print("Object: ");
    Serial.print("Object: ");

    if (objectDetected) {

      display.println("Detected");
      Serial.println("Detected");

    }

    else {

      display.println("Not Found");
      Serial.println("Not Found");

    }

    // ===== Fan 風扇狀態 =====
    display.print("Fan: ");
    Serial.print("Fan: ");

    if (fanOn) {

      display.println("ON");
      Serial.println("ON");

    }

    else {

      display.println("OFF");
      Serial.println("OFF");

    }

    // ===== Wi-Fi 狀態 =====
    display.print("WiFi: ");

    if (WiFi.status() == WL_CONNECTED) {
      display.println("Connected");
    }
    else {
      display.println("Offline");
    }

    // ===== MQTT 狀態 =====
    display.print("MQTT: ");

    if (mqttClient.connected()) {
      display.println("Connected");
    }
    else {
      display.println("Offline");
    }

    // ===== 更新 OLED =====
    display.display();

    // ===== 發布 MQTT 資料 =====
    publishSensorData(
      temperature,
      humidity,
      objectDetected,
      fanOn
    );

    Serial.println("------------------------");

  }

  // ===== 維持網路連線 =====
  maintainConnection();

  delay(10);

}
