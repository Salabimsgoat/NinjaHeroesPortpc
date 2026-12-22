#!/bin/sh
# Cross-compile do launcher Windows (mingw-w64) a partir do Linux.
set -eu
cd "$(dirname "$0")"
CC="${MINGW_CC:-x86_64-w64-mingw32-gcc}"
command -v "$CC" >/dev/null || { echo "mingw-w64 nao encontrado ($CC)"; exit 1; }
mkdir -p dist/NinjaHeroesNewEra-Windows
"$CC" -O2 -Wall -Wextra -std=c11 \
  -o dist/NinjaHeroesNewEra-Windows/NinjaHeroesNewEra.exe \
  src/main_win.c src/nhne_core.c \
  -lwininet -lshell32 -lcomdlg32 -lgdi32 -luser32 -lkernel32 \
  -mwindows -static-libgcc -s
cp README.md dist/NinjaHeroesNewEra-Windows/LEIA-ME.md
cp LICENSE dist/NinjaHeroesNewEra-Windows/ 2>/dev/null || true
cp NOTICES.txt dist/NinjaHeroesNewEra-Windows/ 2>/dev/null || true
echo "OK: dist/NinjaHeroesNewEra-Windows/NinjaHeroesNewEra.exe"
file dist/NinjaHeroesNewEra-Windows/NinjaHeroesNewEra.exe || true
