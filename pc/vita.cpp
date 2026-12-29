// PS Vita: param.sfo, ejecutable SELF, texturas GXT y DDS, y paquetes PSARC. Tambien ZIP/VPK.
#include "pc.h"
Bytes infla(Vista v, size_t max);
Imagen dxt(Vista s, u32 w, u32 h, int t);
static void lim(u32 w, u32 h) { if (!w || !h || w > 4096 || h > 4096) throw Error("medidas de textura imposibles"); }
Txt sfo(Vista v, const char* clave) {
  if (v.n < 20 || v.l32(0) != 0x46535000) return ""; size_t k = v.l32(8), d = v.l32(12); u32 n = v.l32(16); if (n > 1000) return "";
  for (u32 i = 0; i < n; i++) { size_t e = 20 + i * 16; if (v.cadena(k + v.l16(e)) == clave) return v.cadena(d + v.l32(e + 12), v.l32(e + 4)); } return "";
}
Bytes codigoVita(const Bytes& b, Txt& nota) { // primer segmento ejecutable, si no esta cifrado
  Vista v(b); if (v.es(0, "\x7f" "ELF")) return b; if (v.n < 0x80 || v.l32(0) != 0x00454353) return {}; u64 el = v.l64(0x40), ph = v.l64(0x48), si = v.l64(0x58); if (el > v.n || ph > v.n || si > v.n) return {};
  u64 off = v.l64(si), t = v.l64(si + 8), comp = v.l64(si + 16), cif = v.l64(si + 24); if (cif != 2) { nota = "cifrado (hace falta un volcado con el ejecutable descifrado)"; return {}; }
  if (off > v.n || t > v.n - off) return {}; Vista s = v.sub(off, t); return comp == 2 ? infla(s.desde(2), 256u << 20) : Bytes(s.p, s.p + s.n);
}
// Orden Morton de la SGX: el bit mas bajo es de Y. En texturas no cuadradas el lado largo sigue en linea.
static size_t morton(u32 x, u32 y, u32 w, u32 h) { size_t r = 0; int b = 0; u32 m = std::min(w, h); for (u32 k = 1; k < m; k <<= 1) { r |= (size_t)!!(y & k) << b++; r |= (size_t)!!(x & k) << b++; } u32 l = 0; while ((1u << l) < m) l++; return r | (size_t)((w > h ? x : y) >> l) << b; }
static u32 pot(u32 v) { u32 p = 1; while (p < v) p *= 2; return p; }
static u8 e(u32 v, int b) { return b == 5 ? v << 3 | v >> 2 : b == 6 ? v << 2 | v >> 4 : v * 17; }
static void ord4(const u8 c[4], u32 sw, u8* d) { // c = bytes de menor a mayor peso
  static const u8 M[4][4] = {{0,1,2,3},{2,1,0,3},{3,2,1,0},{1,2,3,0}}; const u8* m = M[sw & 3]; for (int i = 0; i < 4; i++) d[i] = c[m[i]]; if (sw >= 4) d[3] = 255; // 1BGR, 1RGB, RGB1, BGR1
}
// PVRTC-I de 4 bits: colores de baja frecuencia interpolados entre bloques + modulacion por pixel
static Imagen pvrtc4(Vista s, u32 w, u32 h) {
  if (w != pot(w) || h != pot(h) || w < 8 || h < 8) throw Error("PVRTC con medidas no soportadas"); u32 bw = w / 4, bh = h / 4; s.pide(0, (size_t)bw * bh * 8); Imagen g(w, h); auto pal = [&](int bx, int by) { return s.p + morton((bx + bw) % bw, (by + bh) % bh, bw, bh) * 8; };
  auto col = [](const u8* b, int cual, int c[4]) { u32 v = b[4] | b[5] << 8 | b[6] << 16 | (u32)b[7] << 24; u32 q = cual ? v >> 16 : v & 0xFFFE; if (q & 0x8000) { c[0] = q >> 10 & 31; c[1] = q >> 5 & 31; c[2] = q & 31; if (!cual) c[2] = (c[2] & 30) | c[2] >> 4; c[3] = 15; } else { int r = q >> 8 & 15, gr = q >> 4 & 15, a = q >> 12 & 7, z = q & 15; c[0] = r << 1 | r >> 3; c[1] = gr << 1 | gr >> 3; c[2] = cual ? z << 1 | z >> 3 : (z & 14) << 1 | (z & 14) >> 2; c[3] = a << 1; } };
  for (u32 y = 0; y < h; y++) for (u32 x = 0; x < w; x++) { int bx = ((int)x - 2) >> 2, by = ((int)y - 2) >> 2, fx = (x + 2) & 3, fy = (y + 2) & 3, ab[2][4]; for (int k = 0; k < 2; k++) { int c[4][4]; for (int j = 0; j < 4; j++) col(pal(bx + (j & 1), by + (j >> 1)), k, c[j]); for (int i = 0; i < 4; i++) { int r = (c[0][i] * (4 - fx) + c[1][i] * fx) * (4 - fy) + (c[2][i] * (4 - fx) + c[3][i] * fx) * fy; ab[k][i] = i < 3 ? (r >> 1) + (r >> 6) : r + (r >> 4); } }
    const u8* b = pal(x / 4, y / 4); u32 m = b[(y & 3)] >> (x & 3) * 2 & 3; int f; bool hueco = false; if (b[4] & 1) { f = m == 0 ? 0 : m == 3 ? 8 : 4; hueco = m == 2; } else f = m == 0 ? 0 : m == 1 ? 3 : m == 2 ? 5 : 8; u8* d = g.en(x, y); for (int i = 0; i < 4; i++) d[i] = std::min(255, (ab[0][i] * (8 - f) + ab[1][i] * f) >> 3); if (hueco) d[3] = 0; }
  return g;
}
static Imagen texGXT(u32 tipo, u32 fmt, u32 w, u32 h, Vista s, Vista pal) {
  lim(w, h); u32 b = fmt >> 24, sw = fmt >> 12 & 7; tipo &= 0xE0000000; bool lin = tipo == 0x60000000 || tipo == 0xC0000000, arb = tipo == 0xA0000000; if (tipo && !lin && !arb) throw Error("GXT cubica o en mosaicos, aun no soportada");
  if (b == 0x81) { if (lin) throw Error("PVRTC lineal"); Imagen g = pvrtc4(s, w, h); if (sw >= 4) for (size_t i = 3; i < g.px.size(); i += 4) g.px[i] = 255; g.origen = hash(s.p, (size_t)w * h / 2); return g; }
  if (b >= 0x85 && b <= 0x87) { u32 W = (w + 3) / 4, H = (h + 3) / 4, PW = lin ? W : pot(W), PH = lin ? H : pot(H), t = b == 0x85 ? 8 : 16; size_t T = (size_t)PW * PH * t; s.pide(0, T); Bytes o((size_t)W * H * t); for (u32 y = 0; y < H; y++) for (u32 x = 0; x < W; x++) memcpy(&o[((size_t)y * W + x) * t], s.p + (lin ? (size_t)y * PW + x : morton(x, y, PW, PH)) * t, t); Imagen g = dxt(o, w, h, b == 0x85 ? 1 : b == 0x86 ? 3 : 5); if (sw >= 4) for (size_t i = 3; i < g.px.size(); i += 4) g.px[i] = 255; g.origen = hash(s.p, T); return g; }
  int bits = b == 0x94 ? 4 : b == 0 || b == 0x95 ? 8 : b == 2 || b == 4 || b == 5 || b == 7 ? 16 : b == 0x98 ? 24 : b == 0x0C ? 32 : 0; if (!bits) { char q[48]; snprintf(q, sizeof q, "formato GXT 0x%08X aun no soportado", fmt); throw Error(q); }
  u32 PW = lin ? (w + 7) & ~7u : pot(w), PH = lin ? h : pot(h); size_t T = ((size_t)PW * PH * bits + 7) / 8; s.pide(0, T); Imagen g(w, h); u32 np = bits == 4 ? 16 : 256; if (b >= 0x94 && b <= 0x95) pal.pide(0, np * 4);
  for (u32 y = 0; y < h; y++) for (u32 x = 0; x < w; x++) { size_t i = lin ? (size_t)y * PW + x : morton(x, y, PW, PH); const u8* q = s.p + i * bits / 8; u8* d = g.en(x, y); u16 v = bits == 16 ? q[0] | q[1] << 8 : 0;
    switch (b) { case 0x0C: ord4(q, sw, d); break; case 0x95: ord4(pal.p + q[0] * 4, sw, d); break; case 0x94: ord4(pal.p + (q[0] >> (i & 1) * 4 & 15) * 4, sw, d); break; case 0x98: d[0] = q[sw ? 2 : 0]; d[1] = q[1]; d[2] = q[sw ? 0 : 2]; d[3] = 255; break;
      case 5: { u8 lo = e(v & 31, 5), hi = e(v >> 11, 5); d[0] = sw ? hi : lo; d[1] = e(v >> 5 & 63, 6); d[2] = sw ? lo : hi; d[3] = 255; break; } case 2: { u8 c[4] = {e(v & 15, 4), e(v >> 4 & 15, 4), e(v >> 8 & 15, 4), e(v >> 12, 4)}; ord4(c, sw, d); break; }
      case 4: { bool abajo = (sw & 3) >= 2; u16 z = abajo ? v >> 1 : v; u8 a = e(z & 31, 5), m = e(z >> 5 & 31, 5), c = e(z >> 10 & 31, 5); bool inv = (sw & 3) == 1 || (sw & 3) == 2; d[0] = inv ? c : a; d[1] = m; d[2] = inv ? a : c; d[3] = sw >= 4 || (abajo ? v & 1 : v >> 15) ? 255 : 0; break; }
      case 0: { u8 r = q[0]; bool una = sw == 2, cero = sw == 1; d[0] = sw == 6 ? 0 : sw == 7 ? 255 : r; d[1] = d[2] = cero || sw == 0 ? 0 : una ? 255 : d[0]; d[3] = sw == 3 || sw == 6 || sw == 7 ? r : sw == 1 || sw == 4 ? 0 : 255; break; }
      case 7: { u8 r = q[0], c = q[1]; if (sw == 2) { d[0] = d[1] = d[2] = r; d[3] = c; } else if (sw == 3) { d[0] = d[1] = d[2] = c; d[3] = r; } else { d[0] = r; d[1] = c; d[2] = 0; d[3] = 255; } break; } } }
  g.origen = hash(s.p, T); if (b >= 0x94 && b <= 0x95) g.origen = hash(pal.p, np * 4, g.origen); return g;
}
bool leeVita(Vista v, std::vector<TexNombrada>& o, std::vector<Txt>& av) {
  if (v.l32(0) == 0x00545847 && v.l32(4) >> 28 == 1) { u32 n = v.l32(8), n4 = v.l32(20), n8 = v.l32(24); u64 fin = (u64)v.l32(12) + v.l32(16), tp = (u64)n4 * 64 + (u64)n8 * 1024; if (n > 4096 || tp > fin || fin > v.n) throw Error("GXT corrupto");
    for (u32 i = 0; i < n; i++) { size_t q = 0x20 + i * 0x20; Txt nom = n > 1 ? std::to_string(i) : ""; try { s32 p = v.l32(q + 8); u32 f = v.l32(q + 20); Vista pal; if (p >= 0 && (f >> 24 == 0x94 || f >> 24 == 0x95)) { bool c4 = f >> 24 == 0x94; if ((u32)p >= (c4 ? n4 : n4 + n8)) throw Error("paleta fuera de rango"); u64 a = fin - tp + (c4 || (u32)p < n4 ? (u64)p * 64 : (u64)n4 * 64 + (u64)(p - n4) * 1024); pal = v.sub(a, c4 ? 64 : std::min<u64>(1024, v.n - a)); }
        o.push_back({nom, texGXT(v.l32(q + 16), f, v.l16(q + 24), v.l16(q + 26), v.sub(v.l32(q), v.l32(q + 4)), pal)}); } catch (Error& x) { av.push_back("textura " + std::to_string(i) + ": " + x.what()); } } return true; }
  if (v.es(0, "DDS ") && v.l32(4) == 124) { u32 h = v.l32(12), w = v.l32(16), pf = v.l32(80); lim(w, h); Vista s = v.desde(128); Imagen g; size_t T; if (pf & 4) { u32 c = v.l32(84); int t = c == 0x31545844 ? 1 : c == 0x33545844 ? 3 : c == 0x35545844 ? 5 : 0; if (!t) throw Error("DDS con compresion no soportada"); g = dxt(s, w, h, t); T = (size_t)((w + 3) / 4) * ((h + 3) / 4) * (t == 1 ? 8 : 16); }
    else { u32 bits = v.l32(88), m[4] = {v.l32(92), v.l32(96), v.l32(100), pf & 1 ? v.l32(104) : 0}; if (bits != 32 && bits != 24 && bits != 16) throw Error("DDS de " + std::to_string(bits) + " bits"); T = (size_t)w * h * bits / 8; s.pide(0, T); g = Imagen(w, h); for (size_t i = 0; i < (size_t)w * h; i++) { u32 x = 0; memcpy(&x, s.p + i * bits / 8, bits / 8); for (int k = 0; k < 4; k++) { if (!m[k]) { g.px[i * 4 + k] = k == 3 ? 255 : 0; continue; } int d = 0; while (!(m[k] >> d & 1)) d++; u64 mx = m[k] >> d; g.px[i * 4 + k] = (u64)((x & m[k]) >> d) * 255 / mx; } } }
    g.origen = hash(s.p, T); o.push_back({"", std::move(g)}); return true; }
  return false;
}
bool abrePSARC(Vista v, std::vector<Pieza>& o) {
  if (!v.es(0, "PSAR")) return false; if (!v.es(8, "zlib")) throw Error("PSARC con compresion distinta de zlib, aun no soportado"); u32 toc = v.g32(12), te = v.g32(16), n = v.g32(20), bl = v.g32(24); if (te != 30 || !n || n > v.n / 30 || bl < 4096 || bl > (16u << 20) || v.g32(28) & 4) throw Error("PSARC no soportado"); int bz = bl <= 65536 ? 2 : bl <= (1u << 24) ? 3 : 4; size_t tz = 32 + (size_t)n * 30; if (toc > v.n || toc < tz) throw Error("PSARC corrupto");
  u64 total = 0; auto saca = [&](u32 i) { size_t q = 32 + (size_t)i * 30 + 16; u32 z = v.g32(q); u64 t = (u64)v.b(q + 4) << 32 | v.g32(q + 5), a = (u64)v.b(q + 9) << 32 | v.g32(q + 10); if (t > (256u << 20) || (total += t) > (2ull << 30)) throw Error("PSARC demasiado grande"); Bytes d; while (d.size() < t) { size_t k = tz + (size_t)z++ * bz; if (k + bz > toc) throw Error("PSARC corrupto"); u32 c = 0; for (int j = 0; j < bz; j++) c = c << 8 | v.b(k + j); u64 falta = t - d.size(); size_t esp = std::min<u64>(bl, falta); if (!c) c = esp; Vista s = v.sub(a, c); a += c; if (c < esp || (c != esp && s.n > 2 && s.p[0] == 0x78)) { Bytes x = infla(s.desde(2), bl); if (x.size() != esp) throw Error("PSARC corrupto"); d.insert(d.end(), x.begin(), x.end()); } else d.insert(d.end(), s.p, s.p + esp); } return d; };
  Bytes m = saca(0); std::vector<Txt> nom(1); for (u8 c : m) if (c == '\n' || !c) nom.push_back(""); else if (c != '\r') nom.back() += c; for (u32 i = 1; i < n; i++) { Txt s = i - 1 < nom.size() && !nom[i - 1].empty() ? nom[i - 1] : std::to_string(i) + ".bin"; if (s[0] == '/') s.erase(0, 1); o.push_back({s, saca(i)}); } return true;
}
