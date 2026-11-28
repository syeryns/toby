// 공부 기록 (플래시) + 새벽 3시 규칙
// PRD "데이터" 절: 세션 하나에 한 줄. 하루는 새벽 3시에 끝나고, 3시에 걸친 세션은 시작한 날.
// 파일을 직접 다루지 않고 Storage(아래)를 통해 읽고 써서, 컴퓨터에서도 시험할 수 있어요.
#pragma once
#include <stdint.h>
#include <stddef.h>

// 세션 기록 한 줄 (24바이트). 시각은 "한국 시간 기준 1970년부터 지난 초"
struct SessionRecord {
  uint32_t start;     // 시작 시각 (0이면 날짜 모름: 시간을 못 받았을 때)
  uint32_t end;       // 끝 시각
  uint32_t totalSec;  // 총 공부 (휴식·일시정지 빼고)
  uint32_t netSec;    // 순공 (총 공부 - 딴짓. v0.3 전에는 총 공부와 같음)
  uint8_t mode;       // 0 = 25/5, 1 = 50/10, 2 = 쭉 가기
  uint8_t pomodoros;  // 끝까지 마친 뽀모도로 수
  uint8_t phoneCount; // 폰 든 횟수 (v0.3)
  uint8_t eyeWarnings;// 눈 감음 경고 수 (v0.3)
  uint16_t seq;       // 그날 몇 번째 세션 (id 만들 때: 20261118-0942-01)
  uint16_t reserved;
};

// 저장 공간: 보드에서는 플래시(LittleFS), 컴퓨터 시험에서는 메모리
struct Storage {
  virtual size_t size(const char *path) = 0;                                  // 없으면 0
  virtual bool read(const char *path, void *buf, size_t len) = 0;              // 처음부터 len바이트
  virtual bool write(const char *path, const void *buf, size_t len) = 0;       // 덮어쓰기
  virtual bool append(const char *path, const void *buf, size_t len) = 0;      // 뒤에 붙이기
  virtual void remove(const char *path) = 0;
  virtual ~Storage() {}
};

// 한국 시간 초 → "기록용 날짜 번호" (1970-01-01부터 며칠째). 새벽 3시 전이면 전날
int32_t dayIndex(uint32_t localSec);

// 날짜 번호 → 2026-11-28 같은 연·월·일
void dayToDate(int32_t day, int &y, int &m, int &d);

// 오늘 누계 단계 0~4 (0 / ~2h / ~4h / ~6h / 6h+). PRD "얼굴 화면" 링 색
int ringStage(uint32_t todayMs, uint32_t hourMs);

class DayLog {
 public:
  explicit DayLog(Storage &st) : store(st) {}

  // 켤 때 바로: 전원이 꺼져 끝나지 못한 세션을 기록으로 마무리 (시간 없어도 돼요)
  void recover();
  // 시간을 받은 뒤 한 번: 최근 KEEP_DAYS일치만 남기고 정리
  void prune(int32_t today);

  // 진행 중인 세션을 1분마다 덮어써 두기 (전원이 꺼져도 남게)
  void checkpoint(const SessionRecord &r);
  // 세션이 끝나면 기록에 붙이고 진행 중 파일 지우기
  void finish(SessionRecord r);

  uint32_t netSecForDay(int32_t day);  // 그날 순공 합 (초)
  int countForDay(int32_t day);        // 그날 세션 수
  int count();                         // 전체 기록 수

 private:
  SessionRecord *loadAll(int &n);
  Storage &store;
};

static const char *const LOG_PATH = "/sessions.bin";
static const char *const CURRENT_PATH = "/current.bin";
