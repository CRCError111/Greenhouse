/*
 * ============================================================================
 * ОСНОВНОЙ КОНТРОЛЛЕР — ESP32 v2.0
 * ============================================================================
 * Платформа:    ESP32-WROOM-32
 * Радио:        CC1101 915 МГц
 * WiFi:         AP + Client
 * Веб:          AsyncWebServer
 * 
 * Версия: 2.0.0
 * Дата: 2024
 * 
 * ИНСТРУКЦИЯ ПО УСТАНОВКЕ:
 * 1. Установите ESP32 Board Manager через Менеджер Плат
 * 2. Установите библиотеки: RadioLib, ArduinoJson, PubSubClient, 
 *    ESPAsyncWebServer, AsyncTCP
 * 3. Выберите плату: ESP32 Dev Module
 * 4. Загрузите скетч
 * ============================================================================
 */

#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <LittleFS.h>
#include <PubSubClient.h>
#include <RadioLib.h>
#include <ArduinoJson.h>

#define CC1101_CS       5
#define CC1101_MOSI     23
#define CC1101_MISO     19
#define CC1101_SCK      18
#define CC1101_GDO0     4

#define MAX_SENSORS     16
#define MAX_MOTORS      16
#define SENSOR_TIMEOUT_HOURS 5
#define XOR_KEY         0x5A

SPIClass spi(VSPI);
CC1101 radio = new Module(CC1101_CS, CC1101_GDO0, RADIOLIB_NC, RADIOLIB_NC, spi);
AsyncWebServer server(80);
WiFiClient espClient;
PubSubClient mqttClient(espClient);

struct SensorConfig {
  char code[9];
  uint16_t sleepTime;
  uint8_t moistureMin;
  uint8_t motorIndex;
  uint8_t bedNumber;
  uint32_t lastSeen;
  uint8_t lastMoisture;
  uint8_t lastBattery;
  uint16_t lastPacketNumber;
  bool active;
};

struct MotorConfig {
  char code[9];
  uint16_t openTime;
  uint8_t bedNumber;
  bool valveOpen;
  uint32_t lastAction;
  bool active;
};

struct WiFiConfig {
  char ssid[33];
  char password[65];
};

struct MQTTConfig {
  char server[65];
  uint16_t port;
  char user[33];
  char password[65];
};

SensorConfig sensors[MAX_SENSORS];
MotorConfig motors[MAX_MOTORS];
WiFiConfig wifiConfig;
MQTTConfig mqttConfig;

bool apMode = true;
bool mqttConnected = false;
uint32_t lastBroadcast = 0;
uint32_t lastTimeoutCheck = 0;

// ============================================================================
// ШИФРОВАНИЕ
// ============================================================================
void encryptString(const char* in, char* out, size_t len) {
  for (size_t i = 0; i < len && in[i]; i++) out[i] = in[i] ^ XOR_KEY;
  out[len > 0 ? len - 1 : 0] = 0;
}

void decryptString(const char* in, char* out, size_t len) {
  encryptString(in, out, len);
}

// ============================================================================
// РАДИО
// ============================================================================
int16_t initRadio() {
  spi.begin(CC1101_SCK, CC1101_MISO, CC1101_MOSI, CC1101_CS);
  int16_t st = radio.begin(915.0, 50.0, 0, 10000, 0, -10);
  if (st == RADIOLIB_ERR_NONE) {
    radio.setOutputPower(-10);
    radio.setSyncWord(0x12, 0xAB);
  }
  return st;
}

// ============================================================================
// LITTLEFS
// ============================================================================
bool initLittleFS() {
  if (!LittleFS.begin(true)) {
    Serial.println("LittleFS failed");
    return false;
  }
  Serial.println("LittleFS mounted");
  return true;
}

void loadSensorConfig() {
  File f = LittleFS.open("/sensor.txt", "r");
  if (!f) return;
  
  uint8_t idx = 0;
  while (f.available() && idx < MAX_SENSORS) {
    String line = f.readStringUntil('\n');
    if (line.length() < 10) continue;
    
    int p1 = line.indexOf(';');
    int p2 = line.indexOf(';', p1 + 1);
    int p3 = line.indexOf(';', p2 + 1);
    int p4 = line.indexOf(';', p3 + 1);
    
    if (p1 > 0 && p2 > p1 && p3 > p2 && p4 > p3) {
      strncpy(sensors[idx].code, line.substring(0, p1).c_str(), 8);
      sensors[idx].code[8] = 0;
      sensors[idx].sleepTime = line.substring(p1 + 1, p2).toInt();
      sensors[idx].moistureMin = line.substring(p2 + 1, p3).toInt();
      sensors[idx].motorIndex = line.substring(p3 + 1, p4).toInt();
      sensors[idx].bedNumber = line.substring(p4 + 1).toInt();
      sensors[idx].active = true;
      sensors[idx].lastSeen = millis();
      sensors[idx].lastPacketNumber = 0xFFFF;
      idx++;
    }
  }
  f.close();
}

void loadMotorConfig() {
  File f = LittleFS.open("/motors.txt", "r");
  if (!f) return;
  
  uint8_t idx = 0;
  while (f.available() && idx < MAX_MOTORS) {
    String line = f.readStringUntil('\n');
    if (line.length() < 10) continue;
    
    int p1 = line.indexOf(';');
    int p2 = line.indexOf(';', p1 + 1);
    
    if (p1 > 0 && p2 > p1) {
      strncpy(motors[idx].code, line.substring(0, p1).c_str(), 8);
      motors[idx].code[8] = 0;
      motors[idx].openTime = line.substring(p1 + 1, p2).toInt();
      motors[idx].bedNumber = line.substring(p2 + 1).toInt();
      motors[idx].active = true;
      motors[idx].lastAction = millis();
      idx++;
    }
  }
  f.close();
}

void loadConfigEncrypted() {
  File f = LittleFS.open("/config.enc", "r");
  if (!f) return;
  
  char enc[65], dec[65];
  f.read((uint8_t*)enc, 33); decryptString(enc, dec, 33); strncpy(wifiConfig.ssid, dec, 32);
  f.read((uint8_t*)enc, 65); decryptString(enc, dec, 65); strncpy(wifiConfig.password, dec, 64);
  f.read((uint8_t*)enc, 65); decryptString(enc, dec, 65); strncpy(mqttConfig.server, dec, 64);
  f.read((uint8_t*)&mqttConfig.port, 2);
  f.read((uint8_t*)enc, 33); decryptString(enc, dec, 33); strncpy(mqttConfig.user, dec, 32);
  f.read((uint8_t*)enc, 65); decryptString(enc, dec, 65); strncpy(mqttConfig.password, dec, 64);
  f.close();
}

// ============================================================================
// WiFi
// ============================================================================
void setupWiFi() {
  WiFi.softAP("Greenhouse-AP", "greenhouse123");
  Serial.println("AP Mode");
  
  if (strlen(wifiConfig.ssid) > 0) {
    WiFi.begin(wifiConfig.ssid, wifiConfig.password);
    int t = 0;
    while (WiFi.status() != WL_CONNECTED && t < 30) {
      delay(500);
      t++;
    }
    if (WiFi.status() == WL_CONNECTED) {
      Serial.println("WiFi connected");
      apMode = false;
    }
  }
}

// ============================================================================
// MQTT
// ============================================================================
void setupMQTT() {
  mqttClient.setServer(mqttConfig.server, mqttConfig.port);
}

void reconnectMQTT() {
  if (!strlen(mqttConfig.server)) return;
  if (mqttClient.connect("ESP32-Greenhouse", mqttConfig.user, mqttConfig.password)) {
    mqttConnected = true;
    mqttClient.subscribe("greenhouse/command/#");
  }
}

// ============================================================================
// ПОИСК УСТРОЙСТВ
// ============================================================================
int8_t findSensor(const char* code) {
  for (uint8_t i = 0; i < MAX_SENSORS; i++)
    if (sensors[i].active && strncmp(sensors[i].code, code, 8) == 0) return i;
  return -1;
}

int8_t findMotor(const char* code) {
  for (uint8_t i = 0; i < MAX_MOTORS; i++)
    if (motors[i].active && strncmp(motors[i].code, code, 8) == 0) return i;
  return -1;
}

int8_t freeSensor() {
  for (uint8_t i = 0; i < MAX_SENSORS; i++)
    if (!sensors[i].active) return i;
  return -1;
}

int8_t freeMotor() {
  for (uint8_t i = 0; i < MAX_MOTORS; i++)
    if (!motors[i].active) return i;
  return -1;
}

// ============================================================================
// ОТПРАВКА СООБЩЕНИЙ
// ============================================================================
void sendACK(const char* code) {
  char ack[32];
  sprintf(ack, "!%s!ACK", code);
  radio.transmit(ack, strlen(ack));
  radio.startReceive();
}

void sendMotorCmd(uint8_t idx, uint16_t t) {
  char cmd[32];
  sprintf(cmd, "#%s#%03d", motors[idx].code, t);
  radio.transmit(cmd, strlen(cmd));
  radio.startReceive();
  motors[idx].valveOpen = true;
  motors[idx].lastAction = millis();
}

// ============================================================================
// ОБРАБОТКА ПАКЕТОВ
// ============================================================================
void processSensor(char* pkt, uint8_t len) {
  if (len < 25) return;
  
  char code[9];
  strncpy(code, pkt + 1, 8);
  code[8] = 0;
  
  int8_t idx = findSensor(code);
  if (idx < 0) {
    idx = freeSensor();
    if (idx >= 0) {
      strncpy(sensors[idx].code, code, 8);
      sensors[idx].code[8] = 0;
      sensors[idx].sleepTime = 240;
      sensors[idx].moistureMin = 30;
      sensors[idx].motorIndex = 0xFF;
      sensors[idx].bedNumber = 0;
      sensors[idx].active = true;
      sensors[idx].lastSeen = millis();
      sensors[idx].lastPacketNumber = 0xFFFF;
    }
  }
  if (idx < 0) return;
  
  char* moisturePtr = strchr(pkt + 9, '!');
  char* packetPtr = strchr(pkt, '&');
  char* batteryPtr = strchr(pkt, '#');
  char* tryPtr = strchr(pkt, '%');
  
  if (!moisturePtr || !packetPtr || !batteryPtr || !tryPtr) return;
  
  uint8_t moist = atoi(moisturePtr + 1);
  uint16_t packetNumber = atoi(packetPtr + 1);
  uint8_t batt = atoi(batteryPtr + 1);
  uint8_t tryNumber = 0;
  if (*(tryPtr + 2) >= '1' && *(tryPtr + 2) <= '3') {
    tryNumber = *(tryPtr + 2) - '0';
  }

  bool isDuplicate = (sensors[idx].lastPacketNumber == packetNumber);
  bool payloadConflict = isDuplicate &&
                         (sensors[idx].lastMoisture != moist ||
                          sensors[idx].lastBattery != batt);
  
  sensors[idx].lastSeen = millis();
  sendACK(code);

  if (isDuplicate) {
    if (payloadConflict) {
      Serial.printf(
        "Protocol error: duplicate packet %u from %s has different payload (try=%u)\n",
        packetNumber,
        code,
        tryNumber
      );
    }
    return;
  }

  sensors[idx].lastMoisture = moist;
  sensors[idx].lastBattery = batt;
  sensors[idx].lastPacketNumber = packetNumber;

  if (moist < sensors[idx].moistureMin) {
    uint8_t mIdx = sensors[idx].motorIndex;
    if (mIdx < MAX_MOTORS && motors[mIdx].active) {
      sendMotorCmd(mIdx, motors[mIdx].openTime);
    }
  }
}

void processConn(char* pkt, uint8_t len, bool motor) {
  if (len < 14) return;
  
  char code[9];
  strncpy(code, pkt + 3, 8);
  code[8] = 0;
  
  char resp[32];
  if (motor) {
    sprintf(resp, "###%s###111", code);
    int8_t idx = findMotor(code);
    if (idx < 0) {
      idx = freeMotor();
      if (idx >= 0) {
        strncpy(motors[idx].code, code, 8);
        motors[idx].code[8] = 0;
        motors[idx].openTime = 60;
        motors[idx].bedNumber = 0;
        motors[idx].active = true;
      }
    }
  } else {
    sprintf(resp, "!!!%s!!!111", code);
    int8_t idx = findSensor(code);
    if (idx < 0) {
      idx = freeSensor();
      if (idx >= 0) {
        strncpy(sensors[idx].code, code, 8);
        sensors[idx].code[8] = 0;
        sensors[idx].sleepTime = 240;
        sensors[idx].moistureMin = 30;
        sensors[idx].motorIndex = 0xFF;
        sensors[idx].bedNumber = 0;
        sensors[idx].active = true;
        sensors[idx].lastPacketNumber = 0xFFFF;
      }
    }
  }
  radio.transmit(resp, strlen(resp));
  radio.startReceive();
}

void processMotorStatus(char* pkt, uint8_t len) {
  if (len < 11) return;
  
  char code[9];
  strncpy(code, pkt + 1, 8);
  code[8] = 0;
  
  int8_t idx = findMotor(code);
  if (idx < 0) return;
  
  uint8_t st = pkt[10] - '0';
  motors[idx].valveOpen = (st == 1);
  motors[idx].lastAction = millis();
}

// ============================================================================
// ВЕБ-СЕРВЕР
// ============================================================================
void handleRoot(AsyncWebServerRequest* r) {
  String html = "<!DOCTYPE html><html><head><meta charset='UTF-8'><title>Теплица</title></head><body>";
  html += "<h1>🌱 Умная Теплица</h1>";
  html += "<div class='tab'><button onclick=\"location.href='/sensors'\">Датчики</button>";
  html += "<button onclick=\"location.href='/motors'\">Моторы</button>";
  html += "<button onclick=\"location.href='/settings'\">Настройки</button></div>";
  html += "</body></html>";
  r->send(200, "text/html", html);
}

void setupWeb() {
  server.on("/", HTTP_GET, handleRoot);
  server.begin();
  Serial.println("Web server started");
}

// ============================================================================
// МОНИТОРИНГ
// ============================================================================
void checkTimeouts() {
  for (uint8_t i = 0; i < MAX_SENSORS; i++) {
    if (sensors[i].active) {
      uint32_t elapsed = (millis() - sensors[i].lastSeen) / 1000 / 3600;
      if (elapsed >= SENSOR_TIMEOUT_HOURS) {
        Serial.printf("ALERT: Sensor %s timeout\n", sensors[i].code);
      }
    }
  }
}

void sendSync() {
  radio.transmit("SYNC", 4);
  radio.startReceive();
}

// ============================================================================
// SETUP
// ============================================================================
void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n=== Main Controller ===");
  
  if (!initLittleFS()) Serial.println("LittleFS failed!");
  
  loadConfigEncrypted();
  loadSensorConfig();
  loadMotorConfig();
  
  setupWiFi();
  setupMQTT();
  
  if (initRadio() == RADIOLIB_ERR_NONE) {
    Serial.println("CC1101 OK");
    radio.startReceive();
  }
  
  setupWeb();
  delay(2000);
  sendSync();
  
  Serial.println("=== Setup Complete ===");
}

// ============================================================================
// LOOP
// ============================================================================
void loop() {
  if (!apMode && WiFi.status() != WL_CONNECTED) WiFi.reconnect();
  if (!apMode && !mqttConnected) reconnectMQTT();
  if (mqttConnected) mqttClient.loop();
  
  if (radio.available()) {
    char buf[128];
    uint8_t len = radio.readData((uint8_t*)buf, 127);
    buf[len] = 0;
    Serial.printf("RX [%d]: %s\n", len, buf);
    
    if (strncmp(buf, "!!!", 3) == 0) {
      processConn(buf, len, false);
    } else if (strncmp(buf, "###", 3) == 0) {
      processConn(buf, len, true);
    } else if (buf[0] == '!' || buf[0] == '@' || buf[0] == '$') {
      processSensor(buf, len);
    } else if (buf[0] == '#') {
      processMotorStatus(buf, len);
    }
  }
  
  if (millis() - lastTimeoutCheck >= 60000) {
    checkTimeouts();
    lastTimeoutCheck = millis();
  }
  
  if (millis() - lastBroadcast >= 30000) {
    sendSync();
    lastBroadcast = millis();
  }
  
  delay(10);
}
