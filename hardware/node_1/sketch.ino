#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <ESP32Servo.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <HX711.h>

// ============================================================================
// SMART LOCKER WOKWI FIRMWARE — NODE 1 (NGĂN 01)
// Hiển thị trực quan trên mạch: LED báo CÓ HÀNG / KHÔNG CÓ HÀNG + OLED + MQTT
// Đồng bộ 2 chiều: Cảm biến cân HX711 <-> Web/Mô phỏng 3D
// ============================================================================
#define NODE_ID 1
#define SLOT_ID 1
#define RELAY_ACTIVE_HIGH true

// Chân phần cứng Ngăn 01
#define SERVO_PIN         13
#define SWITCH_PIN        32
#define TEMP_PIN          16
#define RELAY_PIN         26
#define HX711_DT_PIN      34
#define HX711_SCK_PIN     15

// 2 Đèn LED báo trạng thái hàng hóa ngay trên mạch
#define LED_HAS_ITEM_PIN  2    // Đèn XANH: Sáng khi CÓ HÀNG
#define LED_EMPTY_PIN     12   // Đèn ĐỎ: Sáng khi KHÔNG CÓ HÀNG

// Cấu hình OLED 128x64
#define SCREEN_WIDTH      128
#define SCREEN_HEIGHT     64

#define HX711_CALIB_FACTOR  42.0   // 42.0 cho loại 50kg (đổi thành 420.0 nếu dùng loại 5kg)
#define ITEM_WEIGHT_MIN_KG  0.05   // Từ 50g trở lên tính là CÓ HÀNG

const char* WIFI_SSID    = "Wokwi-GUEST";
const char* WIFI_PASS    = "";
const char* MQTT_BROKER  = "broker.emqx.io";
const int   MQTT_PORT    = 1883;
const char* TOPIC_PREFIX = "uth/iot/smartlocker/nhom4_trnguyen199_live";

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
Servo lockServo;
OneWire oneWire(TEMP_PIN);
DallasTemperature tempSensor(&oneWire);
HX711 scale;

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

String topicCmd;
String topicState;
String topicHeartbeat;

// Trạng thái Ngăn 01 (khởi động ở chế độ tiết kiệm OFF cho đến khi có đơn/lệnh)
bool doorOpen = false;
bool unlocked = false;
bool relayState = false;
String slotMode = "OFF";
float currentTemp = 25.0;
float targetTemp = 25.0;
float currentWeight = 0.0;
bool hasItem = false;
float lastScaleRawWeight = 0.0;
bool scaleHadLocalWeight = false;
float lastRawSensorTemp = -999.0;
unsigned long lastManualTempMs = 0;
bool pendingCmdAck = false;
String lastOledKey = "";

// Biến thời gian & chống nhiễu
int lastRawSwitch = LOW;
int pendingRawSwitch = LOW;
unsigned long switchChangedAt = 0;
unsigned long lastWeightReadMs = 0;
unsigned long lastTempReqMs = 0;
unsigned long tempReadyAtMs = 0;
bool tempConversionPending = false;
unsigned long lastTelemetryMs = 0;
unsigned long lastHeartbeatMs = 0;
float lastPublishedTemp = 25.0;
float lastPublishedWeight = 0.0;

void updateItemIndicators() {
  digitalWrite(LED_HAS_ITEM_PIN, hasItem ? HIGH : LOW);
  digitalWrite(LED_EMPTY_PIN, hasItem ? LOW : HIGH);
}

void setRelay(bool on) {
  relayState = on;
  digitalWrite(RELAY_PIN, RELAY_ACTIVE_HIGH ? (on ? HIGH : LOW) : (on ? LOW : HIGH));
}

void setServo(bool openAngle) {
  unlocked = openAngle;
  lockServo.write(openAngle ? 90 : 0);
}

void evaluateCooling() {
  bool shouldCool = (slotMode == "COOL") && (currentTemp > targetTemp - 0.3);
  setRelay(shouldCool);
}

void publishSlotState(const char* eventName) {
  if (!mqtt.connected()) return;
  StaticJsonDocument<384> doc;
  doc["node_id"] = NODE_ID;
  doc["slot"] = SLOT_ID;
  doc["door_open"] = doorOpen;
  doc["door_locked"] = !unlocked;
  doc["current_temp"] = round(currentTemp * 10.0) / 10.0;
  doc["target_temp"] = round(targetTemp * 10.0) / 10.0;
  doc["mode"] = slotMode;
  doc["relay_on"] = relayState;
  doc["weight_kg"] = round(currentWeight * 100.0) / 100.0;
  doc["has_item"] = hasItem;
  doc["event"] = eventName;

  char out[384];
  serializeJson(doc, out);
  mqtt.publish(topicState.c_str(), out);
}

void publishHeartbeat() {
  if (!mqtt.connected()) return;
  StaticJsonDocument<128> doc;
  doc["node_id"] = NODE_ID;
  doc["online"] = true;
  doc["uptime_ms"] = millis();
  char out[128];
  serializeJson(doc, out);
  mqtt.publish(topicHeartbeat.c_str(), out);
}

void updateOLED() {
  char keyBuf[96];
  snprintf(
    keyBuf, sizeof(keyBuf),
    "%d|%.1f|%.1f|%.2f|%d|%s|%d",
    (doorOpen || unlocked) ? 1 : 0,
    currentTemp, targetTemp, currentWeight,
    hasItem ? 1 : 0, slotMode.c_str(), relayState ? 1 : 0
  );
  String key(keyBuf);
  if (key == lastOledKey) return;
  lastOledKey = key;

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);

  // Dòng tiêu đề
  display.setCursor(0, 0);
  display.printf("TU 01 | CUA: %s", (doorOpen || unlocked) ? "MO" : "DONG");
  display.drawLine(0, 10, 128, 10, SSD1306_WHITE);

  // Dòng nhiệt độ & làm mát
  display.setCursor(0, 14);
  display.printf("Nhiet: %.1fC -> %.1fC", currentTemp, targetTemp);

  // Khung hiển thị trạng thái CÓ / KHÔNG CÓ HÀNG nổi bật
  display.drawRect(0, 26, 128, 23, SSD1306_WHITE);
  display.setCursor(6, 29);
  display.printf("Can nang: %.2f kg", currentWeight);

  display.setCursor(6, 39);
  if (hasItem) {
    display.print("TRANG THAI: CO HANG");
  } else {
    display.print("TRANG THAI: KHONG CO");
  }

  // Dòng cuối: Chế độ & Làm mát
  display.setCursor(0, 55);
  display.printf("Che do:%-4s | LM:%s", slotMode.c_str(), relayState ? "BAT" : "TAT");

  display.display();
}

void onMqttMessage(char* topic, byte* payload, unsigned int length) {
  StaticJsonDocument<384> doc;
  DeserializationError err = deserializeJson(doc, payload, length);
  if (err) return;

  int targetSlot = doc["slot"] | 0;
  if (targetSlot != SLOT_ID) return;

  const char* cmd = doc["cmd"] | "";

  if (doc.containsKey("current_temp") && (millis() - lastManualTempMs >= 3000)) {
    currentTemp = doc["current_temp"].as<float>();
    lastPublishedTemp = currentTemp;
  }
  if (doc.containsKey("target_temp")) {
    targetTemp = doc["target_temp"].as<float>();
  }
  if (doc.containsKey("mode")) {
    slotMode = String((const char*)doc["mode"]);
  }
  if (doc.containsKey("door_open")) {
    setServo(doc["door_open"].as<bool>());
  } else if (strcmp(cmd, "UNLOCK") == 0) {
    setServo(true);
  } else if (strcmp(cmd, "LOCK") == 0) {
    setServo(false);
  }

  // Đồng bộ trạng thái CÓ HÀNG / CÂN NẶNG từ Mô phỏng 3D / Web -> LED Xanh/Đỏ + OLED trên Wokwi
  if (doc.containsKey("has_item")) {
    bool remoteHasItem = doc["has_item"].as<bool>();
    hasItem = remoteHasItem;
    if (doc.containsKey("weight_kg")) {
      currentWeight = max(0.0f, doc["weight_kg"].as<float>());
    } else {
      currentWeight = remoteHasItem ? max(currentWeight, 0.50f) : 0.0f;
    }
    lastPublishedWeight = currentWeight;
    updateItemIndicators();
  }

  if (doc.containsKey("relay_on")) {
    setRelay(doc["relay_on"].as<bool>());
  } else {
    evaluateCooling();
  }

  updateOLED();
  pendingCmdAck = true; // Gửi CMD_ACK ở loop() để không ghi đè buffer PubSubClient trong callback
  Serial.printf("[TU 01] CMD=%s | Khoa=%s | Hang=%s (%.2fkg) | Mode=%s %.1fC | Relay=%s\n",
    cmd, unlocked ? "MO" : "KHOA", hasItem ? "CO" : "TRONG", currentWeight,
    slotMode.c_str(), targetTemp, relayState ? "ON" : "OFF");
}

void ensureConnections() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.print("Dang ket noi WiFi Wokwi-GUEST");
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    while (WiFi.status() != WL_CONNECTED) {
      delay(300);
      Serial.print(".");
    }
    Serial.println(" OK!");
  }
  while (!mqtt.connected()) {
    String clientId = "sl_wokwi_slot1_" + String(random(1000, 9999));
    Serial.printf("Dang ket noi MQTT %s...\n", MQTT_BROKER);
    if (mqtt.connect(clientId.c_str())) {
      mqtt.subscribe(topicCmd.c_str(), 1);
      Serial.printf("Da ket noi MQTT! Subscribed: %s\n", topicCmd.c_str());
      publishHeartbeat();
      publishSlotState("BOOT_SYNC");
    } else {
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  randomSeed(micros());

  pinMode(RELAY_PIN, OUTPUT);
  setRelay(false);

  // Khởi tạo 2 đèn LED báo Có hàng / Không có hàng
  pinMode(LED_HAS_ITEM_PIN, OUTPUT);
  pinMode(LED_EMPTY_PIN, OUTPUT);
  hasItem = false;
  updateItemIndicators();

  Wire.begin(21, 22);
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("Khong tim thay OLED SSD1306!");
  }

  lockServo.attach(SERVO_PIN, 500, 2400);
  setServo(false);

  pinMode(SWITCH_PIN, INPUT_PULLUP);
  lastRawSwitch = digitalRead(SWITCH_PIN);
  pendingRawSwitch = lastRawSwitch;
  doorOpen = (lastRawSwitch == HIGH);

  // Khởi tạo cân nặng HX711
  scale.begin(HX711_DT_PIN, HX711_SCK_PIN);
  scale.set_scale(HX711_CALIB_FACTOR);
  scale.tare();

  // Khởi tạo cảm biến nhiệt độ DS18B20 và đọc mẫu đầu tiên trước khi kết nối MQTT
  tempSensor.begin();
  tempSensor.setResolution(9);
  tempSensor.setWaitForConversion(false);
  tempSensor.requestTemperatures();
  delay(160);
  float bootTemp = tempSensor.getTempCByIndex(0);
  if (bootTemp > -55.0 && bootTemp < 125.0) {
    lastRawSensorTemp = bootTemp;
    currentTemp = bootTemp;
  }
  tempConversionPending = false;
  lastTempReqMs = millis();

  topicCmd = String(TOPIC_PREFIX) + "/wokwi/node_" + String(NODE_ID) + "/cmd";
  topicState = String(TOPIC_PREFIX) + "/wokwi/node_" + String(NODE_ID) + "/state";
  topicHeartbeat = String(TOPIC_PREFIX) + "/wokwi/node_" + String(NODE_ID) + "/heartbeat";

  updateOLED();

  mqtt.setServer(MQTT_BROKER, MQTT_PORT);
  mqtt.setCallback(onMqttMessage);
  mqtt.setBufferSize(512);
  mqtt.setKeepAlive(30);
  mqtt.setSocketTimeout(5);
  ensureConnections();
}

void loop() {
  ensureConnections();
  mqtt.loop();

  if (pendingCmdAck) {
    pendingCmdAck = false;
    publishSlotState("CMD_ACK");
    mqtt.loop();
  }

  unsigned long now = millis();

  // 1. Công tắc cửa
  int sw = digitalRead(SWITCH_PIN);
  if (sw != pendingRawSwitch) {
    pendingRawSwitch = sw;
    switchChangedAt = now;
  } else if (sw != lastRawSwitch && (now - switchChangedAt >= 20)) {
    lastRawSwitch = sw;
    doorOpen = (sw == HIGH);
    setServo(doorOpen);
    updateOLED();
    Serial.printf("[TU 01] Cua -> %s\n", doorOpen ? "MO" : "DONG");
    publishSlotState(doorOpen ? "DOOR_OPENED" : "DOOR_CLOSED");
    mqtt.loop();
  }

  // 3. Cảm biến cân nặng HX711 (Chỉ ghi đè khi thanh cân trên Wokwi thay đổi thực sự >= 80g)
  if (now - lastWeightReadMs >= 350) {
    lastWeightReadMs = now;
    if (scale.is_ready()) {
      float w = scale.get_units(1);
      if (w < 0.0) w = 0.0;

      if (fabs(w - lastScaleRawWeight) >= 0.08) {
        lastScaleRawWeight = w;
        bool nowHasItem = (w >= 0.08);
        if (nowHasItem) {
          scaleHadLocalWeight = true;
          bool itemStateChanged = !hasItem;
          hasItem = true;
          currentWeight = w;
          lastPublishedWeight = w;
          updateItemIndicators();
          updateOLED();
          Serial.printf("[TU 01] Can nang HX711: %.2f kg -> CO HANG\n", w);
          publishSlotState(itemStateChanged ? "ITEM_PLACED" : "WEIGHT_UPDATED");
          mqtt.loop();
        } else if (scaleHadLocalWeight) {
          // Chỉ tắt khi người dùng thực sự vừa nhấc vật nặng đã đặt trên cân HX711 xuống
          scaleHadLocalWeight = false;
          bool itemStateChanged = hasItem;
          hasItem = false;
          currentWeight = 0.0;
          lastPublishedWeight = 0.0;
          if (itemStateChanged) {
            slotMode = "OFF";
            targetTemp = 25.0;
            setRelay(false);
          }
          updateItemIndicators();
          updateOLED();
          Serial.println("[TU 01] Can nang HX711: 0.00 kg -> DA LAY HANG");
          publishSlotState("ITEM_REMOVED");
          mqtt.loop();
        }
      }
    }
  }

  // 4. Cảm biến nhiệt độ DS18B20
  if (!tempConversionPending && (now - lastTempReqMs >= 700)) {
    lastTempReqMs = now;
    tempSensor.requestTemperatures();
    tempConversionPending = true;
    tempReadyAtMs = now + 150;
  } else if (tempConversionPending && (long)(now - tempReadyAtMs) >= 0) {
    tempConversionPending = false;
    bool periodicDue = (now - lastTelemetryMs >= 4000);
    if (periodicDue) lastTelemetryMs = now;

    float t = tempSensor.getTempCByIndex(0);
    bool manualSensorChanged = false;
    if (t > -55.0 && t < 125.0) {
      if (lastRawSensorTemp < -100.0) {
        lastRawSensorTemp = t;
        currentTemp = t;
      } else if (fabs(t - lastRawSensorTemp) >= 0.25) {
        lastRawSensorTemp = t;
        currentTemp = t;
        lastManualTempMs = now;
        manualSensorChanged = true;
      }
    }
    evaluateCooling();

    if (manualSensorChanged) {
      lastPublishedTemp = currentTemp;
      publishSlotState("SENSOR_TEMP");
      mqtt.loop();
    } else if (periodicDue || fabs(currentTemp - lastPublishedTemp) >= 0.1) {
      lastPublishedTemp = currentTemp;
      publishSlotState("TELEMETRY");
      mqtt.loop();
    }
    updateOLED();
  }

  if (now - lastHeartbeatMs >= 5000) {
    lastHeartbeatMs = now;
    publishHeartbeat();
  }
}
