// 움직임 판정: 넘어짐 · 흔들기
// IMU가 재는 가속도(단위 g, 가만히 있으면 중력 때문에 크기가 1)를 1초에 50번(SENSOR_HZ) 넣어 주면 판정해요.
// Arduino에 기대지 않는 순수 C++이라 컴퓨터에서도 시험할 수 있어요.
#pragma once
#include <stdint.h>

class Motion {
 public:
  // 켤 때 방향을 "똑바로"로 기억하기 (처음 몇 번 잰 값을 평균)
  void calibrate(float ax, float ay, float az);

  // 1초에 50번. 흔들기가 막 판정됐으면 true
  bool update(uint32_t now, float ax, float ay, float az);

  bool fallen() const { return isFallen; }
  float tiltDeg() const { return tilt; }  // 똑바른 방향에서 기운 각도

 private:
  float rx = 0, ry = 0, rz = 1;  // 똑바른 방향 (단위 벡터)
  bool hasRef = false;
  float tilt = 0;

  bool isFallen = false;
  uint32_t overSince = 0, underSince = 0;
  bool over = false, under = true;

  // 평소 중력 방향 (지금 값을 천천히 따라감)
  float gx = 0, gy = 0, gz = 1;
  bool hasPrev = false;

  // 흔들기: 평소 중력에서 확 벗어난 순간들의 시각
  uint32_t peaks[16] = {0};
  int peakCount = 0;
  uint32_t lastShake = 0;
  bool shookOnce = false;
};
