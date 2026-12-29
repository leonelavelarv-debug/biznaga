#include "pc.h"
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <set>
#include <thread>
bool leePNG(Vista, Imagen&);
const Perfil PERFILES[3] = {{"ligero", 128, 22050, true}, {"equilibrado", 256, 32000, true}, {"calidad", 512, 48000, true}};
namespace {
struct Salida { // escribe conforme se convierte: la RAM de la PC no limita el tamano del juego
  std::fstream f; std::mutex m; u64 pos = sizeof(Cabecera); std::vector<Entrada> es; Txt nombres; std::map<std::pair<u64, u32>, u64> vistos; std::map<u64, size_t> claves; std::set<Txt> crudos; struct Arreglo { u64 pos; u64 completo, corto; }; std::vector<Arreglo> arreglos; std::map<u64, u64> cortos; u64 ahorrado = 0; size_t nT = 0, nM = 0, nA = 0, nC = 0; std::vector<Txt> avisos; std::map<Txt, size_t> noConv; u64 orig = 0;
  void mete(const Txt& nom, Entrada e, const Bytes& d, const MallaF* ml = nullptr) {
    std::lock_guard<std::mutex> l(m); e.nombre = hashNombre(nom.c_str()); auto ya = claves.insert({e.nombre, es.size()}); if (!ya.second) { Entrada& v = es[ya.first->second]; if (!v.origen && v.tipo == e.tipo) v.origen = e.origen; return; } // el cambio del usuario gana y hereda la identidad del original
    e.tam = d.size(); e.offNombre = nombres.size(); nombres += nom; nombres += '\0';
    auto k = std::make_pair(hash(d.data(), d.size()), (u32)d.size()); auto r = vistos.find(k); if (r != vistos.end() && !ml) { e.off = r->second; ahorrado += d.size(); }
    else { static const char cero[64] = {}; f.write(cero, (64 - pos % 64) % 64); pos += (64 - pos % 64) % 64; e.off = pos; f.write((const char*)d.data(), d.size()); pos += d.size(); vistos[k] = e.off; }
    if (e.tipo == T_TEXTURA) { nT++; size_t q = nom.find_last_of('/'); cortos.insert({hashNombre(nom.c_str() + (q == Txt::npos ? 0 : q + 1)), e.nombre}); } else if (e.tipo == T_MALLA) nM++; else if (e.tipo == T_AUDIO) nA++; else nC++;
    if (ml) { size_t i = 0; for (auto& s : *ml) { if (s.i.empty()) continue; if (!s.textura.empty()) { u64 h; memcpy(&h, &d[sizeof(CabMalla) + i * sizeof(SubMalla)], 8); arreglos.push_back({e.off + sizeof(CabMalla) + i * sizeof(SubMalla), h, hashNombre(s.textura.c_str())}); } i++; } }
    es.push_back(e); }
  void aviso(const Txt& t) { std::lock_guard<std::mutex> l(m); avisos.push_back(t); }
};
bool esInterfaz(const Txt& nom) { Txt n = minus(nom); for (const char* k : {"font","hud","frontend","menu","button","btn","icon","radar","title","logo"}) if (n.find(k) != Txt::npos) return true; return false; }
Bytes cocinaTex(const Imagen& g0, const Perfil& p, Entrada& e, bool nitida) { // letras y HUD conservan su tamano: a 640x480 se nota
  Imagen g = aPotencia(g0, nitida ? 1024 : p.texMax); size_t med = 0, bajo = 0, N = g.px.size() / 4; for (size_t i = 0; i < N; i++) { u8 a = g.px[i * 4 + 3]; if (a < 250) bajo++; if (a > 16 && a < 240) med++; }
  bool alfa = bajo > 0, rec = alfa && med * 20 < N; u32 fmt = g.w * g.h <= 1024 ? (u32)F_RGBA8 : alfa ? F_ETC2_RGBA : F_ETC2_RGB; Bytes o; u32 mips = 0; e.a = g.w | g.h << 16; e.c = !alfa ? 0u : rec ? (u32)TX_RECORTE : (u32)TX_MEZCLA; e.tipo = T_TEXTURA; e.origen = g0.origen;
  for (;;) { Bytes m = fmt == F_RGBA8 ? g.px : codificaETC2(g, alfa); o.insert(o.end(), m.begin(), m.end()); mips++; if (g.w == 1 && g.h == 1) break; g = mitad(g, rec); } e.b = fmt | mips << 8; return o;
}
void remuestrea(Pcm& p, u32 hz) { if (p.hz <= hz) return; double r = (double)p.hz / hz; for (auto& c : p.can) { std::vector<s16> o((size_t)(c.size() / r)); for (size_t i = 0; i < o.size(); i++) { size_t a = i * r, b = std::max<size_t>(a + 1, std::min<size_t>((i + 1) * r, c.size())); long s = 0; for (size_t k = a; k < b; k++) s += c[k]; o[i] = s / (long)(b - a); } c = o; } p.hz = hz; }
void trata(Salida& S, const Fuente& F, const Txt& nom, Bytes b, const Perfil& P, int prof) {
  if (prof > 8) return; try { while (descomprime(b)) {} Vista v(b); std::vector<Pieza> hs;
    size_t bar = nom.find_last_of('/'), pt = nom.rfind('.'); Txt base = pt != Txt::npos && (bar == Txt::npos || pt > bar) ? nom.substr(0, pt) : nom; Txt dir = bar == Txt::npos ? "" : nom.substr(0, bar + 1), ext = extension(nom);
    if (abreContenedor(v, hs)) { for (auto& h : hs) trata(S, F, nom + "/" + h.nombre, std::move(h.datos), P, prof + 1); return; }
    std::vector<TexNombrada> tx; std::vector<Txt> av; bool es = leeTexturas(v, tx, av); Imagen g; if (!es && leePNG(v, g)) { g.origen = 0; tx.push_back({"", g}); es = true; }
    if (!es && ext == "bti" && pareceBTI(v)) { u32 np = v.g16(0xA); tx.push_back({"", texGX(v.b(0), v.g16(2), v.g16(4), v.desde(32), np ? v.sub(v.g32(0xC), np * 2) : Vista(), v.b(9), np)}); es = true; }
    for (auto& t : tx) { Entrada e{}; Bytes d = cocinaTex(t.img, P, e, esInterfaz(nom + "/" + t.nombre)); S.mete(t.nombre.empty() ? base : base + "/" + t.nombre, e, d); } for (auto& a : av) S.aviso(nom + ": " + a); if (es) return;
    MallaF m; if (leeDFF(v, m, av)) es = true; else if (ext == "obj") { Txt mtl; const Ficha* q = F.busca(base + ".mtl"); if (q) { Bytes k = F.leer(*q); mtl.assign((char*)k.data(), k.size()); } es = leeOBJ(v, mtl, m); }
    for (auto& a : av) S.aviso(nom + ": " + a); if (es) { bool algo = false; for (auto& s : m) algo |= !s.i.empty(); if (algo) { Entrada e{}; Bytes d = cocinaMalla(m, ext == "obj" ? dir : base + "/", e); S.mete(base, e, d, &m); } return; }
    if (ext == "sdt" && v.n % 20 == 0) { // banco de efectos: indice .sdt + muestras .raw
      const Ficha* q = F.busca(base + ".raw"); if (!q) throw Error("falta su .raw"); if (F.sistema == "PS2") throw Error("banco SDT de PS2, aun no soportado"); Bytes r = F.leer(*q, 1u << 30); Vista w(r); size_t mal = 0; for (size_t i = 0; i < v.n / 20; i++) { u32 a = v.l32(i * 20), t = v.l32(i * 20 + 4), hz = v.l32(i * 20 + 8); if (hz < 2000 || hz > 48000 || t < 2 || a > w.n || t > w.n - a) { mal++; continue; } Pcm p; p.hz = hz; p.can.resize(1); for (u32 k = 0; k + 1 < t; k += 2) p.can[0].push_back(w.l16(a + k)); p.origen = hash(w.p + a, t); remuestrea(p, P.hzMax); Entrada e{}; e.tipo = T_AUDIO; e.a = p.hz; e.b = 1; e.c = p.can[0].size(); e.origen = p.origen; if (!e.c) { mal++; continue; } char z[32]; snprintf(z, sizeof z, "/%04zu", i); S.mete(base + z, e, codificaIMA(p)); } if (mal) S.aviso(nom + ": " + std::to_string(mal) + " efectos no validos"); return; }
    Pcm p; if (leeAudio(v, p) || conFFmpeg(b, ext, p)) { remuestrea(p, P.hzMax); Entrada e{}; e.tipo = T_AUDIO; e.a = p.hz; e.b = std::min<size_t>(2, p.can.size()); e.c = p.can[0].size(); e.origen = p.origen; S.mete(base, e, codificaIMA(p)); return; }
    if (S.crudos.count(ext) || S.crudos.count("todo")) { Entrada e{}; e.tipo = T_CRUDO; e.origen = hash(v.p, v.n); S.mete(nom, e, b); return; }
    extraeIncrustados(v, hs); if (!hs.empty() && prof < 4) { b.clear(); b.shrink_to_fit(); for (auto& h : hs) trata(S, F, nom + "/" + h.nombre, std::move(h.datos), P, prof + 4); return; }
    std::lock_guard<std::mutex> l(S.m); S.noConv[ext.empty() ? "(sin extension)" : ext]++;
  } catch (std::exception& x) { S.aviso(nom + ": " + x.what()); }
}
}
int cocinar(const Fuente& F, const Txt& sal, const Perfil& P, int hilos, const Txt& crudos) {
  Salida S; { Txt k; for (char c : crudos + ",") if (c == ',') { if (!k.empty()) S.crudos.insert(minus(k)); k.clear(); } else if (c != ' ' && c != '.') k += c; } auto out = std::filesystem::u8path(sal); if (out.has_parent_path()) std::filesystem::create_directories(out.parent_path()); Txt tmp = sal + ".tmp"; S.f.open(std::filesystem::u8path(tmp), std::ios::binary | std::ios::in | std::ios::out | std::ios::trunc); if (!S.f) throw Error("no se puede escribir en " + sal); Cabecera c{}; S.f.write((char*)&c, sizeof c);
  std::atomic<size_t> sig{0}, hechos{0}; std::mutex grande; int nh = hilos > 0 ? hilos : std::max(1u, std::thread::hardware_concurrency()); size_t n = F.fichas.size(); std::set<Txt> conSdt; for (auto& f : F.fichas) if (extension(f.ruta) == "sdt") conSdt.insert(minus(f.ruta.substr(0, f.ruta.size() - 3) + "raw"));
  for (int fase = 0; fase < 2; fase++) { std::vector<std::thread> hs; sig = 0; // primero los cambios del usuario
  for (int h = 0; h < nh; h++) hs.emplace_back([&] { for (size_t i; (i = sig++) < n;) { const Ficha& f = F.fichas[i]; if (f.cambio != (fase == 0)) continue; Txt x = extension(f.ruta); if (f.tam > (1u << 30)) S.aviso(f.ruta + ": mas de 1 GB, omitido"); else if (f.tam && x != "mtl" && !conSdt.count(minus(f.ruta)) && f.ruta != F.ejecutable && x != "dol" && x != "rel" && x != "irx" && x != "pss" && x != "thp" && x != "moflex") try { std::unique_lock<std::mutex> l(grande, std::defer_lock); if (f.tam > (64u << 20)) l.lock(); Bytes b = F.leer(f); { std::lock_guard<std::mutex> g(S.m); S.orig += f.tam; } trata(S, F, f.ruta, std::move(b), P, 0); } catch (std::exception& e) { S.aviso(f.ruta + ": " + e.what()); } size_t k = ++hechos; if (k % 50 == 0 || k == n) { std::lock_guard<std::mutex> l(S.m); printf("\r  %zu/%zu archivos", k, n); fflush(stdout); } } }); for (auto& h : hs) h.join(); } printf("\n");
  size_t huer = 0; for (auto& a : S.arreglos) if (!S.claves.count(a.completo)) { auto r = S.cortos.find(a.corto); u64 v = r == S.cortos.end() ? 0 : r->second; if (!v) huer++; S.f.seekp(a.pos); S.f.write((char*)&v, 8); }
  std::sort(S.es.begin(), S.es.end(), [](const Entrada& a, const Entrada& b) { return a.nombre < b.nombre; }); S.f.seekp(S.pos); static const char cero[64] = {}; S.f.write(cero, (64 - S.pos % 64) % 64); S.pos += (64 - S.pos % 64) % 64; c.magia = MAGIA; c.version = VERSION; c.n = S.es.size(); c.offIndice = S.pos; c.offNombres = S.pos + S.es.size() * sizeof(Entrada); S.nombres += '\0'; c.tamNombres = S.nombres.size(); c.tamTotal = c.offNombres + c.tamNombres; S.f.write((char*)S.es.data(), S.es.size() * sizeof(Entrada)); S.f.write(S.nombres.data(), S.nombres.size()); S.f.seekp(0); S.f.write((char*)&c, sizeof c); S.f.close(); if (!S.f) throw Error("fallo al escribir (¿disco lleno?)"); std::filesystem::rename(std::filesystem::u8path(tmp), out);
  printf("Perfil %s\n  texturas: %zu\n  mallas:   %zu\n  audios:   %zu\n  datos:    %zu\n  tamano:   %.1f MB (leidos %.1f MB, %.1f MB repetidos sin duplicar)\n", P.nombre, S.nT, S.nM, S.nA, S.nC, c.tamTotal / 1048576., S.orig / 1048576., S.ahorrado / 1048576.); if (huer) printf("  materiales sin textura encontrada: %zu\n", huer);
  if (!S.noConv.empty()) { std::vector<std::pair<size_t, Txt>> o; for (auto& k : S.noConv) o.push_back({k.second, k.first}); std::sort(o.rbegin(), o.rend()); printf("  sin convertir, por extension:"); for (size_t i = 0; i < o.size() && i < 10; i++) printf(" %s(%zu)", o[i].second.c_str(), o[i].first); printf("\n"); }
  Txt inf; for (auto& a : S.avisos) inf += a + "\n"; if (!inf.empty()) { escribir(sal + ".avisos.txt", Bytes(inf.begin(), inf.end())); printf("  avisos: %zu (en %s.avisos.txt)\n", S.avisos.size(), sal.c_str()); } printf("Listo: %s\n", sal.c_str()); return S.es.empty() ? 2 : 0;
}
int listar(const Txt& r) {
  Bytes b = leerDisco(r); Vista v(b); if (v.l32(0) != MAGIA) throw Error("no es un .biz"); Cabecera c; memcpy(&c, v.sub(0, 64).p, 64); static const char* T[] = {"?","textura","malla","audio","datos"}; static const char* F[] = {"RGBA8","ETC2-RGB","ETC2-RGBA"};
  for (u32 i = 0; i < c.n; i++) { Entrada e; memcpy(&e, v.sub(c.offIndice + i * 48ull, 48).p, 48); printf("%-8s %9u  ", T[e.tipo < 5 ? e.tipo : 0], e.tam); if (e.tipo == T_TEXTURA) printf("%ux%u %s %u mips  ", e.a & 65535, e.a >> 16, F[std::min(e.b & 255, 2u)], e.b >> 8); else if (e.tipo == T_AUDIO) printf("%u Hz %uc %.1fs  ", e.a, e.b, (double)e.c / e.a); else if (e.tipo == T_MALLA) printf("%u vert %u tri  ", e.a, e.b); printf("%s\n", v.cadena(c.offNombres + e.offNombre, 4096).c_str()); } return 0;
}
