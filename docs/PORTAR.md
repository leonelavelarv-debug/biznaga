# Cómo pasar de recursos convertidos a un juego que corre

1. `analizar` te dice el motor y el camino para el código.
2. `cocinar` crea `datos.biz`. Lee el `.avisos.txt`: ahí sale lo que no se convirtió.
3. Copia el visor a la consola. Si los recursos se ven bien y el modo CARGA aguanta tu escena, los gráficos son viables.
4. Consigue el código: una decompilación compilada para ARM64 o el resultado de un recompilador estático.
5. Parte de `juego/plantilla.cpp` y conecta bucle, texturas y dibujo.

## Punteros y orden de bytes

- PS2 y 3DS son little-endian, igual que ARM64. GameCube y Wii son big-endian: el código de una decompilación tiene que convertir los datos que lee de los archivos.
- Las cuatro consolas usan punteros de 32 bits. Las estructuras guardadas en archivos con punteros dentro hay que leerlas con campos de 32 bits.

## Texturas sin tocar el juego

`cocinar` guarda el hash de los bytes originales de cada textura. En el punto donde el juego la subía:

```cpp
uint32_t t = bz::texturaOriginal(datos, bytes, paleta, bytesPaleta);
```

- GX: `bytes` es solo el nivel 0 (alineado a bloque) y `bytesPaleta` es entradas x 2.
- PS2: índices tal como están en el archivo (sin la cabecera GIF) y la paleta completa.
- 3DS: solo el nivel 0.

## Las dos pantallas de la 3DS

```cpp
bz::camara(proyArriba, vistaArriba, 0, 0, 1, .6f);
// ... dibuja lo de arriba
bz::camara(proyAbajo, vistaAbajo, .2f, .6f, .6f, .4f);
```
