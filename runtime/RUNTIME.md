# Runtime embutido — Ninja Heroes New Era v2 (frente 1/3)

Runtime legal e autossuficiente a partir do AppImage oficial
**APK Starter 0.9.6 x86_64** (fork do Android Translation Layer, GPL-3.0-or-later,
+ Digitalis/Berberis, Apache-2.0), extraído com `--appimage-extract` de
`spike/ApkStarter-0.9.6-x86_64.AppImage` (211.954.168 B, sha256
`ed2dc088…9997`). **Nenhum APK do jogo aqui dentro** — o APK é importado pelo
usuário e passado ao `run-game.sh`.

## O que ficou em `runtime/`

```
runtime/
  run-game.sh            lançador POSIX sh (sem Python nosso; usa o embutido)
  appdir/usr/            árvore pronta p/ entrar no AppDir (copiar usr/ -> AppDir/usr)
    bin/python3          Python 3.13 embutido
    lib/                 GTK 4.18.6, GLib, WebKitGTK 6.0, FFmpeg, ICU 76, …
      apk-starter/       ATL + ART + Digitalis (bin/, lib/, share/)
      nhne/libnhne-egl565.so   shim nosso (ver "No config chosen")
    share/doc/           copyrights Debian (187 pacotes — NÃO remover)
    share/icons/         Adwaita + hicolor
  shim/nhne-egl565.c     fonte do shim (GPL-3.0-or-later)
  licenses/SOURCE-OFFER.md   licenças + oferta de fonte (URLs/commits exatos)
  patches/atl-glsurfaceview-config-fallback.patch  correção upstream (futura)
  test-vm*.log, test-vm-screenshot.png   evidência do teste na VM
  .vm-test-libs/, .vm-home/   SÓ teste na VM — fora do pacote final
```

Tamanhos: extraído bruto 547.432.361 B (3.140 arquivos) → podado
543.643.457 B (2.985 arquivos, inclui o shim de 16 KB). A poda é pequena de
propósito: quase tudo é `DT_NEEDED` de verdade (WebKitGTK 91 MB +
JavaScriptCore 31 MB + ICU 31 MB são dependência direta do
`libtranslation_layer_main.so` — WebView do ATL; FFmpeg idem, MediaCodec).
Comprimido no AppImage final deve ficar na casa dos ~210 MB do oficial.

### O que foi removido e por quê

- `AppRun`, `apprun.py`, `.desktop`, `.svg`, `.DirIcon`,
  `usr/share/metainfo/`, `usr/share/apk-starter-appimage.id` — identidade/
  lançamento do APK Starter; quem lança agora é o nosso menu + `run-game.sh`
  (que replica o ambiente do `apprun.py`, ver abaixo).
- `usr/bin/squashfuse`, `usr/lib/squashfuse.libs`, `usr/lib/libfuse3.so.4` —
  só serviam p/ montar o AppImage deles; a nossa árvore já vai extraída
  dentro do nosso AppImage.
- `usr/lib/apk-starter/include/` (4 MB de headers), `lib/cmake`,
  `lib/pkgconfig`, `lib/libwolfssl.la`, `bin/wolfssl-config` — arquivos de
  desenvolvimento, nada em runtime os lê.
- `usr/lib/x86_64-linux-gnu/webkitgtk-6.0/MiniBrowser` — navegador de teste
  do WebKit (os helpers `WebKitWebProcess` etc. ficaram).

### Pilha gráfica: já era do host (nada p/ remover)

Não há Mesa/libGL/libEGL/libGLES/libvulkan/VA-API embutidos. O fechamento de
`DT_NEEDED` a partir de `android-translation-layer` +
`libtranslation_layer_main.so` resolve no **host**: `libGL.so.1`,
`libEGL.so.1`, `libvulkan.so.1` (só porque o GTK linka nela — desligamos a
sondagem com `GDK_DISABLE=vulkan`), `libwayland-client`, `libX11`,
`libfontconfig`, `libfreetype`, `libharfbuzz`, `libpipewire`, `libasound`,
`libva*`, `libdrm`, `libgbm`, glibc/libstdc++ etc. Ou seja: na HD 3000 quem
renderiza é a Mesa crocus do CachyOS, como queremos. As `libEGL/libGLESv2/
libvulkan.so` em `digitalis/system/lib64/arm64/` são stubs **guest ARM64**
do Berberis e os `libberberis_proxy_*` são as pontes p/ o host — não mexer.
`libepoxy`, `libwayland-egl`, libs X11 cliente embutidas são só cliente,
não driver; ficam (versão casada com o GTK embutido).

Requisito de host que sobra: glibc ≥ 2.38 (binários pedem até `GLIBC_2.38`)
e libs do sistema atuais o bastante (ex.: `libmount` com `MOUNT_2_40`,
`libgpg-error` com `gpgrt_add_post_log_func`, `libva` com `vaMapBuffer2`).
CachyOS rolling atende; a VM Ubuntu (glibc 2.39, resto velho) não — ver teste.

## Como o menu deve chamar

```sh
# padrão do perfil HD 3000: janela 1280x720
NHNE_LOG="$HOME/.cache/nhne/game.log" \
  "$APPDIR/usr/share/nhne/run-game.sh" "$APK_IMPORTADO" 1280 720 0
# opção monitor / fullscreen:
#   ... run-game.sh "$APK" 1366 768 0      (janela no tamanho do monitor)
#   ... run-game.sh "$APK" 1366 768 1      (fullscreen, ATL_FORCE_FULLSCREEN)
```

Montagem no AppDir final: copiar `runtime/appdir/usr/` → `AppDir/usr/`
(fundindo com o que o menu já põe lá), `runtime/run-game.sh` →
`AppDir/usr/share/nhne/run-game.sh`, `runtime/shim/nhne-egl565.c` +
`runtime/licenses/` → `AppDir/usr/share/nhne/` (fonte do shim + oferta).
O `run-game.sh` acha a árvore sozinho nesses layouts
(`./appdir/usr`, `./usr`, ou `../../usr` a partir de `usr/share/nhne/`).

Comportamento: log completo em `NHNE_LOG` (padrão
`$XDG_CACHE_HOME/nhne-game.log`), terminal só com linhas úteis (flood de
`apkenv_reloc`/`Theme parser`/`DexFile` filtrado), exit code do jogo
propagado, sinais repassados ao grupo inteiro (sem órfão), diagnóstico
pt-BR no fim se morrer de `No config chosen`/lib velha/`System.exit`.
Dados e caches ficam onde o APK Starter oficial já põe
(`~/.local/share/io.github.Jimbambuli.ApkStarter`,
`~/.cache/io.github.Jimbambuli.ApkStarter`) — reutiliza instalação, login e
caches dex2oat/shader do Yuri; **nunca apagar** HOME/cache (é performance).
Lançar um APK ainda não instalado instala (copia p/ `apps/com.nextgen.nh.apk`
e tenta entrada de menu via portal, comportamento upstream).

Envs que o menu pode usar: `NHNE_LOG`, `NHNE_GDK_BACKEND=wayland|x11`,
`NHNE_GSK_RENDERER=gl|cairo` (cairo = fallback software),
`NHNE_MOUSE_AS_TOUCH=1`, `NHNE_DIRECT_EGL=1` e `NHNE_NO_DMABUF=1` (A/B se
janela preta), `NHNE_EGL565_SHIM=0` (só p/ diagnóstico — sem shim o jogo
morre), `NHNE_KEEP_XDG=1`, `NHNE_ENTRY_SUFFIX`, `NHNE_RUNTIME_ROOT`.

### Ambiente que o `run-game.sh` monta (réplica do `apprun.py` oficial)

Sem o AppRun deles, o script reproduz: `APK_STARTER_NATIVE=1`,
`APK_STARTER_PREFIX=<usr/lib/apk-starter>`, `APK_STARTER_PROGRAM=<run-game.sh>`
(callbacks `--install-request/--details/...` voltam p/ ele e são repassados),
`APK_STARTER_ENTRY_SUFFIX=AppImage`, `XDG_DATA_HOME/XDG_CACHE_HOME` próprios,
`PATH` com `prefix/bin`, `LD_LIBRARY_PATH=prefix/lib:prefix/lib/art:usr/lib`
(os binários não têm RUNPATH p/ `usr/lib` — sem isso não sobem),
`XDG_DATA_DIRS`, `GI_TYPELIB_PATH`, `GIO_MODULE_DIR`,
`GDK_PIXBUF_MODULE_FILE` (loaders.cache com caminhos absolutos, gerado em
`XDG_RUNTIME_DIR`/cache), `WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1`,
`SSL_CERT_FILE` do host e `BERBERIS_SYSTEM_ROOT` (árvore de links com
`ld.config.*` reescrito p/ os caminhos reais — sem isso a tradução ARM não
acha as libs guest). Por cima, o nosso perfil: `GTK_THEME=Adwaita:dark`
(mata o flood `libadwaita.css` do tema do host), `GSK_RENDERER=gl` (no GTK
4.18 embutido = renderer OpenGL novo, só um warning que filtramos),
`GDK_DISABLE=vulkan`, `GDK_BACKEND=wayland` se houver `WAYLAND_DISPLAY`
(senão `x11`), `vblank_mode=1`, `WEBKIT_DISABLE_DMABUF_RENDERER=1`,
`LD_PRELOAD=libnhne-egl565.so`. `MESA_GL_VERSION_OVERRIDE` **não** é setado:
jogo GLES2 + crocus GLES 3.0 não precisam, e forçar versão desktop arrisca
o renderer do GTK (`NHNE_MESA_GL_OVERRIDE` existe p/ A/B).

Lançar o ATL "direto": quem sobe é
`usr/bin/python3 usr/lib/apk-starter/bin/apk-starter --size WxH <apk>`, que
prepara/instala, roda dex2oat e executa
`usr/lib/apk-starter/bin/android-translation-layer <apk> -w W -h H
--gapplication-app-id … -X -Djavax.net.ssl.trustStore=…` com
`ANDROID_APP_DATA_DIR`, `ATL_UGLY_ENABLE_WEBVIEW=1`, `ATL_TITLEBAR`,
`ATL_INSTALLED_APKS_DIR`, comandos de callback etc. Pular o apk-starter e
chamar o binário ATL na mão perderia instalação/dexopt/dados — não fazer.

## "No config chosen" — causa, correção e prova

**Causa (provada, não chute):** no `classes.dex` do jogo há dois
`setEGLConfigChooser`: o caminho padrão pede **5,6,5,0,16,8** (RGB565 +
depth 16 + stencil 8, clássico Cocos2d-x 2.x) e um alternativo pede
8,8,8,8,16,0. O `ComponentSizeChooser` do GLSurfaceView exige RGBA
**exato** (depth/stencil são mínimos). A Mesa não expõe config de janela
565 nem no Wayland nem no X11 — enumerei na VM (Mesa/llvmpipe): Wayland =
20 configs, só 8888/8880; X11 = 50 configs, idem; 565 = **0 matches** nos
dois, 8888 = matches de sobra. No log do Yuri o GLThread morreu exatamente
aí (`No config chosen` → `System.exit 10`, zero frames). Forçar X11/Xwayland
**não** resolve (também não tem 565). `ATL_DIRECT_EGL` existe de verdade
(`getenv` em `libandroid.so.0`, junto de `ATL_SURFACE_NO_DMABUF`): ele pula
a emulação de surface/FBO do ATL, mas **não** muda o `eglChooseConfig`
(que só remove `EGL_RECORDABLE_ANDROID`/`EGL_FRAMEBUFFER_TARGET_ANDROID` e
converte PBUFFER→WINDOW no Wayland) — ou seja, sozinho não conserta.

**Correção embarcada:** shim `LD_PRELOAD` nosso
(`shim/nhne-egl565.c` → `appdir/usr/lib/nhne/libnhne-egl565.so`, 16 KB,
`-march=x86-64`, sem AVX2). Ele reescreve um pedido exato 5/6/5 p/ 8/8/8
(alpha/depth/stencil intactos → casa 8880 depth 24 stencil 8) e reporta
R/G/B/BUFFER das configs devolvidas como 5/6/5/16 no
`eglGetConfigAttrib` — que é o que o chooser compara. Superfície/contexto
reais usam a config 8880 de verdade (render idêntico, mais profundidade de
cor; alpha continua honesto 0). Só configs de pedidos reescritos são
afetadas; GTK/WebKit veem EGL intocado. Alternativa futura sem shim: patch
de fallback no GLSurfaceView do ATL, pronto e documentado em
`patches/atl-glsurfaceview-config-fallback.patch` (exige compilar o fork).

**Prova na VM:** harness imitando o chooser (mesmos attribs) em Wayland
(weston headless) e X11 (Xvfb), Mesa llvmpipe: sem shim →
`No config chosen`, exit 10 (reproduz o Yuri); com shim → config escolhida
(8880 d24 s8 reportada 5650) e `eglCreateContext` ES2 OK. E no jogo real
(abaixo) o shim disparou (`[nhne] EGL: pedido RGB565 reescrito… 10
config(s)`) e o GLThread passou p/ `egl createSurface` →
`onSurfaceCreated` → `onSurfaceChanged(1270,664)`.

## Teste na VM (2026-12-22) — onde para e o contorno

1. **Sem contorno** (`test-vm.log`), Xvfb + llvmpipe, 1280x720: para na
   linha exata
   `android-translation-layer: /lib/x86_64-linux-gnu/libmount.so.1: version 'MOUNT_2_40' not found (required by …/appdir/usr/lib/libgio-2.0.so.0)`
   — lib do host da VM velha demais, como já conhecido. O diagnóstico do
   `run-game.sh` apontou isso no terminal. (Primeira abertura também gasta
   minutos de dex2oat na VM de 1,5 CPU compilando runtime+app; cache fica.)
2. **Com contorno só de teste** (`.vm-test-libs/` via
   `NHNE_EXTRA_LD_LIBRARY_PATH` + stubs via `LD_PRELOAD` — **fora do pacote
   final**): libs mais novas reaproveitadas de extracts já presentes no
   workspace (`libmount` com `MOUNT_2_41`, `libblkid/uuid/selinux/ffi/
   pcre2/zstd/systemd/harfbuzz/p11-kit`), `libgcrypt` do host no lugar da
   embutida (a embutida pede `gpgrt_*` de `libgpg-error` nova que não temos
   aqui) e stub de `vaMapBuffer2`. Aí o jogo **subiu e renderizou** na VM:
   JVM, Berberis, activity, shim, surface, e a tela inicial com o popup
   "UR NINJA KONAN ANGEL MODE" (`test-vm-screenshot.png`,
   `test-vm-workaround3.log`). Flood: `Theme parser` 483→**0**, Vulkan
   **0** linhas; `apkenv_reloc` continua no log completo (4.431) mas fora do
   terminal. Processo encerrado pelo timeout do teste (exit 124/143), sem
   órfãos. Login/batalha/áudio **não** testados (sem interação, llvmpipe).

O que só o reteste do Yuri confirma: o mesmo caminho na crocus/HD 3000 +
Niri/Wayland (aqui foi X11/llvmpipe), performance real, áudio
MediaPlayer/SoundPool, login Facebook e o servidor do jogo.

## Licenças

Resumo em `licenses/SOURCE-OFFER.md`: APK Starter/ATL GPL-3.0-or-later
(commits exatos do `build-info`), Digitalis Apache-2.0 (LICENSE/NOTICE/
BUILD-INFO dentro da árvore), bibliotecas Debian com copyright em
`usr/share/doc/<pacote>/`, shim nosso GPL-3.0-or-later com fonte incluído.
Redistribuir = manter os avisos + oferta de fonte (URLs/commits no arquivo)
+ declarar as remoções acima. O APK do jogo não é redistribuído.
