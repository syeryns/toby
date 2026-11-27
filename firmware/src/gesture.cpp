#include "gesture.h"
#include "../config.h"

const char *gestureName(Gesture g) {
  switch (g) {
    case G_TAP:        return "한 번 터치";
    case G_DOUBLE_TAP: return "두 번 터치";
    case G_LONG_PRESS: return "길게 누르기";
    default:           return "-";
  }
}

Gesture GestureDetector::update(uint32_t now, bool rawTouching) {
  // 1) 잡신호 거르기: 터치 칩 신호가 아주 잠깐 끊겨도 "뗐다"로 보지 않아요
  if (rawTouching) lastSeen = now;
  bool was = touching;
  touching = rawTouching || (was && now - lastSeen < TOUCH_RELEASE_MS);

  Gesture out = G_NONE;

  // 2) 손가락이 닿는 순간
  if (touching && !was) {
    if (waitingSecond && now - releaseTime <= DOUBLE_TAP_MS) {
      out = G_DOUBLE_TAP;  // 두 번째 터치 → 바로 두 번 터치
      waitingSecond = false;
      pressing = false;    // 이 누름은 더 세지 않아요 (뗄 때까지 무시)
    } else {
      pressing = true;
      pressStart = now;
      longFired = false;
    }
  }

  // 3) 누르고 있는 동안: 1초가 되는 순간 길게 누르기
  if (touching && pressing && !longFired && now - pressStart >= LONG_PRESS_MS) {
    out = G_LONG_PRESS;
    longFired = true;
  }

  // 4) 손가락을 뗀 순간: 짧게 눌렀으면 두 번째 터치를 기다리기 시작
  if (!touching && was) {
    if (pressing && !longFired) {
      waitingSecond = true;
      releaseTime = now;
    }
    pressing = false;
  }

  // 5) 두 번째 터치가 안 오면 한 번 터치로 확정
  if (waitingSecond && !touching && now - releaseTime > DOUBLE_TAP_MS) {
    waitingSecond = false;
    out = G_TAP;
  }

  return out;
}
