#include "study.h"
#include <stdio.h>
#include <string.h>
#include "../config.h"


const char *stateName(StudyState s) {
  switch (s) {
    case ST_IDLE:   return "대기";
    case ST_STUDY:  return "공부 중";
    case ST_PAUSED: return "일시정지";
    case ST_REST:   return "휴식";
  }
  return "?";
}

const char *modeName(StudyMode m) {
  switch (m) {
    case MODE_25_5:  return "25/5";
    case MODE_50_10: return "50/10";
    case MODE_FLOW:  return "쭉 가기";
    default:         return "?";
  }
}

// 화면용 모드 이름 ('@'는 화면에서 ∞ 기호로 그려져요)
static const char *modeLabel(StudyMode m) {
  switch (m) {
    case MODE_25_5:  return "25/5";
    case MODE_50_10: return "50/10";
    default:         return "@";
  }
}

void Study::begin(uint32_t now) {
  st = ST_IDLE;
  textUntil = 0;
  wakeUntil = 0;
  (void)now;
}

// ---------------------------------------------------------------
// 시간 계산
// ---------------------------------------------------------------
uint32_t Study::studyLenMs() const {
  return (curMode == MODE_50_10 ? POMO_B_STUDY_MIN : POMO_A_STUDY_MIN) * MINUTE_MS;
}
uint32_t Study::restLenMs() const {
  return (curMode == MODE_50_10 ? POMO_B_REST_MIN : POMO_A_REST_MIN) * MINUTE_MS;
}
uint32_t Study::blockStudyMs(uint32_t now) const {
  return blockAccum + (st == ST_STUDY ? now - runStart : 0);
}
uint32_t Study::todayStudyMs(uint32_t now) const {
  bool inBlock = st == ST_STUDY || st == ST_PAUSED;
  uint32_t session = st == ST_IDLE ? 0 : sessionAccum + (inBlock ? blockStudyMs(now) : 0);
  return todayAccum + (countsToday ? session : 0);
}

// ---------------------------------------------------------------
// 기록
// ---------------------------------------------------------------
SessionSummary Study::current(uint32_t now) const {
  SessionSummary s;
  bool inBlock = st == ST_STUDY || st == ST_PAUSED;
  s.startMs = sessionStart;
  s.endMs = now;
  s.mode = curMode;
  s.studyMs = sessionAccum + (inBlock ? blockStudyMs(now) : 0);
  s.pomodoros = pomodoros;
  return s;
}

bool Study::takeEnded(SessionSummary &out) {
  if (!endedReady) return false;
  out = ended;
  endedReady = false;
  return true;
}

void Study::newDay() {
  todayAccum = 0;
  if (st != ST_IDLE) countsToday = false;  // 지금 세션은 어제(시작한 날) 것
}
uint32_t Study::restMs(uint32_t now) const {
  return st == ST_REST ? now - restStart : 0;
}

// ---------------------------------------------------------------
// 화면에 잠깐 띄울 글자
// ---------------------------------------------------------------
void Study::show(Overlay kind, uint32_t now, uint32_t ms, const char *s) {
  ovKind = kind;
  textUntil = now + ms;
  if (s) {
    strncpy(text, s, sizeof(text) - 1);
    text[sizeof(text) - 1] = 0;
  }
}

// 밀리초 → "MM:SS" (빠른 시험 모드면 실제 분처럼 보이게 늘려서)
void Study::formatTime(uint32_t ms) {
  uint32_t sec = (uint32_t)((uint64_t)ms * 60000 / MINUTE_MS / 1000);
  snprintf(text, sizeof(text), "%02u:%02u", (unsigned)(sec / 60), (unsigned)(sec % 60));
}

static uint32_t left(uint32_t done, uint32_t len) { return done < len ? len - done : 0; }

const char *Study::overlay(uint32_t now) {
  if (ovKind == OV_NONE || now >= textUntil) return nullptr;
  switch (ovKind) {
    case OV_STUDY_LEFT: formatTime(left(blockStudyMs(now), studyLenMs())); break;
    case OV_STUDY_DONE: formatTime(blockStudyMs(now)); break;
    case OV_REST_LEFT:  formatTime(left(restMs(now), restLenMs())); break;
    case OV_REST_DONE:  formatTime(restMs(now)); break;
    case OV_TODAY: {  // 오늘 누계 → "2h 13m" (1시간 안 되면 "13m")
      uint32_t min = (uint32_t)((uint64_t)todayStudyMs(now) * 60000 / MINUTE_MS / 60000);
      if (min >= 60) snprintf(text, sizeof(text), "%uh %um", (unsigned)(min / 60), (unsigned)(min % 60));
      else           snprintf(text, sizeof(text), "%um", (unsigned)min);
      break;
    }
    default: break;  // OV_TEXT: 저장해 둔 글자 그대로
  }
  return text;
}

// 얼굴 화면 둘레 링: 뽀모도로의 이번 공부(또는 휴식)에서 남은 비율
float Study::ringFraction(uint32_t now) const {
  if (curMode == MODE_FLOW) return -1;  // 쭉 가기는 끝이 없어서 링 없음
  float f;
  if (st == ST_STUDY || st == ST_PAUSED) f = 1.0f - (float)blockStudyMs(now) / studyLenMs();
  else if (st == ST_REST)                f = 1.0f - (float)restMs(now) / restLenMs();
  else return -1;                        // 대기: 링 없음
  return f < 0 ? 0 : (f > 1 ? 1 : f);
}

// ---------------------------------------------------------------
// 상태 바꾸기
// ---------------------------------------------------------------
void Study::startBlock(uint32_t now) {
  st = ST_STUDY;
  blockAccum = 0;
  runStart = now;
  // 시작할 때 타이머 숫자 3초: 뽀모도로는 남은 시간, 쭉 가기는 0부터
  show(curMode == MODE_FLOW ? OV_STUDY_DONE : OV_STUDY_LEFT, now, START_TIMER_MS);
}

void Study::startRest(uint32_t now) {
  if (curMode != MODE_FLOW && blockStudyMs(now) >= studyLenMs()) pomodoros++;  // 끝까지 마친 뽀모도로
  sessionAccum += blockStudyMs(now);  // 끝난 공부 구간을 세션 합계에 넣기
  blockAccum = 0;
  st = ST_REST;
  restStart = now;
  textUntil = 0;  // 공부 시간 표시가 떠 있었다면 닫기
}

void Study::endSession(uint32_t now) {
  ended = current(now);  // 기록용 요약
  endedReady = true;
  if (countsToday) todayAccum += ended.studyMs;
  sessionAccum = 0;
  blockAccum = 0;
  st = ST_IDLE;
  wakeUntil = 0;
  textUntil = 0;  // 보이던 시간도 닫기
}

void Study::cycleMode(uint32_t now) {
  selMode = (StudyMode)((selMode + 1) % MODE_COUNT);
  if (st == ST_IDLE) curMode = selMode;  // 대기 중이면 바로, 공부 중이면 다음 세션부터
  show(OV_TEXT, now, MODE_NAME_MS, modeLabel(selMode));
}

// ---------------------------------------------------------------
// 제스처 (PRD 표)
// ---------------------------------------------------------------
void Study::tap(uint32_t now) {
  switch (st) {
    case ST_IDLE:  // 공부 시작 = 새 세션
      curMode = selMode;
      sessionStart = now;
      sessionAccum = 0;
      pomodoros = 0;
      countsToday = true;
      startBlock(now);
      break;
    case ST_STUDY:
      if (curMode == MODE_FLOW) {
        startRest(now);  // 쭉 가기: 휴식
      } else {
        blockAccum += now - runStart;  // 뽀모도로: 일시정지
        st = ST_PAUSED;
      }
      break;
    case ST_PAUSED:  // 공부 재개
      runStart = now;
      st = ST_STUDY;
      break;
    case ST_REST:
      if (curMode == MODE_FLOW) {  // 쭉 가기: 공부 재개 (새 공부 구간)
        st = ST_STUDY;
        blockAccum = 0;
        runStart = now;
        textUntil = 0;
      }
      // 뽀모도로 휴식 중 한 번 터치는 아무 일 없음
      break;
  }
}

void Study::doubleTap(uint32_t now) {
  switch (st) {
    case ST_IDLE:  // 오늘 누계
      show(OV_TODAY, now, INFO_SHOW_MS);
      break;
    case ST_STUDY:
    case ST_PAUSED:  // 남은 시간 (쭉 가기는 지난 시간)
      show(curMode == MODE_FLOW ? OV_STUDY_DONE : OV_STUDY_LEFT, now, INFO_SHOW_MS);
      break;
    case ST_REST:  // 남은 휴식 (쭉 가기는 쉰 시간)
      show(curMode == MODE_FLOW ? OV_REST_DONE : OV_REST_LEFT, now, INFO_SHOW_MS);
      break;
  }
}

void Study::longPress(uint32_t now) {
  switch (st) {
    case ST_IDLE:
    case ST_STUDY:  // 모드 변경
      cycleMode(now);
      break;
    case ST_PAUSED:  // 세션 끝내기
      endSession(now);
      break;
    case ST_REST:  // 쭉 가기: 세션 끝내기 (11/27 결정) / 뽀모도로: 아무 일 없음
      if (curMode == MODE_FLOW) endSession(now);
      break;
  }
}

// ---------------------------------------------------------------
// 시간 흐름: 뽀모도로 자동 전환
// ---------------------------------------------------------------
void Study::update(uint32_t now) {
  if (curMode == MODE_FLOW) return;  // 쭉 가기는 시간으로 바뀌지 않아요
  if (st == ST_STUDY && blockStudyMs(now) >= studyLenMs()) {
    startRest(now);
  } else if (st == ST_REST && restMs(now) >= restLenMs()) {
    startBlock(now);               // 다음 공부 자동 시작
    wakeUntil = now + WAKE_MS;     // 깨우는 얼굴 2초
  }
}
