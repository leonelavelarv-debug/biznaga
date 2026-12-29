// Compresor ETC2 (modos individual y diferencial) + alfa EAC. 4 u 8 bits por pixel, nativo en Mali-G31.
#include "pc.h"
#include <climits>
#include <cmath>
static const int MOD[8][2] = {{2,8},{5,17},{9,29},{13,42},{18,60},{24,80},{33,106},{47,183}};
static const int EAC[16][8] = {{-3,-6,-9,-15,2,5,8,14},{-3,-7,-10,-13,2,6,9,12},{-2,-5,-8,-13,1,4,7,12},{-2,-4,-6,-13,1,3,5,12},{-3,-6,-8,-12,2,5,7,11},{-3,-7,-9,-11,2,6,8,10},{-4,-7,-8,-11,3,6,7,10},{-3,-5,-8,-11,2,4,7,10},{-2,-6,-8,-10,1,5,7,9},{-2,-5,-8,-10,1,4,7,9},{-2,-4,-8,-10,1,3,7,9},{-2,-5,-7,-10,1,4,6,9},{-3,-4,-7,-10,2,3,6,9},{-1,-2,-3,-10,0,1,2,9},{-4,-6,-8,-9,3,5,7,8},{-3,-5,-7,-9,2,4,6,8}};
static int lim(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
struct Medio { int err, q[3], t; u8 ix[8]; };
static void ajusta(const int px[8][3], const int q[3], int bits, Medio& m) { // mejor tabla para un color base dado
  int c[3]; for (int i = 0; i < 3; i++) c[i] = bits == 5 ? q[i] << 3 | q[i] >> 2 : q[i] * 17;
  for (int t = 0; t < 8; t++) { int col[4][3], tot = 0; u8 ix[8]; for (int k = 0; k < 4; k++) { int d = k & 2 ? -MOD[t][k & 1] : MOD[t][k & 1]; for (int i = 0; i < 3; i++) col[k][i] = lim(c[i] + d); }
    for (int p = 0; p < 8 && tot < m.err; p++) { int mejor = INT_MAX; for (int k = 0; k < 4; k++) { int r = px[p][0] - col[k][0], g = px[p][1] - col[k][1], b = px[p][2] - col[k][2], e = 3 * r * r + 6 * g * g + b * b; if (e < mejor) { mejor = e; ix[p] = k; } } tot += mejor; }
    if (tot < m.err) { m.err = tot; m.t = t; memcpy(m.q, q, 12); memcpy(m.ix, ix, 8); } }
}
static Medio busca(const int px[8][3], int bits, const int* ref) { // ref: color base del otro medio en modo diferencial
  Medio m; m.err = INT_MAX; float o[3] = {0,0,0}; for (int i = 0; i < 3; i++) { for (int p = 0; p < 8; p++) o[i] += px[p][i]; o[i] /= 8; }
  int mx = (1 << bits) - 1; for (int v = 0; v < 3; v++) { int q[3]; for (int i = 0; i < 3; i++) { q[i] = std::clamp((int)lroundf(o[i] * mx / 255), 0, mx); if (ref) q[i] = std::clamp(q[i], std::max(0, ref[i] - 4), std::min(31, ref[i] + 3)); }
    int antes = m.err; ajusta(px, q, bits, m); if (m.err == antes || !m.err) break;
    for (int i = 0; i < 3; i++) { o[i] = 0; for (int p = 0; p < 8; p++) o[i] += px[p][i] - (m.ix[p] & 2 ? -1 : 1) * MOD[m.t][m.ix[p] & 1]; o[i] /= 8; } }
  return m;
}
static u64 color(const u8 b[16][4]) { // b en orden x*4+y
  int mejor = INT_MAX; u64 r = 0;
  for (int fl = 0; fl < 2; fl++) { int px[2][8][3], pos[2][8], n[2] = {0,0}; for (int i = 0; i < 16; i++) { int s = (fl ? i & 3 : i >> 2) >= 2; for (int k = 0; k < 3; k++) px[s][n[s]][k] = b[i][k]; pos[s][n[s]++] = i; }
    for (int dif = 0; dif < 2; dif++) { Medio A = busca(px[0], dif ? 5 : 4, nullptr), B = busca(px[1], dif ? 5 : 4, dif ? A.q : nullptr); int e = A.err + B.err; if (e >= mejor) continue; mejor = e; u64 v = 0;
      for (int k = 0; k < 3; k++) v |= dif ? (u64)(A.q[k] << 3 | ((B.q[k] - A.q[k]) & 7)) << (56 - k * 8) : (u64)(A.q[k] << 4 | B.q[k]) << (56 - k * 8);
      v |= (u64)A.t << 37 | (u64)B.t << 34 | (u64)dif << 33 | (u64)fl << 32; for (int s = 0; s < 2; s++) { const Medio& m = s ? B : A; for (int p = 0; p < 8; p++) v |= (u64)(m.ix[p] & 1) << pos[s][p] | (u64)(m.ix[p] >> 1) << (16 + pos[s][p]); } r = v; } }
  return r;
}
static u64 alfa(const u8 b[16][4]) {
  int mn = 255, mx = 0; for (int i = 0; i < 16; i++) { mn = std::min<int>(mn, b[i][3]); mx = std::max<int>(mx, b[i][3]); }
  if (mn == mx) return (u64)mn << 56 | 13ull << 48 | 0x924924924924ull; // tabla 13, indice 4 (=+0), multiplicador 0
  int mejor = INT_MAX; u64 r = 0; for (int t = 0; t < 16 && mejor; t++) { int rango = EAC[t][7] - EAC[t][3], m0 = (mx - mn + rango / 2) / rango; for (int m = std::max(1, m0 - 1); m <= std::min(15, m0 + 1); m++) for (int d = -1; d <= 1; d++) { int base = lim((mx + mn - m * (EAC[t][7] + EAC[t][3])) / 2 + d * m), tot = 0; u64 ix = 0;
      for (int i = 0; i < 16 && tot < mejor; i++) { int bb = INT_MAX, k = 0; for (int j = 0; j < 8; j++) { int e = b[i][3] - lim(base + EAC[t][j] * m); e *= e; if (e < bb) bb = e, k = j; } tot += bb; ix = ix << 3 | k; } if (tot < mejor) mejor = tot, r = (u64)base << 56 | (u64)m << 52 | (u64)t << 48 | ix; } }
  return r;
}
Bytes codificaETC2(const Imagen& g, bool a) {
  Bytes o; o.reserve((size_t)((g.w + 3) / 4) * ((g.h + 3) / 4) * (a ? 16 : 8)); auto mete = [&](u64 v) { for (int i = 56; i >= 0; i -= 8) o.push_back(v >> i); };
  for (u32 y = 0; y < g.h; y += 4) for (u32 x = 0; x < g.w; x += 4) { u8 b[16][4]; for (u32 i = 0; i < 16; i++) memcpy(b[i], &g.px[((size_t)std::min(y + (i & 3), g.h - 1) * g.w + std::min(x + (i >> 2), g.w - 1)) * 4], 4); if (a) mete(alfa(b)); mete(color(b)); }
  return o;
}
Imagen mitad(const Imagen& g, bool recorte) { // promedio pesado por alfa: evita halos oscuros en rejas y hojas
  Imagen r(std::max(1u, g.w / 2), std::max(1u, g.h / 2)); u32 sx = g.w > 1 ? 2 : 1, sy = g.h > 1 ? 2 : 1;
  for (u32 y = 0; y < r.h; y++) for (u32 x = 0; x < r.w; x++) { u32 c[3] = {0,0,0}, s[3] = {0,0,0}, a = 0, n = 0; for (u32 j = 0; j < sy; j++) for (u32 i = 0; i < sx; i++) { const u8* p = &g.px[((size_t)(y * sy + j) * g.w + x * sx + i) * 4]; for (int k = 0; k < 3; k++) { c[k] += p[k] * p[3]; s[k] += p[k]; } a += p[3]; n++; }
    u8* d = r.en(x, y); for (int k = 0; k < 3; k++) d[k] = a ? (c[k] + a / 2) / a : s[k] / n; d[3] = (a + n / 2) / n; }
  if (recorte) { // conserva la cobertura: sin esto las rejas desaparecen de lejos
    auto cob = [](const Imagen& m, float k) { size_t n = 0, t = m.px.size() / 4; for (size_t i = 0; i < t; i++) n += m.px[i * 4 + 3] * k >= 128; return (float)n / t; }; float meta = cob(g, 1), lo = .25f, hi = 4; for (int i = 0; i < 8; i++) { float k = (lo + hi) / 2; (cob(r, k) < meta ? lo : hi) = k; } for (size_t i = 3; i < r.px.size(); i += 4) r.px[i] = std::min(255.f, r.px[i] * hi); }
  return r;
}
Imagen aPotencia(const Imagen& g, u32 max) { // redondea a potencia de 2 (mips y repeticion baratas) y respeta el tope del perfil
  auto pot = [&](u32 v) { u32 p = 1; while (p < v) p *= 2; if (p > v && p - v > v - p / 2) p /= 2; return p; }; u32 w = pot(g.w), h = pot(g.h); while (w > max || h > max) { w = std::max(1u, w / 2); h = std::max(1u, h / 2); }
  Imagen a = g; while (a.w >= w * 2 && a.h >= h * 2 && !(a.w & 1) && !(a.h & 1)) a = mitad(a, false); if (a.w == w && a.h == h) { a.origen = g.origen; return a; }
  Imagen r(w, h); r.origen = g.origen; for (u32 y = 0; y < h; y++) for (u32 x = 0; x < w; x++) { float fx = std::max(0.f, (x + .5f) * a.w / w - .5f), fy = std::max(0.f, (y + .5f) * a.h / h - .5f); u32 x0 = fx, y0 = fy, x1 = std::min(x0 + 1, a.w - 1), y1 = std::min(y0 + 1, a.h - 1); fx -= x0; fy -= y0; for (int k = 0; k < 4; k++) r.en(x, y)[k] = (a.en(x0, y0)[k] * (1 - fx) + a.en(x1, y0)[k] * fx) * (1 - fy) + (a.en(x0, y1)[k] * (1 - fx) + a.en(x1, y1)[k] * fx) * fy + .5f; }
  return r;
}
