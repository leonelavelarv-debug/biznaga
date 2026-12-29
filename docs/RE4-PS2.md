# Resident Evil 4 de PS2 (SLES-53702) hacia la RG35XX H

Tu disco es la edición europea de PS2. Hoy no existe ningún port nativo basado en la versión de PS2; los que hay (Android, Dreamcast, PC) usan los discos de GameCube, con otros formatos.

## Etapa 1: recursos (hecha, falta probar con tu disco)

`cocinar` abre el ISO y convierte:

| En el disco | Qué es | Estado |
|---|---|---|
| `BIO4DAT.AFS` | paquete principal | se lee por rangos, con nombres |
| `.DAS`, `.DAT` | listas de partes y archivos | se abren |
| `TPL` | texturas de 4, 8 y 32 bits | convierte a ETC2 |
| `SMD` + `BIN` | salas: objetos, posición, giro y escala | convierte; se recorren en el visor, modo SALA |
| `BIN` | personajes, armas y objetos | en su pose base, sin animar |
| `FCV`, `SAT`, `LIT`, `ESP`, `EVD` | animación, colisión, luces, efectos, escenas | pendientes |
| `HD` + `BD`, `SFD` | sonido y videos | pendientes |

Suposiciones por confirmar con tu disco: cada BIN suelto usa el TPL de su mismo lugar en el paquete, y las coordenadas de textura van en 1/256.

## Etapa 2: código

Base: [no-thanks-bro/resident-evil-4-decomp](https://github.com/no-thanks-bro/resident-evil-4-decomp), que reproduce la edición de EE. UU. (`SLUS-211.34`). Tiene unas 400 000 líneas de C++, y casi todo lo que depende de la PS2 está en los archivos `src/ps2*.cpp`, unas 9 500 líneas. El resto llama a funciones con la forma de las de GameCube, así que la capa por reemplazar está bien delimitada:

| Archivos | Líneas | Se cambia por |
|---|---|---|
| `ps2trans`, `ps2_dealtim2`, `ps2gx`, `ps2otw`, `ps2ot`, `ps2vif1`, `ps2_dma`, `ps2gif` | ~3 050 | dibujo con `bz::` |
| `ps2snd`, `eml*`, `efl*`, `Cse*` | 3 026 y las bibliotecas de audio | mezclador de `bz::` |
| `ps2mtx` | 539 | matemáticas en C++ / NEON |
| `ps2dvd` | 532 | `datos.biz` |
| `ps2card`, `ps2pad`, `ps2os`, `ps2scheduler`, `ps2vi` | ~1 460 | archivos, SDL2, hilos |
| `ps2sofdec` | 454 | videos convertidos |

Los programas de la VU1 y las bibliotecas de Sony y CRI no están decompilados: hay que escribir su equivalente.

Dificultades conocidas:

- **Punteros de 32 bits.** El juego guarda direcciones en enteros de 32 bits. En ARM64 hay que mantener su memoria por debajo de 4 GB.
- **Europa y EE. UU. no son iguales.** Los números de archivo dentro del AFS pueden cambiar, y también idiomas y contenido. El código debe buscar por nombre y no por número.
- **La PS2 original corre a 30 fps** con dos unidades vectoriales. Medir el modo SALA dice si la GPU alcanza antes de invertir en el código.

## Etapa 3

Un cuarto jugable: Leon, cámara y colisión en una sala. Después enemigos, menús, sonido y el resto de las salas.
