// 시간 맞추기: Wi-Fi에 잠깐 붙어 인터넷 시계(NTP)로 시간을 받고, 받으면 Wi-Fi를 꺼요.
// 하루에 한 번 다시 맞추고, 못 받으면 몇 분 뒤 다시 시도해요. (기다리는 동안 토비는 그대로 돌아가요)
#pragma once
#include <stdint.h>

namespace Clock {
void begin();                  // 켤 때 한 번: 첫 시도 시작
void update();                 // 매 프레임: Wi-Fi 연결·시간 받기 진행
bool hasTime();                // 시간을 받았나
uint32_t localSec();           // 한국 시간 기준 1970년부터 지난 초 (hasTime일 때만 의미 있음)
bool hasWifiSecrets();         // secrets.h에 Wi-Fi 이름이 있나
}
