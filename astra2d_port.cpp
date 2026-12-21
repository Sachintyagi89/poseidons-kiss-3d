// A port of the 2D solver of the Poseidon's Kiss study (noclipepe/poseidons-kiss, part-1-bowls/solve.cpp).
// The method, the constants and the order of the steps follow that file. The study's file itself is not run.
// The port exists for one purpose: to show the 2D model next to the 3D model for the same drop.
// The study's repository has no licence. Ask its author before you publish this file.
//
//   astra2d_port L0..L300 R0..R300 offset radius [dump.bin] [steps=340]
// Prints: peak_mm markers_above_97mm peak_step peak_all_mm markers_all
// The first two cover the study's 340 steps (0.51 s). peak_step is the step of that peak. peak_all_mm and markers_all cover every step.
// The dump uses the format of solve3d, so render can draw it. Steps after 340 go to the dump only.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
using namespace std;

static const int W = 84, H = 90, N = W * H;
static const float D = 6, dt = .0015f;
static const float Z[7] = {0, 40, 100, 150, 210, 260, 300};
struct Marker { float x, y, u, v; };
struct Face { float w, s, old; };
static Face U[N], V[N];
static int type[N];
static float mass[N], L[7], R[7], leftx[H], rightx[H];

static float wall(const float *a, float y) {
  for (int i = 1; i < 7; i++)
    if (y < Z[i]) return a[i - 1] + (a[i] - a[i - 1]) * max(0.f, (y - Z[i - 1]) / (Z[i] - Z[i - 1]));
  return 216;
}
// put = true: marker to grid. put = false: grid to marker, with a 0.91 FLIP share.
static inline void transfer(Face *F, float x, float y, float &val, bool put) {
  int i = (int)x, j = (int)y;
  float a = x - i, b = y - j;
  F += j * W + i;
  const float w[4] = {(1 - a) * (1 - b), a * (1 - b), (1 - a) * b, a * b};
  const int idx[4] = {0, 1, W, W + 1};
  float sum = 0, div = 0;
  for (int k = 0; k < 4; k++) {
    Face &f = F[idx[k]];
    if (put) { f.w += w[k]; f.s += val * w[k]; }
    else if (f.w > 0) { sum += w[k] * (f.s + .91f * (val - f.old)); div += w[k]; }
  }
  if (!put && div > 0) val = sum / div;
}

int main(int argc, char **argv) {
  if (argc < 17) { fprintf(stderr, "usage: astra2d_port L0..L300 R0..R300 offset radius [dump.bin] [steps]\n"); return 1; }
  for (int i = 0; i < 7; i++) { L[i] = atof(argv[1 + i]); R[i] = atof(argv[8 + i]); }
  float x0 = atof(argv[15]), r = atof(argv[16]);
  FILE *fp = argc > 17 ? fopen(argv[17], "wb") : nullptr;
  int steps = argc > 18 ? atoi(argv[18]) : 340;
  if (fp) {  // markers sit 3 mm apart; 4.4 gives them a drawn radius of 1.5 mm
    float hd[8] = {4.4f, 252, 13, 540, r, dt, steps * dt, 100};
    fwrite(hd, 4, 8, fp); fwrite(L, 4, 7, fp); fwrite(R, 4, 7, fp);
  }
  vector<Marker> p;
  for (int j = 0; j < H; j++) { leftx[j] = -wall(L, (j - 1.5) * D); rightx[j] = wall(R, (j - 1.5) * D); }
  for (float y = 1.5; y < 100; y += 3)
    for (float x = -229.5; x < 230; x += 3)
      if (x >= -wall(L, y) && x <= wall(R, y)) p.push_back({x, y, 0, 0});
  float peak = 0, peakAll = 0, prev = 330 + r;
  int cnt = 0, cntAll = 0, peakStep = 0;
  vector<int> wet;
  // the lowest place where the object fits between the walls
  float bottom = r + 3;
  for (float z = r + 3; z < 146; z += .25) {
    bool fits = true;
    for (float dy = -r; dy < r; dy += .5) {
      float half = sqrtf(r * r - dy * dy) + 2;
      if (x0 - half < -wall(L, z + dy) || x0 + half > wall(R, z + dy)) { fits = false; break; }
    }
    if (fits) { bottom = z; break; }
  }
  for (int step = 0; step < steps; step++) {
    // the object follows a fixed path: free fall, then a brake over the last 32 mm
    float t = dt * step, by = 330 + r - 4905 * t * t;
    float tc = sqrtf((330 + r - bottom - 32) / 4905), dur = 64 / (9810 * tc);
    if (t >= tc) by = bottom + 32 * powf(max(0.f, 1 - (t - tc) / dur), 2);
    float bv = (by - prev) / dt;
    prev = by;
    memset(U, 0, sizeof U); memset(V, 0, sizeof V); memset(mass, 0, sizeof mass);
    wet.clear();
    for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) {
      float x = (i + .5 - 42) * D, y = (j - 1.5) * D;
      type[i + j * W] = (j < 2 || j > H - 3 || x < leftx[j] || x > rightx[j]) ? -1 : ((x - x0) * (x - x0) + (y - by) * (y - by) < r * r ? -2 : 0);
    }
    for (auto &a : p) {
      a.v -= 9810 * dt;
      float x = a.x / D + 42, y = a.y / D + 2;
      transfer(U, x, y - .5, a.u, true); transfer(V, x - .5, y, a.v, true);
      int k = int(x) + int(y) * W;
      if (type[k] == 0) { wet.push_back(k); type[k] = 1; }
      mass[k]++;
    }
    for (int k : wet) for (int q = 0; q < 4; q++) {
      Face &f = q < 2 ? U[k + q] : V[k + (q - 2) * W];
      int ty = type[k + (q == 0 ? -1 : q == 1 ? 1 : q == 2 ? -W : W)];
      if (f.w > 0) { f.s /= f.w; f.w = -1; }
      if (ty < 0) { f.s = q > 1 && ty == -2 ? bv : 0; f.w = -1; }
      f.old = f.s;
    }
    // 19 sweeps that push the flow toward zero divergence, with a term that spreads crowded cells
    for (int it = 0; it < 19; it++) for (int k : wet) {
      int l = type[k - 1] >= 0, rr = type[k + 1] >= 0, b = type[k - W] >= 0, h = type[k + W] >= 0;
      float div = U[k + 1].s - U[k].s + V[k + W].s - V[k].s;
      float dp = 1.55f * (div - max(0.f, mass[k] - 5) * 45) / max(1, l + rr + b + h);
      U[k].s += dp * l; U[k + 1].s -= dp * rr; V[k].s += dp * b; V[k + W].s -= dp * h;
    }
    for (auto &a : p) {
      float x = a.x / D + 42, y = a.y / D + 2;
      for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) {
        int k = (int(y) + j) * W + int(x) + i;
        if (U[k].w > 0) U[k].w = 0;
        if (V[k].w > 0) V[k].w = 0;
      }
    }
    for (int k : wet) U[k].w = U[k + 1].w = V[k].w = V[k + W].w = 1;
    int count = 0, countAll = 0;
    for (auto &a : p) {
      float x = a.x / D + 42, y = a.y / D + 2;
      transfer(U, x, y - .5, a.u, false); transfer(V, x - .5, y, a.v, false);
      a.x += a.u * dt; a.y += a.v * dt;
      float dx = a.x - x0, dy = a.y - by, d = sqrtf(dx * dx + dy * dy);
      if (d < r + 1 && d > .001) {
        dx /= d; dy /= d; a.x = x0 + dx * (r + 1); a.y = by + dy * (r + 1);
        float q = min(0.f, a.u * dx + (a.v - bv) * dy);
        a.u -= dx * q; a.v -= dy * q;
      }
      a.y = min(max(a.y, 1.5f), 500.f);
      if (a.y <= 1.5) a.v = 0;
      float ll = -wall(L, a.y) + 1, rr = wall(R, a.y) - 1;
      if (a.x < ll || a.x > rr) { a.x = min(max(a.x, ll), rr); a.u = 0; }
      if (step < 340) { if (a.y >= 197) count++; if (a.y - 100 > peak) { peak = a.y - 100; peakStep = step; } }
      peakAll = max(peakAll, a.y - 100);
      if (a.y >= 197) countAll++;
    }
    if (step < 340) cnt = max(cnt, count);
    cntAll = max(cntAll, countAll);
    if (fp) {
      int n = (int)p.size();
      float bd[5] = {t, x0, 0, by, bv};
      fwrite(&n, 4, 1, fp); fwrite(bd, 4, 5, fp);
      vector<int16_t> q(n * 3); vector<uint8_t> sp(n);
      for (int m = 0; m < n; m++) {
        q[3 * m] = (int16_t)lroundf(p[m].x * 64); q[3 * m + 1] = 0; q[3 * m + 2] = (int16_t)lroundf(p[m].y * 64);
        sp[m] = (uint8_t)min(255.f, sqrtf(p[m].u * p[m].u + p[m].v * p[m].v) / 20.f);
      }
      fwrite(q.data(), 2, q.size(), fp); fwrite(sp.data(), 1, n, fp);
    }
  }
  if (fp) fclose(fp);
  printf("%g %d %d %g %d\n", peak, cnt, peakStep, peakAll, cntAll);
  return 0;
}
