# Cómo pasar de recursos convertidos a un juego que corre

1. `analizar` te dice el motor y el camino para el código.
2. `cocinar` crea `datos.biz`. Lee el `.avisos.txt`: ahí sale lo que no se convirtió.
3. Copia el visor a la consola. Si los recursos se ven bien y el modo CARGA aguanta tu escena, los gráficos son viables.
4. Consigue el código: una decompilación compilada para ARM64 o el resultado de un recompilador estático.
5. Parte de `juego/plantilla.cpp` y conecta bucle, texturas y dibujo.

## Punteros y orden de bytes

- PS2, 3DS y PS Vita son little-endian, igual que ARM64. GameCube y Wii son big-endian: el código de una decompilación tiene que convertir los datos que lee de los archivos.
- Las cinco consolas usan punteros de 32 bits. Las estructuras guardadas en archivos con punteros dentro hay que leerlas con campos de 32 bits.

## Texturas sin tocar el juego

`cocinar` guarda el hash de los bytes originales de cada textura. En el punto donde el juego la subía:

```cpp
uint32_t t = bz::texturaOriginal(datos, bytes, paleta, bytesPaleta);
```

- GX: `bytes` es solo el nivel 0 (alineado a bloque) y `bytesPaleta` es entradas x 2.
- PS2: índices tal como están en el archivo (sin la cabecera GIF) y la paleta completa.
- 3DS y PS Vita: solo el nivel 0 (en Vita, más su paleta de 16 o 256 colores si lleva).

## Las dos pantallas de la 3DS

```cpp
bz::camara(proyArriba, vistaArriba, 0, 0, 1, .6f);
// ... dibuja lo de arriba
bz::camara(proyAbajo, vistaAbajo, .2f, .6f, .6f, .4f);
```

## La pantalla de la PS Vita

La Vita dibuja a 960x544. Con esto el código conserva sus coordenadas y la imagen se ajusta a 640x363 con franjas:

```cpp
bz::lienzo(960, 544);
```

La consola no tiene pantalla táctil: los juegos que la exigen necesitan un cursor con el stick o cambiar esa parte de la lógica. La GPU de la Vita es más potente que la Mali-G31, así que conviene empezar por juegos 2D o 3D sencillos.
