#pragma once
#include "../comun/formato.h"
#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
using namespace biz;
typedef std::vector<u8> Bytes; typedef std::string Txt;
struct Error : std::runtime_error { using std::runtime_error::runtime_error; };

// Vista con limites: los archivos del juego son datos no confiables, toda lectura se comprueba.
struct Vista {
  const u8* p = nullptr; size_t n = 0;
  Vista() {} Vista(const Bytes& b) : p(b.data()), n(b.size()) {} Vista(const u8* q, size_t m) : p(q), n(m) {}
  void pide(size_t o, size_t t) const { if (o > n || t > n - o) throw Error("archivo truncado o corrupto"); }
  u8 b(size_t o) const { pide(o, 1); return p[o]; }
  u16 l16(size_t o) const { pide(o, 2); return p[o] | p[o+1] << 8; }
  u32 l32(size_t o) const { pide(o, 4); return p[o] | p[o+1] << 8 | p[o+2] << 16 | (u32)p[o+3] << 24; }
  u64 l64(size_t o) const { return l32(o) | (u64)l32(o+4) << 32; }
  u16 g16(size_t o) const { pide(o, 2); return p[o] << 8 | p[o+1]; }
  u32 g32(size_t o) const { pide(o, 4); return (u32)p[o] << 24 | p[o+1] << 16 | p[o+2] << 8 | p[o+3]; }
  float lf(size_t o) const { u32 v = l32(o); float f; memcpy(&f, &v, 4); return f; }
  Vista sub(size_t o, size_t t) const { pide(o, t); return Vista(p + o, t); }
  Vista desde(size_t o) const { pide(o, 0); return Vista(p + o, n - o); }
  bool es(size_t o, const char* m) const { size_t t = strlen(m); return o <= n && t <= n - o && !memcmp(p + o, m, t); }
  Txt cadena(size_t o, size_t max = 256) const { Txt s; while (o < n && p[o] && s.size() < max) s += (char)p[o++]; return s; }
};

struct Imagen { u32 w = 0, h = 0; Bytes px; u64 origen = 0; // RGBA8
  Imagen() {} Imagen(u32 a, u32 b) : w(a), h(b), px((size_t)a * b * 4) {} u8* en(u32 x, u32 y) { return &px[((size_t)y * w + x) * 4]; } };
struct Pcm { u32 hz = 0; std::vector<std::vector<s16>> can; u64 origen = 0; };
struct VertF { float p[3], n[3], t[2]; u8 c[4]; };
struct SubF { std::vector<VertF> v; std::vector<u32> i; Txt textura; u8 color[4] = {255,255,255,255}; };
typedef std::vector<SubF> MallaF;

// disco.cpp
struct Ficha { Txt ruta; u64 off, tam; Txt disco; bool cambio = false; u64 zip = 0; }; // zip: bytes comprimidos con deflate
struct Fuente { Txt sistema, id, titulo, origen, ejecutable; std::vector<Ficha> fichas; u32 sector = 2048, salto = 0; Txt imagen;
  Bytes leer(const Ficha&, u64 max = ~0ull) const; const Ficha* busca(const Txt& ruta) const; };
Fuente abrir(const Txt& ruta); void encima(Fuente&, const Txt& carpeta);
Bytes leerDisco(const Txt& ruta); void escribir(const Txt& ruta, const Bytes&);
Txt minus(Txt); Txt extension(const Txt&);
// contenedores.cpp
struct Pieza { Txt nombre; Bytes datos; };
bool descomprime(Bytes&);                               // Yaz0, LZ10, LZ11
bool abreContenedor(Vista, std::vector<Pieza>&);        // U8, RARC, AFS
void extraeIncrustados(Vista, std::vector<Pieza>&);     // busca TIM2/VAG/Yaz0 dentro de paquetes propios
// texturas.cpp
struct TexNombrada { Txt nombre; Imagen img; };
bool leeTexturas(Vista, std::vector<TexNombrada>&, std::vector<Txt>& avisos); // TIM2, TXD, TPL, BRRES, BTI
Imagen texGX(u32 fmt, u32 w, u32 h, Vista datos, Vista paleta, u32 fmtPal, u32 nPal);
Bytes desentrelazaPS2(Vista crudo, u32 w, u32 h, int bits);
bool pareceBTI(Vista);
// etc2.cpp
Bytes codificaETC2(const Imagen&, bool alfa);
Imagen aPotencia(const Imagen&, u32 max); Imagen mitad(const Imagen&, bool recorte);
// re4.cpp
struct ObjRE4 { u32 bin = 0, tpl = 0; bool comun = false; float m[12] = {}; };
struct SalaRE4 { std::vector<ObjRE4> obj; u32 nb = 0, nt = 0; std::vector<Vista> bins, tpls; };
bool abreRE4(Vista, std::vector<Pieza>&); bool leeBINRE4(Vista, const Txt& texturas, MallaF&); bool leeSMDRE4(Vista, SalaRE4&);
// malla.cpp
bool leeDFF(Vista, MallaF&, std::vector<Txt>& avisos); bool leeOBJ(Vista, const Txt& mtl, MallaF&);
Bytes cocinaMalla(const MallaF&, const Txt& prefijo, Entrada&);
// audio.cpp
bool leeAudio(Vista, Pcm&); Bytes codificaIMA(const Pcm&);
// analiza.cpp
int analizar(const Fuente&, const Txt& salidaJson);
// pack.cpp
struct Paquete { struct E { Entrada e; Txt nombre; Bytes d; }; std::vector<E> es; void escribe(const Txt& ruta); };
struct Perfil { const char* nombre; u32 texMax; u32 hzMax; bool lod; };
extern const Perfil PERFILES[3];
int cocinar(const Fuente&, const Txt& salida, const Perfil&, int hilos, const Txt& crudos);
bool conFFmpeg(const Bytes&, const Txt& ext, Pcm&); // externo.cpp: MP3, OGG, ADX, AT3... si ffmpeg esta instalado
int listar(const Txt& ruta);
// paquete.cpp
int empaquetar(const Txt& carpetaBin, const Txt& nombre, const Txt& titulo, const Txt& salida, const Txt& datos);
// interfaz.cpp
int interfaz(const char* yo, int puerto);
