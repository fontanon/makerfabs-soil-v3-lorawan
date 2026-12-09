#include <Arduino.h>
#include <Wire.h>
#include <lmic.h>
#include <hal/hal.h>
#include <avr/pgmspace.h>
#include <avr/sleep.h>
#include "I2C_AHT10.h"

static const u1_t PROGMEM app_eui[8] = JOIN_EUI_BYTES;
static const u1_t PROGMEM dev_eui[8] = DEV_EUI_BYTES;
static const u1_t PROGMEM app_key[16] = APP_KEY_BYTES;
void os_getArtEui(u1_t *buf) { memcpy_P(buf, app_eui, 8); }
void os_getDevEui(u1_t *buf) { memcpy_P(buf, dev_eui, 8); }
void os_getDevKey(u1_t *buf) { memcpy_P(buf, app_key, 16); }
const lmic_pinmap lmic_pins = {10, LMIC_UNUSED_PIN, 4, {2,6,7}};

static osjob_t sendjob;
static AHT10 aht;
static const uint16_t air = 865, water = 636;
static const uint16_t bandgap_mv = 1100;
static void send_data(osjob_t *);

static bool aht_read(int16_t &temperature, uint16_t &humidity) {
  digitalWrite(5, HIGH);
  delay(20);
  Wire.begin();
  bool ok = aht.begin();
  if (ok) {
    ok = false;
    for (uint8_t i=0; i<10; ++i) {
      if (aht.available()) {
        temperature = (int16_t)(aht.getTemperature() * 100);
        humidity = (uint16_t)(aht.getHumidity() * 100);
        ok = true;
        break;
      }
      delay(50);
    }
  }
  Wire.end(); digitalWrite(5, LOW);
  return ok;
}

static uint16_t vcc_mv() {
  ADMUX = _BV(REFS0) | 14; delay(20);
  for (uint8_t i=0; i<3; ++i) { ADCSRA |= _BV(ADSC); while (ADCSRA & _BV(ADSC)) {} }
  uint16_t reading = ADC;
  return reading ? (uint32_t)bandgap_mv * 1024UL / reading : 0;
}

static void put16(uint8_t *p, uint16_t value) { p[0]=value & 255; p[1]=value >> 8; }
static void send_data(osjob_t *) {
  if (LMIC.opmode & OP_TXRXPEND) return;
  ADCSRA = _BV(ADEN) | _BV(ADPS2) | _BV(ADPS1);
  pinMode(9, OUTPUT); TCCR1A = _BV(COM1A0); TCCR1B = _BV(WGM12) | _BV(CS10); OCR1A=1;
  delay(100); uint16_t raw = analogRead(A2);
  TCCR1A=0; TCCR1B=0; digitalWrite(9, LOW);
  int32_t soil = ((int32_t)air - raw) * 100 / (air - water);
  soil = constrain(soil, 0, 100);
  uint16_t battery = vcc_mv();
  ADCSRA &= ~_BV(ADEN);
  int16_t temperature = INT16_MIN; uint16_t humidity = UINT16_MAX;
  bool ok = aht_read(temperature, humidity);
  uint8_t payload[9]; payload[0]=(uint8_t)soil;
  put16(payload+1, raw); put16(payload+3, (uint16_t)temperature);
  put16(payload+5, humidity); put16(payload+7, battery);
  Serial.print(F("soil ADC=")); Serial.print(raw); Serial.print(F(" soil %=")); Serial.print(soil);
  Serial.print(F(" battery mV=")); Serial.print(battery); Serial.print(F(" AHT=")); Serial.println(ok ? F("ok") : F("error"));
  LMIC_setTxData2(1, payload, sizeof(payload), 0);
}

void onEvent(ev_t ev) {
  Serial.print(F("LMIC event=")); Serial.println((unsigned)ev);
  if (ev == EV_JOINED) { LMIC_setLinkCheckMode(0); Serial.println(F("JOINED")); }
  if (ev == EV_TXCOMPLETE) os_setTimedCallback(&sendjob, os_getTime()+sec2osticks(1200), send_data);
}
void setup() {
  Serial.begin(9600); Serial.println(F("Makerfabs V3 starting"));
  pinMode(5, OUTPUT); digitalWrite(5, LOW);
  os_init(); LMIC_reset(); LMIC_setClockError(MAX_CLOCK_ERROR / 100);
  send_data(&sendjob);
}
void loop() { os_runloop_once(); set_sleep_mode(SLEEP_MODE_IDLE); sleep_mode(); }
