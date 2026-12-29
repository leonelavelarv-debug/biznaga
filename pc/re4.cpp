// Resident Evil 4 de PS2: contenedores DAS y DAT, texturas TPL, modelos BIN y salas SMD.
// Formatos: decompilacion no-thanks-bro/resident-evil-4-decomp (CC0) y las herramientas RE4-PS2 de JADERLINK (MIT).
// Codigo propio, no copiado de ellas.
#include "pc.h"
#include <cmath>
#include <unordered_map>
// Lista de partes de 32 bytes {tipo, tamano, direccion, posicion, ...} que termina en 0xFFFFFFFF (DVD_BLK del juego)
static bool partes(Vista v, size_t base, int prof, Txt pre, std::vector<Pieza>& o) {
  std::vector<std::pair<u32, Vista>> h; size_t p = base; for (int i = 0;; i++, p += 32) { if (i > 32 || p + 32 > v.n) return false; u32 t = v.l32(p); if (t == 0xFFFFFFFF) break; if (t == 0xFFFFFFFE) continue; u32 z = v.l32(p + 4), a = v.l32(p + 12); if (t > 4 || a < 32 || (a & 15) || base + a > v.n || (t != 4 && z > v.n - base - a)) return false; h.push_back({t, t == 4 ? v.desde(base + a) : v.sub(base + a, z)}); } if (h.empty()) return false;
  static const char* X[] = {"dat", "hd", "bd", "aram"}; int i = 0; for (auto& q : h) { char n[32]; if (q.first == 4) { if (prof > 0) return false; snprintf(n, sizeof n, "%02d/", i); if (!partes(v, q.second.p - v.p, prof + 1, pre + n, o)) return false; } else if (q.second.n) { snprintf(n, sizeof n, "%02d.%s", i, X[q.first]); o.push_back({pre + n, Bytes(q.second.p, q.second.p + q.second.n)}); } i++; } return true;
}
static bool datos(Vista v, std::vector<Pieza>& o) { // u32 n, 12 bytes, posiciones[n], extensiones[n] de 4 letras
  u32 n = v.l32(0); if (!n || n > 4096 || 16 + (u64)n * 8 > v.n) return false; std::vector<u32> f; for (u32 i = 0; i < n; i++) { u32 a = v.l32(16 + i * 4); if (a && (a < 16 + n * 8 || a > v.n)) return false; if (a) f.push_back(a); for (int k = 0; k < 3; k++) { u8 c = v.b(16 + n * 4 + i * 4 + k); if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || c == '_')) return false; } } if (f.empty()) return false;
  f.push_back(v.n); std::sort(f.begin(), f.end()); for (u32 i = 0; i < n; i++) { u32 a = v.l32(16 + i * 4); if (!a) continue; u32 z = *std::upper_bound(f.begin(), f.end() - 1, a); if (a >= v.n) continue; char q[24]; snprintf(q, sizeof q, "%03u.", i); o.push_back({q + minus(v.cadena(16 + n * 4 + i * 4, 3)), Bytes(v.p + a, v.p + z)}); } return true;
}
bool abreRE4(Vista v, std::vector<Pieza>& o) { if (v.n < 64) return false; size_t t = o.size(); if (partes(v, 0, 0, "", o)) return true; o.resize(t); if (datos(v, o)) return true; o.resize(t); return false; }

bool leeTPLPS2(Vista v, std::vector<TexNombrada>& o, std::vector<Txt>& av) { // misma firma que en GameCube, en little-endian
  if (v.n < 16 || v.l32(0) != 0x0020AF30) return false; u32 n = v.l32(4); size_t c = v.l32(8); if (n > 4096) throw Error("TPL de PS2 corrupto");
  for (u32 i = 0; i < n; i++, c += 48) try { u32 w = v.l16(c), h = v.l16(c + 2), f = v.l16(c + 4), m = v.l16(c + 6); size_t N = (size_t)w * h; if (!w || !h || w > 1024 || h > 1024) throw Error("medidas imposibles"); int bits = f == 8 ? 4 : f == 9 ? 8 : f == 6 ? 32 : 0; if (!bits) throw Error("formato " + std::to_string(f)); Vista im = v.sub(v.l32(c + 0x20), N * bits / 8); Imagen g(w, h); g.origen = hash(im.p, im.n);
      auto pon = [](u8* d, const u8* s) { memcpy(d, s, 3); d[3] = s[3] >= 128 ? 255 : s[3] * 255 / 128; };
      if (bits == 32) { if (m & 2) throw Error("32 bits entrelazada"); for (size_t k = 0; k < N; k++) pon(&g.px[k * 4], im.p + k * 4); }
      else { Vista pa = v.sub(v.l32(c + 0x24), bits == 4 ? 0x80 : 0x400); Bytes ix; if (m & 2) ix = desentrelazaPS2(im, w, h, bits); else { ix.resize(N); for (size_t k = 0; k < N; k++) ix[k] = bits == 8 ? im.p[k] : im.p[k / 2] >> (k & 1) * 4 & 15; }
        for (size_t k = 0; k < N; k++) { u32 x = ix[k]; x = bits == 4 ? (x & 7) | (x & 8) << 1 : (x & ~0x18u) | (x & 8) << 1 | (x & 16) >> 1; pon(&g.px[k * 4], pa.p + x * 4); } g.origen = hash(pa.p, pa.n, g.origen); }
      o.push_back({std::to_string(i), std::move(g)}); } catch (Error& x) { av.push_back("textura " + std::to_string(i) + ": " + x.what()); }
  return true;
}

bool leeBINRE4(Vista v, const Txt& texturas, MallaF& o) { // modelo: materiales -> nodos -> segmentos de tiras de triangulos
  if (v.n < 0x50 || v.l16(0) != 0x30) return false; u32 nm = v.l16(10); size_t mo = v.l32(12); if (!nm || nm > 512 || mo < 0x30 || mo + nm * 16 > v.n) return false;
  for (u32 m = 0; m < nm; m++) { size_t p = v.l32(mo + m * 16 + 12); if (p < 0x30 || p >= v.n) return false; }
  for (u32 m = 0; m < nm; m++) { size_t q = mo + m * 16, p = v.l32(q + 12); SubF s; if (!texturas.empty()) s.textura = texturas + "/" + std::to_string(v.b(q + 1)); int segs = v.b(p + 2) + 1; p += (4 + v.b(p + 3) + 15) & ~15; std::unordered_map<u64, std::vector<u32>> ya;
    for (int g = 0; g < segs; g++) { bool color = true; if (v.b(p + 12) == 0 && v.b(p + 14) > 1) { color = false; p += 16 + v.b(p) * 16; } u32 n = v.b(p + 16); float esc = v.lf(p + 28); size_t qw = v.b(p + 32) * 16; Vista d = v.sub(p + 48, qw); p += 48 + qw + (g ? 16 : 0); if (n * 24 > d.n) throw Error("BIN de RE4 corrupto"); bool inv = false; std::vector<u32> id;
      for (u32 i = 0; i < n; i++) { size_t e = i * 24; auto S = [&](int k) { return (s16)d.l16(e + k); }; VertF x{}; for (int k = 0; k < 3; k++) x.p[k] = S(k * 2) * esc; int uv = color ? 8 : 16, nr = color ? 16 : 8; x.t[0] = S(uv) / 256.f; x.t[1] = S(uv + 2) / 256.f;
        if (color) { x.n[2] = 1; for (int k = 0; k < 3; k++) x.c[k] = std::clamp(S(nr + k * 2) * 255 / 128, 0, 255); x.c[3] = std::clamp(S(22) * 255 / 128, 0, 255); } else { for (int k = 0; k < 3; k++) x.n[k] = S(nr + k * 2); memset(x.c, 255, 4); if (!x.n[0] && !x.n[1] && !x.n[2]) x.n[1] = 1; }
        auto& c = ya[hash(&x, sizeof x)]; u32 r = ~0u; for (u32 k : c) if (!memcmp(&s.v[k], &x, sizeof x)) r = k; if (r == ~0u) { r = s.v.size(); s.v.push_back(x); c.push_back(r); } id.push_back(r);
        if (i >= 2 && d.l16(e + 14) == 0) { u32 a = id[i - 2], b = id[i - 1], z = r; if (a != b && b != z && a != z) { if (inv) std::swap(a, z); s.i.insert(s.i.end(), {a, b, z}); } inv = !inv; } else inv = false; } }
    o.push_back(std::move(s)); }
  return true;
}
bool leeSMDRE4(Vista v, SalaRE4& s) {
  if (v.n < 80) return false; u32 mg = v.l16(0); if (mg != 0x40 && mg != 0x31) return false; u32 n = v.l16(2); size_t ob = v.l32(4), ot = v.l32(8), ini = 16; if (v.b(1) & 1) ini = 20 + (size_t)v.l32(16) * 4; if (!n || ob < 16 || ob >= v.n || ot >= v.n || ini + (size_t)n * 64 > v.n) return false;
  for (u32 i = 0; i < n; i++) { Vista w = v.sub(ini + i * 64, 64); if (w.b(0x33) == 0xFF) continue; ObjRE4 q; q.comun = w.l32(0x38) & 0x10; q.bin = w.b(0x30) == 255 ? 0 : w.b(0x30); q.tpl = w.b(0x31) == 255 ? 0 : w.b(0x31); float a[3], e[3]; bool ok = true; for (int k = 0; k < 3; k++) { q.m[k * 4 + 3] = w.lf(k * 4); a[k] = w.lf(16 + k * 4); e[k] = w.lf(32 + k * 4); ok &= std::isfinite(q.m[k * 4 + 3]) && std::isfinite(a[k]) && std::isfinite(e[k]); } if (!ok) continue;
    float sx = sinf(a[0]), cx = cosf(a[0]), sy = sinf(a[1]), cy = cosf(a[1]), sz = sinf(a[2]), cz = cosf(a[2]); float R[9] = {cz * cy, cz * sy * sx - sz * cx, cz * sy * cx + sz * sx, sz * cy, sz * sy * sx + cz * cx, sz * sy * cx - cz * sx, -sy, cy * sx, cy * cx}; for (int f = 0; f < 3; f++) for (int c = 0; c < 3; c++) q.m[f * 4 + c] = R[f * 3 + c] * e[c]; s.obj.push_back(q); if (!q.comun) { s.nb = std::max(s.nb, q.bin + 1); s.nt = std::max(s.nt, q.tpl + 1); } }
  auto tabla = [&](size_t b, u32 k, std::vector<Vista>& d) { for (u32 i = 0; i < k; i++) { size_t a = b && b + i * 4 + 4 <= v.n ? v.l32(b + i * 4) : 0; d.push_back(a && b + a < v.n ? v.desde(b + a) : Vista()); } }; tabla(ob, s.nb, s.bins); tabla(ot, s.nt, s.tpls); return true;
}
