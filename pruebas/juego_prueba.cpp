// Prueba del runtime: reconocer textura original, trabajo en paralelo, voces de audio y descarte de memoria.
#include "../runtime/bz.h"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <vector>
static std::vector<uint8_t> lee(const char* r) { std::vector<uint8_t> b; FILE* f = fopen(r, "rb"); int c; while (f && (c = fgetc(f)) != EOF) b.push_back(c); if (f) fclose(f); return b; }
static void ve(bool c, const char* t) { printf("%s: runtime, %s\n", c ? "OK" : "FALLO", t); if (!c) exit(1); }
static int voz, cu = 0; static std::vector<uint8_t> raw, pal;
static bool lz = false;
bool juego_inicia(int, char**) { if (getenv("LIENZO")) { bz::lienzo(960, 544); return lz = true; }
  raw = lee(getenv("RAW")); pal = lee(getenv("PAL"));
  if (getenv("MODO")) { uint32_t t = bz::texturaOriginal(raw.data(), raw.size(), pal.data(), pal.size()); int w = 0, h = 0; bz::medidas(t, w, h); ve(t == bz::recurso("models/v2.img/flecha") && w == 256, "el PNG del usuario responde por la textura original"); size_t n; const char* d = (const char*)bz::datos(bz::recurso("data/autos.cfg"), n); ve(d && n == 15 && d[9] == '9', "datos() entrega la tabla cambiada"); bz::salir(); return true; } uint32_t t = bz::texturaOriginal(raw.data(), raw.size(), pal.data(), pal.size()); ve(t && t == bz::recurso("FILES\\nivel.szs/b_ci8"), "reconoce la textura por sus bytes originales"); raw[5] ^= 1; ve(bz::texturaOriginal(raw.data(), raw.size(), pal.data(), pal.size()) == t, "recuerda por puntero"); bz::olvida(raw.data() + 5, 1); ve(!bz::texturaOriginal(raw.data(), raw.size(), pal.data(), pal.size()), "olvida al reescribir");
  static std::atomic<int> s{0}; for (int k = 0; k < 2000; k++) bz::paralelo(50, [](int i, void*) { s += i; }, nullptr); ve(s == 2000 * 1225, "paralelo() ejecuta cada tarea una vez"); voz = bz::suena(bz::recurso("files/tono")); ve(voz && bz::sonando(voz), "suena"); return true; }
void juego_actualiza(float) { if (lz) return; if (++cu == 40) { ve(!bz::sonando(voz), "la voz termina sola"); bz::salir(); } }
void juego_dibuja() { if (lz) { bz::cuadro(0, 0, 0, 960, 544); return; } bz::cuadro(bz::recurso("files/nivel.szs/c/muro"), 0, 0, 100, 100); }
