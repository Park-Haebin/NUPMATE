/*
 * NEUPMATE (넙메이트) - 일반 사용용 초기 통합 펌웨어
 * 보드: HG-ESP32-DEVKIT V4 (ESP32-WROOM-32E)
 * 주의:
 *  - 본 코드는 실제 인형 조립 후 센서(FSR, GY-61, CDS) 임계값 보정이 필요합니다.
 *  - 모터 및 MOSFET 회로 검증 전까지 ENABLE_MOTORS는 false로 유지합니다.
 */

#include <Arduino.h>
#include <DFRobotDFPlayerMini.h>

// ==========================================
// 1. 안전 및 모드 설정
// ==========================================
#define ENABLE_MOTORS false      // 회로 검증 전까지 반드시 false 유지
#define ENABLE_SOUND  true       // 사운드 출력 허용 여부

// ==========================================
// 2. 핀 배치 정의 (ESP32-WROOM-32E)
// ==========================================
constexpr int PIN_DFPLAYER_RX = 16; // DFPlayer TX 연결
constexpr int PIN_DFPLAYER_TX = 17; // 1kΩ 저항 거쳐 DFPlayer RX 연결

constexpr int PIN_FSR_1       = 25;
constexpr int PIN_FSR_2       = 26;
constexpr int PIN_FSR_3       = 27;

constexpr int PIN_CDS         = 34; // 입력 전용 핀
constexpr int PIN_GY61_X      = 32;
constexpr int PIN_GY61_Y      = 33;
constexpr int PIN_GY61_Z      = 35; // 입력 전용 핀

constexpr int PIN_MOTOR_PWM   = 18; // MOSFET 제어 입력 (설계용)

// ==========================================
// 3. 센서 임계값 (실제 인형 조립 후 보정 필요)
// ==========================================
constexpr int FSR_TOUCH_THRESHOLD   = 800;   // 가벼운 접촉 판정 ADC 기준
constexpr int ACCEL_MOVE_THRESHOLD  = 220;   // 가속도 변화량 움직임 판정 기준
constexpr int DFPLAYER_VOLUME       = 15;    // 0 ~ 30

// ==========================================
// 4. 일반 모드 타이밍 설정 (ms)
// ==========================================
constexpr unsigned long HUG_CONFIRM_MS       = 1800;     // 1.8초 이상 2개 이상 FSR 감지
constexpr unsigned long REST_ENTER_MS        = 35000;    // 약 35초 정지 시 휴식 진입
constexpr unsigned long SOUND_COOLDOWN_MS    = 2500;     // 사운드 최소 간격 2.5초
constexpr unsigned long ALERT_1_WAIT_MS      = 300000;   // 5분
constexpr unsigned long ALERT_2_INTERVAL_MS  = 180000;   // 3분
constexpr unsigned long AMBIENT_WAIT_MS      = 300000;   // 5분

// ==========================================
// 5. 사운드 트랙 번호 (microSD/mp3/0001.mp3 ~ 0012.mp3)
// ==========================================
enum SoundTrack : uint16_t {
  TRACK_BOOT       = 1,   // 0001.mp3: 부팅
  TRACK_TOUCH      = 2,   // 0002.mp3: 가벼운 접촉
  TRACK_CANDIDATE1 = 3,   // 0003.mp3: 추가 후보
  TRACK_HUG        = 4,   // 0004.mp3: 포옹
  TRACK_CANDIDATE2 = 5,   // 0005.mp3: 추가 후보
  TRACK_REST       = 6,   // 0006.mp3: 휴식
  TRACK_MOVE       = 7,   // 0007.mp3: 움직임
  TRACK_ALERT_1    = 8,   // 0008.mp3: 첫 번째 알림
  TRACK_BGM        = 9,   // 0009.mp3: 연속 음악
  TRACK_ENDING     = 10,  // 0010.mp3: 마무리 종지
  TRACK_ALERT_2    = 11,  // 0011.mp3: 두 번째 알림
  TRACK_CANDIDATE3 = 12   // 0012.mp3: 추가 후보
};

// ==========================================
// 6. 상태 머신 정의
// ==========================================
enum DollState {
  STATE_BOOT,
  STATE_IDLE,
  STATE_ENGAGED,
  STATE_HUGGING,
  STATE_MOVING,
  STATE_RESTING
};

HardwareSerial dfSerial(2);
DFRobotDFPlayerMini player;
bool dfReady = false;

DollState currentState = STATE_BOOT;
unsigned long lastSoundTime = 0;
unsigned long lastInteractionTime = 0;
unsigned long hugStartTime = 0;
unsigned long stillStartTime = 0;
int prevAccelMag = 0;

void playTrack(uint16_t track, bool force = false) {
  if (!ENABLE_SOUND || !dfReady) return;
  unsigned long now = millis();
  if (!force && (now - lastSoundTime < SOUND_COOLDOWN_MS)) return;

  player.playMp3Folder(track);
  lastSoundTime = now;
  Serial.printf("[SOUND] Play track %04d.mp3\n", track);
}

void setMotorOutput(uint8_t duty) {
#if ENABLE_MOTORS
  analogWrite(PIN_MOTOR_PWM, duty);
#else
  (void)duty;
  digitalWrite(PIN_MOTOR_PWM, LOW);
#endif
}

int readAccelMagnitude() {
  int x = analogRead(PIN_GY61_X);
  int y = analogRead(PIN_GY61_Y);
  int z = analogRead(PIN_GY61_Z);
  return (x + y + z) / 3;
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n=== NEUPMATE (Integrated Mode) Starting ===");

  pinMode(PIN_MOTOR_PWM, OUTPUT);
  digitalWrite(PIN_MOTOR_PWM, LOW); // 안전을 위해 초기 LOW 고정

  dfSerial.begin(9600, SERIAL_8N1, PIN_DFPLAYER_RX, PIN_DFPLAYER_TX);
  if (player.begin(dfSerial)) {
    dfReady = true;
    player.volume(DFPLAYER_VOLUME);
    Serial.println("[DFPlayer] Ready.");
  } else {
    Serial.println("[DFPlayer] Init failed. Check wiring and FAT32 microSD.");
  }

  prevAccelMag = readAccelMagnitude();
  playTrack(TRACK_BOOT, true);
  lastInteractionTime = millis();
  currentState = STATE_IDLE;
}

void loop() {
  unsigned long now = millis();

  int fsr1 = analogRead(PIN_FSR_1);
  int fsr2 = analogRead(PIN_FSR_2);
  int fsr3 = analogRead(PIN_FSR_3);
  int cds  = analogRead(PIN_CDS);

  int activeFsrCount = 0;
  if (fsr1 >= FSR_TOUCH_THRESHOLD) activeFsrCount++;
  if (fsr2 >= FSR_TOUCH_THRESHOLD) activeFsrCount++;
  if (fsr3 >= FSR_TOUCH_THRESHOLD) activeFsrCount++;

  int accelMag = readAccelMagnitude();
  int accelDelta = abs(accelMag - prevAccelMag);
  prevAccelMag = accelMag;
  bool isMoving = (accelDelta >= ACCEL_MOVE_THRESHOLD);

  // 상호작용 감지 시 타이머 갱신
  if (activeFsrCount > 0 || isMoving) {
    lastInteractionTime = now;
  }

  // 상태 전환 로직
  if (activeFsrCount >= 2) {
    if (hugStartTime == 0) hugStartTime = now;

    if (isMoving) {
      stillStartTime = 0;
      if (currentState != STATE_MOVING) {
        currentState = STATE_MOVING;
        playTrack(TRACK_MOVE);
      }
    } else {
      if (stillStartTime == 0) stillStartTime = now;

      if ((now - stillStartTime) >= REST_ENTER_MS) {
        if (currentState != STATE_RESTING) {
          currentState = STATE_RESTING;
          playTrack(TRACK_REST);
        }
      } else if ((now - hugStartTime) >= HUG_CONFIRM_MS) {
        if (currentState != STATE_HUGGING && currentState != STATE_RESTING) {
          currentState = STATE_HUGGING;
          playTrack(TRACK_HUG);
        }
      }
    }
  } else if (activeFsrCount == 1) {
    hugStartTime = 0;
    if (isMoving) {
      stillStartTime = 0;
      if (currentState != STATE_MOVING) {
        currentState = STATE_MOVING;
        playTrack(TRACK_MOVE);
      }
    } else {
      if (stillStartTime == 0) stillStartTime = now;
      if ((now - stillStartTime) >= REST_ENTER_MS) {
        if (currentState != STATE_RESTING) {
          currentState = STATE_RESTING;
          playTrack(TRACK_REST);
        }
      } else if (currentState == STATE_IDLE) {
        currentState = STATE_ENGAGED;
        playTrack(TRACK_TOUCH);
      }
    }
  } else {
    hugStartTime = 0;
    stillStartTime = 0;
    if (isMoving) {
      if (currentState != STATE_MOVING) {
        currentState = STATE_MOVING;
        playTrack(TRACK_MOVE);
      }
    } else {
      currentState = STATE_IDLE;
    }
  }

  setMotorOutput(0);
  (void)cds; // 추후 밝기 기반 상태 보정에 활용
  delay(50);
}
