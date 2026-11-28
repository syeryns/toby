// 반응 고르기: 공부 중 랜덤 응원 · 부정 반응 랜덤 풀 (PRD "표정과 반응")
// Arduino에 기대지 않는 순수 C++이라 컴퓨터에서도 시험할 수 있어요.
#pragma once
#include <stdint.h>
#include "eyes.h"

class Reactions {
 public:
  void begin(uint32_t now, uint32_t seed);

  // 매 프레임: 공부 중이면 15~30분마다 응원 표정을 돌려줘요. 아직 아니면 EXPR_COUNT
  Expression cheerDue(uint32_t now, bool studying);

  // 부정 반응 하나 뽑기 (v0.3 딴짓 신호에서 씀). heldMs = 딴짓이 이어진 시간
  //  규칙: 시간에 따라 세지기 · 직전과 같은 반응 빼기 · 5% 레어 · 뽑으면 2분간 응원 금지
  Expression pickNegative(uint32_t now, uint32_t heldMs);

 private:
  uint32_t rnd();
  int rndRange(int lo, int hi);  // lo 이상 hi 미만
  void scheduleCheer(uint32_t now);

  uint32_t seedState = 1;
  bool wasStudying = false;
  uint32_t nextCheer = 0;
  Expression lastCheer = EXPR_COUNT;
  Expression lastNeg = EXPR_COUNT;
  uint32_t lastNegAt = 0;
  bool hadNeg = false;
};
