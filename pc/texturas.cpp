// Lectores de textura de PS2 (TIM2, TXD), GameCube/Wii (TPL, BTI, BRRES) y 3DS (CTPK, CGFX, CTXB, BCLIM/BFLIM).
// Cada imagen guarda `origen`: el hash de los bytes tal como estan en el juego. El runtime lo usa para reconocer
// la textura cuando el codigo del juego pide subir los datos originales.
#include "pc.h"
static u8 e(u32 v, int b) { return b == 8 ? v : b == 6 ? v << 2 | v >> 4 : b == 5 ? v << 3 | v >> 2 : b == 4 ? v * 17 : b == 3 ? v << 5 | v << 2 | v >> 1 : v * 255; }
static void lim(u32 w, u32 h) { if (!w || !h || w > 4096 || h > 4096) throw Error("medidas de textura imposibles"); }
static void pon(u8* d, u8 r, u8 g, u8 b, u8 a) { d[0] = r; d[1] = g; d[2] = b; d[3] = a; }
static void s5551(u8* d, u16 v, bool ps2) { pon(d, e(v & 31, 5), e(v >> 5 & 31, 5), e(v >> 10 & 31, 5), ps2 || v >> 15 ? 255 : 0); }
static u8 alfaPS2(u8 a) { return a >= 128 ? 255 : a * 255 / 128; }

// ---- memoria del GS: se escribe como PSMCT32 y se lee como PSMT8/PSMT4 (asi suben las texturas muchos juegos)
static const u8 B32[4][8] = {{0,1,4,5,16,17,20,21},{2,3,6,7,18,19,22,23},{8,9,12,13,24,25,28,29},{10,11,14,15,26,27,30,31}};
static const u8 B4[8][4] = {{0,2,8,10},{1,3,9,11},{4,6,12,14},{5,7,13,15},{16,18,24,26},{17,19,25,27},{20,22,28,30},{21,23,29,31}};
static const u8 C32[2][8] = {{0,1,4,5,8,9,12,13},{2,3,6,7,10,11,14,15}};
static const u8 C8[4][8] = {{0,4,16,20,32,36,48,52},{8,12,24,28,40,44,56,60},{33,37,49,53,1,5,17,21},{41,45,57,61,9,13,25,29}};
static const u8 C4[4][8] = {{0,8,32,40,64,72,96,104},{16,24,48,56,80,88,112,120},{65,73,97,105,1,9,33,41},{81,89,113,121,17,25,49,57}};
static u32 col8(u32 x, u32 y) { u32 c = y / 4, f = y & 3, v = C8[f][(x & 7) ^ (c & 1) * 4]; return v + (x >= 8 ? 2 : 0) + c * 64; }
static u32 col4(u32 x, u32 y) { u32 c = y / 4, f = y & 3, v = C4[f][(x & 7) ^ (c & 1) * 4]; return v + (x / 8) * 2 + c * 128; }
Bytes desentrelazaPS2(Vista s, u32 w, u32 h, int bits) {
  s.pide(0, (size_t)w * h * bits / 8); if (bits != 4 && bits != 8) throw Error("profundidad PS2 no valida");
  u32 sw = w / 2, sh = bits == 8 ? h / 2 : h / 4; if (!sw || !sh) throw Error("textura PS2 demasiado chica para entrelazado");
  u32 pag = std::max(1u, (sw + 63) / 64), filas = (sh + 31) / 32; Bytes m((size_t)pag * filas * 8192), o((size_t)w * h);
  for (u32 y = 0; y < sh; y++) for (u32 x = 0; x < sw; x++) { size_t d = ((size_t)(y / 32) * pag + x / 64) * 8192 + B32[y % 32 / 8][x % 64 / 8] * 256 + (C32[y & 1][x & 7] + (y % 8 / 2) * 16) * 4;
    memcpy(&m[d], s.p + ((size_t)y * sw + x) * 4, 4); }
  for (u32 y = 0; y < h; y++) for (u32 x = 0; x < w; x++) { size_t d;
    if (bits == 8) { d = ((size_t)(y / 64) * pag + x / 128) * 8192 + B32[y % 64 / 16][x % 128 / 16] * 256 + col8(x & 15, y & 15); o[(size_t)y * w + x] = d < m.size() ? m[d] : 0; }
    else { d = (((size_t)(y / 128) * pag + x / 128) * 8192 + B4[y % 128 / 16][x % 128 / 32] * 256) * 2 + col4(x & 31, y & 15); o[(size_t)y * w + x] = d / 2 < m.size() ? m[d / 2] >> (d & 1) * 4 & 15 : 0; } }
  return o;
}
static u32 csm1(u32 i) { return (i & ~0x18u) | (i & 8) << 1 | (i & 16) >> 1; } // orden de la paleta de 256 del GS
static void tim2(Vista v, std::vector<TexNombrada>& o) {
  size_t p = v.b(5) == 1 ? 128 : 16; u32 n = v.l16(6); if (n > 4096) throw Error("TIM2 corrupto");
  for (u32 k = 0; k < n; k++) { u32 tot = v.l32(p), tcl = v.l32(p + 4), tim = v.l32(p + 8), cab = v.l16(p + 12), nc = v.l16(p + 14); u8 fcl = v.b(p + 18), fim = v.b(p + 19); u32 w = v.l16(p + 20), h = v.l16(p + 22); lim(w, h); if (tot < 48) throw Error("TIM2 corrupto");
    Vista im = v.sub(p + cab, tim), cl = v.sub(p + cab + tim, tcl); Imagen g(w, h); size_t N = (size_t)w * h;
    auto dir = [&](Vista s, int t, size_t i, u8* d) { if (t == 1) s5551(d, s.l16(i * 2), true); else if (t == 2) pon(d, s.b(i * 3), s.b(i * 3 + 1), s.b(i * 3 + 2), 255); else pon(d, s.b(i * 4), s.b(i * 4 + 1), s.b(i * 4 + 2), alfaPS2(s.b(i * 4 + 3))); };
    if (fim >= 1 && fim <= 3) for (size_t i = 0; i < N; i++) dir(im, fim, i, &g.px[i * 4]);
    else if (fim == 4 || fim == 5) for (size_t i = 0; i < N; i++) { u32 x = fim == 5 ? im.b(i) : im.b(i / 2) >> (i & 1) * 4 & 15; if (fim == 5 && !(fcl & 0x80)) x = csm1(x); if (x < nc) dir(cl, fcl & 0x3F, x, &g.px[i * 4]); }
    else throw Error("TIM2 con formato desconocido");
    size_t t0 = fim == 1 ? N * 2 : fim == 2 ? N * 3 : fim == 3 ? N * 4 : fim == 4 ? (N + 1) / 2 : N; g.origen = hash(cl.p, cl.n, hash(im.p, std::min(t0, im.n)));
    o.push_back({n > 1 ? std::to_string(k) : "", std::move(g)}); p += tot; }
}
// ---- S3TC (TXD de PC) y CMPR (GX)
static void bloqueS3(u16 a, u16 b, const u8 idx[16], u8 out[16][4], bool cuatro) {
  u8 c[4][4]; for (int k = 0; k < 2; k++) { u16 v = k ? b : a; pon(c[k], e(v >> 11, 5), e(v >> 5 & 63, 6), e(v & 31, 5), 255); }
  for (int i = 0; i < 3; i++) { if (a > b || cuatro) { c[2][i] = (2 * c[0][i] + c[1][i]) / 3; c[3][i] = (c[0][i] + 2 * c[1][i]) / 3; } else c[2][i] = c[3][i] = (c[0][i] + c[1][i]) / 2; }
  c[2][3] = 255; c[3][3] = a > b || cuatro ? 255 : 0; for (int i = 0; i < 16; i++) memcpy(out[i], c[idx[i]], 4);
}
static void copiaBloque(Imagen& g, u32 bx, u32 by, u8 b[16][4]) { for (u32 y = 0; y < 4; y++) for (u32 x = 0; x < 4; x++) if (bx + x < g.w && by + y < g.h) memcpy(g.en(bx + x, by + y), b[y * 4 + x], 4); }
Imagen dxt(Vista s, u32 w, u32 h, int t) {
  Imagen g(w, h); size_t p = 0; for (u32 y = 0; y < h; y += 4) for (u32 x = 0; x < w; x += 4) { u8 al[16]; memset(al, 255, 16);
    if (t == 3) for (int i = 0; i < 16; i++) al[i] = (s.b(p + i / 2) >> (i & 1) * 4 & 15) * 17;
    if (t == 5) { int a = s.b(p), b = s.b(p + 1); u64 q = s.l64(p) >> 16; for (int i = 0; i < 16; i++, q >>= 3) { int k = q & 7; al[i] = k == 0 ? a : k == 1 ? b : a > b ? ((8 - k) * a + (k - 1) * b) / 7 : k == 6 ? 0 : k == 7 ? 255 : ((6 - k) * a + (k - 1) * b) / 5; } }
    if (t != 1) p += 8; u8 ix[16], bl[16][4]; for (int i = 0; i < 16; i++) ix[i] = s.b(p + 4 + i / 4) >> (i & 3) * 2 & 3; bloqueS3(s.l16(p), s.l16(p + 2), ix, bl, t != 1); p += 8; if (t != 1) for (int i = 0; i < 16; i++) bl[i][3] = al[i]; copiaBloque(g, x, y, bl); }
  return g;
}
// ---- RenderWare TXD
struct Trozo { u32 id, tam, lib; Vista d; }; static Trozo trozo(Vista v, size_t& p, u32 esp = 0) { Trozo t{v.l32(p), v.l32(p + 4), v.l32(p + 8), {}}; t.d = v.sub(p + 12, t.tam); p += 12 + t.tam; if (esp && t.id != esp) throw Error("RenderWare: trozo inesperado"); return t; }
static Imagen rwPS2(Vista s, Txt& nom) {
  size_t p = 0; trozo(s, p, 1); nom = trozo(s, p, 2).d.cadena(0); trozo(s, p, 2); Vista c = trozo(s, p, 1).d; size_t q = 0; Vista cab = trozo(c, q, 1).d, dat = trozo(c, q, 1).d;
  u32 w = cab.l32(0), h = cab.l32(4), prof = cab.l32(8), f = cab.l32(12); lim(w, h); u32 tp = cab.l32(0x30), tc = cab.l32(0x34); size_t N = (size_t)w * h, nb = N * prof / 8; bool gif = f & 0x20000; size_t ini = gif ? 0x50 : 0; Vista im = dat.sub(ini, nb); Imagen g(w, h);
  if (prof == 32) { for (size_t i = 0; i < N; i++) pon(&g.px[i * 4], im.p[i * 4], im.p[i * 4 + 1], im.p[i * 4 + 2], alfaPS2(im.p[i * 4 + 3])); g.origen = hash(im.p, nb); return g; }
  if (prof == 16) { for (size_t i = 0; i < N; i++) s5551(&g.px[i * 4], im.l16(i * 2), false); g.origen = hash(im.p, nb); return g; }
  if (prof != 8 && prof != 4) throw Error("TXD PS2 de " + std::to_string(prof) + " bits");
  // cab[0x10] es TEX0; los TXD con cabeceras GIF guardan los indices subidos como PSMCT32, es decir, entrelazados.
  Bytes ix; if (gif && w >= 16 && h >= 16) ix = desentrelazaPS2(im, w, h, prof); else { ix.resize(N); for (size_t i = 0; i < N; i++) ix[i] = prof == 8 ? im.p[i] : im.p[i / 2] >> (i & 1) * 4 & 15; }
  Vista pal = dat.desde(tp).n ? dat.sub(tp + (gif ? 0x50 : 0), std::min<size_t>(tc - (gif ? 0x50 : 0), prof == 8 ? 1024 : 64)) : Vista(); u32 np = pal.n / 4;
  for (size_t i = 0; i < N; i++) { u32 x = prof == 8 ? csm1(ix[i]) : ix[i]; if (x < np) pon(&g.px[i * 4], pal.p[x * 4], pal.p[x * 4 + 1], pal.p[x * 4 + 2], alfaPS2(pal.p[x * 4 + 3])); }
  g.origen = hash(pal.p, pal.n, hash(im.p, nb)); return g;
}
static Imagen rwPC(Vista s, u32 plat, Txt& nom) {
  size_t p = 0; Vista d = trozo(s, p, 1).d; nom = d.cadena(8, 32); u32 f = d.l32(72), w = d.l16(80), h = d.l16(82), prof = d.b(84), comp = d.b(87); lim(w, h); size_t o = 88, np = f & 0x2000 ? 256 : f & 0x4000 ? (prof == 4 ? 16 : 32) : 0; Vista pal = d.sub(o, np * 4); o += np * 4; u32 t = d.l32(o); Vista im = d.sub(o + 4, t); size_t N = (size_t)w * h; Imagen g(w, h);
  u32 cc = plat == 9 ? d.l32(76) : 0; int x = cc == 0x31545844 ? 1 : cc == 0x33545844 ? 3 : cc == 0x35545844 ? 5 : plat == 8 ? comp : 0; if (x) { g = dxt(im, w, h, x); g.origen = hash(im.p, im.n); return g; }
  bool alfa = plat == 9 ? comp & 1 : d.l32(76); u32 k = f & 0xF00;
  for (size_t i = 0; i < N; i++) { u8* q = &g.px[i * 4]; if (np) { u32 j = im.b(i); if (j < np) memcpy(q, pal.p + j * 4, 4); if (!alfa) q[3] = 255; }
    else if (prof == 32) pon(q, im.b(i * 4 + 2), im.b(i * 4 + 1), im.b(i * 4), k == 0x600 ? 255 : im.b(i * 4 + 3)); else { u16 v = im.l16(i * 2); if (k == 0x200) pon(q, e(v >> 11, 5), e(v >> 5 & 63, 6), e(v & 31, 5), 255); else if (k == 0x300) pon(q, e(v >> 8 & 15, 4), e(v >> 4 & 15, 4), e(v & 15, 4), e(v >> 12, 4)); else pon(q, e(v >> 10 & 31, 5), e(v >> 5 & 31, 5), e(v & 31, 5), k == 0x100 && !(v >> 15) ? 0 : 255); } }
  g.origen = hash(im.p, im.n); return g;
}
static void txd(Vista v, std::vector<TexNombrada>& o, std::vector<Txt>& av) {
  size_t p = 0; Vista d = trozo(v, p, 0x16).d; p = 0; trozo(d, p, 1);
  while (p + 12 <= d.n) { Trozo t = trozo(d, p); if (t.id != 0x15) continue; Txt nom; try { u32 plat = t.d.l32(12); Imagen g; if (plat == 0x00325350) g = rwPS2(t.d, nom); else if (plat == 8 || plat == 9) g = rwPC(t.d, plat, nom); else throw Error("TXD de plataforma " + std::to_string(plat) + " aun no soportada"); o.push_back({nom, std::move(g)}); } catch (Error& x) { av.push_back("textura " + nom + ": " + x.what()); } }
}
// ---- GX: GameCube y Wii
static const u8 GXB[15] = {4,8,8,16,16,16,32,0,4,8,16,0,0,0,4};
static size_t tamGX(u32 f, u32 w, u32 h) { if (f > 14 || !GXB[f]) throw Error("formato GX desconocido"); u32 bw = GXB[f] == 4 || GXB[f] == 8 ? 8 : 4, bh = GXB[f] == 4 ? 8 : 4; return (size_t)((w + bw - 1) / bw) * ((h + bh - 1) / bh) * (f == 6 ? 64 : 32); }
static void rgb5a3(u8* d, u16 v) { if (v & 0x8000) pon(d, e(v >> 10 & 31, 5), e(v >> 5 & 31, 5), e(v & 31, 5), 255); else pon(d, e(v >> 8 & 15, 4), e(v >> 4 & 15, 4), e(v & 15, 4), e(v >> 12 & 7, 3)); }
static void ia8(u8* d, u16 v) { pon(d, v & 255, v & 255, v & 255, v >> 8); }
static void r565(u8* d, u16 v) { pon(d, e(v >> 11, 5), e(v >> 5 & 63, 6), e(v & 31, 5), 255); }
Imagen texGX(u32 f, u32 w, u32 h, Vista s, Vista pal, u32 fp, u32 np) {
  lim(w, h); size_t T = tamGX(f, w, h); s.pide(0, T); Imagen g(w, h); u32 bw = GXB[f] == 4 || GXB[f] == 8 ? 8 : 4, bh = GXB[f] == 4 ? 8 : 4; size_t p = 0; bool ci = f >= 8 && f <= 10; if (ci) pal.pide(0, np * 2);
  auto pc = [&](u8* d, u32 i) { if (i >= np) return; u16 v = pal.g16(i * 2); if (fp == 0) ia8(d, v); else if (fp == 1) r565(d, v); else rgb5a3(d, v); };
  for (u32 by = 0; by < h; by += bh) for (u32 bx = 0; bx < w; bx += bw, p += f == 6 ? 64 : 32) {
    if (f == 14) { for (u32 k = 0; k < 4; k++) { size_t q = p + k * 8; u8 ix[16], bl[16][4]; for (int i = 0; i < 16; i++) ix[i] = s.p[q + 4 + i / 4] >> (6 - (i & 3) * 2) & 3; bloqueS3(s.g16(q), s.g16(q + 2), ix, bl, false); copiaBloque(g, bx + (k & 1) * 4, by + (k >> 1) * 4, bl); } continue; }
    for (u32 y = 0; y < bh; y++) for (u32 x = 0; x < bw; x++) { if (bx + x >= w || by + y >= h) continue; u8* d = g.en(bx + x, by + y); u32 i = y * bw + x; const u8* q = s.p + p; u8 a = q[i / (GXB[f] == 4 ? 2 : 1) % 32]; u8 n4 = i & 1 ? a & 15 : a >> 4; u16 w16 = q[i * 2 % 32] << 8 | q[i * 2 % 32 + 1];
      switch (f) { case 0: pon(d, n4 * 17, n4 * 17, n4 * 17, n4 * 17); break; case 1: pon(d, a, a, a, a); break; case 2: pon(d, (a & 15) * 17, (a & 15) * 17, (a & 15) * 17, (a >> 4) * 17); break; case 3: ia8(d, w16); break; case 4: r565(d, w16); break; case 5: rgb5a3(d, w16); break;
        case 6: pon(d, q[i * 2 + 1], q[32 + i * 2], q[33 + i * 2], q[i * 2]); break; case 8: pc(d, n4); break; case 9: pc(d, a); break; case 10: pc(d, w16 & 0x3FFF); break; } } }
  g.origen = ci ? hash(pal.p, np * 2, hash(s.p, T)) : hash(s.p, T); return g;
}
static void tpl(Vista v, std::vector<TexNombrada>& o) { u32 n = v.g32(4); size_t t = v.g32(8); if (n > 8192) throw Error("TPL corrupto");
  for (u32 i = 0; i < n; i++) { size_t im = v.g32(t + i * 8), pl = v.g32(t + i * 8 + 4); u32 np = pl ? v.g16(pl) : 0, fp = pl ? v.g32(pl + 4) : 0; Vista P = pl ? v.sub(v.g32(pl + 8), np * 2) : Vista(); o.push_back({n > 1 ? std::to_string(i) : "", texGX(v.g32(im + 4), v.g16(im + 2), v.g16(im), v.desde(v.g32(im + 8)), P, fp, np)}); } }
bool pareceBTI(Vista v) { try { u32 f = v.b(0), w = v.g16(2), h = v.g16(4), o = v.g32(0x1C); return v.n >= 64 && w && h && w <= 1024 && h <= 1024 && o == 32 && (size_t)32 + tamGX(f, w, h) <= v.n; } catch (Error&) { return false; } }
static void bres(Vista v, std::vector<TexNombrada>& o, std::vector<Txt>& av) {
  if (v.g16(4) != 0xFEFF) throw Error("BRRES corrupto"); size_t r = v.g16(12) + 8; struct T { Txt n; size_t o; }; std::vector<T> tx, pl;
  auto grupo = [&](size_t g, auto fn) { u32 n = v.g32(g + 4); if (n > 65535) throw Error("BRRES corrupto"); for (u32 i = 1; i <= n; i++) { size_t q = g + 8 + i * 16; fn(v.cadena(g + v.g32(q + 8)), g + v.g32(q + 12)); } };
  grupo(r, [&](Txt, size_t s) { grupo(s, [&](Txt n, size_t k) { if (v.es(k, "TEX0")) tx.push_back({n, k}); else if (v.es(k, "PLT0")) pl.push_back({n, k}); }); });
  for (auto& t : tx) try { u32 f = v.g32(t.o + 0x20), np = 0, fp = 0; Vista P; if (f >= 8 && f <= 10) { const T* q = nullptr; for (auto& x : pl) if (x.n == t.n) q = &x; if (!q) for (auto& x : pl) if (x.n.compare(0, t.n.size(), t.n) == 0) q = &x; if (!q) throw Error("falta su paleta"); fp = v.g32(q->o + 0x18); np = v.g16(q->o + 0x1C); P = v.sub(q->o + v.g32(q->o + 0x10), np * 2); }
    o.push_back({t.n, texGX(f, v.g16(t.o + 0x1C), v.g16(t.o + 0x1E), v.desde(t.o + v.g32(t.o + 0x10)), P, fp, np)}); } catch (Error& x) { av.push_back("textura " + t.n + ": " + x.what()); }
}
// ---- PICA200: 3DS
enum { P_RGBA8, P_RGB8, P_5551, P_565, P_4444, P_LA8, P_HILO, P_L8, P_A8, P_LA4, P_L4, P_A4, P_ETC1, P_ETC1A4 };
static const u8 PB[14] = {32,24,16,16,16,16,16,8,8,8,4,4,4,8};
static const int MOD[8][2] = {{2,8},{5,17},{9,29},{13,42},{18,60},{24,80},{33,106},{47,183}};
static void etc1(u64 b, u8 out[16][4]) {
  int c[2][3]; bool dif = b >> 33 & 1, flip = b >> 32 & 1; for (int i = 0; i < 3; i++) { int s = 56 - i * 8; if (dif) { int v = b >> (s + 3) & 31, d = b >> s & 7; if (d > 3) d -= 8; c[0][i] = e(v, 5); c[1][i] = e((v + d) & 31, 5); } else { c[0][i] = (b >> (s + 4) & 15) * 17; c[1][i] = (b >> s & 15) * 17; } }
  int t[2] = {(int)(b >> 37 & 7), (int)(b >> 34 & 7)}; for (int x = 0; x < 4; x++) for (int y = 0; y < 4; y++) { int i = x * 4 + y, s = (flip ? y : x) >= 2, m = MOD[t[s]][b >> i & 1]; if (b >> (16 + i) & 1) m = -m; for (int k = 0; k < 3; k++) out[y * 4 + x][k] = std::clamp(c[s][k] + m, 0, 255); out[y * 4 + x][3] = 255; }
}
static Imagen texPICA(u32 f, u32 w, u32 h, Vista s) {
  if (f > 13) throw Error("formato PICA desconocido"); lim(w, h); u32 W = (w + 7) & ~7u, H = (h + 7) & ~7u; size_t T = (size_t)W * H * PB[f] / 8, p = 0; s.pide(0, T); Imagen g(w, h);
  for (u32 ty = 0; ty < H; ty += 8) for (u32 tx = 0; tx < W; tx += 8) {
    if (f >= P_ETC1) { for (int k = 0; k < 4; k++) { u64 al = ~0ull; if (f == P_ETC1A4) { al = s.l64(p); p += 8; } u8 bl[16][4]; etc1(s.l64(p), bl); p += 8; for (int x = 0; x < 4; x++) for (int y = 0; y < 4; y++) bl[y * 4 + x][3] = (al >> (x * 4 + y) * 4 & 15) * 17; copiaBloque(g, tx + (k & 1) * 4, ty + (k >> 1) * 4, bl); } continue; }
    for (u32 i = 0; i < 64; i++) { u32 x = tx + ((i & 1) | (i >> 1 & 2) | (i >> 2 & 4)), y = ty + ((i >> 1 & 1) | (i >> 2 & 2) | (i >> 3 & 4)); if (x >= w || y >= h) continue; u8* d = g.en(x, y); const u8* q = s.p + p + i * PB[f] / 8; u16 v = PB[f] == 16 ? q[0] | q[1] << 8 : 0; u8 n = i & 1 ? q[0] >> 4 : q[0] & 15;
      switch (f) { case P_RGBA8: pon(d, q[3], q[2], q[1], q[0]); break; case P_RGB8: pon(d, q[2], q[1], q[0], 255); break; case P_5551: pon(d, e(v >> 11, 5), e(v >> 6 & 31, 5), e(v >> 1 & 31, 5), v & 1 ? 255 : 0); break; case P_565: r565(d, v); break; case P_4444: pon(d, e(v >> 12, 4), e(v >> 8 & 15, 4), e(v >> 4 & 15, 4), e(v & 15, 4)); break;
        case P_LA8: pon(d, q[1], q[1], q[1], q[0]); break; case P_HILO: pon(d, q[1], q[0], 0, 255); break; case P_L8: pon(d, q[0], q[0], q[0], 255); break; case P_A8: pon(d, 255, 255, 255, q[0]); break; case P_LA4: { u8 l = (q[0] >> 4) * 17; pon(d, l, l, l, (q[0] & 15) * 17); break; } case P_L4: pon(d, n * 17, n * 17, n * 17, 255); break; case P_A4: pon(d, 255, 255, 255, n * 17); break; } }
    p += 64 * PB[f] / 8; }
  g.origen = hash(s.p, T); return g;
}
static u32 picaGL(u32 f, u32 t) { // enumeraciones GL propias de la 3DS (CGFX y CTXB)
  if (f == 0x675A) return P_ETC1; if (f == 0x675B) return P_ETC1A4; if (f == 0x6752) return t == 0x8033 ? P_4444 : t == 0x8034 ? P_5551 : P_RGBA8; if (f == 0x6754) return t == 0x8363 ? P_565 : P_RGB8;
  if (f == 0x6756) return t == 0x6761 || t == 0x6760 ? P_A4 : P_A8; if (f == 0x6757) return t == 0x6761 || t == 0x6760 ? P_L4 : P_L8; if (f == 0x6758) return t == 0x6760 ? P_LA4 : P_LA8; throw Error("formato GL de 3DS desconocido"); }
static void ctpk(Vista v, std::vector<TexNombrada>& o) { u32 n = v.l16(6), dat = v.l32(8); for (u32 i = 0; i < n; i++) { size_t q = 0x20 + i * 0x20; Txt s = v.cadena(v.l32(q)); o.push_back({s.empty() ? std::to_string(i) : s, texPICA(v.l32(q + 12), v.l16(q + 16), v.l16(q + 18), v.desde((size_t)dat + v.l32(q + 8)))}); } }
static void cgfx(Vista v, std::vector<TexNombrada>& o, std::vector<Txt>& av) {
  for (size_t i = 4; i + 0x48 < v.n; i += 4) if (v.es(i, "TXOB")) { size_t b = i - 4; if ((v.l32(b) & 0x20000011) != 0x20000011) continue; Txt n = v.cadena(b + 0xC + v.l32(b + 0xC)); try { u32 h = v.l32(b + 0x18), w = v.l32(b + 0x1C); o.push_back({n, texPICA(v.l32(b + 0x34), w, h, v.sub(b + 0x48 + (size_t)v.l32(b + 0x48), v.l32(b + 0x44)))}); } catch (Error& x) { av.push_back("textura " + n + ": " + x.what()); } }
}
static void ctxb(Vista v, std::vector<TexNombrada>& o) { size_t c = v.l32(0x10), d = v.l32(0x14); if (!v.es(c, "tex ")) throw Error("CTXB corrupto"); u32 n = v.l32(c + 8); if (n > 4096) throw Error("CTXB corrupto"); for (u32 i = 0; i < n; i++) { size_t q = c + 12 + i * 0x24; o.push_back({v.cadena(q + 20, 16), texPICA(picaGL(v.l16(q + 12), v.l16(q + 14)), v.l16(q + 8), v.l16(q + 10), v.desde(d + v.l32(q + 16)))}); } }
static bool clim(Vista v, std::vector<TexNombrada>& o) {
  if (v.n < 0x28) return false; size_t c = v.n - 0x28; bool f = v.es(c, "FLIM"); if (!f && !v.es(c, "CLIM")) return false; size_t i = v.n - 0x14; if (!v.es(i, "imag") || (f && v.l16(c + 4) != 0xFEFF)) throw Error("BCLIM/BFLIM no valido");
  static const u8 M[14] = {P_L8,P_A8,P_LA4,P_LA8,P_HILO,P_565,P_RGB8,P_5551,P_4444,P_RGBA8,P_ETC1,P_ETC1A4,P_L4,P_A4}; u32 w = v.l16(i + 8), h = v.l16(i + 10), k = f ? v.b(i + 14) : v.l32(i + 12); if (k > 13) throw Error("BCLIM: formato"); if (f && v.b(i + 15) >> 2) throw Error("BFLIM girado, aun no soportado");
  u32 W = 8, H = 8; while (W < w) W *= 2; while (H < h) H *= 2; Imagen g = texPICA(M[k], W, H, v), r(w, h); for (u32 y = 0; y < h; y++) memcpy(r.en(0, y), g.en(0, y), w * 4); r.origen = g.origen; o.push_back({"", std::move(r)}); return true;
}
bool leeTPLPS2(Vista, std::vector<TexNombrada>&, std::vector<Txt>&);
bool leeVita(Vista, std::vector<TexNombrada>&, std::vector<Txt>&);
bool leeTexturas(Vista v, std::vector<TexNombrada>& o, std::vector<Txt>& av) {
  if (v.n < 32) return false;
  if (v.es(0, "TIM2")) tim2(v, o); else if (v.l32(0) == 0x16 && v.l32(12) == 1 && v.l32(4) <= v.n) txd(v, o, av); else if (v.g32(0) == 0x0020AF30) tpl(v, o); else if (v.es(0, "bres")) bres(v, o, av);
  else if (v.es(0, "CTPK")) ctpk(v, o); else if (v.es(0, "CGFX")) cgfx(v, o, av); else if (v.es(0, "ctxb")) ctxb(v, o); else if (!leeTPLPS2(v, o, av) && !leeVita(v, o, av) && !clim(v, o)) return false;
  return true;
}
