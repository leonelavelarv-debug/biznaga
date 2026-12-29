#!/bin/bash
# Prueba completa con juegos falsos: abrir, analizar, convertir, dibujar y comparar colores.
set -eo pipefail
cd "$(dirname "$0")/.."; ./construir.sh pc >/dev/null; cmake -S . -B build/t -DPC=OFF >/dev/null; cmake --build build/t -j2 >/dev/null
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; python3 pruebas/fabrica.py "$T"; B=salida/biznaga
for j in re4.iso ps2.iso wii gc.iso n3ds.3ds vita juego.vpk png; do echo "== $j"; $B analizar "$T/$j" | grep -E '^(Consola|ID|Codigo|Motor)'; $B cocinar "$T/$j" --salida "$T/$j.biz" | grep -E 'texturas|mallas|audios|avisos|materiales' ; $B listar "$T/$j.biz"; test ! -f "$T/$j.biz.avisos.txt" || cat "$T/$j.biz.avisos.txt"; done
($B cocinar "$T/vcif" --salida "$T/x.biz" 2>&1 || true) | grep -q "Open decrypted"; echo "OK: avisa si el juego de Vita sigue cifrado"
echo "== pc + cambios"; $B cocinar "$T/pc" --salida "$T/pc.biz" --encima "$T/cambios" >"$T/pc.log"; $B listar "$T/pc.biz" | tee "$T/pc.txt"
grep -q '(1 sustituyen' "$T/pc.log"; test "$(grep -c '^textura' "$T/pc.txt")" = 2; grep -q '^malla.*GTA.IMG/toro' "$T/pc.txt"; grep -q '256x256.*v2.img/flecha' "$T/pc.txt"; grep -q '22050 Hz 1c 0.2s.*sfx/0000' "$T/pc.txt"; test "$(grep -c '^datos' "$T/pc.txt")" = 1; grep -q 'materiales sin' "$T/pc.log" && exit 1; echo "OK: IMG, SDT, tablas y cambios"
if command -v ffmpeg >/dev/null; then mkdir "$T/adx"; ffmpeg -loglevel error -f lavfi -i sine=440:d=1 -ac 2 "$T/adx/m.adx"; $B cocinar "$T/adx" --salida "$T/adx.biz" >/dev/null; $B listar "$T/adx.biz" | grep -q 'audio.*1.0s' && echo "OK: ADX con ffmpeg"; fi
($B cocinar "$T/cifrado.3ds" --salida "$T/x.biz" 2>&1 || true) | grep -q GodMode9; echo "OK: avisa si el juego de 3DS sigue cifrado"
g++ -std=c++17 -O2 pruebas/unidad.cpp pc/etc2.cpp pc/texturas.cpp pc/audio.cpp pc/vita.cpp pc/re4.cpp pc/png.cpp -o build/unidad; build/unidad "$T"
if command -v xvfb-run >/dev/null; then export LIBGL_ALWAYS_SOFTWARE=1 SDL_AUDIODRIVER=dummy; mkdir -p build/cap
 for q in "ps2.iso 0" "ps2.iso 1" "ps2.iso 2" "wii 0" "n3ds.3ds 0" "png 0" "re4.iso 0" "re4.iso 1" "re4.iso 4" "vita 0" "juego.vpk 0"; do set -- $q; o=build/cap/${1%%.*}_$2.ppm; xvfb-run -a build/t/juego "$T/$1.biz" --ventana --modo $2 --cuadros 90 --captura "$o" 2>&1 | grep -vE '^\[visor|recursos'; done
 cmake -S . -B build/t2 -DPC=OFF -DJUEGO="$PWD/pruebas/juego_prueba.cpp" >/dev/null; cmake --build build/t2 >/dev/null; RAW="$T/ci8.raw" PAL="$T/ci8.pal" xvfb-run -a build/t2/juego "$T/wii.biz" --ventana | grep -E 'OK|FALLO'
 MODO=cambios RAW="$T/origen.raw" PAL="$T/origen.pal" xvfb-run -a build/t2/juego "$T/pc.biz" --ventana | grep -E 'OK|FALLO'
 LIENZO=1 xvfb-run -a build/t2/juego "$T/pc.biz" --ventana --cuadros 5 --captura build/cap/lienzo.ppm >/dev/null
 python3 pruebas/mira.py build/cap; fi
g++ -std=c++17 -g -O1 -fsanitize=address,undefined -Wno-misleading-indentation pc/*.cpp -o build/asan -lpthread; python3 pruebas/corruptos.py build/asan "$T"
echo "TODO BIEN"
