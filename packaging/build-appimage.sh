#!/bin/sh
# Monta o AppDir e gera NinjaHeroesNewEra-Linux-x86_64.AppImage.
# NÃO embute APK/assets do jogo — só o launcher. Usa appimagetool do PATH
# ou baixa da release oficial (AppImage/appimagetool) p/ packaging/tools/.
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
APPDIR="$ROOT/packaging/AppDir"
OUT="$ROOT/packaging/NinjaHeroesNewEra-Linux-x86_64.AppImage"

rm -rf "$APPDIR"
mkdir -p "$APPDIR/usr/share/nhne" "$APPDIR/usr/share/applications" \
         "$APPDIR/usr/share/icons/hicolor/scalable/apps"
cp -r "$ROOT/launcher" "$APPDIR/usr/share/nhne/launcher"
find "$APPDIR/usr/share/nhne/launcher" -name '__pycache__' -type d -exec rm -rf {} + 2>/dev/null || true
cp "$ROOT/packaging/AppRun" "$APPDIR/AppRun"
chmod +x "$APPDIR/AppRun" "$APPDIR/usr/share/nhne/launcher/nhne_launcher.py"
cp "$ROOT/packaging/ninja-heroes-new-era.desktop" "$APPDIR/ninja-heroes-new-era.desktop"
cp "$ROOT/packaging/ninja-heroes-new-era.desktop" "$APPDIR/usr/share/applications/"
cp "$ROOT/packaging/ninja-heroes-new-era.svg" "$APPDIR/ninja-heroes-new-era.svg"
cp "$ROOT/packaging/ninja-heroes-new-era.svg" "$APPDIR/usr/share/icons/hicolor/scalable/apps/"
# .DirIcon precisa ser PNG: converte o SVG se houver conversor, senão gera PNG simples (stdlib)
if command -v rsvg-convert >/dev/null 2>&1; then
  rsvg-convert -w 256 -h 256 "$APPDIR/ninja-heroes-new-era.svg" -o "$APPDIR/ninja-heroes-new-era.png"
else
  python3 - "$APPDIR/ninja-heroes-new-era.png" <<'PYEOF'
import struct, sys, zlib
w = h = 256
rows = b""
for y in range(h):
    row = b"\x00"
    for x in range(w):
        dx, dy = x - 128, y - 128
        row += bytes((139, 92, 246, 255)) if dx*dx + dy*dy < 86*86 else bytes((23, 16, 31, 255))
    rows += row
def chunk(t, d): return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) \
    + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b"")
open(sys.argv[1], "wb").write(png)
PYEOF
fi
ln -sf ninja-heroes-new-era.png "$APPDIR/.DirIcon"
chmod -R a+rX "$APPDIR"
chmod a+rx "$APPDIR/AppRun"
# trava de segurança: nenhum APK pode entrar no pacote
if find "$APPDIR" -iname '*.apk' | grep -q .; then
  echo "ERRO: APK encontrado no AppDir — abortando." >&2; exit 1
fi
echo "AppDir pronto em $APPDIR"

TOOL="$(command -v appimagetool || true)"
if [ -z "$TOOL" ]; then
  mkdir -p "$ROOT/packaging/tools"
  TOOL="$ROOT/packaging/tools/appimagetool-x86_64.AppImage"
  if [ ! -x "$TOOL" ]; then
    echo "Baixando appimagetool da release oficial do AppImageKit…"
    curl -fL -o "$TOOL" \
      "https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage" \
      || { echo "Download falhou. AppDir ficou pronto; instale appimagetool e rode: appimagetool $APPDIR $OUT" >&2; exit 1; }
    chmod +x "$TOOL"
  fi
fi
export ARCH=x86_64
rm -f "$OUT"
"$TOOL" --appimage-extract-and-run "$APPDIR" "$OUT"
chmod +x "$OUT"
echo "Gerado: $OUT"
