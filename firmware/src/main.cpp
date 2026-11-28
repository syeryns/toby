// 토비 펌웨어 3단계: 상태 기계 + 터치 제스처 + 타이머
// 흐름: 터치 칩 → 제스처 구분(gesture) → 상태 기계(study) → 얼굴(eyes)

#include <Arduino.h>
#include <Wire.h>
#include <TFT_eSPI.h>
#include "../config.h"
#include "eyes.h"
#include "gesture.h"
#include "study.h"

TFT_eSPI tft;
TFT_eSprite frame(&tft);  // 보이지 않는 종이: 여기에 다 그린 뒤 한 번에 화면으로 보내요
Eyes eyes;
GestureDetector gestures;
Study study;

// eyes.cpp가 그림을 그릴 수 있게 스프라이트를 Canvas 모양으로 감싸기
struct SpriteCanvas : Canvas {
  TFT_eSprite &s;
  explicit SpriteCanvas(TFT_eSprite &spr) : s(spr) {}
  uint16_t get(int x, int y) override { return s.readPixel(x, y); }
  void set(int x, int y, uint16_t c) override { s.drawPixel(x, y, c); }
  void fill(uint16_t c) override { s.fillSprite(c); }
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
// 상태 → 표정 (PRD "상황별 표정")
// ---------------------------------------------------------------
Expression faceFor(uint32_t now) {
  switch (study.state()) {
    case ST_STUDY:  return study.waking(now) ? EXPR_WAKE : EXPR_FOCUS;
    case ST_PAUSED: return EXPR_PAUSED;
    case ST_REST:   return EXPR_REST;
    default:        return EXPR_DEFAULT;
  }
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("[toby] 3단계: 상태 기계 + 터치 + 타이머");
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
  uint32_t now = millis();
  eyes.begin(now, esp_random());
  study.begin(now);
  Serial.printf("[상태] %s · 모드 %s\n", stateName(study.state()), modeName(study.nextMode()));
}

Expression lastFace = EXPR_DEFAULT;
StudyState lastState = ST_IDLE;
uint32_t fpsStart = 0;
int frames = 0;

void loop() {
  uint32_t now = millis();

  // 1) 터치 → 제스처
  Gesture g = gestures.update(now, touchRead());
  if (g != G_NONE) {
    if (g == G_TAP) study.tap(now);
    else if (g == G_DOUBLE_TAP) study.doubleTap(now);
    else if (g == G_LONG_PRESS) study.longPress(now);
    Serial.printf("[터치] %s\n", gestureName(g));
  }

  // 2) 시간 흐름 (뽀모도로 자동 전환)
  study.update(now);

  if (study.state() != lastState || g == G_LONG_PRESS) {
    lastState = study.state();
    Serial.printf("[상태] %s · 지금 모드 %s · 다음 모드 %s\n", stateName(study.state()),
                  modeName(study.mode()), modeName(study.nextMode()));
  }

  // 3) 상태에 맞는 표정과 글자
  Expression face = faceFor(now);
  if (face != lastFace) {
    eyes.setExpression(face, now);
    lastFace = face;
  }
  eyes.setOverlay(study.overlay(now));
  eyes.setRing(study.ringFraction(now));

  // 4) 그리기
  eyes.update(now);
  eyes.draw(canvas);
  frame.pushSprite(0, 0);

  frames++;
  if (now - fpsStart >= 1000) {
    Serial.printf("[FPS] %d\n", frames);
    frames = 0;
    fpsStart = now;
  }
}
