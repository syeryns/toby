// 토비 펌웨어 1단계: 뼈대
// 하는 일: 화면 켜기 → 90도 회전 → 방향 확인 화면 → 누른 곳에 점 찍기
// (눈·타이머·상태는 2단계 이후에 붙여요)

#include <Arduino.h>
#include <Wire.h>
#include <TFT_eSPI.h>
#include "../config.h"

TFT_eSPI tft;

// ---------------------------------------------------------------
// 터치 칩 CST816S
// I2C라는 두 가닥 통신선(SDA, SCL)으로 "지금 손가락이 어디 있나"를 물어봐요.
// ---------------------------------------------------------------
const uint8_t CST816S_ADDR = 0x15;  // 터치 칩의 I2C 주소

void touchBegin() {
  // 터치 칩을 한 번 껐다 켜서(리셋) 깨끗한 상태로 시작
  pinMode(TOUCH_RST, OUTPUT);
  digitalWrite(TOUCH_RST, LOW);
  delay(10);
  digitalWrite(TOUCH_RST, HIGH);
  delay(50);

  pinMode(TOUCH_INT, INPUT_PULLUP);
  Wire.begin(TOUCH_SDA, TOUCH_SCL);
}

// 손가락이 닿아 있으면 true와 함께 원래(회전 전) 좌표를 돌려줘요.
bool touchRead(int &rawX, int &rawY) {
  Wire.beginTransmission(CST816S_ADDR);
  Wire.write(0x02);  // 0x02번부터 읽기: 손가락 개수, X, Y
  if (Wire.endTransmission(false) != 0) return false;  // 칩이 자는 중이면 대답 없음

  if (Wire.requestFrom(CST816S_ADDR, (uint8_t)5) != 5) return false;
  uint8_t fingers = Wire.read();
  uint8_t xh = Wire.read(), xl = Wire.read();
  uint8_t yh = Wire.read(), yl = Wire.read();
  if (fingers == 0) return false;

  rawX = ((xh & 0x0F) << 8) | xl;
  rawY = ((yh & 0x0F) << 8) | yl;
  return true;
}

// 화면을 돌렸으니 터치 좌표도 같은 각도로 돌려야 손가락 아래에 점이 찍혀요.
void rotateTouch(int rawX, int rawY, int &x, int &y) {
  const int W = 240, H = 240;
  switch (SCREEN_ROTATION) {
    case 1:  x = rawY;          y = W - 1 - rawX; break;
    case 2:  x = W - 1 - rawX;  y = H - 1 - rawY; break;
    case 3:  x = H - 1 - rawY;  y = rawX;         break;
    default: x = rawX;          y = rawY;         break;
  }
}

// ---------------------------------------------------------------
// 방향 확인 화면
// ---------------------------------------------------------------
void drawTestScreen() {
  tft.fillScreen(TFT_BLACK);

  // 원형 화면 테두리
  tft.drawCircle(120, 120, 118, TFT_WHITE);
  tft.drawCircle(120, 120, 117, TFT_WHITE);

  // 위쪽: 화살표 + TOP
  tft.fillTriangle(120, 14, 108, 34, 132, 34, TFT_CYAN);
  tft.setTextDatum(MC_DATUM);  // 글자를 가운데 정렬
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.drawString("TOP", 120, 50, 4);

  // 가운데 원
  tft.drawCircle(120, 120, 30, TFT_DARKGREY);

  // 아래 안내
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("touch me", 120, 185, 2);
  tft.drawString("rot " + String(SCREEN_ROTATION), 120, 205, 2);
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("[toby] 1단계 시작");

  tft.init();                       // 화면 켜기 (백라이트도 같이 켜짐)
  tft.setRotation(SCREEN_ROTATION); // 90도 회전
  drawTestScreen();

  touchBegin();
  Serial.println("[toby] 화면·터치 준비 완료. 화면을 눌러 보세요.");
}

unsigned long lastPrint = 0;

void loop() {
  int rawX, rawY;
  if (touchRead(rawX, rawY)) {
    int x, y;
    rotateTouch(rawX, rawY, x, y);
    tft.fillCircle(x, y, TOUCH_DOT_RADIUS, TFT_YELLOW);

    // 시리얼 모니터에 좌표 출력 (너무 많이 찍히지 않게 0.1초 간격)
    if (millis() - lastPrint > 100) {
      lastPrint = millis();
      Serial.printf("touch raw(%d,%d) -> screen(%d,%d)\n", rawX, rawY, x, y);
    }
  }
  delay(15);
}
