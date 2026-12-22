#!/bin/sh
# run-game.sh — lança o Ninja Heroes New Era (APK do usuário) no runtime
# embutido APK Starter 0.9.6 (fork ATL + Digitalis), sem o AppRun dele.
#
# Uso:
#   run-game.sh APK [LARGURA ALTURA [FULLSCREEN]]   # padrão: 1280 720 0
#   run-game.sh --install-request|--details|...     # callbacks do ATL
#                                                   # (APK_STARTER_PROGRAM)
# Ambiente (principais):
#   NHNE_LOG=caminho        log completo (padrão: cache/nhne-game.log)
#   NHNE_GDK_BACKEND=wayland|x11   (padrão: wayland se houver, senão x11)
#   NHNE_GSK_RENDERER=gl|cairo     (padrão: gl; cairo = fallback software)
#   NHNE_EGL565_SHIM=0      desliga o shim RGB565->RGB888 (não recomendado:
#                           sem ele o jogo morre com "No config chosen")
#   NHNE_DIRECT_EGL=1       liga o EGL direto (padrão: DESLIGADO, caminho 0.2.0 —
#                           subsurface Wayland sem o blit/composite do
#                           GtkGraphicsOffload; desligar se algum overlay
#                           Android sumir, ex. diálogo de login)
#   NHNE_NO_DMABUF=1        ATL_SURFACE_NO_DMABUF=1 (A/B: janela preta)
#   NHNE_MOUSE_AS_TOUCH=1   mouse como toque
#   NHNE_OVERLAY=0          desliga overlays F1 (FPS clean) / F2 (config) (NOTA: o apk-starter apaga
#                           ATL_MOUSE_AS_TOUCH e só liga via settings.json
#                           dele — ver research/V3-PERF.md)
#   NHNE_LOG_FULL=1         log com o flood apkenv_reloc (padrão: sem —
#                           94% das linhas, só startup, sem env p/ desligar
#                           na origem: é printf do bionic_linker)
#   NHNE_LOG_TAGS=*:W       ANDROID_LOG_TAGS (padrão *:I: corta D/V do
#                           liblog, mantém I p/ diagnóstico)
#   NHNE_GLTHREAD=1         mesa_glthread=true (A/B: dispatch GL em thread
#                           separada; 2 núcleos — pode ajudar ou atrapalhar)
#   NHNE_RUNTIME_ROOT=dir   raiz com usr/ (padrão: ./appdir ou ../../)
# Caches (dex2oat/ART, shaders Mesa) são preservados: nada aqui apaga
# HOME/XDG_CACHE_HOME — eles ficam estáveis entre aberturas.
set -u

err() { printf '[nhne] %s\n' "$*" >&2; }

SELF=$(readlink -f "$0" 2>/dev/null || printf '%s' "$0")
SELF_DIR=$(dirname "$SELF")

# --- localizar a árvore do runtime (usr/) -----------------------------------
if [ -n "${NHNE_RUNTIME_ROOT:-}" ]; then
    ROOT=$NHNE_RUNTIME_ROOT
elif [ -d "$SELF_DIR/appdir/usr/lib/apk-starter" ]; then
    ROOT=$SELF_DIR/appdir          # layout do repositório: runtime/appdir/usr
elif [ -d "$SELF_DIR/usr/lib/apk-starter" ]; then
    ROOT=$SELF_DIR                 # run-game.sh ao lado de usr/
elif [ -d "$SELF_DIR/../../../usr/lib/apk-starter" ]; then
    ROOT=$(cd "$SELF_DIR/../../.." && pwd)  # AppImage: usr/share/nhne/run-game.sh
else
    err "runtime não encontrado perto de $SELF_DIR (defina NHNE_RUNTIME_ROOT)"
    exit 1
fi
PREFIX=$ROOT/usr/lib/apk-starter
[ -x "$ROOT/usr/bin/python3" ] && [ -f "$PREFIX/bin/apk-starter" ] || {
    err "árvore incompleta em $ROOT (falta usr/bin/python3 ou apk-starter)"
    exit 1
}

# Caminho estável p/ o runtime (v3, frente C): o mount do AppImage muda a
# cada abertura (/tmp/.mountXXXXXX) e o nome do cache dex2oat embute o
# caminho absoluto dos jars (dexopt.py cache_file: "/"->"@") — sem isto o
# boot image + ghax.jar recompilam TODA abertura e os .oat dos mounts
# antigos acumulam (~100 MB+/abertura). Symlink de nome fixo => prefixo
# idêntico sempre (dladdr devolve o caminho do symlink, testado na VM).
# Se o symlink falhar, segue com o mount direto (comportamento da 0.2.0).
case $ROOT in
    /tmp/.mount*|"${TMPDIR:-/tmp}"/.mount*)
        _stable=${XDG_CACHE_HOME:-$HOME/.cache}/nhne-runtime-root
        mkdir -p "$(dirname "$_stable")" 2>/dev/null
        if ln -sfn "$ROOT" "$_stable.tmp.$$" 2>/dev/null && \
           mv -Tf "$_stable.tmp.$$" "$_stable" 2>/dev/null; then
            ROOT=$_stable
            PREFIX=$ROOT/usr/lib/apk-starter
            # Limpeza dos .oat órfãos dos mounts antigos (o caminho estável
            # nunca gera nome tmp@.mount*, então isto não toca o cache atual;
            # unlink de arquivo mapeado é seguro mesmo com outra instância).
            if [ "${NHNE_KEEP_XDG:-}" = "1" ]; then
                _art=${XDG_CACHE_HOME:-$HOME/.cache}/art/x86_64
            else
                _art=${XDG_CACHE_HOME:-$HOME/.cache}/io.github.Jimbambuli.ApkStarter/art/x86_64
            fi
            rm -f "$_art"/tmp@.mount* 2>/dev/null
            unset _art
        else
            rm -f "$_stable.tmp.$$"
        fi
        unset _stable
        ;;
esac

# --- estado estável (loaders.cache, raiz Digitalis) --------------------------
# Mesmo critério do apprun.py oficial: XDG_RUNTIME_DIR válido, senão cache.
STATE_DIR=
if [ -n "${XDG_RUNTIME_DIR:-}" ] && [ -d "$XDG_RUNTIME_DIR" ] && [ -O "$XDG_RUNTIME_DIR" ]; then
    STATE_DIR=$XDG_RUNTIME_DIR
else
    STATE_DIR=${XDG_CACHE_HOME:-$HOME/.cache}/nhne-runtime
    mkdir -p "$STATE_DIR" 2>/dev/null && chmod 700 "$STATE_DIR" 2>/dev/null
fi

# --- ambiente do runtime (réplica do apprun.py oficial, sem AppImage) -------
# Dados/cache próprios como no build nativo/AppImage oficial: reutiliza a
# instalação e os caches que o Yuri já tem (~/.local/share/io.github...).
if [ "${APK_STARTER_NATIVE:-}" != "1" ] && [ "${NHNE_KEEP_XDG:-}" != "1" ]; then
    _data=${XDG_DATA_HOME:-$HOME/.local/share}
    _cache=${XDG_CACHE_HOME:-$HOME/.cache}
    # 0.4.0: NENHUMA entrada no menu do sistema (Niri/Noctalia etc.).
    # O apk-starter escreve a .desktop dele em APK_STARTER_MENU_DIR ao
    # instalar o APK; apontando p/ uma pasta privada fora do caminho de
    # busca XDG, ela nunca aparece no launcher. (Sem a variavel ele
    # tentaria o portal DynamicLauncher — tambem nao queremos.)
    # Entrada no menu so pelo botao explicito no menu do Ninja Heroes.
    APK_STARTER_MENU_DIR=${XDG_STATE_HOME:-$HOME/.local/state}/ninja-heroes-new-era/menu-entries
    mkdir -p "$APK_STARTER_MENU_DIR" 2>/dev/null
    XDG_DATA_HOME=$_data/io.github.Jimbambuli.ApkStarter
    XDG_CACHE_HOME=$_cache/io.github.Jimbambuli.ApkStarter
    export APK_STARTER_MENU_DIR XDG_DATA_HOME XDG_CACHE_HOME
    APK_STARTER_NATIVE=1; export APK_STARTER_NATIVE
fi
# Reforco: mesmo com ambiente herdado, menu do sistema nunca recebe entrada.
case ${APK_STARTER_MENU_DIR:-} in
    */applications|*/applications/) APK_STARTER_MENU_DIR=${XDG_STATE_HOME:-$HOME/.local/state}/ninja-heroes-new-era/menu-entries ;;
esac
[ -n "${APK_STARTER_MENU_DIR:-}" ] && export APK_STARTER_MENU_DIR
APK_STARTER_PREFIX=$PREFIX; export APK_STARTER_PREFIX
APK_STARTER_PROGRAM=$SELF; export APK_STARTER_PROGRAM
APK_STARTER_ENTRY_SUFFIX=${NHNE_ENTRY_SUFFIX:-AppImage}
export APK_STARTER_ENTRY_SUFFIX
PATH=$PREFIX/bin:$ROOT/usr/bin:$PATH; export PATH
LD_LIBRARY_PATH=$PREFIX/lib:$PREFIX/lib/art:$ROOT/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}
# Só p/ teste em VM com libs do host velhas demais (ver RUNTIME.md).
[ -n "${NHNE_EXTRA_LD_LIBRARY_PATH:-}" ] && \
    LD_LIBRARY_PATH=$NHNE_EXTRA_LD_LIBRARY_PATH:$LD_LIBRARY_PATH
export LD_LIBRARY_PATH
XDG_DATA_DIRS=$PREFIX/share:$ROOT/usr/share:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}
export XDG_DATA_DIRS
GI_TYPELIB_PATH=$ROOT/usr/lib/girepository-1.0; export GI_TYPELIB_PATH
GIO_MODULE_DIR=$ROOT/usr/lib/gio/modules; export GIO_MODULE_DIR
unset PYTHONHOME PYTHONPATH

# GdkPixbuf: loaders.cache com caminhos absolutos desta árvore.
_loaders=$ROOT/usr/lib/gdk-pixbuf-2.0/loaders
_key=$(printf '%s' "$_loaders" | cksum | cut -d' ' -f1)
GDK_PIXBUF_MODULE_FILE=$STATE_DIR/nhne-loaders-$_key.cache
if [ ! -f "$GDK_PIXBUF_MODULE_FILE" ]; then
    sed "s|@LOADERS@|$_loaders|g" \
        "$ROOT/usr/lib/gdk-pixbuf-2.0/loaders.cache" \
        > "$GDK_PIXBUF_MODULE_FILE.tmp.$$" 2>/dev/null && \
        mv "$GDK_PIXBUF_MODULE_FILE.tmp.$$" "$GDK_PIXBUF_MODULE_FILE"
fi
export GDK_PIXBUF_MODULE_FILE

# WebKit (WebView do ATL): helpers em caminho relativo + sem sandbox
# (igual ao apprun oficial); dmabuf renderer desligado p/ crocus/HD 3000.
WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1
export WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS
WEBKIT_DISABLE_DMABUF_RENDERER=${NHNE_WEBKIT_DMABUF:-1}
export WEBKIT_DISABLE_DMABUF_RENDERER
if [ -z "${SSL_CERT_FILE:-}" ]; then
    for _ca in /etc/ssl/certs/ca-certificates.crt \
               /etc/pki/tls/certs/ca-bundle.crt /etc/ssl/ca-bundle.pem \
               /etc/ssl/cert.pem; do
        [ -f "$_ca" ] && { SSL_CERT_FILE=$_ca; export SSL_CERT_FILE; break; }
    done
fi

# Digitalis/Berberis: BERBERIS_SYSTEM_ROOT precisa de ld.config com os
# caminhos reais desta árvore (réplica do digitalis_root do apprun.py).
_digi_tree=$PREFIX/lib/digitalis/system
if [ -d "$_digi_tree" ]; then
    _key=$(printf '%s' "$_digi_tree" | cksum | cut -d' ' -f1)
    _digi_root=$STATE_DIR/nhne-digitalis-$_key
    if [ ! -d "$_digi_root/system/etc" ]; then
        _tmp=$_digi_root.tmp.$$
        rm -rf "$_tmp"; mkdir -p "$_tmp/system/etc"
        for _f in "$_digi_tree"/*; do
            [ "$(basename "$_f")" = etc ] || ln -s "$_f" "$_tmp/system/"
        done
        for _f in "$_digi_tree"/etc/*; do
            _name=$(basename "$_f")
            case $_name in
                ld.config.*)
                    sed "s|/usr/lib/apk-starter/lib/digitalis/system|$_digi_tree|g" \
                        "$_f" > "$_tmp/system/etc/$_name" ;;
                *) ln -s "$_f" "$_tmp/system/etc/" ;;
            esac
        done
        mv "$_tmp" "$_digi_root" 2>/dev/null || rm -rf "$_tmp"
    fi
    BERBERIS_SYSTEM_ROOT=$_digi_root; export BERBERIS_SYSTEM_ROOT
fi

# --- gráfico: anti-flood e HD 3000 -------------------------------------------
# Tema embutido do GTK: sem isso o GTK parseia o CSS libadwaita do host
# (mais novo que o parser embutido) e inunda o log de "Theme parser error".
GTK_THEME=${NHNE_GTK_THEME:-Adwaita:dark}; export GTK_THEME
# Renderer GL (novo renderer OpenGL do GTK embutido); cairo é o fallback
# software documentado (NHNE_GSK_RENDERER=cairo) se o GL quebrar.
GSK_RENDERER=${NHNE_GSK_RENDERER:-gl}; export GSK_RENDERER
# Sem sondagem Vulkan: a HD 3000 não tem Vulkan e o GDK só suja o log.
case ",${GDK_DISABLE:-}," in
    *,vulkan,*) ;;
    *) GDK_DISABLE=${GDK_DISABLE:+$GDK_DISABLE,}vulkan ;;
esac
export GDK_DISABLE
if [ -n "${NHNE_GDK_BACKEND:-}" ]; then
    GDK_BACKEND=$NHNE_GDK_BACKEND
elif [ -n "${WAYLAND_DISPLAY:-}" ]; then
    GDK_BACKEND=wayland
elif [ -n "${DISPLAY:-}" ]; then
    GDK_BACKEND=x11
fi
[ -n "${GDK_BACKEND:-}" ] && export GDK_BACKEND
# Vsync ligado (sem tearing nem busy-loop); MESA_GL_VERSION_OVERRIDE NÃO é
# setado: o jogo é GLES2 e a crocus expõe GLES 3.0 — forçar versão desktop
# só arrisca quebrar o renderer do GTK. NHNE_MESA_GL_OVERRIDE p/ A/B.
vblank_mode=${NHNE_VBLANK_MODE:-1}; export vblank_mode
__GL_SYNC_TO_VBLANK=1; export __GL_SYNC_TO_VBLANK
[ -n "${NHNE_MESA_GL_OVERRIDE:-}" ] && {
    MESA_GL_VERSION_OVERRIDE=$NHNE_MESA_GL_OVERRIDE
    export MESA_GL_VERSION_OVERRIDE
}
# EGL direto LIGADO por padrão (v3): subsurface Wayland direto, sem o
# GtkGraphicsOffload (FBO + blit/composite extra a 720p na HD 3000).
# NHNE_DIRECT_EGL=0 volta ao caminho da 0.2.0 (ex.: se overlay Android
# sobre a surface — diálogo de login/anúncio — sumir).
if [ "${NHNE_DIRECT_EGL:-0}" = "1" ]; then
    ATL_DIRECT_EGL=1; export ATL_DIRECT_EGL
else
    unset ATL_DIRECT_EGL
fi
[ "${NHNE_NO_DMABUF:-}" = "1" ] && {
    ATL_SURFACE_NO_DMABUF=1; export ATL_SURFACE_NO_DMABUF
}
[ "${NHNE_MOUSE_AS_TOUCH:-}" = "1" ] && {
    ATL_MOUSE_AS_TOUCH=1; export ATL_MOUSE_AS_TOUCH
}
# Log Android: corta D/V (o flood apkenv_reloc é printf do bionic_linker,
# sem env — filtrado no pipe abaixo). *:I mantém o diagnóstico do fim.
ANDROID_LOG_TAGS=${NHNE_LOG_TAGS:-*:I}; export ANDROID_LOG_TAGS
# Sem a11y/AT-SPI na janela GTK do ATL: menos D-Bus/CPU, zero efeito no jogo.
if [ "${NHNE_A11Y:-}" != "1" ]; then
    GTK_A11Y=none; export GTK_A11Y
    NO_AT_BRIDGE=1; export NO_AT_BRIDGE
fi
# Cache de shaders Mesa sempre ligado e persistente (fica sob o
# XDG_CACHE_HOME redirecionado, estável entre aberturas).
MESA_SHADER_CACHE_DISABLE=0; export MESA_SHADER_CACHE_DISABLE
mkdir -p "${XDG_CACHE_HOME:-$HOME/.cache}" 2>/dev/null
# A/B opt-in: dispatch GL em thread separada (crocus/Gallium).
[ "${NHNE_GLTHREAD:-}" = "1" ] && { mesa_glthread=true; export mesa_glthread; }
# Aviso honesto: software rendering herdado do ambiente = jogo lento.
case ${LIBGL_ALWAYS_SOFTWARE:-} in
    1|true) err "AVISO: LIBGL_ALWAYS_SOFTWARE=$LIBGL_ALWAYS_SOFTWARE herdado — renderização por software (lento). Desfaça no shell p/ usar a HD 3000." ;;
esac

# Shim RGB565->RGB888: sem ele o Cocos2d-x pede config 5,6,5,0,16,8, a Mesa
# (Wayland e X11) só expõe 8888/8880 e o jogo morre antes do 1º frame.
SHIM=$ROOT/usr/lib/nhne/libnhne-egl565.so
if [ "${NHNE_EGL565_SHIM:-1}" != "0" ]; then
    if [ -f "$SHIM" ]; then
        LD_PRELOAD=$SHIM${LD_PRELOAD:+:$LD_PRELOAD}; export LD_PRELOAD
    else
        err "AVISO: shim EGL565 não encontrado em $SHIM — o jogo deve morrer com 'No config chosen'"
    fi
fi

# --- callbacks do ATL / modos do apk-starter ---------------------------------
case ${1:-} in
    --install-request|--uninstall-request|--details|--list|--version|\
    --install|--remove|--remove-all|--setup-microg|--setup-aurora)
        exec "$ROOT/usr/bin/python3" "$PREFIX/bin/apk-starter" "$@" ;;
    --help|-h|"")
        err "uso: run-game.sh APK [LARGURA ALTURA [FULLSCREEN]]  (menu passa a resolução nativa + fullscreen=1)"
        [ -n "${1:-}" ] && exit 0 || exit 2 ;;
esac

APK=$1; W=${2:-1280}; H=${3:-720}; FULL=${4:-0}
[ -f "$APK" ] || { err "APK não encontrado: $APK"; exit 1; }
case $W$H in *[!0-9]*|"") err "largura/altura inválidas: $W $H"; exit 2 ;; esac
case $FULL in 0|1) ;; *) err "fullscreen deve ser 0 ou 1: $FULL"; exit 2 ;; esac
APK=$(readlink -f "$APK")
if [ "$FULL" = "1" ]; then
    ATL_FORCE_FULLSCREEN=1; export ATL_FORCE_FULLSCREEN
else
    unset ATL_FORCE_FULLSCREEN
fi

# --- log completo + terminal filtrado, exit code e sinais --------------------
LOG=${NHNE_LOG:-${XDG_CACHE_HOME:-$HOME/.cache}/nhne-game.log}
mkdir -p "$(dirname "$LOG")" 2>/dev/null
: > "$LOG" 2>/dev/null || { err "não consigo escrever o log: $LOG"; exit 1; }
{
    printf '[nhne] %s apk=%s tamanho=%sx%s fullscreen=%s backend=%s gsk=%s shim565=%s direct_egl=%s\n' \
        "$(date '+%Y-%m-%d %H:%M:%S' 2>/dev/null)" "$APK" "$W" "$H" "$FULL" \
        "${GDK_BACKEND:-auto}" "$GSK_RENDERER" \
        "$([ "${NHNE_EGL565_SHIM:-1}" != "0" ] && echo on || echo OFF)" \
        "${ATL_DIRECT_EGL:-off}"
    printf '[nhne] log completo: %s\n' "$LOG"
} | tee -a "$LOG" >&2

FILTER='Theme parser error|apkenv_reloc_library|DexFile .*boot class path|symbol may need to be wrapped|is not a prelinked library|Unexpected register location|SystemProperties\(.*Grabbing|Gdk-WARNING.*Vulkan|old GL renderer has been removed|GSK_RENDERER=gl will cause|^[[:space:]]*$'
FIFO=$(mktemp -u "${TMPDIR:-/tmp}/nhne-game.XXXXXX") || exit 1
mkfifo "$FIFO" || exit 1
trap 'rm -f "$FIFO"' EXIT

# Filho em grupo próprio: sinal vai p/ grupo inteiro (apk-starter, ATL,
# dex2oat) — nada de processo órfão.
if command -v setsid >/dev/null 2>&1; then SETSID=setsid; else SETSID=; fi
$SETSID "$ROOT/usr/bin/python3" "$PREFIX/bin/apk-starter" \
    --size "${W}x${H}" "$APK" > "$FIFO" 2>&1 &
CHILD=$!
if [ "${NHNE_LOG_FULL:-}" = "1" ]; then
    # Log cru completo (diagnóstico profundo): flood vai p/ arquivo.
    tee -a "$LOG" < "$FIFO" | grep -a --line-buffered -v -E "$FILTER" >&2 &
else
    # Padrão v3: filtra ANTES de gravar — o flood apkenv_reloc é 94% das
    # linhas (4.431/4.692 no log da VM, tudo no startup) e não tem env p/
    # desligar na origem. Um processo a menos no pipe, log ~522 KB -> ~30 KB,
    # diagnóstico do fim intacto (linhas de sinal não casam o filtro).
    grep -a --line-buffered -v -E "$FILTER" < "$FIFO" | tee -a "$LOG" >&2 &
fi
FILTER_PID=$!
trap 'kill -INT  -"$CHILD" 2>/dev/null || kill -INT  "$CHILD" 2>/dev/null' INT
trap 'kill -TERM -"$CHILD" 2>/dev/null || kill -TERM "$CHILD" 2>/dev/null' TERM
trap 'kill -HUP  -"$CHILD" 2>/dev/null || kill -HUP  "$CHILD" 2>/dev/null' HUP
RC=0
while kill -0 "$CHILD" 2>/dev/null; do
    wait "$CHILD"; RC=$?
    # wait interrompido por sinal repassado: espera de novo p/ pegar o
    # código real do filho.
    [ "$RC" -lt 129 ] && break
done
trap - INT TERM HUP
wait "$FILTER_PID" 2>/dev/null
rm -f "$FIFO"; trap - EXIT

# --- diagnóstico claro no fim (nunca sair mudo) ------------------------------
if grep -a -q 'No config chosen' "$LOG"; then
    err "DIAGNÓSTICO: o jogo morreu na escolha da config EGL ('No config chosen')."
    err "Ele pede RGB565 (5,6,5,0,16,8) e a Mesa só expõe 8888/8880."
    err "O shim libnhne-egl565.so deveria corrigir isso — confira se ele"
    err "está presente e se NHNE_EGL565_SHIM não está 0. Log: $LOG"
elif grep -a -q "version \`[A-Z_0-9.]*' not found" "$LOG"; then
    err "DIAGNÓSTICO: biblioteca do host velha demais p/ o runtime:"
    grep -a -m1 "version \`[A-Z_0-9.]*' not found" "$LOG" >&2
    err "Atualize o sistema (ou veja NHNE_EXTRA_LD_LIBRARY_PATH em RUNTIME.md). Log: $LOG"
elif grep -a -q 'System.exit called' "$LOG"; then
    err "DIAGNÓSTICO: o jogo chamou System.exit — última causa no log:"
    grep -a -B2 -m1 'System.exit called' "$LOG" >&2
    err "Log completo: $LOG"
elif [ "$RC" -ne 0 ]; then
    err "o jogo saiu com código $RC. Log completo: $LOG"
fi
exit "$RC"
