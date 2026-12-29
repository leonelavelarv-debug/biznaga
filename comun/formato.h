// Formato .biz: lo escribe el convertidor (PC) y lo mapea en memoria la consola.
// Todo es little-endian y ya va en el formato que lee la GPU: en la consola no se decodifica nada.
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>
namespace biz {
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32;

constexpr u32 MAGIA = 0x315A4942; // "BIZ1"
constexpr u32 VERSION = 1;
enum Tipo : u32 { T_TEXTURA = 1, T_MALLA = 2, T_AUDIO = 3, T_CRUDO = 4, T_ESCENA = 5 };
enum FmtTex : u32 { F_RGBA8 = 0, F_ETC2_RGB = 1, F_ETC2_RGBA = 2 };
enum BanderaTex : u32 { TX_RECORTE = 1, TX_MEZCLA = 2 }; // alpha todo-o-nada / alpha gradual

struct Cabecera { u32 magia, version, n, reservado; u64 offIndice, offNombres, tamNombres, tamTotal; u32 relleno[4]; };
struct Entrada {            // ordenadas por `nombre` (hash)
  u64 nombre;               // hash de la ruta
  u64 origen;               // hash de los bytes originales del juego (0 = ninguno)
  u64 off; u32 tam; u32 tipo;
  u32 offNombre;
  u32 a, b, c;              // textura: a=ancho|alto<<16, b=formato|mips<<8, c=banderas
                            // audio:   a=Hz, b=canales, c=muestras por canal
};
struct CabMalla { u32 nVert, nIdx, nSub, offVert, offIdx, offSub; float centro[3], escala, radio, escUV; };
struct Vertice { s16 pos[3]; s16 cero; s8 normal[4]; s16 uv[2]; u8 color[4]; }; // 20 bytes
struct CabEscena { u32 n, luz; float centro[3], radio; u32 r[2]; }; // luz 0: los colores ya vienen iluminados
struct Objeto { u64 malla; float m[12]; u32 r[2]; };  // m: 3 filas de 4
struct SubMalla { u64 textura; u32 ini, n, iniLod, nLod; u8 color[4]; u32 banderas; };
static_assert(sizeof(Cabecera) == 64, "cab"); static_assert(sizeof(Entrada) == 48, "ent");
static_assert(sizeof(Vertice) == 20, "vert"); static_assert(sizeof(SubMalla) == 32, "sub");
static_assert(sizeof(CabEscena) == 32 && sizeof(Objeto) == 64, "escena");
static_assert(sizeof(CabMalla) == 48, "malla");

// Audio: IMA ADPCM en bloques de BLOQUE_IMA muestras por canal, cada bloque independiente
// (permite saltar y repetir sin decodificar desde el principio).
constexpr u32 BLOQUE_IMA = 1024;
constexpr u32 BYTES_IMA = 4 + BLOQUE_IMA / 2; // s16 predictor, u8 indice, u8 0, luego nibbles

// Hash de 8 bytes por vuelta: barato en el Cortex-A53, sirve para reconocer datos originales en caliente.
inline u64 hash(const void* p, size_t n, u64 h = 0x9E3779B97F4A7C15ull) {
  const u8* d = (const u8*)p; h ^= n * 0xff51afd7ed558ccdull;
  while (n >= 8) { u64 k; memcpy(&k, d, 8); k *= 0x87c37b91114253d5ull; k = (k << 31) | (k >> 33);
    h ^= k * 0x4cf5ad432745937full; h = ((h << 27) | (h >> 37)) * 5 + 0x52dce729; d += 8; n -= 8; }
  u64 k = 0; memcpy(&k, d, n); h ^= k * 0x87c37b91114253d5ull;
  h ^= h >> 33; h *= 0xff51afd7ed558ccdull; h ^= h >> 33; h *= 0xc4ceb9fe1a85ec53ull; h ^= h >> 33; return h;
}
inline u64 hashNombre(const char* s) { // sin mayusculas y con '/' normal
  char b[512]; size_t n = 0; for (; s[n] && n < sizeof b; n++) { char c = s[n]; if (c >= 'A' && c <= 'Z') c += 32; if (c == '\\') c = '/'; b[n] = c; }
  return hash(b, n);
}
constexpr int IMA_PASO[89] = {7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
constexpr int IMA_IDX[8] = {-1,-1,-1,-1,2,4,6,8};
inline void imaPaso(int nib, int& pred, int& idx) {
  int p = IMA_PASO[idx], d = p >> 3; if (nib & 1) d += p >> 2; if (nib & 2) d += p >> 1; if (nib & 4) d += p;
  pred += (nib & 8) ? -d : d; pred = pred < -32768 ? -32768 : pred > 32767 ? 32767 : pred;
  idx += IMA_IDX[nib & 7]; idx = idx < 0 ? 0 : idx > 88 ? 88 : idx;
}
}
