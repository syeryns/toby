#include "eyes.h"
#include <math.h>
#include "../config.h"

// ---------------------------------------------------------------
// 표정 이름 (시리얼 모니터 출력용)
// ---------------------------------------------------------------
const char *expressionName(Expression e) {
  switch (e) {
    case EXPR_DEFAULT: return "기본 (default)";
    case EXPR_FOCUS:   return "집중 (focus)";
    case EXPR_PAUSED:  return "멈춘 눈 (paused)";
    case EXPR_REST:    return "느긋한 눈 (rest)";
    case EXPR_WAKE:    return "깨우는 얼굴 (wake)";
    case EXPR_CHEER:   return "응원 (cheer)";
    case EXPR_NOD:     return "끄덕 (nod)";
    case EXPR_GLARE:   return "째려보기 (glare)";
    case EXPR_FROWN:   return "찡그림 (frown)";
    case EXPR_HURT:    return "서운함 (hurt)";
    case EXPR_SULK:    return "삐짐 (sulk)";
    case EXPR_SIGH:    return "한숨 (sigh)";
    case EXPR_TEARY:   return "울먹 (teary)";
    case EXPR_DIZZY:   return "어지러움 (dizzy)";
    case EXPR_PEEK:    return "훔쳐보기 (peek)";
    case EXPR_VANISH:  return "사라졌다 돌아오기 (vanish)";
    default:           return "?";
  }
}

// 기본 눈 모양에서 출발
static Face baseFace() {
  Face f = {};
  f.w = EYE_WIDTH;
  f.h = EYE_HEIGHT;
  f.r = EYE_RADIUS;
  return f;
}

// 0~1 사이로 자르기
static float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }

// ---------------------------------------------------------------
// 표정별 목표 모양. t = 이 표정이 시작된 뒤 지난 시간(초)
// ---------------------------------------------------------------
Face Eyes::target(float t) {
  Face f = baseFace();
  switch (expr) {
    case EXPR_DEFAULT:
      f.x = lookX;  // 두리번
      f.y = lookY;
      break;

    case EXPR_FOCUS:  // 가늘게 뜬 눈
      f.w = 60; f.h = 30; f.r = 10;
      break;

    case EXPR_PAUSED:  // 동그란 점 눈, 깜빡이지 않음
      f.w = 44; f.h = 44; f.r = 22;
      break;

    case EXPR_REST:  // 반쯤 내려온 눈꺼풀 + 천천히 좌우로
      f.w = 58; f.h = 60; f.r = 16;
      f.lidTop = 0.45f;
      f.x = 6 * sinf(t * 0.8f);
      break;

    case EXPR_WAKE:  // 크게 뜬 눈 + 통통 튀기
      f.w = 66; f.h = 78; f.r = 18;
      f.y = -8 * fabsf(sinf(t * 8));
      break;

    case EXPR_CHEER:  // 웃는 초승달 눈 + 통통
      f.w = 58; f.h = 58; f.r = 29;  // 위가 둥근 눈
      f.lidBottom = 0.55f;
      f.y = -5 * fabsf(sinf(t * 6));
      break;

    case EXPR_NOD:  // 1초에 두 번 위아래로
      f.y = 14 * sinf(t * 2 * PI * 2);
      break;

    case EXPR_GLARE:  // 옆으로 흘겨보기 (눈 내리깔고 안쪽 찌푸림)
      f.w = 58; f.h = 56;
      f.lidTop = 0.25f;
      f.lidInner = 0.7f;
      f.x = 26; f.y = 4;
      break;

    case EXPR_FROWN:  // 안쪽이 내려온 눈 (화남)
      f.h = 56;
      f.lidInner = 0.5f;
      break;

    case EXPR_HURT:  // 바깥쪽이 처진 눈 + 아래로
      f.h = 60;
      f.lidOuter = 0.5f;
      f.y = 8;
      break;

    case EXPR_SULK:  // 고개 홱 돌리기
      f.lidInner = 0.35f;
      f.lidTop = 0.1f;
      f.x = -44;
      break;

    case EXPR_SIGH: {  // 2.5초마다: 천천히 감기며 아래로 → 다시 뜨기
      float p = fmodf(t, 2.5f) / 2.0f;
      float v = p < 1 ? sinf(PI * p) : 0;
      f.lidTop = 0.7f * v;
      f.lidOuter = 0.2f;
      f.y = 10 * v;
      break;
    }

    case EXPR_TEARY:  // 처진 눈 + 떨림 + 눈물
      f.h = 66;
      f.lidOuter = 0.4f;
      f.x = 1.5f * sinf(t * 40);
      f.tear = 1;
      break;

    case EXPR_DIZZY:  // 작은 동그라미 눈이 빙글빙글
      f.w = 40; f.h = 40; f.r = 20;
      f.x = 14 * cosf(t * 6);
      f.y = 14 * sinf(t * 6);
      break;

    case EXPR_PEEK: {  // 3초마다: 오른쪽 아래(폰 쪽)를 슬쩍 → 가운데
      float p = fmodf(t, 3.0f);
      if (p < 1.2f) {
        f.x = 40; f.y = 16; f.lidTop = 0.35f;
      }
      break;
    }

    case EXPR_VANISH: {  // 4초마다: 오른쪽으로 나감 → 왼쪽에서 들어옴
      float p = fmodf(t, 4.0f);
      if (p < 2.0f)      f.x = 220;
      else if (p < 2.1f) f.x = -220;
      else               f.x = 0;
      break;
    }

    default:
      break;
  }
  return f;
}

float Eyes::morphSpeed() const {
  switch (expr) {
    case EXPR_SULK:   return MORPH_SPEED * 2.5f;  // 홱!
    case EXPR_VANISH: return MORPH_SPEED * 0.4f;  // 천천히 미끄러지기
    case EXPR_NOD:
    case EXPR_DIZZY:
    case EXPR_WAKE:
    case EXPR_CHEER:
    case EXPR_TEARY:  return MORPH_SPEED * 3.0f;  // 빠른 움직임은 잘 따라가게
    default:          return MORPH_SPEED;
  }
}

bool Eyes::blinkAllowed() const {
  return expr != EXPR_PAUSED && expr != EXPR_DIZZY && expr != EXPR_WAKE;
}

// ---------------------------------------------------------------
// 시작 · 표정 바꾸기
// ---------------------------------------------------------------
void Eyes::begin(unsigned long now) {
  cur = baseFace();
  lastUpdate = now;
  exprStart = now;
  randomSeed(esp_random());
  scheduleBlink(now, false);
  nextLook = now + random(LOOK_MIN_MS, LOOK_MAX_MS);
}

void Eyes::setExpression(Expression e, unsigned long now) {
  expr = e;
  exprStart = now;
  playUntil = 0;
}

void Eyes::play(Expression e, unsigned long durationMs, unsigned long now) {
  if (playUntil == 0) returnTo = expr;  // 잠깐 표정 전의 표정을 기억
  expr = e;
  exprStart = now;
  playUntil = now + durationMs;
}

void Eyes::scheduleBlink(unsigned long now, bool allowDouble) {
  if (allowDouble && random(100) < DOUBLE_BLINK_PERCENT) {
    nextBlink = now + 120;  // 바로 한 번 더
  } else {
    nextBlink = now + random(BLINK_MIN_MS, BLINK_MAX_MS);
  }
}

// ---------------------------------------------------------------
// 매 프레임 계산
// ---------------------------------------------------------------
void Eyes::update(unsigned long now) {
  float dt = (now - lastUpdate) / 1000.0f;
  lastUpdate = now;
  timeSec = now / 1000.0f;

  // 잠깐 표정이 끝났으면 원래 표정으로
  if (playUntil != 0 && now >= playUntil) {
    expr = returnTo;
    exprStart = now;
    playUntil = 0;
  }

  // 두리번: 기본 표정일 때만 가끔 시선 옮기기
  if (expr == EXPR_DEFAULT && now >= nextLook) {
    if (random(100) < LOOK_CENTER_PERCENT) {
      lookX = 0; lookY = 0;
    } else {
      lookX = random(-LOOK_RANGE_X, LOOK_RANGE_X + 1);
      lookY = random(-LOOK_RANGE_Y, LOOK_RANGE_Y + 1);
    }
    nextLook = now + random(LOOK_MIN_MS, LOOK_MAX_MS);
  }

  // 목표 모양 쪽으로 조금씩 따라가기 → 부드러운 전환의 비결
  Face tg = target((now - exprStart) / 1000.0f);
  float k = 1.0f - expf(-morphSpeed() * dt);

  // 화면 반대편으로 순간이동해야 하는 경우(사라졌다 돌아오기)는 바로 옮기기
  if (fabsf(tg.x - cur.x) > 300) cur.x = tg.x;

  cur.w += (tg.w - cur.w) * k;
  cur.h += (tg.h - cur.h) * k;
  cur.r += (tg.r - cur.r) * k;
  cur.x += (tg.x - cur.x) * k;
  cur.y += (tg.y - cur.y) * k;
  cur.lidTop += (tg.lidTop - cur.lidTop) * k;
  cur.lidOuter += (tg.lidOuter - cur.lidOuter) * k;
  cur.lidInner += (tg.lidInner - cur.lidInner) * k;
  cur.lidBottom += (tg.lidBottom - cur.lidBottom) * k;
  cur.tear = tg.tear;

  // 깜빡임: 정해 둔 시각이 되면 감았다 뜨기
  if (!blinking && blinkAllowed() && now >= nextBlink) {
    blinking = true;
    blinkStart = now;
  }
  if (blinking) {
    float p = (now - blinkStart) / (float)BLINK_DURATION_MS;
    if (p >= 1) {
      blinking = false;
      blinkScale = 1;
      // 방금 게 "두 번째 깜빡임"이었으면 연달아 또 하지 않기
      bool allowDouble = !pendingDouble;
      scheduleBlink(now, allowDouble);
      pendingDouble = allowDouble && (nextBlink - now < 200);
    } else {
      blinkScale = 1 - 0.92f * sinf(PI * p);  // 0→감기→뜨기
    }
  } else if (!blinkAllowed()) {
    blinkScale = 1;
    if (now >= nextBlink) scheduleBlink(now, false);
  }
}

// ---------------------------------------------------------------
// 그리기
// ---------------------------------------------------------------
void Eyes::drawEye(TFT_eSprite &spr, bool left) {
  float w = cur.w;
  float h = cur.h * blinkScale;
  if (h < 2) h = 2;

  float half = EYE_GAP / 2.0f + w / 2.0f;
  float cx = 120 + cur.x + (left ? -half : half);
  float cy = 120 + cur.y;
  int x0 = (int)(cx - w / 2);
  int y0 = (int)(cy - h / 2);
  int iw = (int)w, ih = (int)h;

  int r = (int)cur.r;
  if (r > ih / 2) r = ih / 2;
  if (r > iw / 2) r = iw / 2;

  // 1) 흰 눈
  spr.fillRoundRect(x0, y0, iw, ih, r, EYE_COLOR);

  // 바깥쪽·안쪽 x 좌표 (왼눈은 왼쪽이 바깥, 오른눈은 오른쪽이 바깥)
  int outerX = left ? x0 - 1 : x0 + iw;
  int innerX = left ? x0 + iw : x0 - 1;

  // 2) 검은 눈꺼풀로 덮어서 표정 만들기
  float lt = clamp01(cur.lidTop);
  if (lt > 0.01f) {
    spr.fillRect(x0 - 1, y0 - 1, iw + 2, (int)(ih * lt) + 1, BG_COLOR);
  }
  float lo = clamp01(cur.lidOuter);
  if (lo > 0.01f) {
    spr.fillTriangle(outerX, y0 - 1, innerX, y0 - 1, outerX, y0 + (int)(ih * lo), BG_COLOR);
  }
  float li = clamp01(cur.lidInner);
  if (li > 0.01f) {
    spr.fillTriangle(innerX, y0 - 1, outerX, y0 - 1, innerX, y0 + (int)(ih * li), BG_COLOR);
  }
  float lb = clamp01(cur.lidBottom);
  if (lb > 0.01f) {
    int ry = (int)(ih * 0.7f);
    int rx = (int)(w * 0.8f);
    int ecy = y0 + (int)(ih * (1 - lb)) + ry;
    spr.fillEllipse((int)cx, ecy, rx, ry, BG_COLOR);
  }

  // 3) 눈물 (왼눈 바깥쪽 아래에서 떨어짐)
  if (left && cur.tear > 0.5f) {
    float p = fmodf(timeSec, 1.2f) / 1.2f;
    int tx = x0 + 8;
    int ty = y0 + ih + 6 + (int)(p * 46);
    spr.fillCircle(tx, ty, 4, EYE_COLOR);
    spr.fillTriangle(tx - 4, ty, tx + 4, ty, tx, ty - 9, EYE_COLOR);
  }
}

void Eyes::draw(TFT_eSprite &spr) {
  spr.fillSprite(BG_COLOR);
  drawEye(spr, true);
  drawEye(spr, false);
}
