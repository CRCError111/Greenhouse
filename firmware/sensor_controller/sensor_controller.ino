/*
 * ============================================================================
 * КОНТРОЛЛЕР ДАТЧИКА ВЛАЖНОСТИ ПОЧВЫ — УМНАЯ ТЕПЛИЦА v2.0
 * ============================================================================
 * Платформа:    ATtiny3224 (megaTinyCore)
 * Радио:        CC1101 915 МГц (RadioLib)
 * Питание:      CR2032
 * Датчик:       Capacitive Soil Moisture Sensor v1.2
 * 
 * Версия: 2.0.0
 * Дата: 2024
 * 
 * ИНСТРУКЦИЯ ПО УСТАНОВКЕ:
 * 1. Установите megaTinyCore через Менеджер Плат
 * 2. Установите библиотеку RadioLib через Менеджер Библиотек
 * 3. Выберите плату: ATtiny3224
 * 4. Частота: 10 MHz internal
 * 5. Выберите программатор: jtag2updi или SerialUPDI
 * 6. Загрузите скетч
 * ============================================================================
 */

#include <RadioLib.h>
#include <EEPROM.h>
#include <SPI.h>
#include <avr/sleep.h>

// Совмещаем старое имя ISR с RTC PIT на tinyAVR 2-series.
#define WDT_vect RTC_PIT_vect

// ============================================================================
// КОНФИГУРАЦИЯ ПИНОВ
// ============================================================================
#define CC1101_CS       4     // PA4
#define CC1101_MOSI     5     // PA5
#define CC1101_MISO     6     // PA6
#define CC1101_SCK      7     // PA7
#define CC1101_GDO0     2     // PB2

#define SOIL_PIN        3     // PA3 (ADC)
#define SOIL_PWR        1     // PB1 (MOSFET)
#define BATT_PIN        0     // PB0 (ADC)

// ============================================================================
// EEPROM MAP
// ============================================================================
#define EE_UNIQUE_CODE      0x10
#define EE_CAL_FLAG         0x1F
#define EE_CAL_DRY          0x20
#define EE_CAL_WET          0x22
#define EE_PKT_COUNTER      0x30
#define EE_SLEEP_TIME       0x32
#define EE_REGISTERED       0x34
#define EE_BATT_ACCUM_MIN   0x35
#define EE_LAST_BATT_PCT    0x39

// ============================================================================
// ПАРАМЕТРЫ
// ============================================================================
#define CODE_LEN            8
#define CAL_FLAG_VAL        0xAA
#define BATT_LOW            15
#define ADC_SAMPLES         5
#define ADC_DELAY           10
#define RETRY_MAX           3
#define RETRY_D1            3000
#define RETRY_D2            5000
#define FAIL_SLEEP          30
#define DEFAULT_SLEEP       240
#define JITTER_MAX          200
#define CRITICAL_MOISTURE   15

// ============================================================================
// ГЛОБАЛЬНЫЕ
// ============================================================================
SPIClass spi;
CC1101 radio = new Module(CC1101_CS, CC1101_GDO0, RADIOLIB_NC, RADIOLIB_NC, spi);

uint8_t uid[CODE_LEN];
uint16_t pktCnt = 0;
uint16_t sleepMin = DEFAULT_SLEEP;
bool calibrated = false;
bool registered = false;
uint16_t adcDry = 800, adcWet = 400;
uint8_t lastBatteryPct = 100;
uint32_t batteryAccumMin = 0;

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
  return (uint32_t)eeRead(a) |
         ((uint32_t)eeRead(a + 1) << 8) |
         ((uint32_t)eeRead(a + 2) << 16) |
         ((uint32_t)eeRead(a + 3) << 24);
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
    s += analogRead(BATT_PIN);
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
// КАЛИБРОВКА
// ============================================================================
void loadCal() {
  if (eeRead(EE_CAL_FLAG) == CAL_FLAG_VAL) {
    calibrated = true;
    adcDry = eeReadW(EE_CAL_DRY);
    adcWet = eeReadW(EE_CAL_WET);
  }
}

uint16_t readSoilRaw() {
  digitalWrite(SOIL_PWR, HIGH);
  delay(50);
  
  uint32_t sum = 0;
  for (uint8_t i = 0; i < ADC_SAMPLES; i++) {
    sum += analogRead(SOIL_PIN);
    delay(ADC_DELAY);
  }
  
  digitalWrite(SOIL_PWR, LOW);
  return sum / ADC_SAMPLES;
}

uint8_t calcMoisture(uint16_t adc) {
  if (adc >= adcDry) return 0;
  if (adc <= adcWet) return 100;
  
  if (calibrated) {
    return (uint8_t)(((uint32_t)(adcDry - adc) * 100UL) / (uint32_t)(adcDry - adcWet));
  }
  return map(adc, adcWet, adcDry, 100, 0);
}

// ============================================================================
// БАТАРЕЯ
// ============================================================================
uint16_t readBatteryMillivolts() {
  uint16_t adc = analogRead(BATT_PIN);
  return (uint16_t)(((uint32_t)adc * 6600UL) / 1023UL);
}

uint8_t calcBatteryPercent(uint16_t millivolts) {
  if (millivolts >= 3300) return 100;
  if (millivolts <= 2000) return 0;
  return (uint8_t)(((uint32_t)(millivolts - 2000) * 100UL) / 1300UL);
}

// ============================================================================
// РАДИО
// ============================================================================
int16_t initRadio() {
  spi.pins(CC1101_MOSI, CC1101_MISO, CC1101_SCK, CC1101_CS);
  spi.begin();
  int16_t st = radio.begin(915.0, 50.0, 0, 10000, 0, -10);
  if (st == RADIOLIB_ERR_NONE) {
    radio.setOutputPower(-10);
    radio.setSyncWord(0x12, 0xAB);
  }
  return st;
}

void radioSleep() {
  radio.sleep();
}

bool transmitPacket(const char* msg, uint8_t len) {
  return radio.transmit(msg, len) == RADIOLIB_ERR_NONE;
}

bool receiveACK(uint16_t timeout_ms = 2000) {
  char buf[64];
  radio.startReceive();
  unsigned long t0 = millis();
  
  while (millis() - t0 < timeout_ms) {
    if (radio.available()) {
      uint8_t len = radio.readData((uint8_t*)buf, 64);
      if (len > 0) {
        buf[len] = 0;
        if (len == 13 &&
            buf[0] == '!' &&
            memcmp(buf + 1, uid, CODE_LEN) == 0 &&
            buf[9] == '!' &&
            buf[10] == 'A' &&
            buf[11] == 'C' &&
            buf[12] == 'K') {
          return true;
        }
      }
    }
    delay(10);
  }
  
  radio.standby();
  return false;
}

// ============================================================================
// ПРОТОКОЛ
// ============================================================================
void writePaddedNumber(char* buf, uint16_t value, uint8_t digits) {
  for (int8_t i = digits - 1; i >= 0; i--) {
    buf[i] = '0' + (value % 10);
    value /= 10;
  }
}

void buildMessage(char* buf, uint8_t moist, uint8_t batt, uint8_t tryN, char prefix) {
  uint8_t p = 0;
  uint8_t payloadMoist = (prefix == '$') ? 0 : moist;
  buf[p++] = prefix;
  for (uint8_t i = 0; i < CODE_LEN; i++) buf[p++] = uid[i];
  buf[p++] = '!';
  writePaddedNumber(&buf[p], payloadMoist, 3);
  p += 3;
  buf[p++] = '&';
  writePaddedNumber(&buf[p], pktCnt % 10000, 4);
  p += 4;
  buf[p++] = '#';
  writePaddedNumber(&buf[p], batt, 3);
  p += 3;
  buf[p++] = '%';
  buf[p++] = '^';
  buf[p++] = '0' + tryN;
  buf[p] = 0;
}

void buildConn(char* buf) {
  uint8_t p = 0;
  for (uint8_t i = 0; i < 3; i++) buf[p++] = '!';
  for (uint8_t i = 0; i < CODE_LEN; i++) buf[p++] = uid[i];
  for (uint8_t i = 0; i < 3; i++) buf[p++] = '!';
  buf[p] = 0;
}

bool sendWithRetry(uint8_t moist, uint8_t batt, char prefix, uint8_t& tries) {
  char msg[64];
  for (tries = 1; tries <= RETRY_MAX; tries++) {
    buildMessage(msg, moist, batt, tries, prefix);
    if (tries > 1) {
      randomSeed(analogRead(BATT_PIN) + millis());
      delay(random(0, 500));
    }
    if (transmitPacket(msg, strlen(msg)) && receiveACK()) return true;
    if (tries < RETRY_MAX) delay(tries == 1 ? RETRY_D1 : RETRY_D2);
  }
  return false;
}

bool tryRegisterSensor() {
  char connMsg[32];
  buildConn(connMsg);

  for (uint8_t i = 0; i < 3; i++) {
    transmitPacket(connMsg, strlen(connMsg));
    delay(500);
  }

  radio.startReceive();
  unsigned long t0 = millis();
  while (millis() - t0 < 5000) {
    if (radio.available()) {
      char buf[64];
      uint8_t len = radio.readData((uint8_t*)buf, 64);
      if (len > 0) {
        buf[len] = 0;
        if (len == 17 &&
            buf[0] == '!' && buf[1] == '!' && buf[2] == '!' &&
            memcmp(buf + 3, uid, CODE_LEN) == 0 &&
            buf[11] == '!' && buf[12] == '!' && buf[13] == '!' &&
            buf[14] == '1' && buf[15] == '1' && buf[16] == '1') {
          eeWrite(EE_REGISTERED, CAL_FLAG_VAL);
          registered = true;
          return true;
        }
      }
    }
    delay(10);
  }

  return false;
}

// ============================================================================
// СОН
// ============================================================================
void deepSleep(uint16_t min) {
  radioSleep();
  digitalWrite(SOIL_PWR, LOW);

  while (RTC.STATUS);
  RTC.PITINTCTRL = RTC_PI_bm;
  RTC.PITCTRLA = RTC_PERIOD_CYC8192_gc | RTC_PITEN_bm;
  set_sleep_mode(SLEEP_MODE_PWR_DOWN);

  uint16_t cycles = (min * 60) / 8;
  for (uint16_t i = 0; i < cycles; i++) {
    sleep_enable();
    sleep_cpu();
    sleep_disable();
    RTC.PITINTFLAGS = RTC_PI_bm;
  }

  RTC.PITCTRLA = 0;
  RTC.PITINTCTRL = 0;
}

// ============================================================================
// НАСТРОЙКА ПИНОВ
// ============================================================================
void setupPins() {
  pinMode(SOIL_PIN, INPUT);
  pinMode(SOIL_PWR, OUTPUT);
  digitalWrite(SOIL_PWR, LOW);
  pinMode(BATT_PIN, INPUT);
  pinMode(CC1101_CS, OUTPUT);
  digitalWrite(CC1101_CS, HIGH);
  pinMode(CC1101_GDO0, INPUT);
}

// ============================================================================
// SETUP
// ============================================================================
void setup() {
  setupPins();
  loadUID();
  loadCal();
  
  pktCnt = eeReadW(EE_PKT_COUNTER);
  sleepMin = eeReadW(EE_SLEEP_TIME);
  if (sleepMin < 60 || sleepMin > 1440) sleepMin = DEFAULT_SLEEP;
  lastBatteryPct = eeRead(EE_LAST_BATT_PCT);
  if (lastBatteryPct == 0xFF) lastBatteryPct = 100;
  batteryAccumMin = eeReadL(EE_BATT_ACCUM_MIN);
  if (batteryAccumMin == 0xFFFFFFFFUL) batteryAccumMin = 0;
  
  registered = (eeRead(EE_REGISTERED) == CAL_FLAG_VAL);
  initRadio();
  delay(100);

  delay(100);
}

// ============================================================================
// LOOP
// ============================================================================
void loop() {
  if (!registered) {
    if (!tryRegisterSensor()) {
      batteryAccumMin += FAIL_SLEEP;
      eeWriteL(EE_BATT_ACCUM_MIN, batteryAccumMin);
      deepSleep(FAIL_SLEEP);
      return;
    }
  }

  randomSeed(analogRead(BATT_PIN) + millis());
  delay(random(0, JITTER_MAX));
  
  uint16_t raw = readSoilRaw();
  uint8_t moist = calcMoisture(raw);
  bool needsBatteryRead = (batteryAccumMin >= 1440UL);
  if (needsBatteryRead) {
    uint16_t batteryMv = readBatteryMillivolts();
    lastBatteryPct = calcBatteryPercent(batteryMv);
    eeWrite(EE_LAST_BATT_PCT, lastBatteryPct);
    batteryAccumMin = 0;
    eeWriteL(EE_BATT_ACCUM_MIN, batteryAccumMin);
  }
  uint8_t batt = lastBatteryPct;
  
  pktCnt++;
  eeWriteW(EE_PKT_COUNTER, pktCnt);
  
  uint8_t tries;
  char prefix = '!';
  
  if (moist < CRITICAL_MOISTURE) prefix = '@';
  else if (batt < BATT_LOW) prefix = '$';

  if (!sendWithRetry(moist, batt, prefix, tries)) {
    batteryAccumMin += FAIL_SLEEP;
    eeWriteL(EE_BATT_ACCUM_MIN, batteryAccumMin);
    deepSleep(FAIL_SLEEP);
    return;
  }

  batteryAccumMin += sleepMin;
  eeWriteL(EE_BATT_ACCUM_MIN, batteryAccumMin);
  deepSleep(sleepMin);
}

// ============================================================================
// RTC PIT ISR
// ============================================================================
ISR(WDT_vect) {
  // Пустой обработчик — только пробуждение
}
