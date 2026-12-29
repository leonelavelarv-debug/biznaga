#include "pc.h"
#include <cstdio>
#include <cstring>
static const char* CRUDOS = "dat,cfg,ini,ide,ipl,col,ifp,gxt,scm,zon,txt,csv,xml,json,bmg,msbt,lua,ptx,yaml";
static void ayuda() { printf(R"(Biznaga 0.3.0: de PS2, GameCube, Wii, 3DS y PS Vita a la RG35XX H

  biznaga interfaz [--puerto 8735]
  biznaga analizar  JUEGO [--json reporte.json]
  biznaga cocinar   JUEGO --salida datos.biz [--perfil ligero|equilibrado|calidad] [--hilos N]
                    [--encima MIS_CAMBIOS] [--crudos ext,ext|todo|ninguno]
  biznaga todo      JUEGO --nombre miport --titulo "Mi Port" [--perfil P] [--encima MIS_CAMBIOS]
  biznaga listar    datos.biz
  biznaga extraer   JUEGO CARPETA           (archivos sin convertir)
  biznaga empaquetar CARPETA_CONSOLA --nombre miport --titulo "Mi Port" --salida miport.zip [--datos datos.biz]

JUEGO: ISO/BIN de PS2, ISO de GameCube, carpeta de Wii extraida con Dolphin,
       carpeta de PS Vita descifrada o .vpk,
--encima: carpeta con las mismas rutas del juego. Sus archivos sustituyen a los originales y un PNG
       llamado como una textura convertida (models/hud/flecha.png) la reemplaza.
       .3ds/.cci/.cxi/.cia descifrado, o una carpeta con archivos sueltos.
)"); }
int main(int c, char** v) {
  std::vector<Txt> p; std::map<Txt, Txt> o; for (int i = 1; i < c; i++) { if (!strncmp(v[i], "--", 2)) { if (i + 1 >= c) { fprintf(stderr, "Falta el valor de %s\n", v[i]); return 1; } o[v[i] + 2] = v[i + 1]; i++; } else p.push_back(v[i]); }
  try { if (p.empty()) { ayuda(); return 0; } if (p[0] == "interfaz") return interfaz(v[0], o.count("puerto") ? atoi(o["puerto"].c_str()) : 8735); if (p.size() < 2) { ayuda(); return 1; }
    if (p[0] == "analizar") return analizar(abrir(p[1]), o["json"]); if (p[0] == "listar") return listar(p[1]);
    if (p[0] == "cocinar" || p[0] == "todo") { bool todo = p[0] == "todo"; if (todo && o["nombre"].empty()) throw Error("falta --nombre"); if (todo && o["salida"].empty()) o["salida"] = "salida/datos.biz"; if (o["crudos"].empty()) o["crudos"] = CRUDOS; if (o["salida"].empty()) o["salida"] = "datos.biz"; const Perfil* q = &PERFILES[1]; if (!o["perfil"].empty()) { q = nullptr; for (auto& k : PERFILES) if (o["perfil"] == k.nombre) q = &k; if (!q) throw Error("perfil desconocido: " + o["perfil"]); } Fuente f = abrir(p[1]); if (todo) { printf("[1/3] Analizar\n"); analizar(f, ""); printf("\n[2/3] Convertir\n"); } if (!o["encima"].empty()) encima(f, o["encima"]); int r = cocinar(f, o["salida"], *q, atoi(o["hilos"].c_str()), o["crudos"] == "ninguno" ? "" : o["crudos"]); if (!todo || r) return r;
      printf("\n[3/3] Paquete de PortMaster\n"); r = empaquetar("salida/consola", o["nombre"], o["titulo"].empty() ? o["nombre"] : o["titulo"], "salida/" + o["nombre"] + ".zip", ""); printf("Instala el zip y copia %s a ports/%s/\n", o["salida"].c_str(), o["nombre"].c_str()); return r; }
    if (p[0] == "extraer" && p.size() > 2) { Fuente f = abrir(p[1]); size_t n = 0; for (auto& a : f.fichas) { if (("/" + a.ruta + "/").find("/../") != Txt::npos || (!a.ruta.empty() && a.ruta[0] == '/')) throw Error("ruta no segura en la imagen: " + a.ruta); escribir(p[2] + "/" + a.ruta, f.leer(a)); n++; } printf("%zu archivos\n", n); return 0; }
    if (p[0] == "empaquetar") return empaquetar(p[1], o["nombre"], o["titulo"].empty() ? o["nombre"] : o["titulo"], o["salida"].empty() ? o["nombre"] + ".zip" : o["salida"], o["datos"]); ayuda(); return 1;
  } catch (std::exception& e) { fflush(stdout); fprintf(stderr, "Error: %s\n", e.what()); return 1; }
}
