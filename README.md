# Biznaga

Herramienta para hacer ports de **PS2, GameCube, Wii y 3DS** a la **Anbernic RG35XX H** (KNULLI + PortMaster). Escrita desde cero en C++17, sin dependencias. Inspirada en el método de [Re3-PSP-DX](https://github.com/hobbo91/Re3-PSP-DX): código nativo, renderizador propio y recursos preparados en la PC.

**No convierte un ISO en un juego jugable por sí sola.** Hace los recursos, los gráficos, el audio, los controles y el paquete. El código del juego lo pones tú, desde una decompilación o una recompilación (ver `docs/PORTAR.md`).

## Uso (Windows, dentro de WSL Ubuntu)

```bash
sudo apt install -y cmake g++ g++-aarch64-linux-gnu
./construir.sh pc && ./construir.sh consola
salida/biznaga interfaz          # abre http://localhost:8735
```

O por comandos:

```bash
salida/biznaga analizar /mnt/c/juegos/SOUP01
salida/biznaga cocinar  /mnt/c/juegos/SOUP01 --salida salida/datos.biz --perfil equilibrado
salida/biznaga empaquetar salida/consola --nombre miport --titulo "Mi Port" --salida salida/miport.zip
```

Copia el zip a `PortMaster/autoinstall/` y, ya instalado, `datos.biz` a `ports/miport/`.

## Qué acepta

| Consola | Entrada | Texturas | Mallas | Audio |
|---|---|---|---|---|
| PS2 | ISO, BIN | TIM2, TXD | DFF genérico | VAG |
| GameCube | ISO | TPL, BTI | por OBJ | DSP, BRSTM |
| Wii | carpeta de Dolphin | TPL, BTI, BRRES | por OBJ | DSP, BRSTM |
| 3DS | .3ds .cci .cxi .cia descifrado | CTPK, CGFX, CTXB, BCLIM, BFLIM | por OBJ | BCSTM, BCWAV |

Abre Yaz0, LZ10, LZ11, U8, RARC, AFS, SARC, DARC y GARC. También busca TIM2, VAG y Yaz0 dentro de paquetes propios del juego.

**Todavía no:** mallas nativas de PS2 (VIF), BMD, MDL0 y BCH; animaciones; videos; TXD de GameCube; ADX.

## Controles del visor

L1/R1 modo · izquierda/derecha elegir · arriba/abajo cantidad de objetos · A tocar audio · L1+R1+Select contador · Select+Start salir. Ajustes en `biznaga.ini`.

## Pruebas

`pruebas/prueba.sh` fabrica juegos falsos de las cuatro consolas, los convierte, los dibuja y compara los colores. También daña 150 archivos al azar para comprobar que el convertidor no truene.

## Licencia

MIT. No incluye claves, código ni recursos de ningún juego. Usa tus propias copias y no compartas `datos.biz`.
