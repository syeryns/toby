// 토비 펌웨어 2단계: 눈 그리기 + 깜빡임 + 표정 전환 (Figma 표정 시트 v3 기준)
// 시험용: 화면을 한 번 누를 때마다 다음 표정으로 넘어가요.
// (언제 어떤 표정을 보일지는 3·4단계에서 상태·센서와 연결해요)

#include <Arduino.h>
#include <Wire.h>
#include <TFT_eSPI.h>
#include "../config.h"
#include "eyes.h"

TFT_eSPI tft;
TFT_eSprite frame(&tft);  // 보이지 않는 종이: 여기에 다 그린 뒤 한 번에 화면으로 보내요
Eyes eyes;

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

bool touchRead(int &rawX, int &rawY) {
  Wire.beginTransmission(CST816S_ADDR);
  Wire.write(0x02);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(CST816S_ADDR, (uint8_t)5) != 5) return false;
  uint8_t fingers = Wire.read();
  uint8_t xh = Wire.read(), xl = Wire.read();
  uint8_t yh = Wire.read(), yl = Wire.read();
  if (fingers == 0) return false;
  rawX = ((xh & 0x0F) << 8) | xl;
  rawY = ((yh & 0x0F) << 8) | yl;
  return true;
}

// ---------------------------------------------------------------
// 시험용: 표정 차례로 보여 주기
// ---------------------------------------------------------------
Expression testExpr = EXPR_DEFAULT;

void showExpression(Expression e, unsigned long now) {
  switch (e) {
    case EXPR_WAKE:
      eyes.setExpression(EXPR_DEFAULT, now);
      eyes.play(e, WAKE_MS, now);
      Serial.printf("[표정] %s — %d초 뒤 기본으로\n", expressionName(e), WAKE_MS / 1000);
      break;
    case EXPR_CHEER:
      eyes.setExpression(EXPR_DEFAULT, now);
      eyes.play(e, CHEER_MS, now);
      Serial.printf("[표정] %s — %d초 뒤 기본으로\n", expressionName(e), CHEER_MS / 1000);
      break;
    case EXPR_NOD:
      eyes.setExpression(EXPR_DEFAULT, now);
      eyes.play(e, NOD_MS, now);
      Serial.printf("[표정] %s — %d초 뒤 기본으로\n", expressionName(e), NOD_MS / 1000);
      break;
    default:
      eyes.setExpression(e, now);
      Serial.printf("[표정] %s\n", expressionName(e));
      break;
  }
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("[toby] 2단계: 눈 시험");

  tft.init();
  tft.setRotation(SCREEN_ROTATION);
  tft.fillScreen(TFT_BLACK);

  // 16비트 색 = 240x240 그림 한 장에 약 115KB. 보라 발광의 부드러운 색 변화를 담으려면 필요해요.
  frame.setColorDepth(16);
  if (frame.createSprite(240, 240) == nullptr) {
    Serial.println("[toby] 오류: 그림 메모리를 못 잡았어요");
    while (true) delay(1000);
  }

  touchBegin();
  eyes.begin(millis(), esp_random());

  Serial.println("[toby] 화면을 한 번 누를 때마다 다음 표정이 나와요. 순서:");
  for (int i = 0; i < EXPR_COUNT; i++) {
    Serial.printf("  %2d. %s\n", i + 1, expressionName((Expression)i));
  }
  showExpression(testExpr, millis());
}

bool wasTouching = false;
unsigned long lastTap = 0;
unsigned long fpsStart = 0;
int frames = 0;

void loop() {
  unsigned long now = millis();

  // 터치: 손가락이 "닿는 순간"에만 한 번 넘기기
  int rx, ry;
  bool touching = touchRead(rx, ry);
  if (touching && !wasTouching && now - lastTap > 250) {
    lastTap = now;
    testExpr = (Expression)((testExpr + 1) % EXPR_COUNT);
    showExpression(testExpr, now);
  }
  wasTouching = touching;

  // 눈 계산 → 보이지 않는 종이에 그리기 → 화면으로 한 번에 보내기
  eyes.update(now);
  eyes.draw(canvas);
  frame.pushSprite(0, 0);

  // 1초마다 초당 프레임 수(FPS) 출력
  frames++;
  if (now - fpsStart >= 1000) {
    Serial.printf("[FPS] %d\n", frames);
    frames = 0;
    fpsStart = now;
  }
}
