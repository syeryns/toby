// 토비 펌웨어 5단계: 테두리 링(오늘 누계 색) + 플래시 기록 + NTP 시간 + 새벽 3시 규칙
// 흐름: 터치 칩 → 제스처(gesture) → 상태 기계(study) ─┐
//       IMU → 움직임 판정(motion) · 랜덤 응원(reactions) ─┼→ 얼굴(eyes)
//       Wi-Fi 시간(clock) → 기록(daylog, 플래시) ─────────┘

#include <Arduino.h>
#include <Wire.h>
#include <TFT_eSPI.h>
#include "../config.h"
#include "eyes.h"
#include "gesture.h"
#include "study.h"
#include "motion.h"
#include "reactions.h"
#include "daylog.h"
#include "flashstore.h"
#include "clock.h"

TFT_eSPI tft;
TFT_eSprite frame(&tft);  // 보이지 않는 종이: 여기에 다 그린 뒤 한 번에 화면으로 보내요
Eyes eyes;
GestureDetector gestures;
Study study;
Motion motion;
Reactions reactions;
FlashStorage flash;
DayLog daylog(flash);
bool flashOk = false;
bool logReady = false;   // 시간을 받고 오늘 기록을 불러왔나
int32_t curDay = 0;      // 지금 "기록용 날짜" (새벽 3시 기준)
uint32_t lastCheckpoint = 0;

// eyes.cpp가 그림을 그릴 수 있게 스프라이트를 Canvas 모양으로 감싸기
struct SpriteCanvas : Canvas {
  TFT_eSprite &s;
  explicit SpriteCanvas(TFT_eSprite &spr) : s(spr) {}
  uint16_t get(int x, int y) override { return s.readPixel(x, y); }
  void set(int x, int y, uint16_t c) override { s.drawPixel(x, y, c); }
  void fill(uint16_t c) override { s.fillSprite(c); }
  uint16_t *buffer() override { return (uint16_t *)s.getPointer(); }
  bool swapped() override { return true; }  // 16비트 스프라이트는 색을 바이트 뒤집어 저장해요
};
SpriteCanvas canvas(frame);

// ---------------------------------------------------------------
// 터치 칩 CST816S (1단계에서 확인한 코드 그대로)
// ---------------------------------------------------------------
const uint8_t CST816S_ADDR = 0x15;

void touchBegin() {
  pinMode(TOUCH_RST, OUTPUT);
  digitalWrite(TOUCH_RST, LOW);
  delay(10);
  digitalWrite(TOUCH_RST, HIGH);
  delay(50);
  pinMode(TOUCH_INT, INPUT_PULLUP);
  Wire.begin(TOUCH_SDA, TOUCH_SCL);
}

bool touchRead() {
  Wire.beginTransmission(CST816S_ADDR);
  Wire.write(0x02);  // 손가락 개수
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(CST816S_ADDR, (uint8_t)1) != 1) return false;
  return Wire.read() > 0;
}

// ---------------------------------------------------------------
// IMU QMI8658: 보드 안 기울기·흔들림 센서 (터치 칩과 같은 I2C 선)
// ---------------------------------------------------------------
uint8_t imuAddr = 0;  // 0이면 못 찾음

void imuWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(imuAddr);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission();
}

bool imuBegin() {
  for (uint8_t addr : {0x6B, 0x6A}) {  // 보드에 따라 두 주소 중 하나
    Wire.beginTransmission(addr);
    Wire.write(0x00);  // WHO_AM_I
    if (Wire.endTransmission(false) != 0) continue;
    if (Wire.requestFrom(addr, (uint8_t)1) == 1 && Wire.read() == 0x05) {
      imuAddr = addr;
      imuWrite(0x02, 0x40);  // CTRL1: 여러 바이트를 이어서 읽기
      imuWrite(0x03, 0x16);  // CTRL2: 가속도 ±4g, 117Hz
      imuWrite(0x08, 0x01);  // CTRL7: 가속도 켜기
      delay(30);
      return true;
    }
  }
  return false;
}

// 가속도 읽기 (단위 g. 가만히 있으면 크기가 1)
bool imuRead(float &ax, float &ay, float &az) {
  if (!imuAddr) return false;
  Wire.beginTransmission(imuAddr);
  Wire.write(0x35);  // AX_L부터 6바이트
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(imuAddr, (uint8_t)6) != 6) return false;
  int16_t v[3];
  for (int i = 0; i < 3; i++) {
    uint8_t lo = Wire.read(), hi = Wire.read();
    v[i] = (int16_t)((hi << 8) | lo);
  }
  const float LSB_PER_G = 8192.0f;  // ±4g 범위
  ax = v[0] / LSB_PER_G; ay = v[1] / LSB_PER_G; az = v[2] / LSB_PER_G;
  return true;
}

// ---------------------------------------------------------------
// 센서 일꾼: 코어 0에서 1초에 SENSOR_HZ번 터치·IMU를 읽고 판정해요
// 그리기(코어 1)가 느려져도 센서는 일정하게 읽혀서 흔들기·터치를 놓치지 않아요.
// 판정 결과는 "우편함"(아래 변수들)에 넣어 두고, loop()가 꺼내 가요.
// ---------------------------------------------------------------
portMUX_TYPE mailLock = portMUX_INITIALIZER_UNLOCKED;  // 우편함을 동시에 만지지 않게 잠그는 자물쇠
Gesture mailGestures[8];
int mailGestureCount = 0;
bool mailShake = false;
bool mailFallen = false;
float mailTilt = 0;

void sensorTask(void *) {
  TickType_t last = xTaskGetTickCount();
  const TickType_t period = pdMS_TO_TICKS(1000 / SENSOR_HZ);
  while (true) {
    uint32_t now = millis();
    Gesture g = gestures.update(now, touchRead());
    float ax, ay, az;
    bool shook = false, haveImu = imuRead(ax, ay, az);
    if (haveImu) shook = motion.update(now, ax, ay, az);

    portENTER_CRITICAL(&mailLock);
    if (g != G_NONE && mailGestureCount < 8) mailGestures[mailGestureCount++] = g;
    if (shook) mailShake = true;
    if (haveImu) { mailFallen = motion.fallen(); mailTilt = motion.tiltDeg(); }
    portEXIT_CRITICAL(&mailLock);

    vTaskDelayUntil(&last, period);
  }
}

// ---------------------------------------------------------------
// 세션 요약 → 기록 한 줄 (시간을 받았으면 한국 시간, 아니면 0 = 날짜 모름)
// ---------------------------------------------------------------
SessionRecord toRecord(const SessionSummary &ss, uint32_t nowMs) {
  SessionRecord r = {};
  if (Clock::hasTime()) {
    uint32_t t = Clock::localSec();
    r.start = t - (nowMs - ss.startMs) / 1000;
    r.end = t - (nowMs - ss.endMs) / 1000;
  }
  r.totalSec = ss.studyMs / 1000;
  r.netSec = r.totalSec;  // 딴짓 감지는 v0.3 → 지금은 순공 = 총 공부
  r.mode = (uint8_t)ss.mode;
  r.pomodoros = ss.pomodoros;
  return r;
}

// 링 색: 오늘 누계 단계 (0 / ~2h / ~4h / ~6h / 6h+)
uint32_t stageColor(int stage) {
  static const uint32_t colors[5] = {RING_STAGE0_COLOR, RING_STAGE1_COLOR, RING_STAGE2_COLOR,
                                     RING_STAGE3_COLOR, RING_STAGE4_COLOR};
  return colors[stage < 0 ? 0 : (stage > 4 ? 4 : stage)];
}

// ---------------------------------------------------------------
// 상태 → 표정 (PRD "상황별 표정")
// ---------------------------------------------------------------
Expression stateFace(uint32_t now) {
  switch (study.state()) {
    case ST_STUDY:  return study.waking(now) ? EXPR_WAKE : EXPR_FOCUS;
    case ST_PAUSED: return EXPR_PAUSED;
    case ST_REST:   return EXPR_REST;
    default:        return EXPR_DEFAULT;
  }
}

void setup() {
  Serial.begin(115200);
  // USB 메시지 통로: 노트북 쪽 시리얼 모니터와 연결될 때까지 최대 2초 기다리기
  // (안 기다리면 켜자마자 보내는 메시지가 사라질 수 있어요. 모니터가 없어도 2초 뒤엔 그냥 시작)
  uint32_t waitStart = millis();
  while (!Serial && millis() - waitStart < 2000) delay(10);
  delay(100);
  Serial.println("[toby] 4단계: IMU 반응 + 랜덤 응원");
  if (FAST_TEST) Serial.println("[toby] ⚠ 빠른 시험 모드: 1분 = 1초");

  tft.init();
  tft.setRotation(SCREEN_ROTATION);
  tft.fillScreen(TFT_BLACK);

  // 16비트 색 = 240x240 그림 한 장에 약 115KB
  frame.setColorDepth(16);
  if (frame.createSprite(240, 240) == nullptr) {
    Serial.println("[toby] 오류: 그림 메모리를 못 잡았어요");
    while (true) delay(1000);
  }

  touchBegin();
  Wire.setClock(400000);  // I2C 빠르게 (터치 + IMU를 1초에 50번 읽어서)

  // IMU: 켤 때 방향에서 가장 가까운 센서 축을 "위"로 (조금 기울어도 괜찮지만, 눕힌 채 켜지는 말기)
  if (imuBegin()) {
    float sx = 0, sy = 0, sz = 0, ax, ay, az;
    int n = 0;
    for (int i = 0; i < 20; i++) {
      if (imuRead(ax, ay, az)) { sx += ax; sy += ay; sz += az; n++; }
      delay(10);
    }
    if (n > 0) motion.calibrate(sx / n, sy / n, sz / n);
    Serial.printf("[IMU] 찾음 (주소 0x%02X) · 위쪽 축: %s (지면에 수직 기준)\n", imuAddr, motion.upAxisName());
  } else {
    Serial.println("[IMU] ⚠ 못 찾음: 흔들기·넘어짐 반응 없이 돌아가요");
  }

  uint32_t now = millis();
  eyes.begin(now, esp_random());
  study.begin(now);
  reactions.begin(now, esp_random());

  // 기록: 플래시 준비 + 전원이 꺼져 못 끝낸 세션 마무리
  flashOk = flash.begin();
  if (flashOk) {
    daylog.recover();
    Serial.printf("[기록] 플래시 준비됨 (기록 %d개)\n", daylog.count());
  } else {
    Serial.println("[기록] ⚠ 플래시를 못 열었어요: 기록 없이 돌아가요");
  }
  Clock::begin();  // Wi-Fi로 시간 받기 시작 (기다리지 않고 바로 다음으로)

  // 센서 일꾼 시작 (코어 0). 이제부터 터치·IMU는 이 일꾼만 읽어요
  xTaskCreatePinnedToCore(sensorTask, "sensors", 4096, nullptr, 2, nullptr, 0);
  Serial.printf("[상태] %s · 모드 %s\n", stateName(study.state()), modeName(study.nextMode()));
}

Expression lastFace = EXPR_DEFAULT;
uint32_t frownUntil = 0;   // 흔들기 → 찡그림
uint32_t cheerUntil = 0;   // 랜덤 응원
Expression cheerFace = EXPR_CHEER;
bool wasFallen = false;
StudyState lastState = ST_IDLE;
uint32_t fpsStart = 0;
int frames = 0;
uint32_t drawUs = 0, pushUs = 0;  // 그리기·보내기에 걸린 시간 합 (느린 곳 찾기용)

void loop() {
  uint32_t now = millis();

  // 1) 우편함 꺼내기 (센서 일꾼이 넣어 둔 터치·흔들기·넘어짐)
  Gesture got[8];
  int gotCount;
  bool shook, fallen;
  float tilt;
  portENTER_CRITICAL(&mailLock);
  gotCount = mailGestureCount;
  for (int i = 0; i < gotCount; i++) got[i] = mailGestures[i];
  mailGestureCount = 0;
  shook = mailShake;
  mailShake = false;
  fallen = mailFallen;
  tilt = mailTilt;
  portEXIT_CRITICAL(&mailLock);

  // 2) 터치 제스처 → 상태 기계
  bool longPressed = false;
  for (int i = 0; i < gotCount; i++) {
    Gesture g = got[i];
    if (g == G_TAP) study.tap(now);
    else if (g == G_DOUBLE_TAP) study.doubleTap(now);
    else if (g == G_LONG_PRESS) { study.longPress(now); longPressed = true; }
    Serial.printf("[터치] %s\n", gestureName(g));
  }

  // 2-1) 시간 받기 진행 · 오늘 기록 불러오기 · 새벽 3시 확인
  Clock::update();
  if (!logReady && Clock::hasTime()) {
    curDay = dayIndex(Clock::localSec());
    if (flashOk) {
      daylog.prune(curDay);
      uint32_t baseSec = daylog.netSecForDay(curDay);
      study.addTodayBase(baseSec * 1000UL);
      int y, m, d;
      dayToDate(curDay, y, m, d);
      Serial.printf("[기록] 오늘(%d-%02d-%02d) 누계 %lu분 불러옴\n", y, m, d, (unsigned long)(baseSec / 60));
    }
    logReady = true;
  }
  if (logReady && dayIndex(Clock::localSec()) != curDay) {
    curDay = dayIndex(Clock::localSec());
    study.newDay();
    Serial.println("[하루] 새벽 3시 → 새 날: 오늘 누계 0, 링 0단계");
  }

  // 3) 시간 흐름 (뽀모도로 자동 전환)
  study.update(now);

  if (study.state() != lastState || longPressed) {
    lastState = study.state();
    Serial.printf("[상태] %s · 지금 모드 %s · 다음 모드 %s\n", stateName(study.state()),
                  modeName(study.mode()), modeName(study.nextMode()));
  }

  // 3-1) 기록 저장: 세션이 끝나면 한 줄, 공부 중엔 1분마다 진행 상황
  if (flashOk) {
    SessionSummary ss;
    if (study.takeEnded(ss)) {
      if (ss.studyMs >= 1000) {
        daylog.finish(toRecord(ss, now));
        Serial.printf("[기록] 세션 저장: 공부 %lu초, 뽀모도로 %d개%s\n", (unsigned long)(ss.studyMs / 1000),
                      ss.pomodoros, Clock::hasTime() ? "" : " (날짜 모름)");
      } else {
        flash.remove(CURRENT_PATH);  // 1초도 안 한 세션은 버리기
      }
    } else if (study.inSession() && now - lastCheckpoint >= CHECKPOINT_SEC * 1000UL) {
      daylog.checkpoint(toRecord(study.current(now), now));
      lastCheckpoint = now;
    }
  }

  // 4) IMU: 흔들기 · 넘어짐
  if (shook) {
    frownUntil = now + FROWN_MS;
    Serial.println("[IMU] 흔들기 → 찡그림");
  }
  if (fallen != wasFallen) {
    wasFallen = fallen;
    Serial.printf("[IMU] %s (기울기 %.0f도)\n", fallen ? "넘어짐 → 어지러움" : "세움 → 원래 얼굴", tilt);
  }

  // 5) 공부 중 랜덤 응원 (깨우는 얼굴일 땐 기다리기)
  bool studying = study.state() == ST_STUDY && !study.waking(now);
  Expression c = reactions.cheerDue(now, studying);
  if (c != EXPR_COUNT) {
    cheerFace = c;
    cheerUntil = now + CHEER_MS;
    Serial.printf("[응원] %s\n", expressionName(c));
  }
  if (!studying) cheerUntil = 0;

  // 6) 표정 고르기: 넘어짐 > 흔들기 > 응원 > 상태 표정
  Expression face = stateFace(now);
  if (fallen) face = EXPR_DIZZY;
  else if (now < frownUntil) face = EXPR_FROWN;
  else if (now < cheerUntil) face = cheerFace;
  if (face != lastFace) {
    eyes.setExpression(face, now);
    lastFace = face;
  }
  eyes.setOverlay(study.overlay(now));
  // 링: 길이 = 뽀모도로 남은 비율 (대기·쭉 가기는 꽉 찬 원), 색 = 오늘 누계 단계
  int stage = ringStage(study.todayStudyMs(now), 60 * MINUTE_MS);
  float frac = study.ringFraction(now);
  if (frac < 0) frac = stage == 0 ? 0 : 1;  // 대기·쭉 가기: 공부한 날이면 꽉 찬 원, 아직이면 바탕만
  eyes.setRing(frac, stageColor(stage));

  // 7) 그리기 → 화면으로 보내기 (각각 걸린 시간도 재요)
  eyes.update(now);
  uint32_t t0 = micros();
  eyes.draw(canvas);
  uint32_t t1 = micros();
  frame.pushSprite(0, 0);
  uint32_t t2 = micros();
  drawUs += t1 - t0;
  pushUs += t2 - t1;

  frames++;
  if (now - fpsStart >= FPS_PRINT_MS) {
    Serial.printf("[FPS] %d  (한 장당 그리기 %lums + 보내기 %lums)\n", (int)(frames * 1000UL / (now - fpsStart)),
                  (unsigned long)(drawUs / frames / 1000), (unsigned long)(pushUs / frames / 1000));
    frames = 0;
    drawUs = pushUs = 0;
    fpsStart = now;
  }
}
