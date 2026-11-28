#include "motion.h"
#include <math.h>
#include "../config.h"

void Motion::calibrate(float ax, float ay, float az) {
  float n = sqrtf(ax * ax + ay * ay + az * az);
  if (n < 0.5f) return;  // 이상한 값이면 무시
  rx = ax / n; ry = ay / n; rz = az / n;
  hasRef = true;
}

bool Motion::update(uint32_t now, float ax, float ay, float az) {
  float n = sqrtf(ax * ax + ay * ay + az * az);

  // 0) 평소 중력 방향: 지금 값을 천천히 따라가요 (흔들림은 걸러지고 기울기만 남아요)
  if (!hasPrev) { gx = ax; gy = ay; gz = az; hasPrev = true; }
  gx += GRAVITY_FOLLOW * (ax - gx);
  gy += GRAVITY_FOLLOW * (ay - gy);
  gz += GRAVITY_FOLLOW * (az - gz);

  // 1) 넘어짐: 평소 중력 방향과 "똑바른 방향" 사이 각도
  float gn = sqrtf(gx * gx + gy * gy + gz * gz);
  if (hasRef && gn > 0.3f) {
    float c = (gx * rx + gy * ry + gz * rz) / gn;
    if (c > 1) c = 1;
    if (c < -1) c = -1;
    tilt = acosf(c) * 180.0f / 3.14159265f;

    bool nowOver = tilt > FALL_DEG;
    bool nowUnder = tilt < UPRIGHT_DEG;
    if (nowOver && !over) overSince = now;
    if (nowUnder && !under) underSince = now;
    over = nowOver;
    under = nowUnder;

    if (!isFallen && over && now - overSince >= FALL_HOLD_MS) isFallen = true;
    if (isFallen && under && now - underSince >= UPRIGHT_HOLD_MS) isFallen = false;
  }

  // 2) 흔들기: 지금 값이 평소 중력 방향에서 SHAKE_G 넘게 확 벗어난 순간을 세기
  //    어느 방향으로 흔들든 잡히고, 천천히 기울이거나 한 번 툭 치는 건 안 잡혀요
  float dx = ax - gx, dy = ay - gy, dz = az - gz;
  float jolt = sqrtf(dx * dx + dy * dy + dz * dz);
  bool shake = false;
  if (jolt > SHAKE_G) {
    if (peakCount < 16) peaks[peakCount++] = now;
    else {
      for (int i = 1; i < 16; i++) peaks[i - 1] = peaks[i];
      peaks[15] = now;
    }
  }
  // 시간 창 밖의 오래된 기록 버리기
  int k = 0;
  for (int i = 0; i < peakCount; i++)
    if (now - peaks[i] <= SHAKE_WINDOW_MS) peaks[k++] = peaks[i];
  peakCount = k;

  bool cooled = !shookOnce || now - lastShake >= SHAKE_COOLDOWN_MS;
  if (peakCount >= SHAKE_PEAKS && cooled && !isFallen) {
    shake = true;
    shookOnce = true;
    lastShake = now;
    peakCount = 0;
  }
  return shake;
}
