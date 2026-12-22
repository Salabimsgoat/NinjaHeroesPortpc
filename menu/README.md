# Menu nativo — Ninja Heroes New Era v0.4.0

Launcher em **C + SDL2, sem Python** (a v1 em Python/tkinter quebrou no CachyOS).
Texto com stb_truetype + DejaVu Sans, fundo com stb_image. Sem SDL_ttf.

## Compilar
Requer gcc, headers do SDL2 e da zlib:
```sh
./build.sh        # ou: make
```
Flags: `-O2 -march=x86-64` (baseline, sem AVX2 — roda no i5-2450M/HD 3000),
rpath `$ORIGIN/libs` para as libs embutidas em `libs/`.

## Estrutura
- `nhne-menu` — binário
- `src/main.c`, `src/stb_truetype.h`, `src/stb_image.h` — fonte (stb: domínio público/MIT)
- `assets/background.jpg` (1366x768), `assets/DejaVuSans*.ttf`,
  `assets/DejaVu-LICENSE.txt`, `assets/NOTICES.txt`
- `libs/libSDL2-2.0.so.0`, `libs/libz.so.1` — únicas libs embutidas.
  O resto (glibc, X11/Wayland, áudio, Mesa/GL/EGL) vem do sistema do usuário,
  de propósito: pilha gráfica embutida briga com o driver i965 da HD 3000.
- `screenshots/*.png` — prova visual das 6 telas (Xvfb)

## Contrato para integração (AppImage)
Copiar `nhne-menu`, `assets/` e `libs/` mantendo a estrutura relativa.
O binário acha os assets em `$NHNE_ASSETS_DIR`, `<exe>/assets/` ou
`<exe>/../share/nhne-menu/assets/`. Não precisa de `LD_LIBRARY_PATH`
(rpath `$ORIGIN/libs`); se o AppRun preferir, pode exportar mesmo assim.

Runtime esperado (outra frente): `<exe>/../runtime/run-game.sh`,
`<exe>/runtime/run-game.sh` ou `$NHNE_RUNTIME_DIR/run-game.sh`, chamado como:
```
run-game.sh <apk> <largura nativa do monitor> <altura nativa> 1
```
com ambiente `NHNE_LOG=<arquivo>`, `NHNE_FPS_LIMIT`, `NHNE_VOLUME`,
`NHNE_CONFIG`, `APK_STARTER_MENU_DIR=<pasta privada>` (nunca
`applications/`). Stdout/stderr do runtime são anexados ao `NHNE_LOG`.
0.4.0: **jogo só em tela cheia na resolução nativa do monitor** — sem
modo janela/borderless/resolução manual; config antiga é migrada e
regravada. Entrada no menu do sistema só pelo botão explícito em
Configurações (desligado por padrão) ou `--menu-entry add|remove|status`.

## Dados do usuário
- Config: `~/.config/ninja-heroes-new-era/config.ini`
  (APK = caminho + SHA-256; o APK nunca é copiado/embutido)
- Log: `~/.local/state/ninja-heroes-new-era/logs/ultimo-jogo.log`
- Overrides p/ teste: `NHNE_CONFIG_DIR`, `NHNE_STATE_DIR`

## CLI
`--import <apk>` (valida ZIP + manifest + `com.nextgen.nh` + .so arm64),
`--play`, `--doctor`, `--config`, `--credits`, `--version`, `--help`,
`--menu-entry add|remove|status`.
Screenshot: `NHNE_SCREENSHOT=<arq.bmp>` + `NHNE_SCREEN=principal|config|controles|diagnostico|creditos|importar`.

## Limitações honestas
Tela cheia nativa é aplicada ao abrir o jogo. Limite de FPS, volume e
mapeamento de controles são salvos e passados ao runtime (env/config);
a aplicação dentro do jogo depende do runtime — a tela avisa isso.
