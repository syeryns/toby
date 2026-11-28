// 토비 눈 그리기
//
// 그리는 원리 (거리장 방식)
//   화면의 점 하나하나에 대해 "가장 가까운 눈 테두리까지 몇 픽셀인가(d)"를 계산해요.
//   d < 0  → 눈 안쪽: 눈 색
//   d ≈ 0  → 테두리: 눈 색과 바탕을 반씩 섞어 매끈하게 (계단 현상 없음)
//   0 < d < 발광 거리 → 바깥: 보라 빛을 점점 옅게 → 은은한 발광
//   이 방식이면 알약·톱니·별·하트·소용돌이 같은 모양을 모두 같은 규칙으로 그릴 수 있어요.

#include "eyes.h"
#include <math.h>
#include <initializer_list>
#include "../config.h"

#ifndef PI
#define PI 3.14159265358979f
#endif

// ---------------------------------------------------------------
// 색 도우미
// ---------------------------------------------------------------
static uint16_t rgb565(uint32_t hex) {
  return (uint16_t)(((hex >> 8) & 0xF800) | ((hex >> 5) & 0x07E0) | ((hex >> 3) & 0x001F));
}

// a(0~255)만큼 fg를 bg 위에 섞기
static uint16_t blend(uint8_t a, uint16_t fg, uint16_t bg) {
  uint32_t r1 = fg >> 11, g1 = (fg >> 5) & 63, b1 = fg & 31;
  uint32_t r0 = bg >> 11, g0 = (bg >> 5) & 63, b0 = bg & 31;
  uint32_t r = (r1 * a + r0 * (255 - a)) / 255;
  uint32_t g = (g1 * a + g0 * (255 - a)) / 255;
  uint32_t b = (b1 * a + b0 * (255 - a)) / 255;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }

// ---------------------------------------------------------------
// 기본 도형 (Prim)과 그 거리 계산
// ---------------------------------------------------------------
enum PrimType { P_PILL, P_SEG, P_CIRCLE, P_RING, P_ARC, P_ELLIPSE, P_STAR, P_HEART, P_GEAR, P_SPIRAL };

struct Prim {
  uint8_t type;
  float p[8];
  float x0, y0, x1, y1;  // 이 도형이 차지하는 대략의 네모 범위
};

// 알약: 중심(cx,cy) 반너비 hw 반높이 hh, 위/아래 둥글기, 위쪽 비스듬한 자르기(왼쪽 깊이 dL, 오른쪽 깊이 dR)
static float sdPill(float px, float py, const float *p) {
  float cx = p[0], cy = p[1], hw = p[2], hh = p[3];
  float x = fabsf(px - cx), y = py - cy;
  float r = y > 0 ? p[5] : p[4];
  float qx = x - hw + r, qy = fabsf(y) - hh + r;
  float d = fminf(fmaxf(qx, qy), 0.0f) + sqrtf(fmaxf(qx, 0) * fmaxf(qx, 0) + fmaxf(qy, 0) * fmaxf(qy, 0)) - r;
  float dL = p[6], dR = p[7];
  if (dL > 0.01f || dR > 0.01f) {
    float ax = cx - hw, ay = cy - hh + dL;
    float tx = 2 * hw, ty = dR - dL;
    float len = sqrtf(tx * tx + ty * ty);
    float nx = -ty / len, ny = tx / len;  // 아래쪽(남기는 쪽)을 향하는 방향
    float plane = -((px - ax) * nx + (py - ay) * ny);
    d = fmaxf(d, plane);
  }
  return d;
}

static float sdSeg(float px, float py, const float *p) {
  float ax = p[0], ay = p[1], bx = p[2], by = p[3];
  float pax = px - ax, pay = py - ay, bax = bx - ax, bay = by - ay;
  float h = clampf((pax * bax + pay * bay) / (bax * bax + bay * bay + 1e-6f), 0, 1);
  float dx = pax - bax * h, dy = pay - bay * h;
  return sqrtf(dx * dx + dy * dy) - p[4];
}

static float sdArc(float px, float py, const float *p) {
  // 중심 (cx,cy), 반지름 R, 두께의 반 half, 가운데 방향 dir, 벌어진 각의 반 ap
  float dx = px - p[0], dy = py - p[1];
  float rho = sqrtf(dx * dx + dy * dy);
  float band = fabsf(rho - p[2]) - p[3];
  if (band > 12) return band;  // 고리에서 멀면 각도 계산 생략 (빠르게)
  float phi = atan2f(dy, dx) - p[4];
  while (phi > PI) phi -= 2 * PI;
  while (phi < -PI) phi += 2 * PI;
  if (fabsf(phi) <= p[5]) {
    return band;
  }
  float ea = p[4] + (phi > 0 ? p[5] : -p[5]);
  float ex = p[0] + p[2] * cosf(ea), ey = p[1] + p[2] * sinf(ea);
  return sqrtf((px - ex) * (px - ex) + (py - ey) * (py - ey)) - p[3];
}

static float sdStar(float px, float py, const float *p) {
  // 별 (Inigo Quilez의 별 거리 공식). 화면은 y가 아래로 커져서 뒤집어 계산
  float x = px - p[0], y = -(py - p[1]);
  float rot = p[4];
  float cr = cosf(rot), sr = sinf(rot);
  float rx = x * cr - y * sr, ry = x * sr + y * cr;
  const int n = 5;
  float r = p[2], m = p[3];
  float an = PI / n, en = PI / m;
  float acx = cosf(an), acy = sinf(an), ecx = cosf(en), ecy = sinf(en);
  float bn = fmodf(atan2f(rx, ry) + 2 * PI * 4, 2 * an) - an;
  float l = sqrtf(rx * rx + ry * ry);
  float qx = l * cosf(bn), qy = l * fabsf(sinf(bn));
  qx -= r * acx; qy -= r * acy;
  float k = clampf(-(qx * ecx + qy * ecy), 0, r * acy / ecy);
  qx += ecx * k; qy += ecy * k;
  float d = sqrtf(qx * qx + qy * qy) * (qx > 0 ? 1 : -1);
  return d - 1.0f;  // 모서리 살짝 둥글게
}

static float sdHeart(float px, float py, const float *p) {
  // 하트 (Inigo Quilez의 하트 거리 공식), 크기 S
  float S = p[2];
  float x = fabsf((px - p[0]) / S), y = -(py - p[1]) / S + 0.55f;
  float d;
  if (y + x > 1.0f) {
    float dx = x - 0.25f, dy = y - 0.75f;
    d = sqrtf(dx * dx + dy * dy) - 0.35355f;
  } else {
    float a1 = x * x + (y - 1) * (y - 1);
    float m = 0.5f * fmaxf(x + y, 0);
    float a2 = (x - m) * (x - m) + (y - m) * (y - m);
    d = sqrtf(fminf(a1, a2)) * (x - y > 0 ? 1 : -1);
  }
  return d * S;
}

static float sdGear(float px, float py, const float *p) {
  // 톱니바퀴: 몸통 반지름 Rb, 톱니 높이 T, 톱니 수 n, 가운데 구멍 hole, 회전 rot
  float dx = px - p[0], dy = py - p[1];
  float rho = sqrtf(dx * dx + dy * dy);
  float th = atan2f(dy, dx) - p[6];
  float n = p[4];
  float u = th * n / (2 * PI);
  u -= floorf(u);
  float arcPx = 2 * PI * fmaxf(rho, 1) / n;               // 톱니 한 칸의 둘레 길이
  float s = clampf((0.22f - fabsf(u - 0.5f)) * arcPx + 0.5f, 0, 1);
  float d = rho - (p[2] + p[3] * s);
  d = fmaxf(d, p[5] - rho);  // 구멍 뚫기
  return d;
}

static float sdSpiral(float px, float py, const float *p) {
  // 소용돌이: 바깥 반지름 R, 감긴 횟수 turns, 두께의 반 half, 회전 rot
  float dx = px - p[0], dy = py - p[1];
  float rho = sqrtf(dx * dx + dy * dy);
  float th = atan2f(dy, dx) - p[5];
  th = fmodf(th, 2 * PI);
  if (th < 0) th += 2 * PI;
  float R = p[2], turns = p[3];
  float a = R / (turns * 2 * PI);
  float best = 1e9f;
  for (int k = 0; k <= (int)turns + 1; k++) {
    float rk = a * (th + 2 * PI * k);
    if (rk > R) break;
    best = fminf(best, fabsf(rho - rk));
  }
  float ea = p[5] + turns * 2 * PI;
  float ex = p[0] + R * cosf(ea), ey = p[1] + R * sinf(ea);
  best = fminf(best, sqrtf((px - ex) * (px - ex) + (py - ey) * (py - ey)));
  return best - p[4];
}

static float primDist(const Prim &pr, float x, float y) {
  const float *p = pr.p;
  switch (pr.type) {
    case P_PILL:   return sdPill(x, y, p);
    case P_SEG:    return sdSeg(x, y, p);
    case P_CIRCLE: return sqrtf((x - p[0]) * (x - p[0]) + (y - p[1]) * (y - p[1])) - p[2];
    case P_RING:   return fabsf(sqrtf((x - p[0]) * (x - p[0]) + (y - p[1]) * (y - p[1])) - p[2]) - p[3];
    case P_ARC:    return sdArc(x, y, p);
    case P_ELLIPSE: {
      float ex = (x - p[0]) / p[2], ey = (y - p[1]) / p[3];
      return (sqrtf(ex * ex + ey * ey) - 1) * fminf(p[2], p[3]);
    }
    case P_STAR:   return sdStar(x, y, p);
    case P_HEART:  return sdHeart(x, y, p);
    case P_GEAR:   return sdGear(x, y, p);
    case P_SPIRAL: return sdSpiral(x, y, p);
  }
  return 1e9f;
}

// ---------------------------------------------------------------
// 도형 묶음(Group): 한 덩어리로 칠해지는 도형들 (예: 눈 하나, 'z' 글자 하나)
// ---------------------------------------------------------------
enum GroupColor { C_EYE, C_DIM, C_TEAR, C_RING, C_TRACK };

struct Group {
  Prim prims[8];
  int n = 0;
  uint8_t color = C_EYE;
  bool glow = true;
};

struct Scene {
  Group groups[14];
  int n = 0;
  Group &add(uint8_t color = C_EYE, bool glow = true) {
    Group &g = groups[n < 13 ? n++ : 13];
    g.n = 0;
    g.color = color;
    g.glow = glow;
    return g;
  }
};

static Prim &addPrim(Group &g, uint8_t type, float x0, float y0, float x1, float y1) {
  Prim &pr = g.prims[g.n < 7 ? g.n++ : 7];
  pr.type = type;
  pr.x0 = x0; pr.y0 = y0; pr.x1 = x1; pr.y1 = y1;
  return pr;
}

static void seg(Group &g, float ax, float ay, float bx, float by, float r) {
  Prim &p = addPrim(g, P_SEG, fminf(ax, bx) - r, fminf(ay, by) - r, fmaxf(ax, bx) + r, fmaxf(ay, by) + r);
  p.p[0] = ax; p.p[1] = ay; p.p[2] = bx; p.p[3] = by; p.p[4] = r;
}
static void circle(Group &g, float cx, float cy, float r) {
  Prim &p = addPrim(g, P_CIRCLE, cx - r, cy - r, cx + r, cy + r);
  p.p[0] = cx; p.p[1] = cy; p.p[2] = r;
}
static void ring(Group &g, float cx, float cy, float R, float half) {
  float e = R + half;
  Prim &p = addPrim(g, P_RING, cx - e, cy - e, cx + e, cy + e);
  p.p[0] = cx; p.p[1] = cy; p.p[2] = R; p.p[3] = half;
}
static void arc(Group &g, float cx, float cy, float R, float half, float dir, float ap) {
  float e = R + half;
  Prim &p = addPrim(g, P_ARC, cx - e, cy - e, cx + e, cy + e);
  p.p[0] = cx; p.p[1] = cy; p.p[2] = R; p.p[3] = half; p.p[4] = dir; p.p[5] = ap;
}
static void ellipse(Group &g, float cx, float cy, float rx, float ry) {
  Prim &p = addPrim(g, P_ELLIPSE, cx - rx, cy - ry, cx + rx, cy + ry);
  p.p[0] = cx; p.p[1] = cy; p.p[2] = rx; p.p[3] = ry;
}
static void star(Group &g, float cx, float cy, float R, float rot) {
  Prim &p = addPrim(g, P_STAR, cx - R - 1, cy - R - 1, cx + R + 1, cy + R + 1);
  p.p[0] = cx; p.p[1] = cy; p.p[2] = R; p.p[3] = 2.6f; p.p[4] = rot;
}
static void heart(Group &g, float cx, float cy, float S) {
  Prim &p = addPrim(g, P_HEART, cx - 0.7f * S, cy - 0.65f * S, cx + 0.7f * S, cy + 0.6f * S);
  p.p[0] = cx; p.p[1] = cy; p.p[2] = S;
}
static void gear(Group &g, float cx, float cy, float Rb, float T, float n, float hole, float rot) {
  float e = Rb + T;
  Prim &p = addPrim(g, P_GEAR, cx - e, cy - e, cx + e, cy + e);
  p.p[0] = cx; p.p[1] = cy; p.p[2] = Rb; p.p[3] = T; p.p[4] = n; p.p[5] = hole; p.p[6] = rot;
}
static void spiral(Group &g, float cx, float cy, float R, float turns, float half, float rot) {
  float e = R + half;
  Prim &p = addPrim(g, P_SPIRAL, cx - e, cy - e, cx + e, cy + e);
  p.p[0] = cx; p.p[1] = cy; p.p[2] = R; p.p[3] = turns; p.p[4] = half; p.p[5] = rot;
}
// 'z' 글자: 가운데 (x,y), 크기 s
static void letterZ(Scene &sc, float x, float y, float s) {
  Group &g = sc.add();
  float h = s / 2, r = fmaxf(1.2f, s * 0.12f);
  seg(g, x - h, y - h, x + h, y - h, r);
  seg(g, x + h, y - h, x - h, y + h, r);
  seg(g, x - h, y + h, x + h, y + h, r);
}

// 알약 두 개를 장면에 넣기
static void addPills(Scene &sc, const Pill &pl) {
  float hw = pl.w / 2, hh = pl.h / 2;
  float rT = fminf(pl.rTop, fminf(hw, hh)), rB = fminf(pl.rBot, fminf(hw, hh));
  float flat = clampf(pl.flatTop, 0, 0.95f) * pl.h;
  for (int side = 0; side < 2; side++) {
    bool left = side == 0;
    float cx = 120 + pl.x + (left ? -pl.spread : pl.spread);
    float cy = 120 + pl.y;
    float dL = (left ? pl.cutOut : pl.cutIn) + pl.tilt + flat;
    float dR = (left ? pl.cutIn : pl.cutOut) + flat;
    Group &g = sc.add();
    Prim &p = addPrim(g, P_PILL, cx - hw, cy - hh, cx + hw, cy + hh);
    p.p[0] = cx; p.p[1] = cy; p.p[2] = hw; p.p[3] = hh;
    p.p[4] = rT; p.p[5] = rB; p.p[6] = dL; p.p[7] = dR;
  }
}

// ---------------------------------------------------------------
// 시간 글자: 눈과 같은 발광 선으로 그린 7분할 숫자 (크기 k배)
// ---------------------------------------------------------------
static const float GLYPH_W = 12, GLYPH_H = 22, STROKE = 2.2f;

static float glyphAdvance(char ch) {
  switch (ch) {
    case ':': case ' ': return 9;
    case '/': return 15;
    case 'm': return 20;
    case '@': return 30;
    default:  return 18;
  }
}

// 7분할: a 위, b 오른쪽 위, c 오른쪽 아래, d 아래, e 왼쪽 아래, f 왼쪽 위, g 가운데
static uint8_t segBits(char ch) {
  static const uint8_t digits[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
  if (ch >= '0' && ch <= '9') return digits[ch - '0'];
  if (ch == 'h') return 0x74;
  return 0;
}

static void addGlyph(Scene &sc, char ch, float x, float y, float k) {
  const float w = GLYPH_W * k, h = GLYPH_H * k, m = h / 2, r = STROKE * k;
  if (ch == ' ') return;
  Group &g = sc.add();
  if (ch == ':') { circle(g, x + 2 * k, y + h * 0.3f, 2.4f * k); circle(g, x + 2 * k, y + h * 0.75f, 2.4f * k); return; }
  if (ch == '/') { seg(g, x + 10 * k, y, x, y + h, r); return; }
  if (ch == '@') { ring(g, x + 6.5f * k, y + m, 6.5f * k, r); ring(g, x + 19.5f * k, y + m, 6.5f * k, r); return; }
  if (ch == 'm') {  // 소문자 m: 가운데 줄 아래에 기둥 셋
    float mw = 14 * k;
    seg(g, x, y + m, x + mw, y + m, r);
    seg(g, x, y + m, x, y + h, r);
    seg(g, x + mw / 2, y + m, x + mw / 2, y + h, r);
    seg(g, x + mw, y + m, x + mw, y + h, r);
    return;
  }
  if (ch == '1') {  // 1은 칸 가운데에 세로줄 하나 (오른쪽에 붙으면 숫자 사이가 벌어져 보여서)
    seg(g, x + w / 2, y, x + w / 2, y + h, r);
    return;
  }
  uint8_t b = segBits(ch);
  if (b & 0x01) seg(g, x, y, x + w, y, r);
  if (b & 0x02) seg(g, x + w, y, x + w, y + m, r);
  if (b & 0x04) seg(g, x + w, y + m, x + w, y + h, r);
  if (b & 0x08) seg(g, x, y + h, x + w, y + h, r);
  if (b & 0x10) seg(g, x, y + m, x, y + h, r);
  if (b & 0x20) seg(g, x, y, x, y + m, r);
  if (b & 0x40) seg(g, x, y + m, x + w, y + m, r);
}

// 글자를 화면 한가운데에 크게: 최대 maxK배, 너비가 maxW를 넘지 않게 자동으로 줄이기
static void addBigText(Scene &sc, const char *s, float maxK, float maxW) {
  float total = 0;
  for (const char *p = s; *p; p++) total += glyphAdvance(*p);
  total -= 6;  // 마지막 글자 뒤 빈칸
  float k = fminf(maxK, maxW / total);
  float x = 120 - total * k / 2;
  float y = 120 - GLYPH_H * k / 2;
  for (const char *p = s; *p; p++) {
    addGlyph(sc, *p, x, y, k);
    x += glyphAdvance(*p) * k;
  }
}

// ---------------------------------------------------------------
// 장면을 캔버스에 칠하기
// ---------------------------------------------------------------
static uint32_t ringColorHex = RING_STAGE1_COLOR;  // 링 색 (오늘 누계 단계에 따라 setRing에서 바뀜)

static inline uint16_t swap16(uint16_t v) { return (uint16_t)((v >> 8) | (v << 8)); }

static void renderScene(Canvas &c, const Scene &sc, float squash, float squashCy) {
  uint16_t *buf = c.buffer();     // 있으면 메모리에 바로 쓰기 (훨씬 빠름)
  const bool sw = c.swapped();
  const uint16_t eyeC = rgb565(COLOR_EYE);
  const uint16_t glowC = rgb565(COLOR_GLOW);
  const uint16_t tearC = rgb565(COLOR_TEAR);
  const uint16_t bgC = rgb565(COLOR_SCREEN);
  const uint16_t dimC = blend(90, glowC, bgC);
  const uint16_t ringC = rgb565(ringColorHex);
  const uint16_t trackC = rgb565(RING_TRACK_COLOR);
  const float G = GLOW_RADIUS;
  float s = fmaxf(squash, 0.04f);

  for (int gi = 0; gi < sc.n; gi++) {
    const Group &g = sc.groups[gi];
    if (g.n == 0) continue;
    uint16_t col = eyeC;
    if (g.color == C_DIM) col = dimC;
    else if (g.color == C_TEAR) col = tearC;
    else if (g.color == C_RING) col = ringC;
    else if (g.color == C_TRACK) col = trackC;
    float pad = (g.glow ? G : 0) + 2;

    // 이 묶음이 차지하는 범위만 계산 (빠르게)
    float bx0 = 1e9f, by0 = 1e9f, bx1 = -1e9f, by1 = -1e9f;
    for (int i = 0; i < g.n; i++) {
      bx0 = fminf(bx0, g.prims[i].x0); by0 = fminf(by0, g.prims[i].y0);
      bx1 = fmaxf(bx1, g.prims[i].x1); by1 = fmaxf(by1, g.prims[i].y1);
    }
    by0 = squashCy + (by0 - squashCy) * s;
    by1 = squashCy + (by1 - squashCy) * s;
    int x0 = (int)fmaxf(0, floorf(bx0 - pad)), x1 = (int)fminf(239, ceilf(bx1 + pad));
    int y0 = (int)fmaxf(0, floorf(by0 - pad)), y1 = (int)fminf(239, ceilf(by1 + pad));

    // 고리 모양 묶음(링)은 고리 근처 띠만 계산 (화면 전체를 돌지 않게)
    bool annulus = s >= 1 && (g.prims[0].type == P_RING || g.prims[0].type == P_ARC);
    float acx = g.prims[0].p[0], acy = g.prims[0].p[1];
    float aRi = annulus ? g.prims[0].p[2] - g.prims[0].p[3] - pad : 0;
    float aRo = annulus ? g.prims[0].p[2] + g.prims[0].p[3] + pad : 0;
    for (int i = 1; i < g.n && annulus; i++) {
      const Prim &pr = g.prims[i];
      if (!(pr.type == P_RING || pr.type == P_ARC) || pr.p[0] != acx || pr.p[1] != acy) annulus = false;
      aRi = fminf(aRi, pr.p[2] - pr.p[3] - pad);
      aRo = fmaxf(aRo, pr.p[2] + pr.p[3] + pad);
    }
    if (aRo < 40) annulus = false;  // 작은 고리(눈)는 그냥 계산

    for (int y = y0; y <= y1; y++) {
      float py = squashCy + (y + 0.5f - squashCy) / s;  // 납작하게 할 때는 세로를 늘려서 계산
      float skipL = 1e9f, skipR = -1e9f;  // 이 줄에서 건너뛸 가운데 구간 (고리 안쪽)
      if (annulus) {
        float dy = py - acy;
        if (fabsf(dy) < aRi) {
          float xi = sqrtf(aRi * aRi - dy * dy);
          skipL = acx - xi; skipR = acx + xi;
        }
      }
      for (int x = x0; x <= x1; x++) {
        float px = x + 0.5f;
        if (px > skipL && px < skipR) { x = (int)skipR; continue; }
        float d = 1e9f;
        for (int i = 0; i < g.n; i++) {
          const Prim &pr = g.prims[i];
          if (px < pr.x0 - pad || px > pr.x1 + pad || py < pr.y0 - pad / s || py > pr.y1 + pad / s) continue;
          d = fminf(d, primDist(pr, px, py));
        }
        if (s < 1) d *= s;
        if (d >= (g.glow ? G : 1)) continue;

        uint16_t out;
        if (buf) { out = buf[y * 240 + x]; if (sw) out = swap16(out); }
        else out = c.get(x, y);
        if (g.glow && d > 0) {
          float k = 1 - d / G;
          out = blend((uint8_t)(255 * GLOW_STRENGTH * k * k), glowC, out);
        }
        float cov = clampf(0.5f - d, 0, 1);  // 테두리는 반만 칠해서 매끈하게
        if (cov > 0) out = blend((uint8_t)(255 * cov), col, out);
        if (buf) buf[y * 240 + x] = sw ? swap16(out) : out;
        else c.set(x, y, out);
      }
    }
  }
}

// ---------------------------------------------------------------
// 표정 이름
// ---------------------------------------------------------------
const char *expressionName(Expression e) {
  switch (e) {
    case EXPR_DEFAULT:   return "기본 (default)";
    case EXPR_BLINK:     return "깜빡임 (blink)";
    case EXPR_CLOSED:    return "눈 감기 (closed)";
    case EXPR_NOD:       return "끄덕 (nod)";
    case EXPR_PAUSED:    return "일시정지 (paused)";
    case EXPR_FOCUS:     return "집중 (focus)";
    case EXPR_SURPRISED: return "놀람 (surprised)";
    case EXPR_SLEEPY:    return "졸림 (sleepy)";
    case EXPR_YAWN:      return "하품 (yawn)";
    case EXPR_REST:      return "쉬는 중 (rest)";
    case EXPR_WAKE:      return "깨우기 (wake)";
    case EXPR_CHEER:     return "응원 (cheer)";
    case EXPR_SPARKLE:   return "반짝 (sparkle)";
    case EXPR_HEART:     return "하트 (heart)";
    case EXPR_GLARE:     return "째려보기 (glare)";
    case EXPR_FROWN:     return "찡그림 (frown)";
    case EXPR_HURT:      return "서운함 (hurt)";
    case EXPR_SULK:      return "삐짐 (sulk)";
    case EXPR_SIGH:      return "한숨 (sigh)";
    case EXPR_TEARY:     return "울먹 (teary)";
    case EXPR_DIZZY:     return "어지러움 (dizzy)";
    case EXPR_WARNING:   return "딴짓 경고 (warning)";
    case EXPR_PEEK:      return "훔쳐보기 (peek)";
    case EXPR_VANISH:    return "사라졌다 돌아오기 (vanish)";
    default:             return "?";
  }
}

// 알약 눈으로 그리는 표정인지 (알약끼리는 스르륵 섞이고, 나머지는 감았다 뜨며 바뀜)
static bool isPill(Expression e) {
  switch (e) {
    case EXPR_DEFAULT: case EXPR_BLINK: case EXPR_NOD: case EXPR_PAUSED: case EXPR_WAKE:
    case EXPR_SLEEPY: case EXPR_GLARE: case EXPR_HURT: case EXPR_SULK: case EXPR_SIGH:
    case EXPR_TEARY: case EXPR_PEEK: case EXPR_VANISH:
      return true;
    default:
      return false;
  }
}

// 깜빡여도 되는 표정
static bool canBlink(Expression e) {
  switch (e) {
    case EXPR_DEFAULT: case EXPR_NOD: case EXPR_GLARE: case EXPR_HURT: case EXPR_SULK:
    case EXPR_TEARY: case EXPR_PEEK: case EXPR_VANISH:
      return true;
    default:
      return false;
  }
}

static Pill basePill() {
  Pill p = {};
  p.w = EYE_WIDTH; p.h = EYE_HEIGHT;
  p.rTop = p.rBot = EYE_WIDTH / 2.0f;
  p.spread = EYE_SPREAD;
  return p;
}

static Pill lerpPill(const Pill &a, const Pill &b, float t) {
  Pill r;
  r.w = lerpf(a.w, b.w, t); r.h = lerpf(a.h, b.h, t);
  r.rTop = lerpf(a.rTop, b.rTop, t); r.rBot = lerpf(a.rBot, b.rBot, t);
  r.spread = lerpf(a.spread, b.spread, t);
  r.x = lerpf(a.x, b.x, t); r.y = lerpf(a.y, b.y, t);
  r.cutIn = lerpf(a.cutIn, b.cutIn, t); r.cutOut = lerpf(a.cutOut, b.cutOut, t);
  r.tilt = lerpf(a.tilt, b.tilt, t); r.flatTop = lerpf(a.flatTop, b.flatTop, t);
  return r;
}

// ---------------------------------------------------------------
// 알약 표정들의 목표 모양 (Figma 시트에서 잰 값을 화면 크기로 옮김). t = 표정 시작 후 초
// ---------------------------------------------------------------
Pill Eyes::pillTarget(Expression e, float t) {
  Pill p = basePill();
  switch (e) {
    case EXPR_DEFAULT:
      p.x = lookX; p.y = lookY;
      break;
    case EXPR_BLINK:
      p.w = 35; p.h = 10; p.rTop = p.rBot = 5;
      break;
    case EXPR_NOD: {  // 1초에 두 번: 아래를 보는 짧은 눈 ↔ 기본
      Pill down = basePill();
      down.w = 30; down.h = 46; down.rTop = down.rBot = 15; down.y = 25;
      float s = t < 1 ? (1 - cosf(4 * PI * t)) / 2 : 0;
      p = lerpPill(p, down, s);
      break;
    }
    case EXPR_PAUSED:  // ‖ 일시정지 기호
      p.w = 15; p.h = 63; p.rTop = p.rBot = 7.5f; p.spread = 16;
      break;
    case EXPR_WAKE:  // 크고 동그란 눈 + 통통
      p.w = 46; p.h = 46; p.rTop = p.rBot = 23;
      p.y = -6 * fabsf(sinf(t * 8));
      break;
    case EXPR_SLEEPY:  // 반달 눈이 천천히 오르내림
      p.w = 30; p.h = 30; p.rTop = p.rBot = 15; p.flatTop = 0.5f;
      p.y = 2 * sinf(t * 1.2f);
      break;
    case EXPR_GLARE:  // 안쪽 위가 깎인 눈 (화남)
      p.w = 33; p.h = 56; p.rTop = 3; p.rBot = 16.5f; p.y = 7; p.cutIn = 12;
      break;
    case EXPR_HURT:  // 바깥쪽 위가 깎인 눈 (처짐)
      p.w = 33; p.h = 56; p.rTop = 3; p.rBot = 16.5f; p.y = 7; p.cutOut = 12;
      break;
    case EXPR_SULK:  // 고개 홱: 오른쪽으로 비켜서 비스듬히
      p.w = 30; p.h = 42; p.rTop = 3; p.rBot = 15; p.x = 25; p.y = 15; p.tilt = 12;
      break;
    case EXPR_SIGH:  // 반달 눈
      p.w = 30; p.h = 30; p.rTop = p.rBot = 15; p.flatTop = 0.5f;
      break;
    case EXPR_TEARY:  // 처진 눈 + 떨림
      p.w = 35; p.h = 58; p.rTop = 3; p.rBot = 17.5f; p.y = 8; p.cutOut = 13;
      p.x = 1.2f * sinf(t * 30);
      break;
    case EXPR_PEEK: {  // 3초마다 오른쪽 아래(폰 쪽)를 슬쩍
      float c = fmodf(t, 3.0f);
      if (c < 1.2f) { p.x = 32; p.y = 18; p.h = 50; }
      break;
    }
    case EXPR_VANISH: {  // 4초마다 오른쪽으로 나갔다가 왼쪽에서 들어오기
      float c = fmodf(t, 4.0f);
      if (c < 2.0f)      p.x = 220;
      else if (c < 2.1f) p.x = -220;
      else               p.x = 0;
      break;
    }
    default:
      break;
  }
  return p;
}

// ---------------------------------------------------------------
// 시작 · 표정 바꾸기
// ---------------------------------------------------------------
uint32_t Eyes::rnd() {  // 간단한 난수 (xorshift)
  uint32_t x = seedState;
  x ^= x << 13; x ^= x >> 17; x ^= x << 5;
  seedState = x;
  return x;
}
int Eyes::rndRange(int lo, int hi) { return hi <= lo ? lo : lo + (int)(rnd() % (uint32_t)(hi - lo)); }

void Eyes::begin(uint32_t now, uint32_t seed) {
  seedState = seed ? seed : 12345;
  cur = basePill();
  lastUpdate = now;
  shownStart = now;
  scheduleBlink(now, false);
  nextLook = now + rndRange(LOOK_MIN_MS, LOOK_MAX_MS);
}

void Eyes::startChange(Expression e, uint32_t now) {
  want = e;
  if (isPill(shown) && isPill(e) && swapPhase == 0) {
    shown = e;  // 알약끼리: 숫자만 옮겨 가며 스르륵
    shownStart = now;
  } else if (swapPhase == 0) {
    swapPhase = 1;  // 기호 표정: 납작하게 감고 → 바꾸고 → 뜨기
    swapStart = now;
  }
  // 감는 중이면 다 감았을 때 want로 바뀌어요
}

void Eyes::setExpression(Expression e, uint32_t now) {
  playUntil = 0;
  startChange(e, now);
}

void Eyes::play(Expression e, uint32_t durationMs, uint32_t now) {
  if (playUntil == 0) returnTo = want;
  playUntil = now + durationMs;
  startChange(e, now);
}

void Eyes::scheduleBlink(uint32_t now, bool allowDouble) {
  if (allowDouble && rndRange(0, 100) < DOUBLE_BLINK_PERCENT) {
    nextBlink = now + 120;
    secondBlink = true;
  } else {
    nextBlink = now + rndRange(BLINK_MIN_MS, BLINK_MAX_MS);
    secondBlink = false;
  }
}

// ---------------------------------------------------------------
// 매 프레임 계산
// ---------------------------------------------------------------
void Eyes::update(uint32_t now) {
  float dt = (now - lastUpdate) / 1000.0f;
  lastUpdate = now;
  nowMs = now;

  if (playUntil != 0 && now >= playUntil) {
    playUntil = 0;
    startChange(returnTo, now);
  }

  // 기호 표정 전환: 감기 → 바꾸기 → 뜨기
  if (swapPhase == 1) {
    float p = (now - swapStart) / (float)SWAP_HALF_MS;
    squash = 1 - clampf(p, 0, 1);
    if (p >= 1) {
      shown = want;
      shownStart = now;
      if (isPill(shown)) cur = pillTarget(shown, 0);  // 새 모양에서 바로 시작
      swapPhase = 2;
      swapStart = now;
    }
  } else if (swapPhase == 2) {
    float p = (now - swapStart) / (float)SWAP_HALF_MS;
    squash = clampf(p, 0, 1);
    if (p >= 1) {
      swapPhase = 0;
      squash = 1;
      if (want != shown) startChange(want, now);  // 그사이 또 바뀌었으면 이어서
    }
  }

  // 두리번 (기본 표정일 때만)
  if (shown == EXPR_DEFAULT && now >= nextLook) {
    if (rndRange(0, 100) < LOOK_CENTER_PERCENT) {
      lookX = 0; lookY = 0;
    } else {
      lookX = rndRange(-LOOK_RANGE_X, LOOK_RANGE_X + 1);
      lookY = rndRange(-LOOK_RANGE_Y, LOOK_RANGE_Y + 1);
    }
    nextLook = now + rndRange(LOOK_MIN_MS, LOOK_MAX_MS);
  }

  // 알약 모양을 목표 쪽으로 조금씩 따라가기
  if (isPill(shown)) {
    Pill tg = pillTarget(shown, (now - shownStart) / 1000.0f);
    float speed = MORPH_SPEED;
    if (shown == EXPR_SULK) speed *= 2.5f;                 // 홱!
    if (shown == EXPR_VANISH) speed *= 0.4f;               // 천천히 미끄러지기
    if (shown == EXPR_NOD || shown == EXPR_WAKE || shown == EXPR_TEARY) speed *= 3;
    if (fabsf(tg.x - cur.x) > 300) cur.x = tg.x;           // 화면 반대편으로 순간이동
    cur = lerpPill(cur, tg, 1.0f - expf(-speed * dt));
  }

  // 깜빡임
  if (!blinking && canBlink(shown) && swapPhase == 0 && now >= nextBlink) {
    blinking = true;
    blinkStart = now;
  }
  if (blinking) {
    float p = (now - blinkStart) / (float)BLINK_DURATION_MS;
    if (p >= 1) {
      blinking = false;
      blinkAmt = 0;
      scheduleBlink(now, !secondBlink);
    } else {
      blinkAmt = sinf(PI * p);
    }
  } else if (!canBlink(shown) && now >= nextBlink) {
    scheduleBlink(now, false);
  }
}

// ---------------------------------------------------------------
// 그리기: 지금 표정을 도형 묶음(장면)으로 만들어 칠하기
// ---------------------------------------------------------------
void Eyes::draw(Canvas &c) {
  c.fill(rgb565(COLOR_SCREEN));
  static Scene sc;  // 크기가 커서 static으로 (작업 공간 아끼기)
  sc.n = 0;

  // 시간 화면: 눈 없이 숫자만 크게
  if (overlay[0]) {
    addBigText(sc, overlay, BIG_TEXT_SCALE, BIG_TEXT_MAX_W);
    renderScene(c, sc, 1, 120);
    return;
  }

  // 얼굴 화면 둘레 링: 남은 비율만큼 12시부터 시계 방향으로
  if (ringFrac >= 0) {
    const float RR = RING_RADIUS, half = RING_WIDTH / 2.0f;
    Group &track = sc.add(C_TRACK, false);  // 바탕 고리 (전체 100%)
    ring(track, 120, 120, RR, half);
    float f = clampf(ringFrac, 0, 1);
    if (f > 0.002f) {
      Group &g = sc.add(C_RING, false);
      float ap = PI * f;  // 벌어진 각의 반
      arc(g, 120, 120, RR, half, -PI / 2 + ap, ap);
    }
    renderScene(c, sc, 1, 120);  // 링은 눈이 납작해질 때도 그대로
    sc.n = 0;
  }
  float t = (nowMs - shownStart) / 1000.0f;
  const float L = 120 - EYE_SPREAD, R = 120 + EYE_SPREAD, CY = 120;

  if (isPill(shown)) {
    Pill p = cur;
    if (blinkAmt > 0) {  // 깜빡임: Figma "깜빡임" 모양(가로 막대)으로 잠깐
      Pill shut = p;
      shut.h = 10; shut.w = fmaxf(p.w, 35); shut.rTop = shut.rBot = 5;
      shut.cutIn = shut.cutOut = shut.tilt = shut.flatTop = 0;
      p = lerpPill(p, shut, blinkAmt);
    }
    addPills(sc, p);

    // 알약 표정의 덧붙임 그림
    if (shown == EXPR_WAKE) {  // 느낌표
      float b = -3 * fabsf(sinf(t * 8));
      Group &g = sc.add();
      seg(g, 120, 34 + b, 120, 58 + b, 4);
      circle(g, 120, 70 + b, 4.5f);
    } else if (shown == EXPR_SLEEPY) {  // z z
      float f = 3 * sinf(t * 2);
      letterZ(sc, 120 + 61, CY - 65 + f, 13);
      letterZ(sc, 120 + 78, CY - 85 + f * 1.3f, 9);
    } else if (shown == EXPR_SIGH) {  // 입김 ~
      float drift = 6 * fmodf(t, 1.6f);
      Group &g = sc.add();
      arc(g, 120 + 58 + drift, CY + 48, 8, 1.6f, -PI / 2, 1.1f);
      arc(g, 120 + 74 + drift, CY + 48, 8, 1.6f, -PI / 2, 1.1f);
    } else if (shown == EXPR_TEARY) {  // 눈물 (왼눈 아래로 떨어짐)
      float k = fmodf(t, 1.4f) / 1.4f;
      float ty = CY + 46 + k * 30;
      float tx = 120 + cur.x - cur.spread;
      Group &g = sc.add(C_TEAR, false);
      circle(g, tx, ty, 4.5f);
      seg(g, tx, ty - 10, tx, ty - 1, 1.6f);
    }
  } else {
    switch (shown) {
      case EXPR_CLOSED:  // ‿ ‿
        for (float ex : {L, R}) { Group &g = sc.add(); arc(g, ex, CY - 18, 24, 4, PI / 2, 1.05f); }
        break;

      case EXPR_FOCUS: {  // ⚙ ⚙ 돌아가는 톱니
        Group &g1 = sc.add(); gear(g1, L, CY, 21, 6, 8, 6.5f, t * 1.5f);
        Group &g2 = sc.add(); gear(g2, R, CY, 21, 6, 8, 6.5f, -t * 1.5f + 0.2f);
        break;
      }

      case EXPR_SURPRISED: {  // ◯ ◯ (처음에 살짝 커졌다 돌아옴)
        float pop = 1 + 0.15f * expf(-t * 6);
        for (float ex : {L, R}) { Group &g = sc.add(); ring(g, ex, CY, 22 * pop, 4.5f); }
        break;
      }

      case EXPR_YAWN: {  // > < + 하품 입 + z
        float m = 1 + 0.15f * sinf(t * 2);
        Group &a = sc.add();
        seg(a, L - 18, CY - 16, L + 14, CY - 2, 4); seg(a, L + 14, CY - 2, L - 18, CY + 12, 4);
        Group &b = sc.add();
        seg(b, R + 18, CY - 16, R - 14, CY - 2, 4); seg(b, R - 14, CY - 2, R + 18, CY + 12, 4);
        Group &mo = sc.add(); ellipse(mo, 120, CY + 48, 10 * m, 14 * m);
        letterZ(sc, 120 + 65, CY - 68 + 3 * sinf(t * 2), 12);
        break;
      }

      case EXPR_REST: {  // ‿ ‿ + 작은 미소 (천천히 숨쉬기)
        float br = 2 * sinf(t * 1.5f);
        for (float ex : {L, R}) { Group &g = sc.add(); arc(g, ex, CY - 18 + br, 24, 4, PI / 2, 1.05f); }
        Group &m = sc.add(); arc(m, 120, CY + 24 + br, 26, 3, PI / 2, 0.75f);
        break;
      }

      case EXPR_CHEER: {  // ^ ^ + 반짝 별 (통통)
        float b = -5 * fabsf(sinf(t * 6));
        for (float ex : {L, R}) { Group &g = sc.add(); arc(g, ex, CY + 14 + b, 22, 4.5f, -PI / 2, 0.95f); }
        Group &s = sc.add(); star(s, 120 + 72, CY - 57 + b, 9 * (1 + 0.15f * sinf(t * 10)), t * 2);
        break;
      }

      case EXPR_SPARKLE: {  // ★ ★
        float k = 1 + 0.08f * sinf(t * 6);
        for (float ex : {L, R}) { Group &g = sc.add(); star(g, ex, CY + 2, 23 * k, 0.15f * sinf(t * 3)); }
        break;
      }

      case EXPR_HEART: {  // ♥ ♥ 두근두근
        float beat = fmaxf(0, sinf(t * 7));
        float S = 28 * (1 + 0.12f * beat * beat);
        for (float ex : {L, R}) { Group &g = sc.add(); heart(g, ex, CY, S); }
        break;
      }

      case EXPR_FROWN: {  // > < (부르르)
        float j = 1.0f * sinf(t * 40);
        Group &a = sc.add();
        seg(a, L - 16 + j, CY - 14, L + 14 + j, CY, 4); seg(a, L + 14 + j, CY, L - 16 + j, CY + 14, 4);
        Group &b = sc.add();
        seg(b, R + 16 + j, CY - 14, R - 14 + j, CY, 4); seg(b, R - 14 + j, CY, R + 16 + j, CY + 14, 4);
        break;
      }

      case EXPR_DIZZY:  // 소용돌이 빙글빙글
        for (float ex : {L, R}) { Group &g = sc.add(); spiral(g, ex, CY, 22, 2.0f, 3.5f, -t * 6); }
        break;

      case EXPR_WARNING: {  // ⊗ ⊗ 깜빡깜빡
        float k = 1 + 0.06f * sinf(t * 10);
        for (float ex : {L, R}) {
          Group &fill = sc.add(C_DIM, false); circle(fill, ex, CY, 23 * k);
          Group &g = sc.add();
          ring(g, ex, CY, 24 * k, 4);
          float a = 12 * k;
          seg(g, ex - a, CY - a, ex + a, CY + a, 3.5f);
          seg(g, ex - a, CY + a, ex + a, CY - a, 3.5f);
        }
        break;
      }

      default:
        break;
    }
  }

  renderScene(c, sc, squash, CY);
}

void Eyes::setOverlay(const char *text) {
  if (!text) { overlay[0] = 0; return; }
  int i = 0;
  for (; text[i] && i < (int)sizeof(overlay) - 1; i++) overlay[i] = text[i];
  overlay[i] = 0;
}

void Eyes::setRing(float fraction, uint32_t colorHex) {
  ringFrac = fraction;
  ringColorHex = colorHex;
}
