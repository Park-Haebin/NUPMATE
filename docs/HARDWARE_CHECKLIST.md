# NEUPMATE 하드웨어 배선 및 안전 점검표

## 1. 핀 배치 확인 (HG-ESP32-DEVKIT V4)

| 기능 | ESP32 핀 | 연결 대상 | 비고 |
|---|---:|---|---|
| DFPlayer RX | GPIO16 | DFPlayer TX | 9600 bps UART2 |
| DFPlayer TX | GPIO17 | 1kΩ 직렬 저항 → DFPlayer RX | 직렬 저항 필수 |
| FSR 1 | GPIO25 | FSR 1 + 10kΩ 분압 출력 | ADC 입력 |
| FSR 2 | GPIO26 | FSR 2 + 10kΩ 분압 출력 | ADC 입력 |
| FSR 3 | GPIO27 | FSR 3 + 10kΩ 분압 출력 | ADC 입력 |
| CDS | GPIO34 | CDS + 10kΩ 분압 출력 | 입력 전용 핀 |
| GY-61 X | GPIO32 | ADXL335 X | 3.3V 기준 |
| GY-61 Y | GPIO33 | ADXL335 Y | 3.3V 기준 |
| GY-61 Z | GPIO35 | ADXL335 Z | 입력 전용 핀 |
| 모터 제어 | GPIO18 | MOSFET 제어 입력 | 검증 전 비활성화 |

## 2. 전원 및 안전 점검 항목

- [ ] 배선 변경 전 USB 전원 케이블이 분리되어 있는가?
- [ ] 전원 인가 전 멀티미터로 VCC(5V / 3.3V)와 GND 간 단락 여부를 확인했는가?
- [ ] ESP32와 DFPlayer Mini의 GND가 공통으로 연결되어 있는가?
- [ ] `ENABLE_MOTORS=false` 상태가 유지되고 있는가?
- [ ] 진동 모터를 ESP32 GPIO에 직접 연결하지 않았는가?
- [ ] 3V 코인형 진동 모터를 완충된 26650 리튬이온 셀(약 4.2V)에 직접 연결하지 않았는가?
- [ ] 26650 배터리 셀에 직접 납땜하지 않고 규격 홀더 및 보호회로를 확인했는가?
