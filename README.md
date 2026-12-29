# Biznaga

Herramienta para hacer ports de **PS2, GameCube, Wii, 3DS y PS Vita** a la **Anbernic RG35XX H** (KNULLI + PortMaster). Escrita desde cero en C++17, sin dependencias. Inspirada en el método de [Re3-PSP-DX](https://github.com/hobbo91/Re3-PSP-DX): código nativo, renderizador propio y recursos preparados en la PC.

**No convierte un ISO en un juego jugable por sí sola.** Hace los recursos, los gráficos, el audio, los controles y el paquete. El código del juego lo pones tú, desde una decompilación o una recompilación (ver `docs/PORTAR.md`).

## Uso (Windows, dentro de WSL Ubuntu)

```bash
sudo apt install -y cmake g++ g++-aarch64-linux-gnu
./construir.sh pc && ./construir.sh consola
salida/biznaga interfaz          # abre http://localhost:8735
```

Todo en un paso (analiza, convierte y empaqueta):

```bash
salida/biznaga todo /mnt/c/juegos/SOUP01 --nombre miport --titulo "Mi Port"
```

Paso por paso:

```bash
salida/biznaga analizar /mnt/c/juegos/SOUP01
salida/biznaga cocinar  /mnt/c/juegos/SOUP01 --salida salida/datos.biz --perfil equilibrado
salida/biznaga empaquetar salida/consola --nombre miport --titulo "Mi Port" --salida salida/miport.zip
```

Copia el zip a `PortMaster/autoinstall/` y, ya instalado, `datos.biz` a `ports/miport/`.

## Qué acepta

| Consola | Entrada | Texturas | Mallas | Audio |
|---|---|---|---|---|
| PS2 | ISO, BIN | TIM2, TXD, TPL de RE4 | DFF genérico, BIN y salas SMD de RE4 | VAG |
| GameCube | ISO | TPL, BTI | por OBJ | DSP, BRSTM |
| Wii | carpeta de Dolphin | TPL, BTI, BRRES | por OBJ | DSP, BRSTM |
| 3DS | .3ds .cci .cxi .cia descifrado | CTPK, CGFX, CTXB, BCLIM, BFLIM | por OBJ | BCSTM, BCWAV |
| PS Vita | carpeta descifrada, .vpk | GXT, DDS | por OBJ | AT9 (con ffmpeg), VAG clásico |

**PS Vita:** en VitaShell, sobre la carpeta del juego en `ux0:app`, usa *Open decrypted* y copia desde ahí. Sirven también archivos dentro de PSARC. No se leen PVRTC de 2 bits, PVRTC-II, HE-VAG, `.phyre` ni `.assets` de Unity.

También acepta carpetas de juegos de PC con RenderWare (TXD, DFF, IMG/DIR, SDT/RAW).

Abre Yaz0, LZ10, LZ11, U8, RARC, AFS, SARC, DARC, GARC, PSARC, ZIP e IMG (con `.dir` o VER2). También busca TIM2, VAG y Yaz0 dentro de paquetes propios del juego.

**Todavía no:** mallas nativas de PS2 (VIF), BMD, MDL0 y BCH; animaciones; videos; TXD de GameCube.

MP3, OGG, ADX y AT3 se convierten si tienes ffmpeg (`sudo apt install -y ffmpeg`).

## Traducciones y texturas propias

Haz una carpeta con las mismas rutas del juego y pásala con `--encima`:

- Un archivo con la misma ruta sustituye al original.
- Un PNG llamado como una textura convertida la reemplaza: `models/fonts.txd` con textura `font1` se cambia con `models/fonts/font1.png`. Usa `listar` para ver los nombres.

## Tablas, textos y guiones

Los archivos pequeños que necesita la lógica (`cfg`, `dat`, `gxt`, `scm`, `col`...) pasan tal cual y se leen con `bz::datos()`. Cambia la lista con `--crudos ext,ext`, `todo` o `ninguno`.

## Controles del visor

L1/R1 modo (texturas, malla, carga, audio, sala) · en Sala: stick izquierdo camina, derecho mira, L2/R2 baja y sube · izquierda/derecha elegir · arriba/abajo cantidad de objetos · A tocar audio · L1+R1+Select contador · Select+Start salir. Ajustes en `biznaga.ini`.

## Pruebas

`pruebas/prueba.sh` fabrica juegos falsos de las cinco consolas, uno con la estructura de Resident Evil 4,, los convierte, los dibuja y compara los colores. También daña 300 archivos al azar para comprobar que el convertidor no truene.

## Licencia

MIT. No incluye claves, código ni recursos de ningún juego. Usa tus propias copias y no compartas `datos.biz`.
