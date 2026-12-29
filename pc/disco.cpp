// Entrada: ISO/BIN de PS2 (ISO9660), ISO de GameCube, carpeta de Wii extraida con Dolphin, o carpeta suelta.
#include "pc.h"
#include <filesystem>
#include <fstream>
#include <set>
namespace fs = std::filesystem;
Txt minus(Txt s) { for (auto& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
Txt extension(const Txt& r) { size_t p = r.find_last_of("./"); return p == Txt::npos || r[p] == '/' ? "" : minus(r.substr(p + 1)); }
static Bytes lee(const Txt& ruta, u64 off, u64 n) {
  std::ifstream f(fs::u8path(ruta), std::ios::binary); if (!f) throw Error("no se puede abrir " + ruta);
  f.seekg(0, std::ios::end); u64 t = f.tellg(); if (off > t) throw Error("lectura fuera del archivo"); n = std::min(n, t - off);
  Bytes b(n); f.seekg(off); f.read((char*)b.data(), n); if ((u64)f.gcount() != n) throw Error("lectura incompleta de " + ruta); return b;
}
Bytes leerDisco(const Txt& r) { return lee(r, 0, ~0ull); }
void escribir(const Txt& r, const Bytes& b) { fs::path p = fs::u8path(r); if (p.has_parent_path()) fs::create_directories(p.parent_path());
  std::ofstream f(p, std::ios::binary); f.write((const char*)b.data(), b.size()); f.close(); if (!f) throw Error("no se pudo escribir " + r); }
static Bytes leeSectores(const Fuente& s, u64 off, u64 n) { // BIN de 2352: quita cabecera y ECC de cada sector
  if (s.sector == 2048) return lee(s.imagen, off, n);
  Bytes o; u64 a = off / 2048, z = (off + n + 2047) / 2048; Bytes c = lee(s.imagen, a * s.sector, (z - a) * s.sector);
  for (u64 k = 0; (k + 1) * s.sector <= c.size(); k++) o.insert(o.end(), &c[k * s.sector + s.salto], &c[k * s.sector + s.salto] + 2048);
  u64 d = off % 2048; if (o.size() < d + n) throw Error("imagen truncada"); return Bytes(o.begin() + d, o.begin() + d + n);
}
Bytes infla(Vista v, size_t max); Txt sfo(Vista, const char*);
Bytes Fuente::leer(const Ficha& f, u64 max) const { u64 n = std::min(f.tam, max); if (f.zip) { if (f.tam > (1u << 30)) throw Error("archivo de mas de 1 GB dentro del zip"); Bytes o = infla(lee(imagen, f.off, f.zip), f.tam); if (o.size() != f.tam) throw Error("zip danado en " + f.ruta); o.resize(n); return o; }
  Bytes b = f.disco.empty() ? leeSectores(*this, f.off, n) : lee(f.disco, f.off, n);
  if (b.size() != n) throw Error("la imagen esta truncada en " + f.ruta); return b; }
const Ficha* Fuente::busca(const Txt& r) const { Txt q = minus(r); for (auto& f : fichas) if (minus(f.ruta) == q) return &f; return nullptr; }

static void recorreISO(Fuente& s, u32 lba, u32 tam, const Txt& base, std::set<u32>& vistos) {
  if (!vistos.insert(lba).second || tam > (32u << 20)) return;
  Bytes d = leeSectores(s, (u64)lba * 2048, tam); Vista v(d);
  for (size_t o = 0; o < v.n;) { u32 l = v.b(o); if (!l) { o = (o / 2048 + 1) * 2048; continue; }
    if (l < 34) throw Error("directorio ISO9660 corrupto");
    v.pide(o, l); u32 nl = v.b(o + 32); v.pide(o + 33, nl); Txt nom((const char*)v.p + o + 33, nl); u32 e = v.l32(o + 2), t = v.l32(o + 10); u8 fl = v.b(o + 25); o += l;
    if (nl == 1 && (u8)nom[0] < 2) continue;
    size_t pc = nom.find(';'); if (pc != Txt::npos) nom.resize(pc);
    if (fl & 2) recorreISO(s, e, t, base + nom + "/", vistos); else s.fichas.push_back({base + nom, (u64)e * 2048, t, ""}); }
}
static void leeFST(Fuente& s, const Bytes& fst, u64 mult) {
  Vista v(fst); u32 n = v.g32(8); if (!n || n > v.n / 12) throw Error("FST invalido");
  std::vector<std::pair<u32, Txt>> pila{{n, ""}};
  for (u32 i = 1; i < n; i++) { while (pila.size() > 1 && i >= pila.back().first) pila.pop_back();
    u32 a = v.g32(i * 12); Txt nom = v.cadena((size_t)n * 12 + (a & 0xFFFFFF)); u32 o = v.g32(i * 12 + 4), t = v.g32(i * 12 + 8);
    if (a >> 24) pila.push_back({std::min(t, n), pila.back().second + nom + "/"}); else s.fichas.push_back({pila.back().second + nom, o * mult, t, ""}); }
}
static void identificaPS2(Fuente& s) {
  const Ficha* c = s.busca("SYSTEM.CNF"); if (!c) return; Bytes b = s.leer(*c); Txt t((char*)b.data(), b.size());
  size_t p = t.find("BOOT2"); if (p == Txt::npos) { if (t.find("BOOT") != Txt::npos) throw Error("es un disco de PS1, no de PS2"); return; }
  p = t.find('\\', p); if (p == Txt::npos) return; size_t e = t.find_first_of(";\r\n", p); Txt ej = t.substr(p + 1, e - p - 1);
  for (auto& ch : ej) if (ch == '\\') ch = '/';
  s.sistema = "PS2"; s.ejecutable = ej; for (char ch : ej) { if (ch == '_') ch = '-'; if (ch != '.') s.id += ch; }
}
static void identificaNintendo(Fuente& s, Vista b) {
  s.id = b.cadena(0, 6); s.titulo = b.cadena(0x20, 64); s.sistema = b.g32(0x18) == 0x5D1C9EA3 ? "Wii" : b.g32(0x1C) == 0xC2339F3D ? "GameCube" : "";
}
// ---------- 3DS: CIA / NCSD (.3ds/.cci) / NCCH (.cxi) -> ExeFS + RomFS ----------
static void romfs(Fuente& s, u64 base) {
  Bytes c = lee(s.imagen, base, 0x60); Vista v(c); if (!v.es(0, "IVFC")) throw Error("RomFS no valido (¿sigue cifrado?)");
  u32 bloque = v.l32(0x4C); if (bloque < 4 || bloque > 24) throw Error("RomFS corrupto"); u64 a = 1ull << bloque, l3 = base + ((0x60 + (u64)v.l32(8) + a - 1) & ~(a - 1));
  Bytes h = lee(s.imagen, l3, 0x28); Vista q(h); if (q.l32(0) != 0x28) throw Error("RomFS corrupto");
  if (q.l32(0x10) > (64u << 20) || q.l32(0x20) > (128u << 20)) throw Error("RomFS corrupto");
  Bytes bd = lee(s.imagen, l3 + q.l32(0xC), q.l32(0x10)), bf = lee(s.imagen, l3 + q.l32(0x1C), q.l32(0x20)); Vista d(bd), f(bf); u64 dat = l3 + q.l32(0x24);
  auto nombre = [](Vista t, size_t o, u32 n) { Txt r; for (u32 i = 0; i + 1 < n; i += 2) { u16 k = t.l16(o + i); if (k < 0x80) r += (char)k; else if (k < 0x800) { r += (char)(0xC0 | k >> 6); r += (char)(0x80 | (k & 63)); } else { r += (char)(0xE0 | k >> 12); r += (char)(0x80 | (k >> 6 & 63)); r += (char)(0x80 | (k & 63)); } } return r; };
  std::vector<std::pair<u32, Txt>> pila{{0, "romfs/"}}; std::set<u32> vd, vf;
  while (!pila.empty()) { auto [o, ruta] = pila.back(); pila.pop_back(); if (!vd.insert(o).second) continue;
    for (u32 k = d.l32(o + 0xC); k != ~0u; k = f.l32(k + 4)) { if (!vf.insert(k).second) break; s.fichas.push_back({ruta + nombre(f, k + 0x20, f.l32(k + 0x1C)), dat + f.l64(k + 8), f.l64(k + 16), ""}); }
    std::set<u32> her; for (u32 k = d.l32(o + 8); k != ~0u; k = d.l32(k + 4)) { if (!her.insert(k).second) break; pila.push_back({k, ruta + nombre(d, k + 0x18, d.l32(k + 0x14)) + "/"}); } }
}
static void ncch(Fuente& s, u64 b) {
  Bytes c = lee(s.imagen, b, 0x200); Vista v(c); if (!v.es(0x100, "NCCH")) throw Error("contenido de 3DS cifrado o no valido. Vuelca tu juego ya descifrado con GodMode9 en tu 3DS");
  s.sistema = "3DS"; s.id = v.cadena(0x150, 16); if (!(v.b(0x18F) & 4)) throw Error("este juego de 3DS (" + s.id + ") sigue cifrado. Vuelcalo descifrado con GodMode9 en tu 3DS (opcion \"Decrypt file\")");
  u64 un = 0x200ull << v.b(0x18E), ex = v.l32(0x1A0) * un, ro = v.l32(0x1B0) * un;
  if (ex) { Bytes e = lee(s.imagen, b + ex, 0x200); Vista q(e); for (int i = 0; i < 10; i++) { Txt n = q.cadena(i * 16, 8); if (n.empty()) continue; if (n[0] == '.') n.erase(0, 1);
      s.fichas.push_back({"exefs/" + n + (n == "code" ? ".bin" : ""), b + ex + 0x200 + q.l32(i * 16 + 8), q.l32(i * 16 + 12), ""}); } s.ejecutable = "exefs/code.bin"; }
  if (ro) romfs(s, b + ro);
}
static bool abre3DS(Fuente& s, Vista v) {
  if (v.es(0x100, "NCSD")) { ncch(s, v.l32(0x120) * 0x200ull); return true; } if (v.es(0x100, "NCCH")) { ncch(s, 0); return true; }
  if (v.n > 0x2020 && v.l32(0) == 0x2020 && v.l32(8) == 0xA00) { auto r = [](u64 x) { return (x + 63) & ~63ull; }; ncch(s, r(0x2020) + r(v.l32(8)) + r(v.l32(12)) + r(v.l32(16))); return true; }
  return false;
}
// Archivos IMG de RenderWare/GTA: el indice va aparte (.dir) o dentro (VER2). Se tratan como una carpeta mas,
// asi un IMG de varios GB nunca se carga entero.
static void abreIMG(Fuente& s) {
  std::vector<Ficha> o; for (auto& f : s.fichas) { if (extension(f.ruta) != "img" || f.zip || f.tam < 2048) { o.push_back(f); continue; } std::vector<Ficha> h; try {
      Ficha c = f; Bytes b = s.leer(c, 8); Vista v(b); bool v2 = v.es(0, "VER2"); size_t paso = 32, ini = 0; if (v2) { u32 n = v.l32(4); if (n > 1000000) throw Error("x"); b = s.leer(c, 8 + (u64)n * 32); ini = 8; } else { const Ficha* d = s.busca(f.ruta.substr(0, f.ruta.size() - 3) + "dir"); if (!d || d->tam % 32 || d->tam > (64u << 20)) throw Error("x"); b = s.leer(*d); } v = Vista(b);
      for (size_t p = ini; p + paso <= v.n; p += paso) { u64 a = v.l32(p) * 2048ull, t = (v2 ? v.l16(p + 4) : v.l32(p + 4)) * 2048ull; Txt n = v.cadena(p + 8, 24); if (n.empty() || n.find('/') != Txt::npos || a > f.tam || t > f.tam - a) throw Error("x"); h.push_back({f.ruta + "/" + n, f.off + a, t, f.disco}); } } catch (Error&) { h.clear(); }
    if (h.empty()) o.push_back(f); else o.insert(o.end(), h.begin(), h.end()); }
  s.fichas = o;
}
// AFS por rangos: BIO4DAT.AFS de RE4 pasa de 1 GB. Los nombres vienen al final o, en RE4, en el primer archivo.
static void abreAFS(Fuente& s) {
  std::vector<Ficha> o; for (auto& f : s.fichas) { if (extension(f.ruta) != "afs" || f.zip || f.tam < 64) { o.push_back(f); continue; } std::vector<Ficha> h; try {
      auto rango = [&](u64 a, u64 t) { if (a > f.tam || t > f.tam - a) throw Error("x"); Ficha g = f; g.off += a; g.tam = t; return s.leer(g); }; Bytes c = rango(0, 8); Vista v(c); if (!v.es(0, "AFS")) throw Error("x"); u32 n = v.l32(4); if (!n || n > 65536) throw Error("x"); Bytes b = rango(8, std::min<u64>(f.tam - 8, n * 8ull + 8)); v = Vista(b); std::vector<Txt> nom(n);
      if (v.n >= n * 8ull + 8) { u32 to = v.l32(n * 8), tt = v.l32(n * 8 + 4); if (to && tt >= n * 48ull && (u64)to + n * 48ull <= f.tam) { Bytes d = rango(to, n * 48ull); Vista w(d); for (u32 i = 0; i < n; i++) nom[i] = w.cadena(i * 48, 32); } }
      if (nom[0].empty() && v.l32(4) < (1u << 20)) { Bytes d = rango(v.l32(0), v.l32(4)); std::vector<Txt> l(1); bool texto = true; size_t lim = 0; for (u8 x : d) { if (lim >= n) break; if (x == '\n') { l.push_back(""); lim++; } else if (x != '\r') { if (x < 32 || x > 126) { texto = lim > 1; break; } l.back() += (char)x; } } if (texto && l.size() > 1) for (u32 i = 0; i < n && i < l.size(); i++) nom[i] = l[i]; }
      std::set<Txt> vistos; for (u32 i = 0; i < n; i++) { u32 a = v.l32(i * 8), t = v.l32(i * 8 + 4); if (!t) continue; if (a > f.tam || t > f.tam - a) throw Error("x"); Txt q = nom[i]; for (char& x : q) if (x == '\\') x = '/'; while (!q.empty() && q[0] == '/') q.erase(0, 1); char z[16]; snprintf(z, sizeof z, "%05u", i); if (q.empty() || ("/" + q + "/").find("/../") != Txt::npos) q = Txt(z) + ".bin"; else if (!vistos.insert(minus(q)).second) q = Txt(z) + "_" + q; h.push_back({f.ruta + "/" + q, f.off + a, t, f.disco}); } } catch (Error&) { h.clear(); }
    if (h.empty()) o.push_back(f); else o.insert(o.end(), h.begin(), h.end()); }
  s.fichas = o;
}
static Fuente abre(const Txt& ruta);
Fuente abrir(const Txt& ruta) { Fuente s = abre(ruta); abreIMG(s); abreAFS(s); return s; }
void encima(Fuente& s, const Txt& carpeta) { // archivos que sustituyen o se suman a los del juego
  if (!std::filesystem::is_directory(std::filesystem::u8path(carpeta))) throw Error("no existe la carpeta de cambios: " + carpeta); Fuente c = abrir(carpeta); std::map<Txt, size_t> m; for (size_t i = 0; i < s.fichas.size(); i++) m[minus(s.fichas[i].ruta)] = i; size_t r = 0; for (auto f : c.fichas) { f.cambio = true; auto k = m.find(minus(f.ruta)); if (k == m.end()) s.fichas.push_back(f); else { f.ruta = s.fichas[k->second].ruta; s.fichas[k->second] = f; r++; } } printf("Cambios: %zu archivos (%zu sustituyen a uno del juego)\n", c.fichas.size(), r);
}
static void identificaVita(Fuente& s) {
  const Ficha* f = s.busca("sce_sys/param.sfo"); Txt raiz; if (!f) for (auto& x : s.fichas) { Txt m = minus(x.ruta); size_t p = m.rfind("/sce_sys/param.sfo"); if (p != Txt::npos && p + 18 == m.size()) { f = &x; raiz = x.ruta.substr(0, p + 1); break; } } if (!f) return; Bytes b = s.leer(*f, 1 << 20); Vista v(b); Txt id = sfo(v, "TITLE_ID"); if (id.compare(0, 2, "PC") && id.size() != 9) return; if (!s.busca(raiz + "eboot.bin")) return;
  s.sistema = "PS Vita"; s.id = id; s.titulo = sfo(v, "TITLE"); s.ejecutable = s.busca(raiz + "eboot.bin")->ruta;
  for (auto& x : s.fichas) if (minus(x.ruta).find("sce_pfs/files.db") != Txt::npos) throw Error("este juego de PS Vita (" + id + ") sigue cifrado (PFS). Abre su carpeta en VitaShell con \"Open decrypted\", copiala desde ahi y dame esa copia");
}
static bool abreZip(Fuente& s) { // VPK de Vita, o cualquier zip con los archivos de un juego
  u64 t = std::filesystem::file_size(std::filesystem::u8path(s.imagen)); if (t < 22) return false; u64 ini = t > 65557 ? t - 65557 : 0; Bytes c = lee(s.imagen, ini, ~0ull); Vista v(c); size_t p = v.n - 22; while (v.l32(p) != 0x06054b50) if (!p--) return false; u32 n = v.l16(p + 10), dt = v.l32(p + 12), d = v.l32(p + 16); if (d == ~0u || n == 65535) throw Error("zip de mas de 4 GB: descomprimelo y dame la carpeta"); Bytes cd = lee(s.imagen, d, dt); Vista q(cd); size_t o = 0;
  for (u32 i = 0; i < n; i++) { if (q.l32(o) != 0x02014b50) throw Error("zip danado"); u32 met = q.l16(o + 10), z = q.l32(o + 20), r = q.l32(o + 24), ln = q.l16(o + 28), lo = q.l32(o + 42); q.pide(o + 46, ln); Txt nom((const char*)q.p + o + 46, ln); if (q.l16(o + 8) & 1) throw Error("zip con contrasena"); o += 46 + ln + q.l16(o + 30) + q.l16(o + 32); if (nom.empty() || nom.back() == '/') continue; if (met != 0 && met != 8) throw Error("zip con compresion no soportada"); Bytes h = lee(s.imagen, lo, 30); Vista w(h); if (w.l32(0) != 0x04034b50) throw Error("zip danado"); s.fichas.push_back({nom, (u64)lo + 30 + w.l16(26) + w.l16(28), r, "", false, met == 8 ? z : 0}); }
  return true;
}
static Fuente abre(const Txt& ruta) {
  Fuente s; s.origen = ruta; fs::path r = fs::u8path(ruta); if (!fs::exists(r)) throw Error("no existe: " + ruta);
  if (fs::is_directory(r)) {
    fs::path base = r; for (auto c : {r, r / "DATA"}) if (fs::exists(c / "sys" / "boot.bin")) {
      Bytes b = leerDisco((c / "sys" / "boot.bin").u8string()); identificaNintendo(s, b); base = c; s.ejecutable = "sys/main.dol"; }
    for (auto it = fs::recursive_directory_iterator(base, fs::directory_options::skip_permission_denied); it != fs::recursive_directory_iterator(); ++it)
      if (it->is_directory() && it->path().filename().u8string()[0] == '.') it.disable_recursion_pending(); else if (it->is_regular_file()) s.fichas.push_back({fs::relative(it->path(), base).generic_u8string(), 0, it->file_size(), it->path().u8string()});
    std::sort(s.fichas.begin(), s.fichas.end(), [](const Ficha& a, const Ficha& b) { return a.ruta < b.ruta; });
    if (s.sistema.empty()) identificaPS2(s); if (s.sistema.empty()) identificaVita(s); if (s.sistema.empty()) s.sistema = "carpeta"; return s;
  }
  s.imagen = ruta; Bytes c = lee(ruta, 0, 0x9400); Vista v(c);
  if (v.es(0, "RVZ\1") || v.es(0, "WIA\1") || v.es(0, "WBFS") || v.es(0, "CISO"))
    throw Error("imagen comprimida. Abrela en Dolphin: clic derecho > Propiedades > Sistema de archivos > Extraer todo el disco, y dame esa carpeta");
  if (v.n >= 0x440 && v.g32(0x18) == 0x5D1C9EA3)
    throw Error("los discos de Wii van cifrados. Extraelo con Dolphin (Propiedades > Sistema de archivos > Extraer todo el disco) y dame esa carpeta");
  if (v.n >= 0x440 && v.g32(0x1C) == 0xC2339F3D) { identificaNintendo(s, v); leeFST(s, lee(ruta, v.g32(0x424), v.g32(0x428)), 1);
    Bytes dol = lee(ruta, v.g32(0x420), 0x100); Vista d(dol); u32 fin = 0x100; for (int i = 0; i < 18; i++) fin = std::max(fin, d.g32(i * 4) + d.g32(0x90 + i * 4));
    s.fichas.push_back({"sys/main.dol", v.g32(0x420), fin, ""}); s.ejecutable = "sys/main.dol"; return s; }
  if (v.es(0, "PK\3\4") && abreZip(s)) { identificaVita(s); if (s.sistema.empty()) s.sistema = "carpeta"; return s; }
  if (v.n > 4 && !v.b(0) && v.es(1, "PKG")) throw Error("los .pkg van cifrados. Usa la carpeta del juego instalado, copiada con VitaShell (Open decrypted)");
  if (abre3DS(s, v)) return s;
  static const u8 sinc[12] = {0,255,255,255,255,255,255,255,255,255,255,0};
  if (v.n > 16 && !memcmp(v.p, sinc, 12)) { s.sector = 2352; s.salto = v.b(15) == 2 ? 24 : 16; }
  Bytes pvd = leeSectores(s, 16 * 2048, 2048); Vista p(pvd); if (!p.es(1, "CD001")) throw Error("no reconozco esta imagen (acepto ISO/BIN de PS2, ISO de GameCube, carpeta de Wii o de PS Vita, .vpk y .3ds/.cci/.cia/.cxi descifrado)");
  s.fichas.clear(); std::set<u32> vistos; recorreISO(s, p.l32(156 + 2), p.l32(156 + 10), "", vistos); identificaPS2(s); if (s.sistema.empty()) s.sistema = "ISO9660"; return s;
}
