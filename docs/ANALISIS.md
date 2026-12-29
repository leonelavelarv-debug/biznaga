# Qué se aprendió de Re3-PSP-DX

**Límite del análisis:** el repositorio publica README, licencias, capturas y binarios. Su autor dice que el código fuente no es público por ahora. Lo de abajo sale de lo que el proyecto declara; la columna "En Biznaga" es diseño propio, no código copiado ni deducido de sus binarios.

| Lo que declara el port | Por qué importa | En Biznaga |
|---|---|---|
| Usa el código del juego (re3) compilado para la consola | No se emula una CPU ajena | `juego_actualiza()` llama a código nativo; `analizar` busca primero una decompilación |
| Renderizador propio para la PSP | Evita traducir una API gráfica a otra | `runtime/`: un renderizador GLES 3 directo, sin capa GX/GS/PICA |
| Convertidor gráfico en la PC, con tu copia del juego | La consola no gasta tiempo decodificando | `cocinar`: ETC2 con mipmaps, vértices de 20 bytes, IMA ADPCM |
| Perfiles PSP-1000 y PSP-2000+ | El mismo juego con presupuestos distintos | perfiles `ligero`, `equilibrado`, `calidad` |
| Menos fallos de caché de código y datos (12 a 19 %) | En CPU pequeñas la memoria manda | índices ordenados para caché, dibujo agrupado por estado |
| meshoptimizer en sus créditos | Menos vértices por triángulo | Tipsify propio, LOD por agrupación |
| Limitador a 20/30/40/50 | Un ritmo parejo se siente mejor que picos | reloj de rejilla fija a 20/30/40/60 |
| HUD nítido | La interfaz se lee aunque baje el 3D | HUD siempre a 640x480; solo el 3D cambia de resolución |
| Contador, registro y `hang.txt` | Permite arreglar fallos reportados por otros | mismas ideas: L1+R1+Select, `log.txt`, `hang.txt` |
| ReSA-PSP-DX (mismo autor) usa el segundo procesador | Libera al principal | carga, audio y `paralelo()` en otros núcleos |
| No incluye datos del juego | Se puede compartir | el zip no lleva `datos.biz` salvo que lo pidas |

## Diferencias de hardware

La PSP usa texturas con paleta y memoria de video aparte. La RG35XX H (Allwinner H700: 4 Cortex-A53, Mali-G31, 1 GB, 640x480) comparte la RAM y su GPU trabaja por mosaicos. Por eso aquí se usa ETC2 en vez de paletas, se evita `discard` salvo en rejas y hojas, y se invalida la profundidad al terminar el cuadro.

# Qué se aprendió de st1x51/re3psp_files

Es otro port de GTA III a PSP. Este repositorio trae un ejecutable ya compilado, un módulo de kernel y archivos para copiar sobre el juego; la herramienta Re3PSPTools se descarga aparte y no se analizó. No incluye código fuente ni una licencia.

| Lo que hace | En Biznaga |
|---|---|
| "Start Repack": un botón convierte todo el juego | `biznaga todo` y el botón **Hacer todo** |
| Sus archivos se copian encima del juego antes de convertir | `--encima CARPETA`, sin tocar tu copia original |
| Fuentes y textos por idioma | fuentes y HUD conservan su resolución; los textos pasan con `bz::datos()` |
| Trae guiones y tablas propios (`.scm`, `.cfg`) | tipo de recurso "datos" |
| Busca su música en AT3, el formato del hardware de la PSP | IMA ADPCM, barato en el Cortex-A53; entrada con ffmpeg |
| Lee `gta3.dir` / IMG | lector IMG por rangos, sin cargar el archivo entero |
| Juegos de iconos para cada mando | se reemplazan con PNG en `--encima` |

Sus 14 TXD sirvieron como primera prueba con archivos reales: 380 texturas convertidas sin avisos. Contienen arte de GTA III, así que **no se incluyen** en este proyecto.
