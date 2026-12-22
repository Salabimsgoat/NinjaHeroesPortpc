#!/bin/sh
# v4 (0.4.0): AppImage único autossuficiente. Jogo só em tela cheia na
# resolução nativa do monitor; F1 clean; nenhuma entrada no menu do
# sistema por padrão (só botão explícito no menu).
#  - menu nativo C/SDL2 (menu/), zero Python do host
#  - runtime ATL+Digitalis embutido (runtime/appdir/usr, GPL/Apache c/ notices)
#  - pilha gráfica (Mesa/GL/EGL) do HOST, nada embutido
#  - APK do jogo NUNCA entra (trava abaixo; só framework-res.apk do ATL)
set -eu
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
APPDIR="$ROOT/packaging/AppDir-v2"
OUT="$ROOT/packaging/NinjaHeroesNewEra-Linux-x86_64.AppImage"

[ -x "$ROOT/menu/nhne-menu" ] || { echo "compile o menu antes (menu/build.sh)" >&2; exit 1; }
[ -d "$ROOT/runtime/appdir/usr/lib/apk-starter" ] || { echo "runtime/ ausente" >&2; exit 1; }

rm -rf "$APPDIR"
mkdir -p "$APPDIR/usr/bin" "$APPDIR/usr/share/nhne" \
         "$APPDIR/usr/share/applications" \
         "$APPDIR/usr/share/icons/hicolor/scalable/apps"

# runtime embutido (usr/ inteiro: bin/lib/share do APK Starter podado)
cp -a "$ROOT/runtime/appdir/usr/." "$APPDIR/usr/"
mkdir -p "$APPDIR/usr/share/nhne"
cp "$ROOT/runtime/run-game.sh" "$APPDIR/usr/share/nhne/run-game.sh"
chmod +x "$APPDIR/usr/share/nhne/run-game.sh"
cp -r "$ROOT/runtime/licenses" "$APPDIR/usr/share/nhne/licenses"
cp -r "$ROOT/runtime/shim" "$APPDIR/usr/share/nhne/shim"
cp -r "$ROOT/runtime/patches" "$APPDIR/usr/share/nhne/patches" 2>/dev/null || true
cp "$ROOT/config/perfil-hd3000.ini" "$APPDIR/usr/share/nhne/" 2>/dev/null || true
cp "$ROOT/docs/CREDITOS.md" "$APPDIR/usr/share/nhne/" 2>/dev/null || true
cp "$ROOT/docs/USO.md" "$APPDIR/usr/share/nhne/" 2>/dev/null || true
cp "$ROOT/menu/assets/NOTICES.txt" "$APPDIR/usr/share/nhne/MENU-NOTICES.txt"

# menu nativo + assets + libs (rpath $ORIGIN/libs)
cp "$ROOT/menu/nhne-menu" "$APPDIR/usr/bin/nhne-menu"
cp -r "$ROOT/menu/assets" "$APPDIR/usr/bin/assets"
cp -r "$ROOT/menu/libs" "$APPDIR/usr/bin/libs"
chmod +x "$APPDIR/usr/bin/nhne-menu"

cat > "$APPDIR/AppRun" <<'EOF'
#!/bin/sh
# Ninja Heroes New Era — launcher de preservação (menu nativo, sem Python do host)
# Sem coreutils: funciona até com PATH vazio (APPDIR vem do runtime AppImage).
if [ -z "${APPDIR:-}" ]; then
  case $0 in */*) APPDIR=${0%/*} ;; *) APPDIR=. ;; esac
fi
export NHNE_RUNTIME_DIR="$APPDIR/usr/share/nhne"
exec "$APPDIR/usr/bin/nhne-menu" "$@"
EOF'
#!/bin/sh
# Ninja Heroes New Era — launcher de preservação (menu nativo, sem Python do host)
SELF=$(readlink -f "$0" 2>/dev/null || printf '%s' "$0")
APPDIR=$(dirname "$SELF")
export NHNE_RUNTIME_DIR="$APPDIR/usr/share/nhne"
exec "$APPDIR/usr/bin/nhne-menu" "$@"
EOF
chmod +x "$APPDIR/AppRun"

sed 's/^Exec=.*/Exec=AppRun/' "$ROOT/packaging/ninja-heroes-new-era.desktop" \
  > "$APPDIR/ninja-heroes-new-era.desktop"
cp "$APPDIR/ninja-heroes-new-era.desktop" "$APPDIR/usr/share/applications/"
cp "$ROOT/packaging/ninja-heroes-new-era.svg" "$APPDIR/ninja-heroes-new-era.svg"
cp "$ROOT/packaging/ninja-heroes-new-era.svg" \
   "$APPDIR/usr/share/icons/hicolor/scalable/apps/"
cp "$ROOT/packaging/AppDir/ninja-heroes-new-era.png" \
   "$APPDIR/ninja-heroes-new-era.png" 2>/dev/null || true
[ -f "$APPDIR/ninja-heroes-new-era.png" ] && \
  ln -sf ninja-heroes-new-era.png "$APPDIR/.DirIcon"

chmod -R a+rX "$APPDIR"
chmod a+rx "$APPDIR/AppRun" "$APPDIR/usr/bin/nhne-menu" \
           "$APPDIR/usr/share/nhne/run-game.sh"

# trava: nenhum APK do jogo no pacote (só framework-res.apk do ATL)
BAD=$(find "$APPDIR" -iname '*.apk' ! -name 'framework-res.apk' | head -5)
if [ -n "$BAD" ]; then
  echo "ERRO: APK estranho no AppDir — abortando:" >&2; echo "$BAD" >&2; exit 1
fi
# trava 0.4.0: run-game empacotado nao pode apontar o menu do
# apk-starter p/ applications/ (entrada no launcher do sistema)
if grep -q 'APK_STARTER_MENU_DIR=.*applications' "$APPDIR/usr/share/nhne/run-game.sh"; then
  echo "ERRO: run-game.sh criaria entrada no menu do sistema — abortando" >&2; exit 1
fi
grep -q 'ninja-heroes-new-era/menu-entries' "$APPDIR/usr/share/nhne/run-game.sh" || {
  echo "ERRO: run-game.sh sem MENU_DIR privado — abortando" >&2; exit 1; }
# trava: nada de Mesa/GL/EGL/Vulkan embutido (host manda na gráfica)
BADGL=$(find "$APPDIR/usr/lib" -maxdepth 1 \( -name 'libGL.so*' -o -name 'libEGL.so*' \
  -o -name 'libGLESv2.so*' -o -name 'libvulkan.so*' -o -name 'libgallium*' \) | head -5)
if [ -n "$BADGL" ]; then
  echo "ERRO: pilha gráfica embutida — abortando:" >&2; echo "$BADGL" >&2; exit 1
fi

TOOL="$ROOT/packaging/tools/appimagetool-x86_64.AppImage"
[ -x "$TOOL" ] || TOOL=$(command -v appimagetool)
echo "AppDir pronto: $(du -sh "$APPDIR" | cut -f1) — gerando AppImage..."
ARCH=x86_64 "$TOOL" --appimage-extract-and-run "$APPDIR" "$OUT"
ls -lh "$OUT"
sha256sum "$OUT"
