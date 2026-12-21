// Draws a solver dump as a cut-away 3D view. Writes raw RGB24 frames to stdout.
//   render dump.bin W H scale [tilt_deg=16] [stride=1] | ffmpeg -f rawvideo -pix_fmt rgb24 -s WxH -i - ...
// The water in front of the centre plane (y < 0) is removed, so the cavity and the jet are visible.
//   render dump.bin W H scale tilt stride stats|- mode [prefall=0] [frame_dt=0.0015]
// mode 1: a 2D dump, drawn flat. mode 2: a 3D dump, only the centre slice. mode 3: a 3D cut-away with a bright cut face.
// mode 4: a 3D dump seen from above. mode 5: a 2D dump seen from above; a 2D model has no depth, so every row is the same.
// prefall: frames to add before the dump starts. They show the object in free fall above still water.
// Water above the +97 mm line is drawn in coral.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <vector>
using namespace std;

static const float ZS[7] = {0, 40, 100, 150, 210, 260, 300};
static float Lp[7], Rp[7];
static int W, H;
static float S, CT, ST, X0, Y0;
static vector<uint8_t> img;
static vector<float> zb;

static void radii(float z, float &l, float &r) {
  if (z <= 0) { l = Lp[0]; r = Rp[0]; return; }
  if (z >= 300) { l = Lp[6]; r = Rp[6]; return; }
  int s = 0;
  while (s < 5 && z > ZS[s + 1]) s++;
  float t = (z - ZS[s]) / (ZS[s + 1] - ZS[s]);
  l = Lp[s] + t * (Lp[s + 1] - Lp[s]); r = Rp[s] + t * (Rp[s + 1] - Rp[s]);
}
static inline void proj(float x, float y, float z, float &sx, float &sy, float &d) {
  sx = X0 + S * x; sy = Y0 - S * (y * ST + z * CT); d = y * CT - z * ST;
}
static inline void put(int x, int y, float d, float r, float g, float b, float a = 1) {
  if (x < 0 || y < 0 || x >= W || y >= H) return;
  int q = y * W + x;
  if (d > zb[q]) return;
  if (a >= 1) zb[q] = d;
  img[3 * q] = (uint8_t)(img[3 * q] * (1 - a) + r * a);
  img[3 * q + 1] = (uint8_t)(img[3 * q + 1] * (1 - a) + g * a);
  img[3 * q + 2] = (uint8_t)(img[3 * q + 2] * (1 - a) + b * a);
}
static void ball(float x, float y, float z, float rw, float r, float g, float b) {
  float sx, sy, d; proj(x, y, z, sx, sy, d);
  float rp = rw * S; int ir = (int)ceilf(rp);
  for (int dy = -ir; dy <= ir; dy++) for (int dx = -ir; dx <= ir; dx++) {
    float q = (dx * dx + dy * dy) / (rp * rp);
    if (q > 1) continue;
    float nz = sqrtf(1 - q), sh = 0.42f + 0.58f * nz + 0.25f * powf(max(0.f, nz - 0.2f * dx / rp + 0.3f * dy / rp - 0.2f), 12);
    put((int)sx + dx, (int)sy + dy, d - nz * rw, min(255.f, r * sh), min(255.f, g * sh), min(255.f, b * sh));
  }
}
static void line3(float x0, float y0, float z0, float x1, float y1, float z1, float th, float r, float g, float b, float a, float bias) {
  float ax, ay, ad, bx, by, bd; proj(x0, y0, z0, ax, ay, ad); proj(x1, y1, z1, bx, by, bd);
  int n = (int)(max(fabsf(bx - ax), fabsf(by - ay)) * 1.5f) + 1;
  int t2 = (int)ceilf(th / 2);
  for (int i = 0; i <= n; i++) {
    float t = (float)i / n, x = ax + (bx - ax) * t, y = ay + (by - ay) * t, d = ad + (bd - ad) * t + bias;
    for (int dy = -t2; dy <= t2; dy++) for (int dx = -t2; dx <= t2; dx++)
      if (dx * dx + dy * dy <= th * th / 4 + 0.3f) put((int)x + dx, (int)y + dy, d, r, g, b, a);
  }
}

int main(int argc, char **argv) {
  if (argc < 5) return 1;
  FILE *fp = fopen(argv[1], "rb"); if (!fp) return 1;
  W = atoi(argv[2]); H = atoi(argv[3]); S = atof(argv[4]);
  float tilt = argc > 5 ? atof(argv[5]) : 16.f; int stride = argc > 6 ? atoi(argv[6]) : 1;
  CT = cosf(tilt * 0.0174533f); ST = sinf(tilt * 0.0174533f);
  float hd[8]; fread(hd, 4, 8, fp); fread(Lp, 4, 7, fp); fread(Rp, 4, 7, fp);
  float h = hd[0], rad = hd[4], kiss = 197.f;  // the seat does not move: the line is 197 mm above the floor
  X0 = W * 0.5f; Y0 = H - 50.f;
  float water = hd[7] > 0 ? hd[7] : 100.f;
  int k8 = max(1, (int)lroundf(0.216f / (h * h * h / 8000.f)));
  FILE *st = argc > 7 && argv[7][0] != '-' ? fopen(argv[7], "w") : nullptr;
  int mode = argc > 8 ? atoi(argv[8]) : 0;  // 1: a 2D dump, no back half and no cut. 2: a 3D dump, only the centre slice
  bool slab = mode == 1 || mode == 2;
  int prefall = argc > 9 ? atoi(argv[9]) : 0;
  float fdt = argc > 10 ? atof(argv[10]) : 0.0015f;
  float half = 4 * h;                        // the 2D slab is 8 cells thick, so the slice is too  // per frame: time, height that 0.2 ml reaches now
  vector<float> top;
  img.resize(W * H * 3); zb.resize(W * H);
  int frame = 0;
  while (true) {
    int n; float bd[5];
    if (fread(&n, 4, 1, fp) != 1) break;
    fread(bd, 4, 5, fp);
    vector<int16_t> q(n * 3); vector<uint8_t> sp(n);
    fread(q.data(), 2, q.size(), fp); fread(sp.data(), 1, n, fp);
    if (frame++ % stride) continue;
    if (st) {
      top.clear();
      for (int p = 0; p < n; p++) { float z = q[3 * p + 2] / 64.f - water; if (z > 3) top.push_back(z); }
      float h8 = 0;
      if ((int)top.size() >= k8) { nth_element(top.begin(), top.begin() + (k8 - 1), top.end(), greater<float>()); h8 = top[k8 - 1]; }
      fprintf(st, "%.4f %.1f\n", bd[0], h8);
    }
    // Top view: the highest water under each pixel. Colour shows speed, brightness shows height.
    static vector<float> hm, wz; static vector<uint8_t> sm;
    auto drawTop = [&](const float *bd) {
      bool flat = mode == 5;
      float Yc = H * 0.5f;
      auto bowlF = [&](float wx, float wy, float z) {
        float l, r; radii(z, l, r); float a = wx < 0 ? l : r, b = 0.5f * (l + r);
        return flat ? fabsf(wx) / a - 1 : sqrtf(wx * wx / (a * a) + wy * wy / (b * b)) - 1;
      };
      if (wz.empty()) {  // height of the dry bowl wall under each pixel; -1 outside the rim
        wz.assign(W * H, -1);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
          float wx = (x - X0) / S, wy = (Yc - y) / S;
          if (bowlF(wx, wy, 300) > 0) continue;
          if (bowlF(wx, wy, 0) <= 0) { wz[y * W + x] = 0; continue; }
          float lo = 0, hi = 300;
          for (int it = 0; it < 12; it++) { float mid = 0.5f * (lo + hi); if (bowlF(wx, wy, mid) > 0) lo = mid; else hi = mid; }
          wz[y * W + x] = hi;
        }
      }
      hm.assign(W * H, -1e9f); sm.assign(W * H, 0);
      float rp = max(1.6f, 0.55f * h * S); int ir = (int)ceilf(rp);
      for (int p = 0; p < n; p++) {
        float z = q[3 * p + 2] / 64.f;
        int cx = (int)lroundf(X0 + S * q[3 * p] / 64.f), cy = flat ? 0 : (int)lroundf(Yc - S * q[3 * p + 1] / 64.f);
        for (int dy = flat ? 0 : -ir; dy <= (flat ? 0 : ir); dy++) for (int dx = -ir; dx <= ir; dx++) {
          if (dx * dx + dy * dy > rp * rp) continue;
          int X = cx + dx, Y = cy + dy;
          if (X < 0 || Y < 0 || X >= W || Y >= H) continue;
          if (z > hm[Y * W + X]) { hm[Y * W + X] = z; sm[Y * W + X] = sp[p]; }
        }
      }
      if (flat) {  // smooth the single row a little, so one stray marker does not draw a hard line
        vector<float> t(hm.begin(), hm.begin() + W);
        for (int x = 2; x < W - 2; x++) { float m = 0; int c = 0; for (int e = -2; e <= 2; e++) if (t[x + e] > -1e8f) { m += t[x + e]; c++; } if (c >= 4 && t[x] > -1e8f && t[x] < kiss) hm[x] = m / c; }
      }
      if (flat) for (int y = 1; y < H; y++) for (int x = 0; x < W; x++) { hm[y * W + x] = hm[x]; sm[y * W + x] = sm[x]; }
      for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        int k = y * W + x;
        float r = 9, g = 12, b = 18, z = hm[k], wall = wz[k];
        float dx = (x - X0) / S - bd[1], dy = flat ? 0 : (Yc - y) / S - bd[2], d2 = dx * dx + dy * dy;
        float bz = d2 < rad * rad && rad > 2 ? bd[3] + sqrtf(rad * rad - d2) : -1e9f;
        if (wall >= 0 && bz > z && bz > wall) {  // the object
          float nz = sqrtf(1 - d2 / (rad * rad)), sh = 0.42f + 0.58f * nz;
          r = 214 * sh; g = 170 * sh; b = 104 * sh;
        } else if (wall >= 0 && z > -1e8f) {     // water
          float t = min(1.f, sm[k] * 20.f / 2600.f), d = z - water;
          if (z >= kiss) { r = 255; g = 112; b = 98; }
          else {
            if (t < 0.5f) { float c = t * 2; r = 22 + 40 * c; g = 96 + 96 * c; b = 150 + 82 * c; }
            else { float c = t * 2 - 1; r = 62 + 180 * c; g = 192 + 58 * c; b = 232 + 23 * c; }
            float dark = d < 0 ? max(0.3f, 1 + d / 80) : 1, up = min(max(d / 70, 0.f), 1.f) * 0.7f;
            float sl = 0;  // light from the upper left
            if (x >= 3 && y >= 3 && x < W - 3 && y < H - 3) {
              float a = hm[k - 3], c = hm[k + 3], e = hm[k - 3 * W], f = hm[k + 3 * W];
              if (a > -1e8f && c > -1e8f && e > -1e8f && f > -1e8f) sl = ((a - c) + (e - f)) * S / 6;
            }
            float sh = min(max(1 + 0.35f * sl, 0.6f), 1.5f) * dark;
            r = min(255.f, (r + (255 - r) * up) * sh); g = min(255.f, (g + (255 - g) * up) * sh); b = min(255.f, (b + (255 - b) * up) * sh);
          }
        } else if (wall >= 0) {                  // dry bowl
          float c = 24 + 46 * wall / 300; r = c * 0.82f; g = c * 0.92f; b = c * 1.08f;
        }
        if (wall >= 0) {  // rim line
          bool edge = false;
          for (int e = -2; e <= 2 && !edge; e++) {
            if (x + e >= 0 && x + e < W && wz[k + e] < 0) edge = true;
            if (y + e >= 0 && y + e < H && wz[k + e * W] < 0) edge = true;
          }
          if (edge) { r = 226; g = 232; b = 240; }
        }
        img[3 * k] = (uint8_t)r; img[3 * k + 1] = (uint8_t)g; img[3 * k + 2] = (uint8_t)b;
      }
      fwrite(img.data(), 1, img.size(), stdout);
    };
    auto draw = [&](const float *bd) {
    if (mode >= 4) { drawTop(bd); return; }
    for (int p = 0; p < W * H; p++) { img[3 * p] = 9; img[3 * p + 1] = 12; img[3 * p + 2] = 18; zb[p] = 1e9f; }
    // back half of the bowl: rings and ribs
    for (int ring = 0; ring < 7 && !slab; ring++) {
      float z = ZS[ring], l, r; radii(z, l, r); float b = 0.5f * (l + r);
      for (int s = 0; s < 64; s++) {
        float a0 = 3.14159265f * s / 64, a1 = 3.14159265f * (s + 1) / 64;
        auto pt = [&](float a, float &x, float &y) { float c = cosf(a); x = (c < 0 ? l : r) * c; y = b * sinf(a); };
        float x0, y0, x1, y1; pt(a0, x0, y0); pt(a1, x1, y1);
        line3(x0, y0, z, x1, y1, z, ring == 6 ? 3 : 1.5f, 70, 84, 104, ring == 6 ? 0.9f : 0.45f, 2);
      }
    }
    // water markers behind the cut plane
    for (int p = 0; p < n; p++) {
      float x = q[3 * p] / 64.f, y = q[3 * p + 1] / 64.f, z = q[3 * p + 2] / 64.f;
      if (y < 0 && !slab) continue;
      if (mode == 2 && fabsf(y) > half) continue;
      float t = min(1.f, sp[p] * 20.f / 2600.f), fog = slab ? 1.f : 1 - 0.45f * min(1.f, y / 210.f);
      float r, g, b;
      if (z >= kiss) { r = 255; g = 112; b = 98; fog = max(fog, 0.85f); }
      else if (t < 0.5f) { float k = t * 2; r = 22 + 40 * k; g = 96 + 96 * k; b = 150 + 82 * k; }
      else { float k = t * 2 - 1; r = 62 + 180 * k; g = 192 + 58 * k; b = 232 + 23 * k; }
      // airborne water is drawn at least 3 px wide, so a thin jet stays visible on fine grids
      if (mode == 3 && y > half) { r *= 0.5f; g *= 0.5f; b *= 0.5f; }  // water behind the cut face is dimmed
      float rw = h * 0.34f;
      if (z > water + 12) rw = max(rw, 3.0f / S);
      ball(x, y, z, rw, r * fog, g * fog, b * fog);
    }
    // the sphere
    // in the flat views the object is drawn in front, as its cut face
    if (rad > 2) ball(bd[1], slab ? -1e4f : bd[2], bd[3], rad, 214, 170, 104);
    // bowl profile on the cut plane, the floor, the still-water mark and the +97 mm line
    for (int s = 0; s < 6; s++) {
      line3(-Lp[s], 0, ZS[s], -Lp[s + 1], 0, ZS[s + 1], 5, 226, 232, 240, 1, -400);
      line3(Rp[s], 0, ZS[s], Rp[s + 1], 0, ZS[s + 1], 5, 226, 232, 240, 1, -400);
    }
    line3(-Lp[0], 0, 0, Rp[0], 0, 0, 5, 226, 232, 240, 1, -400);
    for (int s = -27; s < 27; s += 2) line3(s * 8.f, 0, kiss, s * 8.f + 8, 0, kiss, 2.5f, 255, 112, 98, 0.95f, -500);
    fwrite(img.data(), 1, img.size(), stdout);
    };
    for (; prefall > 0; prefall--) {  // go back in time: the object rises, the water does not move
      float sb = prefall * fdt, b2[5] = {bd[0] - sb, bd[1], bd[2], bd[3] - bd[4] * sb - 4905.f * sb * sb, bd[4] + 9810.f * sb};
      draw(b2);
    }
    draw(bd);
  }
  if (st) fclose(st);
  return 0;
}
