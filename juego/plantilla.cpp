// Punto de partida de un port. Aqui se conecta el codigo del juego con el runtime.
// Compila:  CMAKE_ARGS="-DJUEGO=ruta/a/tu/port.cpp" ./construir.sh consola
//
// Los tres puentes que hacen falta, en este orden:
//  1. Bucle: juego_actualiza() llama a la logica del juego. Si el original corre a paso fijo, acumula dt.
//  2. Texturas: donde el juego llamaba a GXInitTexObj / sceGsExecLoadImage / la PICA, usa
//     bz::texturaOriginal(datos, bytes, paleta, bytesPaleta). Devuelve la version ETC2 ya cocinada.
//     Wii/GameCube: bytes = solo el nivel 0. Si devuelve 0, esa textura no se convirtio.
//  3. Dibujo: cambia los modelos enteros por bz::dibuja(). No traduzcas triangulo a triangulo.
#include "../runtime/bz.h"
bool juego_inicia(int, char**) { bz::fondo(.1f, .12f, .2f); return true; }
void juego_actualiza(float dt) { bz::etapa("logica del juego"); static float acum = 0; acum += dt; for (; acum >= 1 / 30.f; acum -= 1 / 30.f) { /* un paso de la logica original a 30 Hz */ } }
void juego_dibuja() { bz::texto(200, 230, 20, "AQUI VA TU PORT"); }
