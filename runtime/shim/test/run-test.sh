#!/bin/sh
# Prova do overlay na VM (Xvfb + llvmpipe, sem o jogo real):
#   sh test/run-test.sh   (a partir de runtime/shim/)
set -e
cd "$(dirname "$0")/.."
make >/dev/null
cd test
gcc -O2 -shared -fPIC -o libEGL.so.1 stubegl.c -l:libGL.so.1 -l:libX11.so.6
gcc -O2 -o game game.c -L. -l:libEGL.so.1 -l:libGL.so.1 -l:libX11.so.6 -ldl -Wl,-rpath,"$PWD"
mkdir -p cfg
cat > cfg/config.ini <<'INI'
[jogo]
apk_path=/tmp/jogo.apk
apk_sha256=abc
[video]
width=1280
height=720
fullscreen=0
borderless=1
fps_limit=60
[audio]
volume=80
[controles]
controle_toque_centro=Space
controle_cima=W
controle_baixo=S
controle_esquerda=A
controle_direita=D
controle_confirmar=Return
controle_voltar=Escape
controle_menu=F3
INI
Xvfb :99 -screen 0 1366x768x24 >xvfb.log 2>&1 & XV=$!
trap 'kill $XV' EXIT
sleep 1
export DISPLAY=:99 LIBGL_ALWAYS_SOFTWARE=1
SHIM=$PWD/../libnhne-egl565.so
echo "== 1a) F1 clean forcado + screenshot =="
NHNE_OVERLAY_FORCE=1 NHNE_OVERLAY_DEBUG=1 NHNE_OVERLAY_SHOT=$PWD/shot-f1-clean.ppm \
  NHNE_CONFIG=$PWD/cfg/config.ini LD_PRELOAD=$SHIM ./game both 4
echo "== 1b) F1+F2 forcados + screenshot =="
NHNE_OVERLAY_FORCE=3 NHNE_OVERLAY_SHOT=$PWD/shot-both.ppm \
  NHNE_CONFIG=$PWD/cfg/config.ini LD_PRELOAD=$SHIM ./game both 4
echo "== 2) teclas: F1, F2, nav, fps 60->30, volume +5, captura X =="
NHNE_OVERLAY_SHOT=$PWD/shot-keys.ppm NHNE_CONFIG=$PWD/cfg/config.ini \
  LD_PRELOAD=$SHIM ./game keys 4
echo "-- config depois (esperado fps=30 volume=85 toque=X apk intacto,"
echo "   fullscreen=1 width=1366 height=768 e SEM borderless: migracao 0.4.0):"
grep -E "width|height|fullscreen|borderless|fps_limit|volume|controle_toque|apk_path" cfg/config.ini
grep -q "^fullscreen=1" cfg/config.ini
grep -q "^width=1366" cfg/config.ini
if grep -q "^borderless" cfg/config.ini; then echo "FALHA: borderless sobreviveu"; exit 1; fi
echo "migracao overlay OK"
echo "== 3) fechado (caminho Wayland, sem polling) x baseline =="
WAYLAND_DISPLAY=wayland-1 NHNE_FPS_LIMIT=60 NHNE_CONFIG=$PWD/cfg/config.ini LD_PRELOAD=$SHIM ./game both 3
./game both 3
echo "== 4) NHNE_OVERLAY=0 =="
NHNE_OVERLAY=0 LD_PRELOAD=$SHIM ./game both 3
python3 -c "
from PIL import Image
for n in ['shot-f1-clean','shot-both','shot-keys']:
    Image.open(n+'.ppm').save(n+'.png')" 2>/dev/null || true
ls -la shot-*.png 2>/dev/null || ls -la shot-*.ppm
