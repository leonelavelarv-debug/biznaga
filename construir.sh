#!/bin/bash
# ./construir.sh pc       -> salida/biznaga (convertidor)
# ./construir.sh consola  -> salida/consola/juego (ARM64)
# Otro juego: CMAKE_ARGS="-DJUEGO=ruta/port.cpp" ./construir.sh consola
set -e
cd "$(dirname "$0")"; mkdir -p salida
case "$1" in
pc) cmake -S . -B build/pc -DRUNTIME=OFF; cmake --build build/pc -j"$(nproc)"; cp build/pc/biznaga salida/ ;;
consola)
  if [ "$(uname -m)" = aarch64 ]; then CX=${CXX:-g++}; else CX=aarch64-linux-gnu-g++; fi
  command -v $CX >/dev/null || { echo "Falta el compilador: sudo apt install -y g++-aarch64-linux-gnu"; exit 1; }
  cmake -S . -B build/consola -DPC=OFF -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64 -DCMAKE_CXX_COMPILER=$CX $CMAKE_ARGS
  cmake --build build/consola -j"$(nproc)"; mkdir -p salida/consola; cp build/consola/juego salida/consola/; cp runtime/biznaga.ini LICENSE salida/consola/
  echo "glibc que pide:"; ${CX%g++}objdump -T salida/consola/juego | grep -o 'GLIBC_[0-9.]*' | sort -Vu | tail -1 ;;
*) echo "uso: ./construir.sh pc|consola"; exit 1 ;;
esac
