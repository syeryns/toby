#include "daylog.h"
#include "../config.h"

int32_t dayIndex(uint32_t localSec) {
  int64_t t = (int64_t)localSec - (DAY_START_HOUR * 3600 + DAY_START_MINUTE * 60);
  int64_t d = t / 86400;
  if (t < 0 && t % 86400) d--;
  return (int32_t)d;
}

// 날짜 번호 → 연월일 (Howard Hinnant의 civil_from_days)
void dayToDate(int32_t z, int &y, int &m, int &d) {
  z += 719468;
  int32_t era = (z >= 0 ? z : z - 146096) / 146097;
  uint32_t doe = (uint32_t)(z - era * 146097);
  uint32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  int32_t yy = (int32_t)yoe + era * 400;
  uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  uint32_t mp = (5 * doy + 2) / 153;
  d = (int)(doy - (153 * mp + 2) / 5 + 1);
  m = (int)(mp < 10 ? mp + 3 : mp - 9);
  y = (int)(yy + (m <= 2));
}

int ringStage(uint32_t todayMs, uint32_t hourMs) {
  if (todayMs == 0) return 0;
  uint32_t step = 2 * hourMs;            // 2시간마다 한 단계
  uint32_t s = 1 + (todayMs - 1) / step; // (0,2h] → 1, (2h,4h] → 2, ...
  return s > 4 ? 4 : (int)s;
}

// 기록 파일 전체 읽기 (60일 × 하루 몇 개라 수십 KB 이하). 다 쓰면 delete[] 해야 해요
SessionRecord *DayLog::loadAll(int &n) {
  n = count();
  if (n == 0) return nullptr;
  SessionRecord *all = new SessionRecord[n];
  if (!store.read(LOG_PATH, all, n * sizeof(SessionRecord))) { delete[] all; n = 0; return nullptr; }
  return all;
}

int DayLog::count() { return (int)(store.size(LOG_PATH) / sizeof(SessionRecord)); }

uint32_t DayLog::netSecForDay(int32_t day) {
  int n;
  SessionRecord *all = loadAll(n);
  uint32_t sum = 0;
  for (int i = 0; i < n; i++)
    if (all[i].start != 0 && dayIndex(all[i].start) == day) sum += all[i].netSec;
  delete[] all;
  return sum;
}

int DayLog::countForDay(int32_t day) {
  int n;
  SessionRecord *all = loadAll(n);
  int c = 0;
  for (int i = 0; i < n; i++)
    if (all[i].start != 0 && dayIndex(all[i].start) == day) c++;
  delete[] all;
  return c;
}

void DayLog::checkpoint(const SessionRecord &r) {
  store.write(CURRENT_PATH, &r, sizeof(r));
}

void DayLog::finish(SessionRecord r) {
  r.seq = (uint16_t)(r.start ? countForDay(dayIndex(r.start)) + 1 : 0);
  store.append(LOG_PATH, &r, sizeof(r));
  store.remove(CURRENT_PATH);
}

void DayLog::recover() {
  // 전원이 꺼져서 못 끝낸 세션: 마지막으로 저장된 데까지를 기록으로
  if (store.size(CURRENT_PATH) == sizeof(SessionRecord)) {
    SessionRecord r;
    if (store.read(CURRENT_PATH, &r, sizeof(r)) && r.totalSec > 0) finish(r);
    else store.remove(CURRENT_PATH);
  } else if (store.size(CURRENT_PATH) > 0) {
    store.remove(CURRENT_PATH);
  }
}

void DayLog::prune(int32_t today) {
  // 최근 KEEP_DAYS일치만 남기기 (날짜 모름 기록은 그대로 둬요)
  int n;
  SessionRecord *all = loadAll(n);
  int k = 0;
  for (int i = 0; i < n; i++)
    if (all[i].start == 0 || dayIndex(all[i].start) >= today - KEEP_DAYS) all[k++] = all[i];
  if (k != n) store.write(LOG_PATH, all, k * sizeof(SessionRecord));
  delete[] all;
}
