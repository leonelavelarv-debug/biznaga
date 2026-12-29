// API del runtime de Biznaga para la RG35XX H (Mali-G31, OpenGL ES 3).
// Tu codigo de juego (decompilacion, recompilacion o propio) implementa las 3 funciones juego_* y dibuja con bz::.
#pragma once
#include <cstddef>
#include <cstdint>
namespace bz {
struct Mat { float m[16]; };                    // por columnas, como OpenGL
Mat identidad(); Mat por(const Mat& a, const Mat& b); Mat traslada(float x, float y, float z); Mat giraY(float r); Mat escala(float s);
Mat perspectiva(float fovRad, float aspecto, float cerca, float lejos); Mat mira(const float ojo[3], const float a[3], const float arriba[3]);

enum Boton : uint32_t { A = 1, B = 2, X = 4, Y = 8, L1 = 16, R1 = 32, L2 = 64, R2 = 128, SELECT = 256, START = 512, ARRIBA = 1024, ABAJO = 2048, IZQ = 4096, DER = 8192, L3 = 16384, R3 = 32768 };
struct Mando { uint32_t ahora, nuevo; float lx, ly, rx, ry; }; const Mando& mando();

// Recursos. Un id 0 es "no existe". Nada bloquea: si aun no esta en la GPU, la textura sale gris y la malla se omite.
uint32_t recurso(const char* nombre);
// Reconoce una textura por los bytes ORIGINALES del juego (los que recibiria GXInitTexObj, sceGsExecLoadImage o PICA).
// paleta = nullptr si no lleva. Devuelve 0 si no se convirtio. El resultado se recuerda por puntero:
// llama a olvida() cuando el juego reescriba esa memoria.
uint32_t texturaOriginal(const void* datos, size_t n, const void* paleta = nullptr, size_t nPaleta = 0);
void olvida(const void* datos, size_t n);
// Archivos que pasaron tal cual (tablas, textos, guiones). Se leen directo del paquete, sin copia ni cierre.
const void* datos(uint32_t id, size_t& n);
void precarga(uint32_t id); bool lista(uint32_t id); uint32_t cuantos(); uint32_t tipo(uint32_t id); const char* nombre(uint32_t id);

// Dibujo 3D. camara() fija la vista; el rectangulo (0..1) permite pantalla dividida o las dos pantallas de la 3DS.
void camara(const Mat& proy, const Mat& vista, float x = 0, float y = 0, float w = 1, float h = 1);
void luz(float dx, float dy, float dz, float ambiente, float difusa); void niebla(float ini, float fin, float r, float g, float b); void fondo(float r, float g, float b);
void dibuja(uint32_t malla, const Mat& mundo, uint32_t color = 0xFFFFFFFF, uint32_t textura = 0); // textura: reemplaza la del material
// Una sala completa: todos sus objetos colocados. limites() da el centro y el radio de una sala o una malla.
void dibujaEscena(uint32_t escena); bool limites(uint32_t escena, float centro[3], float& radio);
// Dibujo 2D en coordenadas de 640x480, siempre a resolucion completa aunque baje la escala 3D.
void cuadro(uint32_t tex, float x, float y, float w, float h, float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1, uint32_t color = 0xFFFFFFFF);
void texto(float x, float y, float tam, const char* s, uint32_t color = 0xFFFFFFFF);
// Tamano de la pantalla original. Con lienzo(960, 544) usas las coordenadas de la Vita y todo se ajusta con franjas.
// Llamalo antes de camara(): tambien acomoda el 3D.
void lienzo(float ancho, float alto);
int medidas(uint32_t tex, int& w, int& h);

int suena(uint32_t audio, float volumen = 1, float paneo = 0, bool repite = false); void calla(int voz); bool sonando(int voz);
// Reparte trabajo entre los 4 nucleos (animacion, fisica, particulas). f(i) para i en [0,n). No llames a bz:: dentro.
void paralelo(int n, void (*f)(int i, void* u), void* u);
void etapa(const char* que); // marca donde va el juego; si se congela, queda en hang.txt
struct Medidas { float fps, msCpu, escala; uint32_t llamadas, triangulos, texMB; }; const Medidas& medidas();
void salir();
}
bool juego_inicia(int argc, char** argv); void juego_actualiza(float dt); void juego_dibuja();
