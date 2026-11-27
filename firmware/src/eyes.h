// 토비 눈: 그리기 · 깜빡임 · 표정 전환
// RoboEyes(FluxGarage)의 방식(둥근 사각형 눈 + 검은 눈꺼풀 도형)을 참고해 새로 짠 코드예요.
#pragma once
#include <TFT_eSPI.h>

// 표정 목록 (PRD "상황별 표정" 표의 v0.1 표정)
enum Expression {
  EXPR_DEFAULT,  // 평소·대기: 기본 눈 + 깜빡임 + 가끔 두리번
  EXPR_FOCUS,    // 공부 중: 집중하는 눈 (가늘게)
  EXPR_PAUSED,   // 일시정지: 멈춘 눈
  EXPR_REST,     // 휴식: 느긋한 눈
  EXPR_WAKE,     // 휴식 끝: 깨우는 얼굴
  EXPR_CHEER,    // 응원
  EXPR_NOD,      // 끄덕
  EXPR_GLARE,    // 부정: 째려보기
  EXPR_FROWN,    // 부정: 찡그림
  EXPR_HURT,     // 부정: 서운함
  EXPR_SULK,     // 부정: 삐짐 (고개 홱)
  EXPR_SIGH,     // 부정: 한숨
  EXPR_TEARY,    // 부정: 울먹
  EXPR_DIZZY,    // 부정·넘어짐: 어지러움
  EXPR_PEEK,     // 레어: 폰 쪽 훔쳐보기
  EXPR_VANISH,   // 레어: 화면 밖으로 사라졌다 돌아오기
  EXPR_COUNT
};

const char *expressionName(Expression e);

// 눈 모양을 정하는 숫자 묶음. 표정은 결국 이 숫자들의 조합이에요.
struct Face {
  float w, h, r;     // 눈 너비, 높이, 모서리 둥글기
  float x, y;        // 두 눈을 함께 옮기는 거리 (시선)
  float lidTop;      // 위 눈꺼풀이 평평하게 덮는 정도 (0~1)
  float lidOuter;    // 바깥쪽 위가 처지는 정도 (0~1) → 서운함·졸림
  float lidInner;    // 안쪽 위가 내려오는 정도 (0~1) → 화남·찡그림
  float lidBottom;   // 아래에서 둥글게 올라오는 정도 (0~1) → 웃는 초승달 눈
  float tear;        // 눈물 (0 = 없음, 1 = 있음)
};

class Eyes {
 public:
  void begin(unsigned long now);

  // 계속 유지되는 표정으로 바꾸기
  void setExpression(Expression e, unsigned long now);
  // 잠깐(ms) 보여 주고 원래 표정으로 돌아가기
  void play(Expression e, unsigned long durationMs, unsigned long now);

  Expression current() const { return expr; }
  bool isPlaying() const { return playUntil != 0; }

  // 매 프레임: 숫자 계산 → 그리기
  void update(unsigned long now);
  void draw(TFT_eSprite &spr);

 private:
  Face target(float t);       // 지금 표정이 이 순간 되고 싶은 모양
  float morphSpeed() const;   // 표정마다 바뀌는 속도
  bool blinkAllowed() const;
  void scheduleBlink(unsigned long now, bool allowDouble);
  void drawEye(TFT_eSprite &spr, bool left);

  Expression expr = EXPR_DEFAULT;
  Expression returnTo = EXPR_DEFAULT;
  unsigned long exprStart = 0;
  unsigned long playUntil = 0;  // 0이면 잠깐 표정이 아님
  unsigned long lastUpdate = 0;

  Face cur;  // 지금 화면에 그려지는 모양 (target 쪽으로 조금씩 따라감)

  // 깜빡임
  unsigned long nextBlink = 0;
  unsigned long blinkStart = 0;
  bool blinking = false;
  bool pendingDouble = false;
  float blinkScale = 1.0f;  // 1 = 뜬 눈, 0에 가까우면 감은 눈

  // 두리번
  unsigned long nextLook = 0;
  float lookX = 0, lookY = 0;

  float timeSec = 0;  // 눈물 애니메이션용
};
