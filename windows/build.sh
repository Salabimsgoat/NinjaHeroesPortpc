#!/bin/sh
# Cross-compile do launcher Windows (mingw-w64) a partir do Linux.
# Produto principal: exe UNICO portatil (icone, manifesto DPI/Win10-11,
# versao e LEIA-ME/licencas embutidos) em dist/NinjaHeroesNewEra-Windows-0.4.0.exe
# Tambem mantem a pasta do zip como alternativa.
set -eu
cd "$(dirname "$0")"
CC="${MINGW_CC:-x86_64-w64-mingw32-gcc}"
WINDRES="${MINGW_WINDRES:-x86_64-w64-mingw32-windres}"
command -v "$CC" >/dev/null || { echo "mingw-w64 nao encontrado ($CC)"; exit 1; }
command -v "$WINDRES" >/dev/null || { echo "windres nao encontrado ($WINDRES)"; exit 1; }

# Icone preto/roxo (gerado da fonte; o .ico nao precisa ficar no git)
if [ ! -f src/app.ico ]; then
  python3 tools/make_icon.py src/app.ico
fi

mkdir -p dist/NinjaHeroesNewEra-Windows
"$WINDRES" -I src src/app.rc -O coff -o dist/app_res.o
"$CC" -O2 -Wall -Wextra -std=c11 \
  -o dist/NinjaHeroesNewEra-Windows-0.4.0.exe \
  src/main_win.c src/nhne_core.c dist/app_res.o \
  -lwininet -lshell32 -lcomdlg32 -lgdi32 -luser32 -lkernel32 \
  -mwindows -static-libgcc -s
rm -f dist/app_res.o

# Alternativa zip: mesmo exe + textos soltos
cp dist/NinjaHeroesNewEra-Windows-0.4.0.exe dist/NinjaHeroesNewEra-Windows/NinjaHeroesNewEra.exe
cp README.md dist/NinjaHeroesNewEra-Windows/LEIA-ME.md
cp LICENSE dist/NinjaHeroesNewEra-Windows/ 2>/dev/null || true
cp NOTICES.txt dist/NinjaHeroesNewEra-Windows/ 2>/dev/null || true

( cd dist && sha256sum NinjaHeroesNewEra-Windows-0.4.0.exe > NinjaHeroesNewEra-Windows-0.4.0.exe.sha256 )
echo "OK: dist/NinjaHeroesNewEra-Windows-0.4.0.exe (exe unico portatil)"
file dist/NinjaHeroesNewEra-Windows-0.4.0.exe || true
cat dist/NinjaHeroesNewEra-Windows-0.4.0.exe.sha256
