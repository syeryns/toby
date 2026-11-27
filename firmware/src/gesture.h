// 터치 제스처 구분: 한 번 터치 · 두 번 터치 · 길게 누르기
// 매 프레임 "지금 손가락이 닿아 있나"만 넣어 주면, 제스처가 확정되는 순간 알려 줘요.
// Arduino에 기대지 않는 순수 C++이라 컴퓨터에서도 시험할 수 있어요.
#pragma once
#include <stdint.h>

enum Gesture { G_NONE, G_TAP, G_DOUBLE_TAP, G_LONG_PRESS };

class GestureDetector {
 public:
  Gesture update(uint32_t now, bool rawTouching);

 private:
  bool touching = false;     // 잡신호를 걸러 낸 "닿아 있음"
  uint32_t lastSeen = 0;     // 마지막으로 손가락이 감지된 시각
  bool pressing = false;     // 지금 누르는 중이고, 이 누름을 제스처로 셀지
  uint32_t pressStart = 0;
  bool longFired = false;    // 이번 누름에서 길게 누르기를 이미 알렸나
  bool waitingSecond = false;  // 첫 터치를 뗐고 두 번째를 기다리는 중
  uint32_t releaseTime = 0;
};

const char *gestureName(Gesture g);
