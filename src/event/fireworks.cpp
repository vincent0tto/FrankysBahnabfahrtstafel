#include "event/fireworks.h"

#include <math.h>

#include "config.h"
#include "event/event.h"
#include "race/race.h"

static const int W = PANEL_RES_X * PANEL_CHAIN;
static const int H = PANEL_RES_Y;

static const uint32_t SLOT_MS = 420;    // a new rocket every
static const uint32_t LATTE_SLOT_MS = 750;  // fewer, the pictures need room and time
static const uint32_t RISE_MS = 800;    // from the ground to the burst
static const uint32_t BURST_MS = 1700;  // until the last spark is out
static const uint32_t LATTE_MS = 2600;  // the same for latte art
// The panel shows channels below 55 as black (README, Farben auf dem Panel),
// so sparks fade out by flickering and not only by getting darker.
static const uint32_t COLORS[] = {0xFF3030, 0xFFD400, 0x4BE04B, 0x29C6FF, 0xFF3BD0, 0xFF7800, 0xA060FF, 0xFFFFFF};
static const int N_COLORS = sizeof(COLORS) / sizeof(COLORS[0]);
static const uint32_t GOLD = 0xFFB030;
static const uint32_t MILK = 0xFFF0D0, CREMA = 0xD27818;

enum Kind { PEONY, RING, DOUBLE, WILLOW, KINDS };

// ---- Latte art: dots of milk that fly out into a picture, in a ring of crema ----
enum Art { HEART, ROSETTA, TULIP, ARTS };
static const int ART_DOTS = 120;

// `a` 0..2 pi round a heart that fits into -1..1
static void heartPoint(float a, float& x, float& y) {
  float s = sinf(a);
  x = 0.94f * s * s * s;
  y = -(13 * cosf(a) - 5 * cosf(2 * a) - 2 * cosf(3 * a) - cosf(4 * a)) / 17;
}

// Dot `i` of a picture, in -1..1 with y downwards.
static void artPoint(int art, int i, float& x, float& y) {
  const float TURN = 2 * (float)M_PI;
  if (art == HEART) {  // one in the other
    bool inner = i >= 76;
    heartPoint(inner ? (i - 76) * TURN / 44 : i * TURN / 76, x, y);
    if (inner) x *= 0.5f, y = y * 0.5f - 0.05f;
    return;
  }
  if (i < 20) {  // the stem, where the milk is drawn through at the end
    x = 0;
    y = -0.4f + i * 1.4f / 19;
    return;
  }
  i -= 20;
  if (i < 25) {  // a small heart on top
    heartPoint(i * TURN / 25, x, y);
    x *= 0.33f, y = y * 0.3f - 0.68f;
    return;
  }
  i -= 25;  // 75 left, in leaves on both sides of the stem
  int leaves = art == ROSETTA ? 5 : 3, per = 75 / leaves;
  int leaf = i / per;
  float u = (i % per) * 2.0f / (per - 1) - 1;  // -1 (left tip) .. 1 (right tip)
  if (art == ROSETTA) {  // narrow at both ends, pointing up
    static const float WIDTH[] = {0.42f, 0.66f, 0.78f, 0.7f, 0.45f};
    x = u * WIDTH[leaf];
    y = -0.12f + leaf * 0.24f - 0.3f * fabsf(u);
  } else {  // cups, one in the other
    static const float WIDTH[] = {0.5f, 0.72f, 0.62f};
    x = WIDTH[leaf] * sinf(u * 1.9f);
    y = -0.3f + leaf * 0.4f + 0.36f * cosf(u * 1.9f);
  }
}

static void drawLatteArt(Adafruit_GFX& g, uint32_t n, int cx, int cy, float radius, uint32_t age) {
  float t = (float)age / LATTE_MS;
  float out = t < 0.3f ? 1 - (1 - t / 0.3f) * (1 - t / 0.3f) : 1;  // poured quickly, then it stays
  float late = t > 0.65f ? (t - 0.65f) / 0.35f : 0;                // and trickles down in the end
  int gone = (int)(late * 100);
  int level = 256 - (int)(late * 100);
  const int RING = 40;
  for (int s = 0; s < RING; s++) {
    if ((s * 37 + 11) % 100 < gone) continue;
    float a = s * 2 * (float)M_PI / RING;
    float r = radius * 1.3f * out;
    g.drawPixel(cx + (int)lroundf(cosf(a) * r), cy + (int)lroundf(sinf(a) * r + late * late * 8),
                rgb565(dimColor(CREMA, level)));
  }
  for (int i = 0; i < ART_DOTS; i++) {
    int order = (i * 37) % 100;
    if (order < gone) continue;
    float x, y;
    artPoint((int)(n % ARTS), i, x, y);
    float fall = late * late * (6 + order % 9);
    g.drawPixel(cx + (int)lroundf(x * radius * out), cy + (int)lroundf(y * radius * out + fall),
                rgb565(dimColor(MILK, level)));
  }
}

// Rocket number `n`, `age` ms after its launch.
static void drawShell(Adafruit_GFX& g, uint32_t n, uint32_t age, bool latte) {
  uint32_t rng = n * 0x9E3779B9u + 0x2026;
  raceRand(rng);
  // left, right and middle third in turn, so they spread over the wide board
  int cx = (int)(n * 2 % 3) * (W / 3) + 10 + (int)(raceRand(rng) % (W / 3 - 20));
  int cy = 14 + (int)(raceRand(rng) % 20);
  if (latte) {  // the whole picture on the board
    cy = 22 + (cy - 14) / 2;
    cx = cx < 25 ? 25 : cx > W - 26 ? W - 26 : cx;
  }
  int drift = (int)(raceRand(rng) % 17) - 8;  // where it was launched
  uint32_t color = COLORS[raceRand(rng) % N_COLORS];
  uint32_t color2 = COLORS[raceRand(rng) % N_COLORS];
  int kind = (int)(raceRand(rng) % KINDS);
  float radius = 15 + (int)(raceRand(rng) % 9);
  float turn = (raceRand(rng) % 100) * 0.063f;

  if (age < RISE_MS) {
    for (int i = 0; i < 6; i++) {  // the head and its tail, slowing down towards the top
      if (age < (uint32_t)i * 22) break;
      float left = 1 - (float)(age - i * 22) / RISE_MS;
      g.drawPixel(cx + (int)lroundf(drift * left), cy + (int)lroundf((H - cy) * left * left),
                  rgb565(i ? dimColor(latte ? MILK : GOLD, 256 - i * 28) : 0xFFFFFF));
    }
    return;
  }
  age -= RISE_MS;
  if (latte) {
    if (age < LATTE_MS) drawLatteArt(g, n, cx, cy, radius * 0.5f + 7, age);
    return;
  }
  if (age >= BURST_MS) return;
  if (age < 90) g.fillCircle(cx, cy, 2, 0xFFFF);

  if (kind == WILLOW) color = color2 = GOLD, radius += 4;
  int sparks = kind == WILLOW ? 16 : 20;
  int tail = kind == WILLOW ? 7 : 3;
  for (int s = 0; s < sparks; s++) {
    if (age > BURST_MS * 6 / 10 && (s * 7 + age / 70) % 3 == 0) continue;  // flickers
    if (age > BURST_MS * 8 / 10 && (s * 5 + age / 70) % 2 == 0) continue;
    bool inner = kind != RING && s % 2;
    float a = turn + s * 2 * (float)M_PI / sparks;
    float r = inner ? radius * 0.55f : radius;
    float dx = cosf(a) * r, dy = sinf(a) * r;
    uint32_t c = inner && kind == DOUBLE ? color2 : color;
    for (int i = tail - 1; i >= 0; i--) {  // the bright head last
      if (age < (uint32_t)i * 55) continue;
      float t = (float)(age - i * 55) / BURST_MS;
      float out = 1 - (1 - t) * (1 - t) * (1 - t);  // fast at first
      float fall = (kind == WILLOW ? 22 : 9) * t * t;
      int level = 256 - i * (kind == WILLOW ? 24 : 64) - (int)(t * 90);
      g.drawPixel(cx + (int)lroundf(dx * out), cy + (int)lroundf(dy * out + fall),
                  rgb565(dimColor(age < 180 && i == 0 ? 0xFFFFFF : c, level)));
    }
  }
}

void drawFireworks(Adafruit_GFX& g, uint32_t ms, bool latte) {
  const uint32_t SLOT = latte ? LATTE_SLOT_MS : SLOT_MS;
  // rockets in the air at once, at most
  const uint32_t SHELLS = (SLOT + RISE_MS + (latte ? LATTE_MS : BURST_MS)) / SLOT + 1;
  ms += SHELLS * SLOT;  // as if it had been going on already
  uint32_t slot = ms / SLOT;
  for (uint32_t i = SHELLS; i-- > 0;) {
    uint32_t n = slot - i;
    uint32_t rng = n ^ 0x5EED;
    raceRand(rng);
    uint32_t launch = raceRand(rng) % SLOT;  // not like clockwork
    uint32_t age = ms - n * SLOT;
    if (age >= launch) drawShell(g, n, age - launch, latte);
  }
}
