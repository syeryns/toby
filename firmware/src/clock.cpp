#include "clock.h"
#include <Arduino.h>
#include <WiFi.h>
#include <time.h>
#include "../config.h"

// secrets.h가 없으면 예시 파일로 (Wi-Fi 없이 돌아가요)
#if __has_include("../secrets.h")
#include "../secrets.h"
#else
#include "../secrets.example.h"
#define TOBY_NO_SECRETS 1
#endif

namespace Clock {

enum Phase { IDLE, CONNECTING, SYNCING };
static Phase phase = IDLE;
static uint32_t phaseStart = 0;
static uint32_t nextTry = 0;
static bool gotTime = false;

bool hasWifiSecrets() {
#ifdef TOBY_NO_SECRETS
  return false;
#else
  return strlen(WIFI_SSID) > 0 && strncmp(WIFI_SSID, "여기에", strlen("여기에")) != 0;
#endif
}

static void wifiOff() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  phase = IDLE;
}

static void startTry() {
  if (!hasWifiSecrets()) return;
  Serial.println("[시간] Wi-Fi 연결 중...");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  phase = CONNECTING;
  phaseStart = millis();
}

void begin() {
  if (!hasWifiSecrets()) {
    Serial.println("[시간] ⚠ secrets.h에 Wi-Fi가 없어요: 시간 없이 돌아가요 (기록은 '날짜 모름')");
    return;
  }
  startTry();
}

bool hasTime() { return gotTime; }

uint32_t localSec() {
  time_t t = time(nullptr);
  return (uint32_t)(t + TIMEZONE_HOURS * 3600);
}

void update() {
  uint32_t now = millis();
  switch (phase) {
    case IDLE:
      if (nextTry && (int32_t)(now - nextTry) >= 0) {
        nextTry = 0;
        startTry();
      }
      break;
    case CONNECTING:
      if (WiFi.status() == WL_CONNECTED) {
        Serial.println("[시간] Wi-Fi 연결됨 → 인터넷 시계에 묻는 중");
        configTime(0, 0, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
        phase = SYNCING;
        phaseStart = now;
      } else if (now - phaseStart > WIFI_TIMEOUT_MS) {
        Serial.printf("[시간] ⚠ Wi-Fi에 못 붙었어요 (2.4GHz인지, 이름·비밀번호 확인). %d분 뒤 다시\n", WIFI_RETRY_MIN);
        wifiOff();
        nextTry = now + WIFI_RETRY_MIN * 60000UL;
      }
      break;
    case SYNCING:
      if (time(nullptr) > 1700000000) {  // 2023년 이후면 제대로 받은 시간
        gotTime = true;
        wifiOff();
        nextTry = now + TIME_RESYNC_HOURS * 3600000UL;
        uint32_t t = localSec();
        Serial.printf("[시간] 맞춤: %02u:%02u (Wi-Fi 끔)\n", (unsigned)(t / 3600 % 24), (unsigned)(t / 60 % 60));
      } else if (now - phaseStart > WIFI_TIMEOUT_MS) {
        Serial.printf("[시간] ⚠ 인터넷 시계 대답 없음. %d분 뒤 다시\n", WIFI_RETRY_MIN);
        wifiOff();
        nextTry = now + WIFI_RETRY_MIN * 60000UL;
      }
      break;
  }
}

}  // namespace Clock
