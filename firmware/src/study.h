// 공부 상태 기계: 대기 · 공부 중 · 일시정지 · 휴식
// PRD "v0.1 로봇 펌웨어 > 터치 제스처" 표를 그대로 옮겼어요.
// Arduino에 기대지 않는 순수 C++이라 컴퓨터에서도 시험할 수 있어요.
#pragma once
#include <stdint.h>

enum StudyState { ST_IDLE, ST_STUDY, ST_PAUSED, ST_REST };
enum StudyMode { MODE_25_5, MODE_50_10, MODE_FLOW, MODE_COUNT };  // FLOW = 쭉 가기

// 세션 하나 요약 (기록 저장용). 시각은 보드가 켜진 뒤 지난 밀리초(millis)
struct SessionSummary {
  uint32_t startMs, endMs;
  StudyMode mode;
  uint32_t studyMs;    // 총 공부 (휴식·일시정지 빼고)
  uint8_t pomodoros;   // 끝까지 마친 뽀모도로 공부 구간 수
};

const char *stateName(StudyState s);
const char *modeName(StudyMode m);

class Study {
 public:
  void begin(uint32_t now);

  // 제스처가 들어왔을 때
  void tap(uint32_t now);
  void doubleTap(uint32_t now);
  void longPress(uint32_t now);

  // 매 프레임: 시간이 다 됐는지 확인 (뽀모도로 공부 끝 → 휴식, 휴식 끝 → 다음 공부)
  void update(uint32_t now);

  StudyState state() const { return st; }
  StudyMode mode() const { return curMode; }        // 지금 세션의 모드
  StudyMode nextMode() const { return selMode; }    // 다음 세션에 쓸 모드
  bool waking(uint32_t now) const { return now < wakeUntil; }  // 깨우는 얼굴 보여 줄 때

  uint32_t todayStudyMs(uint32_t now) const;  // 오늘 누계 (휴식·일시정지 빼고)
  uint32_t blockStudyMs(uint32_t now) const;  // 이번 공부 구간에서 공부한 시간
  uint32_t restMs(uint32_t now) const;        // 이번 휴식에서 지난 시간
  uint32_t studyLenMs() const;                // 뽀모도로 공부 길이
  uint32_t restLenMs() const;                 // 뽀모도로 휴식 길이

  // ---- 기록 (5단계) ----
  bool inSession() const { return st != ST_IDLE; }
  SessionSummary current(uint32_t now) const;     // 진행 중인 세션 요약 (1분마다 저장용)
  bool takeEnded(SessionSummary &out);            // 방금 끝난 세션이 있으면 한 번만 꺼내 주기
  void addTodayBase(uint32_t ms) { todayAccum += ms; }  // 플래시에 있던 오늘 기록 더하기
  void newDay();  // 새벽 3시: 오늘 누계 0으로 (3시에 걸친 세션은 시작한 날 것)

  // 화면에 잠깐 띄울 글자 (없으면 nullptr). 남은 시간은 보이는 동안 실시간으로 줄어요
  const char *overlay(uint32_t now);
  // 얼굴 화면 둘레 링에 보여 줄 남은 비율 0~1 (뽀모도로 공부·일시정지·휴식 중. 아니면 -1)
  float ringFraction(uint32_t now) const;

 private:
  void startBlock(uint32_t now);   // 공부 구간 시작
  void startRest(uint32_t now);    // 휴식 시작
  void endSession(uint32_t now);
  void cycleMode(uint32_t now);
  // 화면에 띄울 것의 종류
  enum Overlay { OV_NONE, OV_TEXT, OV_TODAY, OV_STUDY_LEFT, OV_STUDY_DONE, OV_REST_LEFT, OV_REST_DONE };
  void show(Overlay kind, uint32_t now, uint32_t ms, const char *s = nullptr);
  void formatTime(uint32_t ms);

  StudyState st = ST_IDLE;
  StudyMode curMode = MODE_25_5;
  StudyMode selMode = MODE_25_5;

  uint32_t blockAccum = 0;  // 이번 공부 구간에서 (일시정지 전까지) 쌓인 시간
  uint32_t runStart = 0;    // 공부가 마지막으로 다시 시작된 시각
  uint32_t restStart = 0;
  uint32_t todayAccum = 0;  // 오늘 끝난 세션들의 합 (+ 플래시에서 읽은 오늘 기록)
  uint32_t sessionAccum = 0;  // 이번 세션에서 끝난 공부 구간들의 합
  uint32_t sessionStart = 0;
  uint8_t pomodoros = 0;
  bool countsToday = true;    // 이번 세션이 "오늘"에 들어가나 (3시를 넘기면 false)
  bool endedReady = false;
  SessionSummary ended = {};
  uint32_t wakeUntil = 0;

  Overlay ovKind = OV_NONE;
  char text[16] = {0};
  uint32_t textUntil = 0;
};
