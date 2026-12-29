#include "pc.h"
#include <cstdio>
#include <cstring>
static void ayuda() { printf(R"(Biznaga: de PS2, GameCube, Wii y 3DS a la RG35XX H

  biznaga interfaz [--puerto 8735]
  biznaga analizar  JUEGO [--json reporte.json]
  biznaga cocinar   JUEGO --salida datos.biz [--perfil ligero|equilibrado|calidad] [--hilos N]
  biznaga listar    datos.biz
  biznaga extraer   JUEGO CARPETA           (archivos sin convertir)
  biznaga empaquetar CARPETA_CONSOLA --nombre miport --titulo "Mi Port" --salida miport.zip [--datos datos.biz]

JUEGO: ISO/BIN de PS2, ISO de GameCube, carpeta de Wii extraida con Dolphin,
       .3ds/.cci/.cxi/.cia descifrado, o una carpeta con archivos sueltos.
)"); }
int main(int c, char** v) {
  std::vector<Txt> p; std::map<Txt, Txt> o; for (int i = 1; i < c; i++) { if (!strncmp(v[i], "--", 2)) { if (i + 1 >= c) { fprintf(stderr, "Falta el valor de %s\n", v[i]); return 1; } o[v[i] + 2] = v[i + 1]; i++; } else p.push_back(v[i]); }
  try { if (p.empty()) { ayuda(); return 0; } if (p[0] == "interfaz") return interfaz(v[0], o.count("puerto") ? atoi(o["puerto"].c_str()) : 8735); if (p.size() < 2) { ayuda(); return 1; }
    if (p[0] == "analizar") return analizar(abrir(p[1]), o["json"]); if (p[0] == "listar") return listar(p[1]);
    if (p[0] == "cocinar") { if (o["salida"].empty()) o["salida"] = "datos.biz"; const Perfil* q = &PERFILES[1]; if (!o["perfil"].empty()) { q = nullptr; for (auto& k : PERFILES) if (o["perfil"] == k.nombre) q = &k; if (!q) throw Error("perfil desconocido: " + o["perfil"]); } return cocinar(abrir(p[1]), o["salida"], *q, atoi(o["hilos"].c_str())); }
    if (p[0] == "extraer" && p.size() > 2) { Fuente f = abrir(p[1]); size_t n = 0; for (auto& a : f.fichas) { if (("/" + a.ruta + "/").find("/../") != Txt::npos || (!a.ruta.empty() && a.ruta[0] == '/')) throw Error("ruta no segura en la imagen: " + a.ruta); escribir(p[2] + "/" + a.ruta, f.leer(a)); n++; } printf("%zu archivos\n", n); return 0; }
    if (p[0] == "empaquetar") return empaquetar(p[1], o["nombre"], o["titulo"].empty() ? o["nombre"] : o["titulo"], o["salida"].empty() ? o["nombre"] + ".zip" : o["salida"], o["datos"]); ayuda(); return 1;
  } catch (std::exception& e) { fflush(stdout); fprintf(stderr, "Error: %s\n", e.what()); return 1; }
}
