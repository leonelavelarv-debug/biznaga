// VAG/ADPCM (PS2), DSP y BRSTM (GameCube/Wii), BCSTM y BCWAV (3DS), WAV -> IMA ADPCM por bloques.
#include "pc.h"
static s16 cl(int v) { return v < -32768 ? -32768 : v > 32767 ? 32767 : v; }
static void vag(Vista d, std::vector<s16>& o) {
  static const int F[5][2] = {{0,0},{60,0},{115,-52},{98,-55},{122,-60}}; int a = 0, b = 0;
  for (size_t p = 0; p + 16 <= d.n; p += 16) { int f = d.p[p] >> 4, s = d.p[p] & 15; if (d.p[p + 1] == 7) break; if (f > 4) f = 0; if (s > 12) s = 9; for (int i = 0; i < 28; i++) { int n = d.p[p + 2 + i / 2] >> (i & 1) * 4 & 15; int v = cl((((s16)(n << 12)) >> s) + ((a * F[f][0] + b * F[f][1]) >> 6)); b = a; a = v; o.push_back(v); } }
}
static void dsp(Vista d, const s16 c[16], u32 n, int& h1, int& h2, std::vector<s16>& o) {
  for (u32 i = 0; i < n; i++) { size_t f = i / 14 * 8; int k = d.b(f) >> 4 & 7, s = d.p[f] & 15; int j = i % 14, x = d.b(f + 1 + j / 2) >> (j & 1 ? 0 : 4) & 15; if (x > 7) x -= 16; int v = cl((x * (1 << s) * 2048 + 1024 + c[k * 2] * h1 + c[k * 2 + 1] * h2) >> 11); h2 = h1; h1 = v; o.push_back(v); }
}
struct Can { s16 c[16]; int h1, h2; };
static void bloques(Vista v, size_t dat, const std::vector<Can>& ca, int cod, bool be, u32 nb, u32 tb, u32 mb, u32 tu, u32 mu, u32 pu, Pcm& p) { // ADPCM/PCM intercalado por bloques
  size_t q = dat; std::vector<Can> e = ca; p.can.resize(ca.size()); if (!nb || nb > 1000000) throw Error("audio corrupto");
  for (u32 b = 0; b < nb; b++) for (size_t c = 0; c < e.size(); c++) { bool u = b == nb - 1; u32 t = u ? tu : tb, m = u ? mu : mb; Vista d = v.sub(q, t); if (cod == 2) dsp(d, e[c].c, m, e[c].h1, e[c].h2, p.can[c]); else for (u32 i = 0; i < m; i++) p.can[c].push_back(cod == 1 ? (be ? d.g16(i * 2) : d.l16(i * 2)) : (s8)d.b(i) * 256); q += u ? pu : tb; }
}
static bool rstm(Vista v, Pcm& p) {
  if (v.g16(4) != 0xFEFF) throw Error("BRSTM corrupto"); size_t h = v.g32(0x10) + 8, dat = 0; auto ref = [&](size_t o) { return h + v.g32(o + 4); }; size_t a = ref(h), l = ref(h + 16); int cod = v.b(a); u32 nc = v.b(a + 2); p.hz = v.g16(a + 4); dat = v.g32(a + 0x10); u32 n = v.b(l); if (n != nc || !n || n > 16) throw Error("BRSTM corrupto"); std::vector<Can> ca(n);
  if (cod == 2) for (u32 i = 0; i < n; i++) { size_t k = ref(l + 4 + i * 8); k = ref(k); for (int j = 0; j < 16; j++) ca[i].c[j] = v.g16(k + j * 2); ca[i].h1 = (s16)v.g16(k + 36); ca[i].h2 = (s16)v.g16(k + 38); } else for (auto& c : ca) c = {};
  bloques(v, dat, ca, cod, true, v.g32(a + 0x14), v.g32(a + 0x18), v.g32(a + 0x1C), v.g32(a + 0x20), v.g32(a + 0x24), v.g32(a + 0x28), p); return true;
}
static bool cstm(Vista v, Pcm& p) { // BCSTM: referencias {u16 tipo, u16, u32 desplazamiento}
  if (v.l16(4) != 0xFEFF) throw Error("BCSTM corrupto"); size_t inf = v.l32(0x18), dat = 0; u32 nb = v.l16(0x10); for (u32 i = 0; i < nb; i++) if (v.l16(0x14 + i * 12) == 0x4002) dat = v.l32(0x18 + i * 12); if (!v.es(inf, "INFO") || !v.es(dat, "DATA")) throw Error("BCSTM corrupto");
  size_t b = inf + 8, a = b + v.l32(b + 4), t = b + v.l32(b + 20); int cod = v.b(a); u32 n = v.b(a + 2); if (cod > 2) throw Error("BCSTM con IMA, aun no soportado"); if (!n || n > 16) throw Error("BCSTM corrupto"); p.hz = v.l32(a + 4); std::vector<Can> ca(n); if (cod == 2) for (u32 i = 0; i < n; i++) { size_t c = t + v.l32(t + 4 + i * 8 + 4), k = c + v.l32(c + 4); for (int j = 0; j < 16; j++) ca[i].c[j] = v.l16(k + j * 2); ca[i].h1 = (s16)v.l16(k + 34); ca[i].h2 = (s16)v.l16(k + 36); } else for (auto& c : ca) c = {};
  bloques(v, dat + 8 + v.l32(a + 0x34), ca, cod, false, v.l32(a + 0x10), v.l32(a + 0x14), v.l32(a + 0x18), v.l32(a + 0x1C), v.l32(a + 0x20), v.l32(a + 0x24), p); return true;
}
static bool cwav(Vista v, Pcm& p) {
  if (v.l16(4) != 0xFEFF) throw Error("BCWAV corrupto"); size_t inf = v.l32(0x18), dat = v.l32(0x24), b = inf + 8; int cod = v.b(b); if (cod > 2) throw Error("BCWAV con IMA, aun no soportado"); p.hz = v.l32(b + 4); u32 m = v.l32(b + 12), n = v.l32(b + 20); if (!n || n > 16 || m > 100000000) throw Error("BCWAV corrupto"); size_t t = b + 20; p.can.resize(n);
  for (u32 i = 0; i < n; i++) { size_t c = t + v.l32(t + 8 + i * 8); Vista d = v.desde(dat + 8 + v.l32(c + 4)); if (cod == 2) { size_t k = c + v.l32(c + 12); s16 co[16]; for (int j = 0; j < 16; j++) co[j] = v.l16(k + j * 2); int h1 = (s16)v.l16(k + 34), h2 = (s16)v.l16(k + 36); dsp(d, co, m, h1, h2, p.can[i]); } else for (u32 j = 0; j < m; j++) p.can[i].push_back(cod ? (s16)d.l16(j * 2) : (s8)d.b(j) * 256); } return true;
}
static bool dspSolo(Vista v, Pcm& p) { // .dsp no tiene firma: se valida cada campo
  if (v.n < 0x60) return false; u32 m = v.g32(0), nib = v.g32(4), hz = v.g32(8); if (!m || hz < 4000 || hz > 48000 || v.g16(14) || nib < m || nib > m + m / 7 + 32 || 0x60 + (u64)nib / 2 > (u64)v.n + 16 || v.g16(0x3E) != v.b(0x60 < v.n ? 0x60 : 0)) return false;
  s16 c[16]; for (int j = 0; j < 16; j++) c[j] = v.g16(0x1C + j * 2); int h1 = (s16)v.g16(0x40), h2 = (s16)v.g16(0x42); p.hz = hz; p.can.resize(1); dsp(v.desde(0x60), c, m, h1, h2, p.can[0]); return true;
}
static bool wav(Vista v, Pcm& p) { size_t o = 12; u32 n = 0, bits = 0; while (o + 8 <= v.n) { u32 t = v.l32(o + 4); if (v.es(o, "fmt ")) { if (v.l16(o + 8) != 1) return false; n = v.l16(o + 10); p.hz = v.l32(o + 12); bits = v.l16(o + 22); } else if (v.es(o, "data")) { if (bits != 16 || !n || n > 8) return false; t = std::min<size_t>(t, v.n - o - 8); p.can.resize(n); for (u32 i = 0; i < t / 2 / n; i++) for (u32 c = 0; c < n; c++) p.can[c].push_back(v.l16(o + 8 + (i * n + c) * 2)); return true; } o += 8 + (size_t)t + (t & 1); } return false; }
bool leeAudio(Vista v, Pcm& p) {
  bool ok = false; if (v.n < 48) return false;
  if (v.es(0, "VAGp") && v.g32(4) >= 0x00020001 && v.g32(4) != 0x00000020 && v.g32(4) >> 16 < 0x10) throw Error("VAG de alta eficiencia (HE-VAG de PS Vita), aun no soportado");
  if (v.es(0, "VAGp")) { p.hz = v.g32(16); p.can.resize(1); vag(v.sub(48, std::min<size_t>(v.g32(12), v.n - 48)), p.can[0]); ok = true; } else if (v.es(0, "RSTM")) ok = rstm(v, p); else if (v.es(0, "CSTM")) ok = cstm(v, p); else if (v.es(0, "CWAV")) ok = cwav(v, p); else if (v.es(0, "RIFF") && v.es(8, "WAVE")) ok = wav(v, p); else ok = dspSolo(v, p);
  if (ok) p.origen = hash(v.p, v.n); return ok && p.hz && !p.can.empty() && !p.can[0].empty();
}
Bytes codificaIMA(const Pcm& p) { // por bloque: [canal 0][canal 1]
  size_t nc = std::min<size_t>(2, p.can.size()), n = p.can[0].size(), nb = (n + BLOQUE_IMA - 1) / BLOQUE_IMA; Bytes o(nb * nc * BYTES_IMA); std::vector<int> idx(nc, 0);
  for (size_t b = 0; b < nb; b++) for (size_t c = 0; c < nc; c++) { u8* d = &o[(b * nc + c) * BYTES_IMA]; auto en = [&](size_t i) -> int { return i < p.can[c].size() ? p.can[c][i] : 0; }; int pr = en(b * BLOQUE_IMA), ix = idx[c]; s16 s = pr; memcpy(d, &s, 2); d[2] = ix;
    for (u32 i = 0; i < BLOQUE_IMA; i++) { int df = en(b * BLOQUE_IMA + i) - pr, k = 0, ps = IMA_PASO[ix]; if (df < 0) k = 8, df = -df; if (df >= ps) k |= 4, df -= ps; if (df >= ps / 2) k |= 2, df -= ps / 2; if (df >= ps / 4) k |= 1; imaPaso(k, pr, ix); d[4 + i / 2] |= k << (i & 1) * 4; } idx[c] = ix; }
  return o;
}
