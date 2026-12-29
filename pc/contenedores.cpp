#include "pc.h"
static const size_t MAXD = 256u << 20;
static Bytes yaz0(Vista v) {
  u32 t = v.g32(4); if (t > MAXD) throw Error("Yaz0 demasiado grande"); Bytes o; o.reserve(t); size_t s = 16; u8 c = 0; int b = 0;
  while (o.size() < t) { if (!b) { c = v.b(s++); b = 8; } if (c & 0x80) o.push_back(v.b(s++)); else {
      u32 x = v.g16(s); s += 2; u32 n = x >> 12, d = (x & 0xFFF) + 1; n = n ? n + 2 : v.b(s++) + 18; if (d > o.size()) throw Error("Yaz0 corrupto");
      while (n-- && o.size() < t) o.push_back(o[o.size() - d]); } c <<= 1; b--; }
  return o;
}
static Bytes lz1x(Vista v) { // LZ10 / LZ11 de Nintendo
  u8 tipo = v.b(0); u32 t = v.l32(0) >> 8; size_t s = 4; if (!t) { t = v.l32(4); s = 8; } if (t > MAXD) throw Error("LZ demasiado grande"); Bytes o; o.reserve(t);
  while (o.size() < t) { u8 c = v.b(s++); for (int i = 0; i < 8 && o.size() < t; i++, c <<= 1) { if (!(c & 0x80)) { o.push_back(v.b(s++)); continue; }
      u32 a = v.b(s), n, d; if (tipo == 0x10) { n = (a >> 4) + 3; d = (v.g16(s) & 0xFFF) + 1; s += 2; }
      else if (a >> 4 == 0) { n = ((a & 15) << 4 | v.b(s + 1) >> 4) + 17; d = (v.g16(s + 1) & 0xFFF) + 1; s += 3; }
      else if (a >> 4 == 1) { n = ((a & 15) << 12 | v.b(s + 1) << 4 | v.b(s + 2) >> 4) + 273; d = (v.g16(s + 2) & 0xFFF) + 1; s += 4; }
      else { n = (a >> 4) + 1; d = (v.g16(s) & 0xFFF) + 1; s += 2; }
      if (d > o.size()) throw Error("LZ corrupto"); while (n-- && o.size() < t) o.push_back(o[o.size() - d]); } }
  return o;
}
bool descomprime(Bytes& b) {
  Vista v(b); if (v.n < 16) return false;
  if (v.es(0, "Yaz0") || v.es(0, "Yaz1")) { b = yaz0(v); return true; }
  if (v.b(0) == 0x10 || v.b(0) == 0x11) { // sin firma fiable: solo se acepta si lo que sale es un formato conocido
    try { Bytes o = lz1x(v); Vista q(o); if (q.n > 16 && (q.es(0, "bres") || q.g32(0) == 0x55AA382D || q.g32(0) == 0x0020AF30 || q.es(0, "RARC") || q.es(0, "RSTM") || q.es(0, "CGFX") || q.es(0, "darc") || q.es(0, "SARC") || q.es(0, "CTPK"))) { b = o; return true; } } catch (Error&) {} }
  return false;
}
static void u8arc(Vista v, std::vector<Pieza>& o) {
  u32 r = v.g32(4), n = v.g32(r + 8); if (!n || n > v.n / 12) throw Error("U8 corrupto"); size_t nom = r + (size_t)n * 12; std::vector<std::pair<u32, Txt>> p{{n, ""}};
  for (u32 i = 1; i < n; i++) { while (p.size() > 1 && i >= p.back().first) p.pop_back(); size_t e = r + i * 12; u32 a = v.g32(e); Txt s = v.cadena(nom + (a & 0xFFFFFF));
    if (a >> 24) p.push_back({std::min(v.g32(e + 8), n), s == "." ? p.back().second : p.back().second + s + "/"});
    else { Vista d = v.sub(v.g32(e + 4), v.g32(e + 8)); o.push_back({p.back().second + s, Bytes(d.p, d.p + d.n)}); } }
}
static void rarc(Vista v, std::vector<Pieza>& o) {
  size_t dat = 0x20 + v.g32(0xC); u32 nn = v.g32(0x20), nodos = v.g32(0x24), arch = v.g32(0x2C), cad = v.g32(0x34); size_t b = 0x20;
  std::function<void(u32, Txt, int)> rec = [&](u32 k, Txt base, int prof) { if (k >= nn || prof > 32) return; size_t q = b + nodos + k * 16; u32 c = v.g16(q + 10), ini = v.g32(q + 12);
    for (u32 i = 0; i < c; i++) { size_t e = b + arch + ((size_t)ini + i) * 20; u32 tn = v.g32(e + 4); Txt s = v.cadena(b + cad + (tn & 0xFFFFFF)); if (s == "." || s == "..") continue;
      if (tn >> 24 & 2) rec(v.g32(e + 8), base + s + "/", prof + 1); else { Vista d = v.sub(dat + v.g32(e + 8), v.g32(e + 12)); o.push_back({base + s, Bytes(d.p, d.p + d.n)}); } } };
  rec(0, "", 0);
}
static void afs(Vista v, std::vector<Pieza>& o) {
  u32 n = v.l32(4); if (n > 65536) throw Error("AFS corrupto"); u32 to = v.l32(8 + n * 8), tt = v.l32(12 + n * 8); bool dir = to && (u64)to + (u64)n * 48 <= v.n && tt >= n * 48;
  for (u32 i = 0; i < n; i++) { u32 a = v.l32(8 + i * 8), t = v.l32(12 + i * 8); if (!t) continue; Vista d = v.sub(a, t); char q[16]; snprintf(q, sizeof q, "%05u", i);
    Txt s = dir ? v.cadena(to + i * 48, 32) : ""; o.push_back({s.empty() ? Txt(q) + ".bin" : Txt(q) + "_" + s, Bytes(d.p, d.p + d.n)}); }
}
bool abrePSARC(Vista, std::vector<Pieza>&);
static void sarc(Vista v, std::vector<Pieza>& o) { // 3DS
  if (v.l16(6) != 0xFEFF) throw Error("SARC big-endian (no es de 3DS)"); u32 dat = v.l32(12); size_t f = v.l16(4); u32 n = v.l16(f + 6); size_t nom = f + 12 + n * 16 + 8;
  for (u32 i = 0; i < n; i++) { size_t e = f + 12 + i * 16; u32 at = v.l32(e + 4), a = v.l32(e + 8), z = v.l32(e + 12); if (z < a) throw Error("SARC corrupto"); Vista d = v.sub((size_t)dat + a, z - a);
    char q[16]; snprintf(q, sizeof q, "%08x.bin", v.l32(e)); o.push_back({at >> 24 ? v.cadena(nom + (at & 0xFFFFFF) * 4) : Txt(q), Bytes(d.p, d.p + d.n)}); }
}
static void darc(Vista v, std::vector<Pieza>& o) { // 3DS: como U8 pero little-endian y nombres UTF-16
  u32 r = v.l32(0x10), n = v.l32(r + 8); if (!n || n > v.n / 12) throw Error("DARC corrupto"); size_t nom = r + (size_t)n * 12; std::vector<std::pair<u32, Txt>> p{{n, ""}};
  for (u32 i = 1; i < n; i++) { while (p.size() > 1 && i >= p.back().first) p.pop_back(); size_t e = r + i * 12; u32 a = v.l32(e); Txt s; for (size_t k = nom + (a & 0xFFFFFF); v.l16(k); k += 2) s += (char)v.l16(k);
    if (a >> 24) p.push_back({std::min(v.l32(e + 8), n), s == "." ? p.back().second : p.back().second + s + "/"}); else { Vista d = v.sub(v.l32(e + 4), v.l32(e + 8)); o.push_back({p.back().second + s, Bytes(d.p, d.p + d.n)}); } }
}
static void garc(Vista v, std::vector<Pieza>& o) { // 3DS: CRAG, el paquete numerado de varios juegos
  u32 dat = v.l32(0x10); size_t fato = v.l16(4); if (!v.es(fato, "OTAF")) throw Error("GARC corrupto"); size_t fatb = fato + v.l32(fato + 4); if (!v.es(fatb, "BTAF")) throw Error("GARC corrupto"); u32 n = v.l16(fato + 8);
  for (u32 i = 0; i < n; i++) { size_t e = fatb + 12 + v.l32(fato + 12 + i * 4); u32 m = v.l32(e); e += 4; for (int k = 0; k < 32; k++) if (m >> k & 1) { Vista d = v.sub((size_t)dat + v.l32(e), v.l32(e + 8)); e += 12;
      char q[24]; snprintf(q, sizeof q, "%05u_%d.bin", i, k); o.push_back({q, Bytes(d.p, d.p + d.n)}); } }
}
bool abreContenedor(Vista v, std::vector<Pieza>& o) {
  if (v.n < 32) return false;
  if (v.g32(0) == 0x55AA382D) { u8arc(v, o); return true; } if (v.es(0, "RARC")) { rarc(v, o); return true; } if (v.es(0, "AFS\0") && v.b(3) == 0) { afs(v, o); return true; }
  if (v.es(0, "SARC")) { sarc(v, o); return true; } if (v.es(0, "darc")) { darc(v, o); return true; } if (v.es(0, "CRAG")) { garc(v, o); return true; }
  return abrePSARC(v, o) || abreRE4(v, o);
}
void extraeIncrustados(Vista v, std::vector<Pieza>& o) {
  char q[32]; for (size_t i = 0; i + 64 < v.n; i += 4) { if (v.p[i] != 'T' && v.p[i] != 'V' && v.p[i] != 'Y') continue; size_t t = 0; const char* ext = "";
    try { if (v.es(i, "TIM2") && v.b(i + 4) <= 4) { size_t c = v.b(i + 5) == 1 ? 128 : 16; t = c; u32 n = v.l16(i + 6); if (n > 512) continue; for (u32 k = 0; k < n; k++) { u32 z = v.l32(i + t); if (z < 48) throw Error("x"); t += z; } ext = ".tm2"; }
      else if (v.es(i, "VAGp")) { t = 48 + (size_t)v.g32(i + 12); ext = ".vag"; }
      else if (v.es(i, "Yaz0") && v.g32(i + 8) == 0) { Bytes d = yaz0(v.desde(i)); snprintf(q, sizeof q, "%08zx.szs", i); o.push_back({q, d}); continue; }
      else continue;
      if (t < 48) continue; Vista d = v.sub(i, t); snprintf(q, sizeof q, "%08zx%s", i, ext); o.push_back({q, Bytes(d.p, d.p + d.n)}); i += (t & ~(size_t)3) - 4; } catch (Error&) {} }
}
