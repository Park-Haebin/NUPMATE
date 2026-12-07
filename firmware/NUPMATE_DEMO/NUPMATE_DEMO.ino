/*
 * NEUPMATE (넙메이트) - 발표 시연용 단축 타이밍 펌웨어
 * 보드: HG-ESP32-DEVKIT V4 (ESP32-WROOM-32E)
 * 특징:
 *  - 포옹(0.5초), 휴식(2.5초), 무입력 알림 시퀀스를 시연 환경에 맞게 단축
 *  - 모터 회로 검증 전까지 ENABLE_MOTORS는 false 유지
 */

#include <Arduino.h>
#include <DFRobotDFPlayerMini.h>

#define ENABLE_MOTORS false
#define ENABLE_SOUND  true

constexpr int PIN_DFPLAYER_RX = 16;
constexpr int PIN_DFPLAYER_TX = 17;
constexpr int PIN_FSR_1       = 25;
constexpr int PIN_FSR_2       = 26;
constexpr int PIN_FSR_3       = 27;
constexpr int PIN_CDS         = 34;
constexpr int PIN_GY61_X      = 32;
constexpr int PIN_GY61_Y      = 33;
constexpr int PIN_GY61_Z      = 35;
constexpr int PIN_MOTOR_PWM   = 18;

constexpr int FSR_TOUCH_THRESHOLD   = 800;
constexpr int ACCEL_MOVE_THRESHOLD  = 220;
constexpr int DFPLAYER_VOLUME       = 18;

// 시연 모드 타이밍 (ms)
constexpr unsigned long HUG_CONFIRM_MS        = 500;   // 0.5초
constexpr unsigned long REST_ENTER_MS         = 2500;  // 2.5초
constexpr unsigned long SOUND_COOLDOWN_MS     = 250;   // 250ms
constexpr unsigned long IDLE_PRE_ALERT_MS     = 7000;  // 부팅/무입력 후 7초 대기
constexpr unsigned long ALERT_1_DELAY_MS      = 5000;  // 이후 5초 뒤 0008
constexpr unsigned long ALERT_2_DELAY_MS      = 4000;  // 이후 4초 뒤 0011
constexpr unsigned long BGM_START_DELAY_MS    = 5000;  // 이후 5초 뒤 0009
constexpr unsigned long BGM_PLAY_DURATION_MS  = 12000; // 0009 약 12초 재생 후 0010 마무리

enum SoundTrack : uint16_t {
  TRACK_BOOT    = 1,
  TRACK_TOUCH   = 2,
  TRACK_HUG     = 4,
  TRACK_REST    = 6,
  TRACK_MOVE    = 7,
  TRACK_ALERT_1 = 8,
  TRACK_BGM     = 9,
  TRACK_ENDING  = 10,
  TRACK_ALERT_2 = 11
};

enum DollState {
  STATE_IDLE,
  STATE_ENGAGED,
  STATE_HUGGING,
  STATE_MOVING,
  STATE_RESTING
};

HardwareSerial dfSerial(2);
DFRobotDFPlayerMini player;
bool dfReady = false;

DollState currentState = STATE_IDLE;
unsigned long lastSoundTime = 0;
unsigned long lastInteractionTime = 0;
unsigned long hugStartTime = 0;
unsigned long stillStartTime = 0;
int prevAccelMag = 0;
int idleSequenceStep = 0;
unsigned long sequenceStepTimer = 0;

void playTrack(uint16_t track, bool force = false) {
  if (!ENABLE_SOUND || !dfReady) return;
  unsigned long now = millis();
  if (!force && (now - lastSoundTime < SOUND_COOLDOWN_MS)) return;

  player.playMp3Folder(track);
  lastSoundTime = now;
  Serial.printf("[DEMO SOUND] Play %04d.mp3\n", track);
}

void resetIdleSequence(unsigned long now) {
  idleSequenceStep = 0;
  sequenceStepTimer = now;
}

int readAccelMagnitude() {
  return (analogRead(PIN_GY61_X) + analogRead(PIN_GY61_Y) + analogRead(PIN_GY61_Z)) / 3;
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n=== NEUPMATE (DEMO Mode) Starting ===");

  pinMode(PIN_MOTOR_PWM, OUTPUT);
  digitalWrite(PIN_MOTOR_PWM, LOW);

  dfSerial.begin(9600, SERIAL_8N1, PIN_DFPLAYER_RX, PIN_DFPLAYER_TX);
  if (player.begin(dfSerial)) {
    dfReady = true;
    player.volume(DFPLAYER_VOLUME);
    Serial.println("[DFPlayer] Ready.");
  } else {
    Serial.println("[DFPlayer] Init failed.");
  }

  prevAccelMag = readAccelMagnitude();
  playTrack(TRACK_BOOT, true);
  lastInteractionTime = millis();
  resetIdleSequence(lastInteractionTime);
}

void loop() {
  unsigned long now = millis();

  int fsr1 = analogRead(PIN_FSR_1);
  int fsr2 = analogRead(PIN_FSR_2);
  int fsr3 = analogRead(PIN_FSR_3);
  int activeFsr = (fsr1 >= FSR_TOUCH_THRESHOLD) +
                  (fsr2 >= FSR_TOUCH_THRESHOLD) +
                  (fsr3 >= FSR_TOUCH_THRESHOLD);

  int accelMag = readAccelMagnitude();
  bool isMoving = abs(accelMag - prevAccelMag) >= ACCEL_MOVE_THRESHOLD;
  prevAccelMag = accelMag;

  // 사용자 상호작용 발생 시 무입력 시퀀스 즉시 취소
  if (activeFsr > 0 || isMoving) {
    lastInteractionTime = now;
    resetIdleSequence(now);
  }

  if (activeFsr >= 2) {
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
  } else if (activeFsr == 1) {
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

      // 시연 모드 무입력 알림 순서
      switch (idleSequenceStep) {
        case 0:
          if (now - lastInteractionTime >= IDLE_PRE_ALERT_MS) {
            idleSequenceStep = 1;
            sequenceStepTimer = now;
            Serial.println("[DEMO] Entered pre-alert wait stage.");
          }
          break;
        case 1:
          if (now - sequenceStepTimer >= ALERT_1_DELAY_MS) {
            playTrack(TRACK_ALERT_1, true);
            idleSequenceStep = 2;
            sequenceStepTimer = now;
          }
          break;
        case 2:
          if (now - sequenceStepTimer >= ALERT_2_DELAY_MS) {
            playTrack(TRACK_ALERT_2, true);
            idleSequenceStep = 3;
            sequenceStepTimer = now;
          }
          break;
        case 3:
          if (now - sequenceStepTimer >= BGM_START_DELAY_MS) {
            playTrack(TRACK_BGM, true);
            idleSequenceStep = 4;
            sequenceStepTimer = now;
          }
          break;
        case 4:
          if (now - sequenceStepTimer >= BGM_PLAY_DURATION_MS) {
            playTrack(TRACK_ENDING, true);
            idleSequenceStep = 5;
          }
          break;
        default:
          break;
      }
    }
  }

  delay(40);
}
