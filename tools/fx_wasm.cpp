// The bar's own effect code, compiled for the browser, so every preview on the page is the real thing.
#include "../src/effects.cpp"
uint32_t g_now = 0;
Config cfg;
static Layer slots[256];
static uint8_t px[MAX_LEDS * 3];
static FxInputs in;
#define EXPORT(n) extern "C" __attribute__((export_name(#n)))
EXPORT(pixels) uint8_t *pixels() { return px; }
EXPORT(seed) void seed(uint32_t s) { rngState = s | 1; }
EXPORT(inputs) void inputs(int live, float progress, float heat, float sound, float bass, float mid, float high) {
  in.live = live; in.heating = live == 1; in.progress = progress; in.heat = heat; in.sound = sound; in.bass = bass; in.mid = mid; in.high = high;
}
EXPORT(set) void set(int s, int fx, uint32_t c1, uint32_t c2, int speed, uint32_t now) {
  Layer &L = slots[s];
  Look k; k.effect = fx; k.c1 = c1; k.c2 = c2; k.speed = speed; k.bright = 100;
  if (L.active && L.look.effect == fx) L.look = k; else L.reset(k, now);
}
EXPORT(restart) void restart(int s, uint32_t now) { slots[s].reset(Look(slots[s].look), now); }
EXPORT(draw) void draw(int s, int n, uint32_t now, float dt) {
  g_now = now;
  if (n > MAX_LEDS) n = MAX_LEDS;
  render(slots[s], n, dt, in, outA, -1);
  for (int i = 0; i < n; i++) { px[i*3] = clamp01(outA[i].r) * 255; px[i*3+1] = clamp01(outA[i].g) * 255; px[i*3+2] = clamp01(outA[i].b) * 255; }
}
