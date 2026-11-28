// 토비 눈: 그리기 · 깜빡임 · 표정 전환
// 모양은 Figma "토비 캐릭터 시트 v3"의 표정 22개를 따르고,
// 움직임 방식(깜빡임·두리번·표정 섞기)은 RoboEyes(FluxGarage)를 참고해 새로 짰어요.
//
// 이 파일과 eyes.cpp는 Arduino에 기대지 않는 순수 C++이에요.
// 그래서 컴퓨터에서도 똑같이 돌려 미리보기 그림을 만들 수 있어요.
#pragma once
#include <stdint.h>

// 그림을 그릴 "종이". 보드에서는 TFT_eSPI 스프라이트, 컴퓨터에서는 이미지 파일이에요.
struct Canvas {
  virtual uint16_t get(int x, int y) = 0;
  virtual void set(int x, int y, uint16_t color) = 0;
  virtual void fill(uint16_t color) = 0;
  // 빠른 길: 240x240 그림 메모리를 직접 쓸 수 있으면 그 주소 (없으면 nullptr)
  // swapped = 메모리에 색을 바이트 순서 뒤집어 저장하는지 (TFT_eSPI 스프라이트가 그래요)
  virtual uint16_t *buffer() { return nullptr; }
  virtual bool swapped() { return false; }
  virtual ~Canvas() {}
};

// 표정 목록: Figma 표정 22개 순서 + PRD 레어 반응 2개
enum Expression {
  // 기본·상태
  EXPR_DEFAULT,    // 기본
  EXPR_BLINK,      // 깜빡임 (감은 순간 모양)
  EXPR_CLOSED,     // 눈 감기
  EXPR_NOD,        // 끄덕
  EXPR_PAUSED,     // 일시정지
  EXPR_FOCUS,      // 집중 (톱니)
  EXPR_SURPRISED,  // 놀람
  EXPR_SLEEPY,     // 졸림
  EXPR_YAWN,       // 하품
  EXPR_REST,       // 쉬는 중
  EXPR_WAKE,       // 깨우기
  // 응원·칭찬
  EXPR_CHEER,      // 응원
  EXPR_SPARKLE,    // 반짝
  EXPR_HEART,      // 하트
  // 부정 반응 풀
  EXPR_GLARE,      // 째려보기
  EXPR_FROWN,      // 찡그림
  EXPR_HURT,       // 서운함
  EXPR_SULK,       // 삐짐
  EXPR_SIGH,       // 한숨
  EXPR_TEARY,      // 울먹
  EXPR_DIZZY,      // 어지러움
  EXPR_WARNING,    // 딴짓 경고
  // 레어 (PRD)
  EXPR_PEEK,       // 폰 쪽 훔쳐보기
  EXPR_VANISH,     // 화면 밖으로 사라졌다 돌아오기
  EXPR_COUNT
};

const char *expressionName(Expression e);

// 알약 모양 눈을 정하는 숫자 묶음. 알약 눈끼리는 이 숫자를 조금씩 옮겨서 스르륵 바뀌어요.
struct Pill {
  float w, h;        // 너비, 높이
  float rTop, rBot;  // 위·아래 모서리 둥글기
  float spread;      // 가운데에서 각 눈 중심까지 거리
  float x, y;        // 두 눈을 함께 옮기는 거리 (시선)
  float cutIn;       // 안쪽 위를 비스듬히 깎는 깊이 → 째려보기
  float cutOut;      // 바깥쪽 위를 비스듬히 깎는 깊이 → 서운함·울먹
  float tilt;        // 두 눈 모두 왼쪽 위를 깎는 깊이 → 삐짐
  float flatTop;     // 위를 평평하게 잘라 내는 비율(0~1) → 졸림·한숨의 반달 눈
};

class Eyes {
 public:
  void begin(uint32_t now, uint32_t seed);

  // 계속 유지되는 표정으로 바꾸기
  void setExpression(Expression e, uint32_t now);
  // 잠깐(ms) 보여 주고 원래 표정으로 돌아가기
  void play(Expression e, uint32_t durationMs, uint32_t now);

  Expression current() const { return want; }

  // 시간 화면: 눈 대신 크게 띄울 글자 (숫자 0-9, ':', '/', 'h', 'm', ' ', '@'=∞). nullptr면 눈으로
  void setOverlay(const char *text);
  // 얼굴 화면 둘레 링: 채울 비율 (0~1, 음수면 링 없음)과 색 (0xRRGGBB, 오늘 누계 단계 색)
  void setRing(float fraction, uint32_t colorHex);

  // 매 프레임: 계산 → 그리기
  void update(uint32_t now);
  void draw(Canvas &c);

 private:
  uint32_t rnd();
  int rndRange(int lo, int hi);  // lo 이상 hi 미만
  void startChange(Expression e, uint32_t now);
  void scheduleBlink(uint32_t now, bool allowDouble);
  Pill pillTarget(Expression e, float t);

  Expression want = EXPR_DEFAULT;   // 보여 주려는 표정
  Expression shown = EXPR_DEFAULT;  // 지금 화면에 그려지는 표정
  Expression returnTo = EXPR_DEFAULT;
  uint32_t shownStart = 0;
  uint32_t playUntil = 0;
  uint32_t lastUpdate = 0;
  uint32_t nowMs = 0;

  Pill cur = {};  // 지금 그려지는 알약 모양

  // 기호 표정으로 바꿀 때 납작하게 감았다 뜨기
  int swapPhase = 0;  // 0 없음, 1 감는 중, 2 뜨는 중
  uint32_t swapStart = 0;
  float squash = 1;   // 1 = 보통, 0에 가까우면 납작

  // 깜빡임
  uint32_t nextBlink = 0, blinkStart = 0;
  bool blinking = false, secondBlink = false;
  float blinkAmt = 0;  // 0 = 뜬 눈, 1 = 감은 눈

  // 두리번
  uint32_t nextLook = 0;
  float lookX = 0, lookY = 0;

  uint32_t seedState = 1;
  char overlay[16] = {0};
  float ringFrac = -1;
};
