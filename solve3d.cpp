// Poseidon's Kiss in 3D.
// A FLIP/PIC free-surface solver with a falling sphere that the water can push back.
// Units: mm and seconds. Water density is 1.
// Written by Claude Fable 5.2. No code from the 2D study is used.
//
// Usage:
//   solve3d L0..L300 R0..R300 offx offy radius density [h=6] [T=0.6] [seed=1] [dump.bin] [dumpEvery=0.004]
// Prints one line:
//   peak_mm h8_mm n97 vol97_ml escaped_ml maxdepth_mm steps unknowns
//
// peak_mm    highest marker above still water at any time
// h8_mm      highest level that at least 8 markers (0.2 ml at h=6) reach at the same time
// n97        most markers above the +97 mm line at the same time
// vol97_ml   the same, as water volume
// escaped_ml water that left the bowl over the rim

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>
#include <chrono>
using namespace std;
static double TM[8];
static inline double now() { return chrono::duration<double>(chrono::steady_clock::now().time_since_epoch()).count(); }

static const float GRAV = 9810.f;
static float WATER = 100.f;   // still water depth, mm
static float TOP = 384.f;     // height of the domain, mm
static const float LINE = 97.f;
static const float DROP = 230.f;
static bool SLAB = false;      // POS_SLAB=1: the 2D model. A thin slab, a flat bowl profile and a log in place of the sphere.
static const float ZS[7] = {0, 40, 100, 150, 210, 260, 300};
enum { AIR = 0, FLUID = 1, SOLID = 2, BODY = 3 };

struct Bowl {
  float L[7], R[7];
  bool open = false;  // dam-break check: no bowl, only a box
  void radii(float z, float &l, float &r) const {
    if (z <= 0) { l = L[0]; r = R[0]; return; }
    if (z >= 300) { l = L[6]; r = R[6]; return; }
    int s = 0;
    while (s < 5 && z > ZS[s + 1]) s++;
    float t = (z - ZS[s]) / (ZS[s + 1] - ZS[s]);
    l = L[s] + t * (L[s + 1] - L[s]);
    r = R[s] + t * (R[s + 1] - R[s]);
  }
  // Each height is two half-ellipses. The left-right slice at y = 0 equals the 2D profile.
  // Returns s - 1, where s = 1 on the wall. Negative means inside.
  float f(float x, float y, float z) const {
    if (open) return -1.f;
    float l, r;
    radii(z, l, r);
    float a = x < 0 ? l : r, b = 0.5f * (l + r);
    if (SLAB) return fabsf(x) / a - 1.f;
    return sqrtf((x * x) / (a * a) + (y * y) / (b * b)) - 1.f;
  }
};

struct Sim {
  int NX, NY, NZ;
  float h, HX, HY;
  Bowl bowl;
  vector<float> u, v, w, uo, vo, wo, wu, wv, ww;
  vector<uint8_t> vu, vv, vw;
  vector<uint8_t> type, wall;
  vector<float> dens, P, rhs;
  vector<int> id;
  vector<float> px, py, pz, pvx, pvy, pvz;
  float cx, cy, cz, rad, rho;
  float Vx = 0, Vy = 0, Vz = 0;
  float dens0 = 0;
  float alpha = 0.95f, driftK = 0.f, driftT = 1.f;
  double escaped = 0;
  int unknowns = 0, lastIt = 0;

  inline int C(int i, int j, int k) const { return (k * NY + j) * NX + i; }
  inline int U(int i, int j, int k) const { return (k * NY + j) * (NX + 1) + i; }
  inline int V(int i, int j, int k) const { return (k * (NY + 1) + j) * NX + i; }
  inline int W(int i, int j, int k) const { return (k * NY + j) * NX + i; }
  inline float X(int i) const { return (i + 0.5f) * h - HX; }
  inline float Y(int j) const { return (j + 0.5f) * h - HY; }
  inline float Z(int k) const { return (k + 0.5f) * h; }
  inline int T(int i, int j, int k) const {
    if (k < 0) return SOLID;
    if (bowl.open && (i < 0 || j < 0 || i >= NX || j >= NY)) return SOLID;
    if (SLAB && (j < 0 || j >= NY)) return SOLID;
    if (i < 0 || j < 0 || i >= NX || j >= NY || k >= NZ) return AIR;
    return type[C(i, j, k)];
  }

  void init(const Bowl &b, float hh, float ox, float oy, float r, float density, unsigned seed) {
    bowl = b; h = hh; rad = r; rho = density;
    NX = NY = (int)ceilf(432.f / h); NZ = (int)ceilf(TOP / h);
    if (SLAB) { NY = 8; oy = 0; }
    HX = NX * h * 0.5f; HY = NY * h * 0.5f;
    int nc = NX * NY * NZ;
    u.assign((NX + 1) * NY * NZ, 0); v.assign(NX * (NY + 1) * NZ, 0); w.assign(NX * NY * (NZ + 1), 0);
    uo = u; vo = v; wo = w; wu = u; wv = v; ww = w;
    vu.assign(u.size(), 0); vv.assign(v.size(), 0); vw.assign(w.size(), 0);
    type.assign(nc, AIR); wall.assign(nc, 0); dens.assign(nc, 0); P.assign(nc, 0); rhs.assign(nc, 0); id.assign(nc, -1);
    for (int k = 0; k < NZ; k++) for (int j = 0; j < NY; j++) for (int i = 0; i < NX; i++)
      if (Z(k) <= 300 && bowl.f(X(i), Y(j), Z(k)) >= 0) wall[C(i, j, k)] = 1;
    cx = ox; cy = oy; cz = WATER + h + rad;
    Vz = -sqrtf(2 * GRAV * (DROP - h));
    mt19937 rng(seed);
    uniform_real_distribution<float> jit(0.05f, 0.45f);
    for (int k = 0; k < NZ; k++) for (int j = 0; j < NY; j++) for (int i = 0; i < NX; i++) {
      if (wall[C(i, j, k)]) continue;
      for (int s = 0; s < 8; s++) {
        float x = X(i) - 0.5f * h + ((s & 1) * 0.5f + jit(rng)) * h;
        float y = Y(j) - 0.5f * h + (((s >> 1) & 1) * 0.5f + jit(rng)) * h;
        float z = Z(k) - 0.5f * h + (((s >> 2) & 1) * 0.5f + jit(rng)) * h;
        if (z >= WATER || bowl.f(x, y, z) >= -0.01f) continue;
        px.push_back(x); py.push_back(y); pz.push_back(z);
        pvx.push_back(0); pvy.push_back(0); pvz.push_back(0);
      }
    }
  }

  // Dam-break check (Martin and Moyce 1952): a column of width a and height n2*a against the left wall.
  void initDam(float hh, float a, float n2) {
    bowl.open = true; h = hh; rad = 0; rho = 1;
    NX = (int)ceilf(432.f / h); NY = 8; NZ = (int)ceilf(TOP / h);
    HX = NX * h * 0.5f; HY = NY * h * 0.5f;
    int nc = NX * NY * NZ;
    u.assign((NX + 1) * NY * NZ, 0); v.assign(NX * (NY + 1) * NZ, 0); w.assign(NX * NY * (NZ + 1), 0);
    uo = u; vo = v; wo = w; wu = u; wv = v; ww = w;
    vu.assign(u.size(), 0); vv.assign(v.size(), 0); vw.assign(w.size(), 0);
    type.assign(nc, AIR); wall.assign(nc, 0); dens.assign(nc, 0); P.assign(nc, 0); rhs.assign(nc, 0); id.assign(nc, -1);
    cx = cy = 0; cz = 1e6f; Vz = 0;
    mt19937 rng(1);
    uniform_real_distribution<float> jit(0.05f, 0.45f);
    for (int k = 0; k < NZ; k++) for (int j = 0; j < NY; j++) for (int i = 0; i < NX; i++)
      for (int s = 0; s < 8; s++) {
        float x = X(i) - 0.5f * h + ((s & 1) * 0.5f + jit(rng)) * h;
        float y = Y(j) - 0.5f * h + (((s >> 1) & 1) * 0.5f + jit(rng)) * h;
        float z = Z(k) - 0.5f * h + (((s >> 2) & 1) * 0.5f + jit(rng)) * h;
        if (x + HX >= a || z >= n2 * a) continue;
        px.push_back(x); py.push_back(y); pz.push_back(z);
        pvx.push_back(0); pvy.push_back(0); pvz.push_back(0);
      }
  }

  // Trilinear weights for a staggered component with offsets (ox, oy, oz) in cells.
  inline void stencil(float x, float y, float z, float ox, float oy, float oz, int nx, int ny, int nz,
                      int &i0, int &j0, int &k0, float &fx, float &fy, float &fz) const {
    float gx = (x + HX) / h - ox, gy = (y + HY) / h - oy, gz = z / h - oz;
    gx = min(max(gx, 0.f), nx - 1.001f); gy = min(max(gy, 0.f), ny - 1.001f); gz = min(max(gz, 0.f), nz - 1.001f);
    i0 = (int)gx; j0 = (int)gy; k0 = (int)gz;
    fx = gx - i0; fy = gy - j0; fz = gz - k0;
  }

  void splat(vector<float> &g, vector<float> &wg, const vector<float> &pv, float ox, float oy, float oz, int nx, int ny, int nz) {
    fill(g.begin(), g.end(), 0.f); fill(wg.begin(), wg.end(), 0.f);
    size_t n = px.size();
    for (size_t p = 0; p < n; p++) {
      int i0, j0, k0; float fx, fy, fz;
      stencil(px[p], py[p], pz[p], ox, oy, oz, nx, ny, nz, i0, j0, k0, fx, fy, fz);
      for (int c = 0; c < 8; c++) {
        int di = c & 1, dj = (c >> 1) & 1, dk = c >> 2;
        float wt = (di ? fx : 1 - fx) * (dj ? fy : 1 - fy) * (dk ? fz : 1 - fz);
        int q = ((k0 + dk) * ny + (j0 + dj)) * nx + (i0 + di);
        g[q] += wt * pv[p]; wg[q] += wt;
      }
    }
    for (size_t q = 0; q < g.size(); q++) g[q] = wg[q] > 0 ? g[q] / wg[q] : 0.f;
  }

  void gather(const vector<float> &g, const vector<float> &go, const vector<uint8_t> &valid, vector<float> &pv,
              float ox, float oy, float oz, int nx, int ny, int nz) {
    size_t n = px.size();
    for (size_t p = 0; p < n; p++) {
      int i0, j0, k0; float fx, fy, fz;
      stencil(px[p], py[p], pz[p], ox, oy, oz, nx, ny, nz, i0, j0, k0, fx, fy, fz);
      float s = 0, a = 0, d = 0;
      for (int c = 0; c < 8; c++) {
        int di = c & 1, dj = (c >> 1) & 1, dk = c >> 2;
        int q = ((k0 + dk) * ny + (j0 + dj)) * nx + (i0 + di);
        if (!valid[q]) continue;
        float wt = (di ? fx : 1 - fx) * (dj ? fy : 1 - fy) * (dk ? fz : 1 - fz);
        s += wt; a += wt * g[q]; d += wt * (g[q] - go[q]);
      }
      if (s > 1e-6f) pv[p] = alpha * (pv[p] + d / s) + (1 - alpha) * (a / s);
    }
  }

  inline bool inBody(float x, float y, float z) const {
    float dx = x - cx, dy = SLAB ? 0.f : y - cy, dz = z - cz;
    return dx * dx + dy * dy + dz * dz < rad * rad;
  }

  void collide() {
    size_t n = px.size(), m = 0;
    const float e = 0.25f;
    for (size_t p = 0; p < n; p++) {
      float x = px[p], y = py[p], z = pz[p], vx = pvx[p], vy = pvy[p], vz = pvz[p];
      // sphere
      float dx = x - cx, dy = SLAB ? 0.f : y - cy, dz = z - cz, d2 = dx * dx + dy * dy + dz * dz;
      if (d2 < rad * rad) {
        float d = sqrtf(max(d2, 1e-6f)), nx = dx / d, ny = dy / d, nz = dz / d;
        x = cx + nx * rad; if (!SLAB) y = cy + ny * rad; z = cz + nz * rad;
        float vn = (vx - Vx) * nx + (vy - Vy) * ny + (vz - Vz) * nz;
        if (vn < 0) { vx -= vn * nx; vy -= vn * ny; vz -= vn * nz; }
      }
      // floor
      if (z < e) { z = e; if (vz < 0) vz = 0; }
      // bowl wall, up to the rim
      if (z <= 300) {
        for (int it = 0; it < 3; it++) {
          float f0 = bowl.f(x, y, z);
          if (f0 < -0.005f) break;
          float gx = (bowl.f(x + e, y, z) - bowl.f(x - e, y, z)) / (2 * e);
          float gy = (bowl.f(x, y + e, z) - bowl.f(x, y - e, z)) / (2 * e);
          float gz = (bowl.f(x, y, z + e) - bowl.f(x, y, max(z - e, 0.f))) / (z >= e ? 2 * e : z + e);
          float g2 = gx * gx + gy * gy + gz * gz;
          if (g2 < 1e-12f) break;
          float step = (f0 + 0.01f) / g2;
          x -= gx * step; y -= gy * step; z -= gz * step;
          if (z < e) z = e;
          float gl = sqrtf(g2), vn = (vx * gx + vy * gy + vz * gz) / gl;
          if (vn > 0) { vx -= vn * gx / gl; vy -= vn * gy / gl; vz -= vn * gz / gl; }
        }
      }
      if (bowl.open) {
        if (x < -HX + e) { x = -HX + e; if (vx < 0) vx = 0; }
        if (x > HX - e) { x = HX - e; if (vx > 0) vx = 0; }
        if (y < -HY + e) { y = -HY + e; if (vy < 0) vy = 0; }
        if (y > HY - e) { y = HY - e; if (vy > 0) vy = 0; }
        if (z > NZ * h - e) { z = NZ * h - e; if (vz > 0) vz = 0; }
        px[m] = x; py[m] = y; pz[m] = z; pvx[m] = vx; pvy[m] = vy; pvz[m] = vz; m++;
        continue;
      }
      if (SLAB) {  // the slab has flat, frictionless front and back walls
        if (y < -HY + e) { y = -HY + e; if (vy < 0) vy = 0; }
        if (y > HY - e) { y = HY - e; if (vy > 0) vy = 0; }
      }
      // water that leaves the bowl is gone
      bool out = fabsf(x) > HX - e || (!SLAB && fabsf(y) > HY - e) || z > NZ * h - e;
      if (!out && z > 300) { float l, r; bowl.radii(300, l, r); float a = x < 0 ? l : r, b = 0.5f * (l + r); out = (x * x) / (a * a) + (SLAB ? 0.f : (y * y) / (b * b)) > 1.1f; }
      if (out) { escaped += 1; continue; }
      px[m] = x; py[m] = y; pz[m] = z; pvx[m] = vx; pvy[m] = vy; pvz[m] = vz; m++;
    }
    px.resize(m); py.resize(m); pz.resize(m); pvx.resize(m); pvy.resize(m); pvz.resize(m);
  }

  void classify() {
    int nc = NX * NY * NZ;
    for (int q = 0; q < nc; q++) type[q] = wall[q] ? SOLID : AIR;
    fill(dens.begin(), dens.end(), 0.f);
    size_t n = px.size();
    for (size_t p = 0; p < n; p++) {
      int i = (int)((px[p] + HX) / h), j = (int)((py[p] + HY) / h), k = (int)(pz[p] / h);
      if (i < 0 || j < 0 || k < 0 || i >= NX || j >= NY || k >= NZ) continue;
      int q = C(i, j, k);
      if (type[q] == AIR) type[q] = FLUID;
      dens[q] += 1;
    }
    int i0 = max(0, (int)((cx - rad + HX) / h) - 1), i1 = min(NX - 1, (int)((cx + rad + HX) / h) + 1);
    int j0 = max(0, (int)((cy - rad + HY) / h) - 1), j1 = min(NY - 1, (int)((cy + rad + HY) / h) + 1);
    int k0 = max(0, (int)((cz - rad) / h) - 1), k1 = min(NZ - 1, (int)((cz + rad) / h) + 1);
    for (int k = k0; k <= k1; k++) for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) {
      int q = C(i, j, k);
      if (type[q] == SOLID) continue;
      int in = 0;
      for (int s = 0; s < 8; s++)
        in += inBody(X(i) + ((s & 1) - 0.5f) * 0.5f * h, Y(j) + (((s >> 1) & 1) - 0.5f) * 0.5f * h, Z(k) + ((s >> 2) - 0.5f) * 0.5f * h);
      if (in >= 4) type[q] = BODY;
    }
  }

  // Wall faces carry zero. Faces of the sphere carry its velocity.
  void boundaries(float bx, float by, float bz) {
    for (int k = 0; k < NZ; k++) for (int j = 0; j < NY; j++) for (int i = 0; i <= NX; i++) {
      int a = T(i - 1, j, k), b = T(i, j, k), q = U(i, j, k);
      vu[q] = 0;
      if (a == SOLID || b == SOLID) { u[q] = 0; vu[q] = (a == FLUID || b == FLUID || a == BODY || b == BODY); }
      else if (a == BODY || b == BODY) { u[q] = bx; vu[q] = 1; }
      else if (a == FLUID || b == FLUID) vu[q] = 1;
    }
    for (int k = 0; k < NZ; k++) for (int j = 0; j <= NY; j++) for (int i = 0; i < NX; i++) {
      int a = T(i, j - 1, k), b = T(i, j, k), q = V(i, j, k);
      vv[q] = 0;
      if (a == SOLID || b == SOLID) { v[q] = 0; vv[q] = (a == FLUID || b == FLUID || a == BODY || b == BODY); }
      else if (a == BODY || b == BODY) { v[q] = by; vv[q] = 1; }
      else if (a == FLUID || b == FLUID) vv[q] = 1;
    }
    for (int k = 0; k <= NZ; k++) for (int j = 0; j < NY; j++) for (int i = 0; i < NX; i++) {
      int a = T(i, j, k - 1), b = T(i, j, k), q = W(i, j, k);
      vw[q] = 0;
      if (a == SOLID || b == SOLID) { w[q] = 0; vw[q] = (a == FLUID || b == FLUID || a == BODY || b == BODY); }
      else if (a == BODY || b == BODY) { w[q] = bz; vw[q] = 1; }
      else if (a == FLUID || b == FLUID) vw[q] = 1;
    }
  }

  // Variable-density pressure projection. The sphere is part of the solve, with its own density,
  // so the pressure field already knows how hard the sphere is to stop.
  int project(float dt) {
    struct Row { int c; int nb[6]; float cf[6]; float diag; };
    static vector<Row> rows;
    rows.clear();
    int nc = NX * NY * NZ;
    for (int q = 0; q < nc; q++) id[q] = -1;
    const int DI[6] = {-1, 1, 0, 0, 0, 0}, DJ[6] = {0, 0, -1, 1, 0, 0}, DK[6] = {0, 0, 0, 0, -1, 1};
    for (int k = 0; k < NZ; k++) for (int j = 0; j < NY; j++) for (int i = 0; i < NX; i++) {
      int q = C(i, j, k), t = type[q];
      if (t != FLUID && t != BODY) continue;
      id[q] = (int)rows.size();
      Row r; r.c = q; r.diag = 0;
      for (int s = 0; s < 6; s++) { r.nb[s] = -1; r.cf[s] = 0; }
      rows.push_back(r);
    }
    int n = (int)rows.size();
    unknowns = max(unknowns, n);
    if (!n) return 0;
    static vector<float> b, x, r, z, p, Ap;
    b.assign(n, 0); x.assign(n, 0); r.resize(n); z.resize(n); p.resize(n); Ap.resize(n);
    for (int m = 0; m < n; m++) {
      Row &row = rows[m];
      int q = row.c, i = q % NX, j = (q / NX) % NY, k = q / (NX * NY);
      float rc = type[q] == BODY ? rho : 1.f;
      for (int s = 0; s < 6; s++) {
        int ti = i + DI[s], tj = j + DJ[s], tk = k + DK[s], t = T(ti, tj, tk);
        if (t == SOLID) continue;
        if (t == AIR) { row.diag += 1.f / rc; continue; }
        int qn = C(ti, tj, tk);
        float rn = t == BODY ? rho : 1.f, cf = 2.f / (rc + rn);
        row.diag += cf; row.cf[s] = cf; row.nb[s] = id[qn];
      }
      float div = u[U(i + 1, j, k)] - u[U(i, j, k)] + v[V(i, j + 1, k)] - v[V(i, j, k)] + w[W(i, j, k + 1)] - w[W(i, j, k)];
      float drift = 0;
      if (type[q] == FLUID && driftK > 0) drift = driftK * min(max(dens[q] / dens0 - driftT, 0.f), 1.f) * h / dt;
      b[m] = -div + drift;
      x[m] = P[q];
    }
    auto mul = [&](const vector<float> &in, vector<float> &out) {
      for (int m = 0; m < n; m++) {
        const Row &row = rows[m];
        float a = row.diag * in[m];
        for (int s = 0; s < 6; s++) if (row.nb[s] >= 0) a -= row.cf[s] * in[row.nb[s]];
        out[m] = a;
      }
    };
    // Modified incomplete Cholesky preconditioner, level 0 (Bridson, Fluid Simulation for Computer Graphics).
    static vector<float> pre, qq;
    pre.assign(n, 0); qq.resize(n);
    for (int m = 0; m < n; m++) {
      const Row &row = rows[m];
      float e = row.diag;
      const int lo[3] = {0, 2, 4}, oa[3] = {3, 1, 1}, ob[3] = {5, 5, 3};
      for (int a = 0; a < 3; a++) {
        int nbm = row.nb[lo[a]];
        if (nbm < 0) continue;
        float c = row.cf[lo[a]], pp = pre[nbm];
        e -= c * c * pp * pp + 0.97f * c * (rows[nbm].cf[oa[a]] + rows[nbm].cf[ob[a]]) * pp * pp;
      }
      if (e < 0.25f * row.diag) e = row.diag;
      pre[m] = e > 0 ? 1.f / sqrtf(e) : 0.f;
    }
    auto precond = [&](const vector<float> &in, vector<float> &out) {
      for (int m = 0; m < n; m++) {
        const Row &row = rows[m];
        float t = in[m];
        for (int a = 0; a < 6; a += 2) if (row.nb[a] >= 0) t += row.cf[a] * pre[row.nb[a]] * qq[row.nb[a]];
        qq[m] = t * pre[m];
      }
      for (int m = n - 1; m >= 0; m--) {
        const Row &row = rows[m];
        float t = qq[m];
        for (int a = 1; a < 6; a += 2) if (row.nb[a] >= 0) t += row.cf[a] * pre[m] * out[row.nb[a]];
        out[m] = t * pre[m];
      }
    };
    mul(x, Ap);
    double rz = 0, bb = 0;
    for (int m = 0; m < n; m++) { r[m] = b[m] - Ap[m]; bb += (double)b[m] * b[m]; }
    precond(r, z);
    for (int m = 0; m < n; m++) { p[m] = z[m]; rz += (double)r[m] * z[m]; }
    double tol = 1e-8 * max(bb, 1e-12);
    int it = 0;
    for (; it < 400; it++) {
      double rr = 0;
      for (int m = 0; m < n; m++) rr += (double)r[m] * r[m];
      if (rr <= tol) break;
      mul(p, Ap);
      double pAp = 0;
      for (int m = 0; m < n; m++) pAp += (double)p[m] * Ap[m];
      if (pAp <= 0) break;
      float a = (float)(rz / pAp);
      double rz2 = 0;
      for (int m = 0; m < n; m++) { x[m] += a * p[m]; r[m] -= a * Ap[m]; }
      precond(r, z);
      for (int m = 0; m < n; m++) rz2 += (double)r[m] * z[m];
      float be = (float)(rz2 / rz); rz = rz2;
      for (int m = 0; m < n; m++) p[m] = z[m] + be * p[m];
    }
    fill(P.begin(), P.end(), 0.f);
    for (int m = 0; m < n; m++) P[rows[m].c] = x[m];
    auto upd = [&](float &vel, int ta, int tb, int qa, int qb) {
      if (ta == SOLID || tb == SOLID) return;
      bool fa = ta == FLUID || ta == BODY, fb = tb == FLUID || tb == BODY;
      if (!fa && !fb) return;
      float ra = ta == BODY ? rho : 1.f, rb = tb == BODY ? rho : 1.f;
      float rf = fa && fb ? 0.5f * (ra + rb) : (fa ? ra : rb);
      vel -= ((fb ? P[qb] : 0.f) - (fa ? P[qa] : 0.f)) / rf;
    };
    for (int k = 0; k < NZ; k++) for (int j = 0; j < NY; j++) for (int i = 1; i < NX; i++)
      upd(u[U(i, j, k)], type[C(i - 1, j, k)], type[C(i, j, k)], C(i - 1, j, k), C(i, j, k));
    for (int k = 0; k < NZ; k++) for (int j = 1; j < NY; j++) for (int i = 0; i < NX; i++)
      upd(v[V(i, j, k)], type[C(i, j - 1, k)], type[C(i, j, k)], C(i, j - 1, k), C(i, j, k));
    for (int k = 1; k < NZ; k++) for (int j = 0; j < NY; j++) for (int i = 0; i < NX; i++)
      upd(w[W(i, j, k)], type[C(i, j, k - 1)], type[C(i, j, k)], C(i, j, k - 1), C(i, j, k));
    return it;
  }

  // The sphere takes the mean velocity that the projection left inside it.
  void bodyVelocity() {
    double sx = 0, sy = 0, sz = 0; int n = 0;
    for (int k = 0; k < NZ; k++) for (int j = 0; j < NY; j++) for (int i = 0; i < NX; i++) {
      if (type[C(i, j, k)] != BODY) continue;
      sx += 0.5 * (u[U(i, j, k)] + u[U(i + 1, j, k)]);
      sy += 0.5 * (v[V(i, j, k)] + v[V(i, j + 1, k)]);
      sz += 0.5 * (w[W(i, j, k)] + w[W(i, j, k + 1)]);
      n++;
    }
    if (n) { Vx = (float)(sx / n); Vy = SLAB ? 0.f : (float)(sy / n); Vz = (float)(sz / n); }
  }

  void moveBody(float dt) {
    float ox = cx, oy = cy, oz = cz;
    cx += Vx * dt; cy += Vy * dt; cz += Vz * dt;
    if (cz - rad < 0) { cz = rad; Vx = Vy = 0; if (Vz < 0) Vz = 0; }
    bool hit = false;
    for (int a = 0; a < 16 && !hit; a++) for (int b = -3; b <= 0 && !hit; b++) {
      float th = a * 0.3926991f, ph = b * 0.5235988f;
      float x = cx + rad * cosf(ph) * cosf(th), y = cy + rad * cosf(ph) * sinf(th), z = cz + rad * sinf(ph);
      if (z <= 300 && z >= 0 && bowl.f(x, y, z) > 0) hit = true;
    }
    if (hit) { cx = ox; cy = oy; cz = oz; Vx = Vy = Vz = 0; }
  }

  float maxSpeed() const {
    float m = bowl.open ? 0.f : Vx * Vx + Vy * Vy + Vz * Vz;
    for (size_t p = 0; p < px.size(); p++) m = max(m, pvx[p] * pvx[p] + pvy[p] * pvy[p] + pvz[p] * pvz[p]);
    return sqrtf(m);
  }

  void step(float dt) {
    double t0 = now();
    size_t n = px.size();
    for (size_t p = 0; p < n; p++) {
      pvz[p] -= GRAV * dt;
      px[p] += pvx[p] * dt; py[p] += pvy[p] * dt; pz[p] += pvz[p] * dt;
    }
    collide();
    double t1 = now(); TM[0] += t1 - t0;
    splat(u, wu, pvx, 0, 0.5f, 0.5f, NX + 1, NY, NZ);
    splat(v, wv, pvy, 0.5f, 0, 0.5f, NX, NY + 1, NZ);
    splat(w, ww, pvz, 0.5f, 0.5f, 0, NX, NY, NZ + 1);
    double t2 = now(); TM[1] += t2 - t1;
    classify();
    dens0 = 8.f;
    boundaries(Vx, Vy, bowl.open ? 0.f : Vz - GRAV * dt);
    uo = u; vo = v; wo = w;
    double t3 = now(); TM[2] += t3 - t2;
    lastIt = project(dt);
    double t4 = now(); TM[3] += t4 - t3;
    bodyVelocity();
    boundaries(Vx, Vy, Vz);
    double t5 = now(); TM[4] += t5 - t4;
    gather(u, uo, vu, pvx, 0, 0.5f, 0.5f, NX + 1, NY, NZ);
    gather(v, vo, vv, pvy, 0.5f, 0, 0.5f, NX, NY + 1, NZ);
    gather(w, wo, vw, pvz, 0.5f, 0.5f, 0, NX, NY, NZ + 1);
    moveBody(dt);
    TM[5] += now() - t5;
  }
};

int main(int argc, char **argv) {
  if (argc >= 2 && !strcmp(argv[1], "dam")) {
    // solve3d dam a n2 h   -> prints t, front position, T = n t sqrt(g/a), Z = front/a
    float a = atof(argv[2]), n2 = atof(argv[3]), h = atof(argv[4]);
    Sim s;
    if (getenv("POS_DRIFT")) s.driftK = atof(getenv("POS_DRIFT"));
    if (getenv("POS_DRIFT_T")) s.driftT = atof(getenv("POS_DRIFT_T"));
    s.initDam(h, a, n2);
    float t = 0, lastZ = 0;
    while (true) {
      float dt = min(0.0015f * h / 6.f, 0.8f * h / max(s.maxSpeed(), 1.f));
      s.step(dt); t += dt;
      vector<float> xs(s.px.size());
      for (size_t p = 0; p < xs.size(); p++) xs[p] = s.px[p] + s.HX;
      size_t k = xs.size() / 1000;  // front = the 99.9th percentile, so one stray marker does not count
      nth_element(xs.begin(), xs.begin() + k, xs.end(), greater<float>());
      float Z = xs[k] / a;
      if (Z >= lastZ + 0.02f) { printf("%.5f %.3f %.4f %.4f\n", t, xs[k], sqrtf(n2) * t * sqrtf(GRAV / a), Z); lastZ = Z; }
      if (xs[k] > 2 * s.HX - 2 * h || t > 1.0f) break;
    }
    return 0;
  }
  if (argc < 19) { fprintf(stderr, "usage: solve3d L0..L300 R0..R300 offx offy radius density [h] [T] [seed] [dump] [dumpEvery]\n"); return 1; }
  Bowl b;
  for (int s = 0; s < 7; s++) { b.L[s] = atof(argv[1 + s]); b.R[s] = atof(argv[8 + s]); }
  float ox = atof(argv[15]), oy = atof(argv[16]), rad = atof(argv[17]), rho = atof(argv[18]);
  float h = argc > 19 ? atof(argv[19]) : 6.f;
  float T = argc > 20 ? atof(argv[20]) : 0.6f;
  unsigned seed = argc > 21 ? (unsigned)atoi(argv[21]) : 1u;
  const char *dump = argc > 22 ? argv[22] : nullptr;
  float every = argc > 23 ? atof(argv[23]) : 0.004f;

  if (getenv("POS_WATER")) WATER = atof(getenv("POS_WATER"));
  if (getenv("POS_TOP")) TOP = atof(getenv("POS_TOP"));
  if (getenv("POS_SLAB")) SLAB = atoi(getenv("POS_SLAB")) != 0;
  Sim s;
  if (getenv("POS_DRIFT")) s.driftK = atof(getenv("POS_DRIFT"));
  if (getenv("POS_DRIFT_T")) s.driftT = atof(getenv("POS_DRIFT_T"));
  if (getenv("POS_ALPHA")) s.alpha = atof(getenv("POS_ALPHA"));
  s.init(b, h, ox, oy, rad, rho, seed);
  float mlPer = h * h * h / 8.f / 1000.f;
  int k8 = max(1, (int)lroundf(0.216f / mlPer));
  FILE *fp = dump ? fopen(dump, "wb") : nullptr;
  if (fp) { float hd[8] = {h, s.HX, s.HY, s.NZ * h, rad, every, T, WATER}; fwrite(hd, 4, 8, fp); fwrite(b.L, 4, 7, fp); fwrite(b.R, 4, 7, fp); }

  float t = 0, nextDump = 0, peak = 0, h8 = 0, maxDepth = 0;
  int n97 = 0, steps = 0;
  vector<float> top;
  while (t < T) {
    float dt = min(0.0015f * h / 6.f, 0.8f * h / max(s.maxSpeed(), 1.f));
    dt = min(dt, T - t + 1e-6f);
    s.step(dt); t += dt; steps++;
    int above = 0; float zmax = 0;
    top.clear();
    for (size_t p = 0; p < s.pz.size(); p++) {
      float z = s.pz[p] - WATER;
      if (z > zmax) zmax = z;
      if (z >= LINE) above++;
      if (z > 5) top.push_back(z);
    }
    peak = max(peak, zmax); n97 = max(n97, above);
    if ((int)top.size() >= k8) { nth_element(top.begin(), top.begin() + (k8 - 1), top.end(), greater<float>()); h8 = max(h8, top[k8 - 1]); }
    maxDepth = max(maxDepth, WATER - (s.cz - rad));
    if (getenv("POS_VERBOSE") && steps % 10 == 0) fprintf(stderr, "t=%.3f cz=%.1f Vz=%.0f zmax=%.1f above=%d n=%zu cg=%d\n", t, s.cz, s.Vz, zmax, above, s.pz.size(), s.lastIt);
    if (fp && t >= nextDump) {
      nextDump += every;
      int n = (int)s.px.size();
      float bd[5] = {t, s.cx, s.cy, s.cz, s.Vz};
      fwrite(&n, 4, 1, fp); fwrite(bd, 4, 5, fp);
      vector<int16_t> q(n * 3); vector<uint8_t> sp(n);
      for (int p = 0; p < n; p++) {
        q[3 * p] = (int16_t)lroundf(s.px[p] * 64); q[3 * p + 1] = (int16_t)lroundf(s.py[p] * 64); q[3 * p + 2] = (int16_t)lroundf(s.pz[p] * 64);
        float v = sqrtf(s.pvx[p] * s.pvx[p] + s.pvy[p] * s.pvy[p] + s.pvz[p] * s.pvz[p]);
        sp[p] = (uint8_t)min(255.f, v / 20.f);
      }
      fwrite(q.data(), 2, q.size(), fp); fwrite(sp.data(), 1, n, fp);
    }
  }
  if (fp) fclose(fp);
  if (getenv("POS_TIME")) fprintf(stderr, "move+collide %.1f  splat %.1f  classify+bc %.1f  project %.1f  body+bc %.1f  gather %.1f\n", TM[0], TM[1], TM[2], TM[3], TM[4], TM[5]);
  printf("%.3f %.3f %d %.3f %.3f %.2f %d %d\n", peak, h8, n97, n97 * mlPer, s.escaped * mlPer, maxDepth, steps, s.unknowns);
  return 0;
}
