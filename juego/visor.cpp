// Visor: comprueba en la consola lo que se convirtio y mide cuanto aguanta. L1/R1 cambian de modo.
#include "../runtime/bz.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
static int lim(int v, size_t t) { return t ? (v % (int)t + (int)t) % (int)t : 0; }
static std::vector<uint32_t> tex, mal, aud, sal; static float cam[3], giro = 0, alza = 0, radio = 1; static int modo = 0, sel = 0, n = 200, voz = 0; static float ang = 0, dist = 3;
bool juego_inicia(int argc, char** argv) {
  for (int i = 1; i + 1 < argc; i++) if (!strcmp(argv[i], "--modo")) modo = atoi(argv[i + 1]); else if (!strcmp(argv[i], "--sel")) sel = atoi(argv[i + 1]);
  for (uint32_t i = 1; i <= bz::cuantos(); i++) { int t = bz::tipo(i); if (t == 5) sal.push_back(i); if (t < 4) (t == 1 ? tex : t == 2 ? mal : aud).push_back(i); }
  printf("[visor] %zu texturas, %zu mallas, %zu audios\n", tex.size(), mal.size(), aud.size()); bz::fondo(.08f, .11f, .14f); bz::luz(.4f, .8f, .6f, .45f, .75f); return true;
}

void juego_actualiza(float dt) {
  auto& m = bz::mando(); if (m.nuevo & bz::R1) modo = (modo + 1) % 5, sel = 0; if (m.nuevo & bz::L1) modo = (modo + 4) % 5, sel = 0; int paso = modo == 0 ? 12 : 1; if (m.nuevo & bz::DER) sel += paso; if (m.nuevo & bz::IZQ) sel -= paso; if (m.nuevo & bz::ARRIBA) n += 100; if (m.nuevo & bz::ABAJO && n > 100) n -= 100;
  if (modo == 4 && !sal.empty()) { static uint32_t ant = 0; uint32_t s = sal[lim(sel, sal.size())]; if (s != ant) { ant = s; bz::limites(s, cam, radio); giro = alza = 0; cam[1] += radio * .15f; cam[2] += radio * .5f; } giro -= m.rx * dt * 2; alza -= m.ry * dt * 1.5f; if (alza > 1.4f) alza = 1.4f; if (alza < -1.4f) alza = -1.4f; float v = radio * dt * .35f, s1 = std::sin(giro), c1 = std::cos(giro); cam[0] += (m.lx * c1 + m.ly * s1) * v; cam[2] += (m.ly * c1 - m.lx * s1) * v; cam[1] += ((m.ahora & bz::R2 ? 1 : 0) - (m.ahora & bz::L2 ? 1 : 0)) * v; }
  ang += dt * .7f + m.rx * dt * 3; dist += m.ly * dt * 3; if (dist < 1.2f) dist = 1.2f; if (modo == 3 && m.nuevo & bz::A && !aud.empty()) { bz::calla(voz); voz = bz::suena(aud[lim(sel, aud.size())]); }
}
void juego_dibuja() {
  bz::luz(.4f, .8f, .6f, .45f, .75f); char s[160]; static const char* T[] = {"TEXTURAS", "MALLA", "CARGA", "AUDIO", "SALA"}; const float arr[3] = {0,1,0}, a[3] = {0,0,0};
  if (modo == 0) { if (!tex.empty()) sel = lim(sel, tex.size()); for (int i = 0; i < 12 && sel + i < (int)tex.size(); i++) { uint32_t t = tex[sel + i]; int w, h; bz::medidas(t, w, h); float x = 20 + i % 4 * 155, y = 50 + i / 4 * 138, k = 110.f / (w > h ? w : h); bz::cuadro(0, x, y, 110, 110, 0, 0, 1, 1, 0xFF403830); bz::cuadro(t, x, y, w * k, h * k); const char* b = strrchr(bz::nombre(t), '/'); snprintf(s, sizeof s, "%.16s", b ? b + 1 : bz::nombre(t)); bz::texto(x, y + 114, 8, s, 0xFFC0C0C0); } }
  else if (modo == 4 && !sal.empty()) { uint32_t q = sal[lim(sel, sal.size())]; float a2[3] = {cam[0] - std::sin(giro) * std::cos(alza), cam[1] + std::sin(alza), cam[2] - std::cos(giro) * std::cos(alza)}; bz::luz(0, 1, 0, 1, 0); bz::camara(bz::perspectiva(1, 4.f / 3, radio * .002f, radio * 6), bz::mira(cam, a2, arr)); bz::dibujaEscena(q); bz::texto(20, 440, 10, bz::nombre(q)); snprintf(s, sizeof s, "%.0f FPS  %u TRI  %u DIB", bz::medidas().fps, bz::medidas().triangulos, bz::medidas().llamadas); bz::texto(20, 424, 10, s); }
  else if (modo < 3 && !mal.empty()) { uint32_t m = mal[lim(sel, mal.size())]; float lado = modo == 1 ? dist : 12, ojo[3] = {0, lado * .4f, lado}; bz::camara(bz::perspectiva(1, 4.f / 3, .05f, 500), bz::mira(ojo, a, arr));
    float ce[3] = {0, 0, 0}, ra = 1; bz::limites(m, ce, ra); bz::Mat uno = bz::por(bz::escala(ra > 0 ? 1 / ra : 1), bz::traslada(-ce[0], -ce[1], -ce[2])); if (modo == 1) bz::dibuja(m, bz::por(bz::giraY(ang), uno)); else for (int i = 0; i < n; i++) bz::dibuja(m, bz::por(bz::traslada((i % 20 - 9.5f) * 1.5f, 0, -(i / 20) * 1.5f), bz::por(bz::giraY(ang + i), uno))); bz::texto(20, 440, 10, bz::nombre(m)); if (modo == 2) { snprintf(s, sizeof s, "%d OBJETOS  %.0f FPS", n, bz::medidas().fps); bz::texto(20, 424, 10, s); } }
  else if (modo == 3 && !aud.empty()) { uint32_t q = aud[lim(sel, aud.size())]; bz::texto(20, 200, 15, bz::nombre(q)); bz::texto(20, 230, 12, bz::sonando(voz) ? "SONANDO" : "A - TOCAR", 0xFF60E080); }
  else bz::texto(20, 200, 15, "NO HAY RECURSOS DE ESTE TIPO"); snprintf(s, sizeof s, "BIZNAGA  %s  %d", T[modo], sel); bz::texto(20, 456, 12, s, 0xFF60E080);
}
