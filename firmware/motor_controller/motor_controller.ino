/*
 * ============================================================================
 * КОНТРОЛЛЕР ЭЛЕКТРОМОТОРА КРАНА — УМНАЯ ТЕПЛИЦА v2.0
 * ============================================================================
 * Платформа:    ATMega328P (Arduino Nano/Uno)
 * Радио:        CC1101 915 МГц (RadioLib)
 * Питание:      12В DC
 * Датчики:      Щелевые оптопары
 * 
 * Версия: 2.0.0
 * Дата: 2024
 * 
 * ИНСТРУКЦИЯ ПО УСТАНОВКЕ:
 * 1. Установите библиотеку RadioLib через Менеджер Библиотек
 * 2. Выберите плату: Arduino Nano или Arduino Uno
 * 3. Выберите процессор: ATmega328P
 * 4. Загрузите скетч
 * ============================================================================
 */

#include <RadioLib.h>
#include <EEPROM.h>

#define CC1101_CS       10
#define CC1101_MOSI     11
#define CC1101_MISO     12
#define CC1101_SCK      13
#define CC1101_GDO0     2

#define MOTOR_IN1       5
#define MOTOR_IN2       6
#define MOTOR_ENA       3
#define SLOT_CLOSED     4
#define SLOT_OPEN       7
#define LED_RED         0
#define LED_GREEN       1

#define CODE_LEN        8
#define EE_UNIQUE_CODE  0x10
#define EE_OPEN_TIME    0x20
#define EE_REGISTERED   0x22
#define EE_LAST_OPEN    0x23
#define REG_FLAG_VAL    0xAA
#define MAINTENANCE_HOURS 72
#define DEFAULT_OPEN_TIME 60
#define RETRY_MAX       3
#define MOTOR_SPEED     255
#define REG_RETRY_INTERVAL_MS 10000UL
#define CHANNEL_SENSE_MS 150

SPIClass spi;
CC1101 radio = new Module(CC1101_CS, CC1101_GDO0, RADIOLIB_NC, RADIOLIB_NC, spi);

uint8_t uid[CODE_LEN];
uint16_t openTime = DEFAULT_OPEN_TIME;
bool registered = false;
uint32_t lastOpenHours = 0;
bool valveOpen = false;
unsigned long lastRegisterAttemptMs = 0;

void logMovementError(const char* action) {
  Serial.print("Movement error: ");
  Serial.println(action);
  digitalWrite(LED_RED, HIGH);
}

// ============================================================================
// EEPROM HELPERS
// ============================================================================
void eeWrite(uint16_t a, uint8_t v) { EEPROM.update(a, v); }
uint8_t eeRead(uint16_t a) { return EEPROM.read(a); }

void eeWriteW(uint16_t a, uint16_t v) {
  eeWrite(a, v & 0xFF);
  eeWrite(a + 1, (v >> 8) & 0xFF);
}

uint16_t eeReadW(uint16_t a) {
  return eeRead(a) | (eeRead(a + 1) << 8);
}

void eeWriteL(uint16_t a, uint32_t v) {
  eeWrite(a, v & 0xFF);
  eeWrite(a + 1, (v >> 8) & 0xFF);
  eeWrite(a + 2, (v >> 16) & 0xFF);
  eeWrite(a + 3, (v >> 24) & 0xFF);
}

uint32_t eeReadL(uint16_t a) {
  return eeRead(a) | (eeRead(a + 1) << 8) | 
         (eeRead(a + 2) << 16) | (eeRead(a + 3) << 24);
}

void eeWriteB(uint16_t a, const uint8_t* d, uint8_t l) {
  for (uint8_t i = 0; i < l; i++) eeWrite(a + i, d[i]);
}

void eeReadB(uint16_t a, uint8_t* d, uint8_t l) {
  for (uint8_t i = 0; i < l; i++) d[i] = eeRead(a + i);
}

// ============================================================================
// УНИКАЛЬНЫЙ КОД
// ============================================================================
void genUID() {
  uint32_t s = 0;
  for (uint8_t i = 0; i < 10; i++) {
    s += analogRead(A0);
    delay(10);
  }
  s += millis();
  
  for (uint8_t i = 0; i < CODE_LEN; i++) {
    s = s * 1103515245 + 12345;
    uid[i] = '0' + ((s >> 16) % 10);
  }
  eeWriteB(EE_UNIQUE_CODE, uid, CODE_LEN);
}

void loadUID() {
  eeReadB(EE_UNIQUE_CODE, uid, CODE_LEN);
  bool empty = true;
  for (uint8_t i = 0; i < CODE_LEN; i++) {
    if (uid[i] != 0 && uid[i] != 255) {
      empty = false;
      break;
    }
  }
  if (empty) genUID();
}

// ============================================================================
// УПРАВЛЕНИЕ МОТОРОМ
// ============================================================================
void motorStop() {
  digitalWrite(MOTOR_IN1, LOW);
  digitalWrite(MOTOR_IN2, LOW);
  analogWrite(MOTOR_ENA, 0);
}

void motorOpen() {
  digitalWrite(MOTOR_IN1, HIGH);
  digitalWrite(MOTOR_IN2, LOW);
  analogWrite(MOTOR_ENA, MOTOR_SPEED);
}

void motorClose() {
  digitalWrite(MOTOR_IN1, LOW);
  digitalWrite(MOTOR_IN2, HIGH);
  analogWrite(MOTOR_ENA, MOTOR_SPEED);
}

bool isClosed() {
  return digitalRead(SLOT_CLOSED) == HIGH;
}

bool isOpen() {
  return digitalRead(SLOT_OPEN) == HIGH;
}

bool moveToOpen() {
  if (isOpen()) return true;
  if (isOpen() && isClosed()) {
    logMovementError("invalid limit state before open");
    return false;
  }
  motorOpen();
  digitalWrite(LED_RED, HIGH);
  
  unsigned long t0 = millis();
  while (!isOpen() && millis() - t0 < 30000) {
    delay(10);
  }
  
  motorStop();
  bool success = isOpen();
  if (success) {
    digitalWrite(LED_RED, LOW);
    digitalWrite(LED_GREEN, HIGH);
  } else {
    logMovementError("open timeout");
  }
  delay(100);
  return success;
}

bool moveToClosed() {
  if (isClosed()) return true;
  if (isOpen() && isClosed()) {
    logMovementError("invalid limit state before close");
    return false;
  }
  motorClose();
  digitalWrite(LED_RED, HIGH);
  
  unsigned long t0 = millis();
  while (!isClosed() && millis() - t0 < 30000) {
    delay(10);
  }
  
  motorStop();
  bool success = isClosed();
  if (success) {
    digitalWrite(LED_RED, LOW);
    digitalWrite(LED_GREEN, LOW);
  } else {
    logMovementError("close timeout");
  }
  delay(100);
  return success;
}

// ============================================================================
// РАДИО
// ============================================================================
int16_t initRadio() {
  spi.begin();
  int16_t st = radio.begin(915.0, 50.0, 0, 10000, 0, -10);
  if (st == RADIOLIB_ERR_NONE) {
    radio.setOutputPower(-10);
    radio.setSyncWord(0x12, 0xAB);
  }
  return st;
}

bool tx(const char* m, uint8_t l) {
  bool ok = radio.transmit(m, l) == RADIOLIB_ERR_NONE;
  radio.startReceive();
  return ok;
}

bool rxCmd(char* buf, uint8_t max, uint16_t to = 100) {
  unsigned long t0 = millis();
  while (millis() - t0 < to) {
    if (radio.available()) {
      uint8_t l = radio.readData(buf, max);
      if (l > 0) {
        buf[l] = 0;
        return true;
      }
    }
    delay(1);
  }
  return false;
}

bool isChannelBusy(uint16_t windowMs = CHANNEL_SENSE_MS) {
  radio.startReceive();
  unsigned long t0 = millis();
  while (millis() - t0 < windowMs) {
    if (radio.available()) {
      char noiseBuf[64];
      uint8_t len = radio.readData(noiseBuf, 63);
      if (len > 0) {
        noiseBuf[len] = 0;
        return true;
      }
    }
    delay(1);
  }
  return false;
}

// ============================================================================
// ПРОТОКОЛ
// ============================================================================
void buildStatus(char* buf, uint8_t st) {
  uint8_t p = 0;
  buf[p++] = '#';
  for (uint8_t i = 0; i < CODE_LEN; i++) buf[p++] = uid[i];
  buf[p++] = '#';
  buf[p++] = '0' + st;
  buf[p] = 0;
}

void buildConn(char* buf) {
  uint8_t p = 0;
  for (uint8_t i = 0; i < 3; i++) buf[p++] = '#';
  for (uint8_t i = 0; i < CODE_LEN; i++) buf[p++] = uid[i];
  for (uint8_t i = 0; i < 3; i++) buf[p++] = '#';
  buf[p] = 0;
}

void sendStatus(uint8_t st) {
  char msg[32];
  buildStatus(msg, st);
  for (uint8_t i = 0; i < RETRY_MAX; i++) {
    if (tx(msg, strlen(msg))) break;
    delay(1000);
  }
}

bool tryRegisterMotor() {
  if (millis() - lastRegisterAttemptMs < REG_RETRY_INTERVAL_MS) {
    return false;
  }

  lastRegisterAttemptMs = millis();
  if (isChannelBusy()) {
    return false;
  }

  char conn[32];
  buildConn(conn);
  for (uint8_t i = 0; i < 3; i++) {
    tx(conn, strlen(conn));
    delay(500);
  }

  char buf[64];
  unsigned long t0 = millis();
  while (millis() - t0 < 5000) {
    if (rxCmd(buf, 64, 100)) {
      if (strlen(buf) == 17 &&
          buf[0] == '#' && buf[1] == '#' && buf[2] == '#' &&
          memcmp(buf + 3, uid, CODE_LEN) == 0 &&
          buf[11] == '#' && buf[12] == '#' && buf[13] == '#' &&
          buf[14] == '1' && buf[15] == '1' && buf[16] == '1') {
        eeWrite(EE_REGISTERED, REG_FLAG_VAL);
        registered = true;
        digitalWrite(LED_GREEN, HIGH);
        delay(500);
        digitalWrite(LED_GREEN, LOW);
        return true;
      }
    }
  }

  return false;
}

// ============================================================================
// НАСТРОЙКА ПИНОВ
// ============================================================================
void setupPins() {
  pinMode(MOTOR_IN1, OUTPUT);
  pinMode(MOTOR_IN2, OUTPUT);
  pinMode(MOTOR_ENA, OUTPUT);
  motorStop();
  
  pinMode(SLOT_CLOSED, INPUT_PULLUP);
  pinMode(SLOT_OPEN, INPUT_PULLUP);
  
  pinMode(LED_RED, OUTPUT);
  pinMode(LED_GREEN, OUTPUT);
  digitalWrite(LED_RED, LOW);
  digitalWrite(LED_GREEN, LOW);
  
  pinMode(CC1101_CS, OUTPUT);
  digitalWrite(CC1101_CS, HIGH);
  pinMode(CC1101_GDO0, INPUT);
}

// ============================================================================
// SETUP
// ============================================================================
void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("\n=== Motor Controller ===");
  
  setupPins();
  loadUID();
  
  openTime = eeReadW(EE_OPEN_TIME);
  if (openTime == 0 || openTime > 999) openTime = DEFAULT_OPEN_TIME;
  
  registered = (eeRead(EE_REGISTERED) == REG_FLAG_VAL);
  lastOpenHours = eeReadL(EE_LAST_OPEN);
  
  int16_t radioStatus = initRadio();
  Serial.print("Radio: ");
  Serial.println(radioStatus);
  radio.startReceive();
  delay(100);
  
  valveOpen = isOpen();
  Serial.println("=== Setup Complete ===");
}

// ============================================================================
// LOOP
// ============================================================================
void loop() {
  char buf[64];

  if (!registered) {
    tryRegisterMotor();
    delay(50);
    return;
  }
  
  if (rxCmd(buf, 64, 50)) {
    Serial.print("RX: ");
    Serial.println(buf);
    
    if (buf[0] == '#' && strlen(buf) >= 12 && memcmp(buf + 1, uid, CODE_LEN) == 0) {
      uint16_t t = atoi(buf + 10);
      Serial.print("Open: ");
      Serial.print(t);
      Serial.println(" sec");
      
      bool opened = moveToOpen();
      if (!opened) {
        delay(10);
        return;
      }
      valveOpen = true;
      sendStatus(1);
      
      for (uint16_t i = 0; i < t * 10; i++) {
        delay(100);
        if (rxCmd(buf, 64, 1) && buf[0] == '#' && memcmp(buf + 1, uid, CODE_LEN) == 0) break;
      }
      
      bool closed = moveToClosed();
      if (closed) {
        valveOpen = false;
        sendStatus(0);
        lastOpenHours = millis() / 3600000;
        eeWriteL(EE_LAST_OPEN, lastOpenHours);
      }
    }
  }
  
  uint32_t curHours = millis() / 3600000;
  if (curHours - lastOpenHours >= MAINTENANCE_HOURS) {
    Serial.println("Maintenance!");
    if (moveToOpen()) {
      sendStatus(1);
      delay(1000);
      if (moveToClosed()) {
        sendStatus(0);
        lastOpenHours = curHours;
        eeWriteL(EE_LAST_OPEN, lastOpenHours);
      }
    }
  }
  
  delay(10);
}
