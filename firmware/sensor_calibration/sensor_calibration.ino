/*
 * NEUPMATE (넙메이트) - 센서 ADC 측정 및 임계값 보정용 스케치
 * 시리얼 모니터(115200 baud)에서 FSR 3개, CDS, GY-61 값을 실시간 확인합니다.
 */

#include <Arduino.h>

constexpr int PIN_FSR_1  = 25;
constexpr int PIN_FSR_2  = 26;
constexpr int PIN_FSR_3  = 27;
constexpr int PIN_CDS    = 34;
constexpr int PIN_GY61_X = 32;
constexpr int PIN_GY61_Y = 33;
constexpr int PIN_GY61_Z = 35;

int prevMag = 0;

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("FSR1,FSR2,FSR3,CDS,ACC_X,ACC_Y,ACC_Z,ACC_DELTA");
  prevMag = (analogRead(PIN_GY61_X) + analogRead(PIN_GY61_Y) + analogRead(PIN_GY61_Z)) / 3;
}

void loop() {
  int f1 = analogRead(PIN_FSR_1);
  int f2 = analogRead(PIN_FSR_2);
  int f3 = analogRead(PIN_FSR_3);
  int cds = analogRead(PIN_CDS);
  int ax = analogRead(PIN_GY61_X);
  int ay = analogRead(PIN_GY61_Y);
  int az = analogRead(PIN_GY61_Z);

  int mag = (ax + ay + az) / 3;
  int delta = abs(mag - prevMag);
  prevMag = mag;

  Serial.printf("%d,%d,%d,%d,%d,%d,%d,%d\n", f1, f2, f3, cds, ax, ay, az, delta);
  delay(100);
}
