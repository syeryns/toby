#include "reactions.h"
#include "../config.h"

uint32_t Reactions::rnd() {  // 간단한 난수 (xorshift)
  uint32_t x = seedState;
  x ^= x << 13; x ^= x >> 17; x ^= x << 5;
  seedState = x;
  return x;
}
int Reactions::rndRange(int lo, int hi) { return hi <= lo ? lo : lo + (int)(rnd() % (uint32_t)(hi - lo)); }

void Reactions::begin(uint32_t now, uint32_t seed) {
  seedState = seed ? seed : 98765;
  wasStudying = false;
  (void)now;
}

void Reactions::scheduleCheer(uint32_t now) {
  uint32_t lo = CHEER_MIN_MIN * MINUTE_MS, hi = CHEER_MAX_MIN * MINUTE_MS;
  nextCheer = now + lo + rnd() % (hi - lo + 1);
}

// ---------------------------------------------------------------
// 공부 중 랜덤 응원: 응원 ^^ · 반짝 ★ · 하트 ♥ 중 하나 (같은 것 연달아 안 나오게)
// ---------------------------------------------------------------
Expression Reactions::cheerDue(uint32_t now, bool studying) {
  if (!studying) {
    wasStudying = false;
    return EXPR_COUNT;
  }
  if (!wasStudying) {  // 공부가 (다시) 시작되면 그때부터 15~30분 뒤로 예약
    wasStudying = true;
    scheduleCheer(now);
    return EXPR_COUNT;
  }
  if ((int32_t)(now - nextCheer) < 0) return EXPR_COUNT;

  // 부정 반응 뒤 2분 안이면 2분이 지날 때까지 미루기
  if (hadNeg && now - lastNegAt < CHEER_BLOCK_AFTER_NEG_MS) {
    nextCheer = lastNegAt + CHEER_BLOCK_AFTER_NEG_MS;
    return EXPR_COUNT;
  }

  static const Expression pool[] = {EXPR_CHEER, EXPR_SPARKLE, EXPR_HEART};
  Expression e;
  do { e = pool[rndRange(0, 3)]; } while (e == lastCheer);
  lastCheer = e;
  scheduleCheer(now);
  return e;
}

// ---------------------------------------------------------------
// 부정 반응 랜덤 풀
// ---------------------------------------------------------------
Expression Reactions::pickNegative(uint32_t now, uint32_t heldMs) {
  hadNeg = true;
  lastNegAt = now;

  // 4) 5% 레어 반응
  if (rndRange(0, 100) < NEG_RARE_PERCENT) {
    Expression e = rndRange(0, 2) ? EXPR_PEEK : EXPR_VANISH;
    if (e == lastNeg) e = (e == EXPR_PEEK) ? EXPR_VANISH : EXPR_PEEK;
    lastNeg = e;
    return e;
  }

  // 3) 오래 이어질수록 센 반응
  static const Expression tier1[] = {EXPR_GLARE, EXPR_SIGH};
  static const Expression tier2[] = {EXPR_FROWN, EXPR_HURT, EXPR_DIZZY};
  static const Expression tier3[] = {EXPR_SULK, EXPR_TEARY};
  const Expression *pool;
  int n;
  if (heldMs < NEG_TIER2_MS)      { pool = tier1; n = 2; }
  else if (heldMs < NEG_TIER3_MS) { pool = tier2; n = 3; }
  else                            { pool = tier3; n = 2; }

  // 2) 직전 반응은 빼고 뽑기
  Expression e;
  do { e = pool[rndRange(0, n)]; } while (e == lastNeg);
  lastNeg = e;
  return e;
}
