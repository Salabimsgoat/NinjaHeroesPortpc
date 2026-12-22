# Ninja Heroes New Era v3 0.3.0 — Performance (Frente B)

Data: 2026-12-22 · Yuri confirmou: jogo **completo** na máquina dele
(i5-2450M/HD 3000 crocus, CachyOS/Niri, 1366×768) na 0.2.0, mas lento.
Escopo editado: só `runtime/run-game.sh` + este arquivo.

## Gargalos, com evidência

1. **dex2oat do runtime recompilando TODA abertura (o maior).** Frente C
   (`DADOS-PATCH.md`, confirmado no código): `dexopt.py:cache_file()` embute
   o caminho absoluto dos jars no nome do `.oat`; os jars vivem no mount
   aleatório do AppImage (`/tmp/.mountXXXXXX`) ⇒ `runtime_ready()` falha
   sempre ⇒ boot image + `ghax.jar` recompilam antes do jogo abrir, e os
   `.oat` antigos acumulam (~100 MB+/abertura; VM: `art/` = 182 MB p/ um
   prefixo). Some a isso o dexopt FULL do app em background
   (`cli.py:_compile_later`, SCHED_IDLE+nice 19, `-j4`) competindo nos
   2 núcleos nas primeiras sessões até concluir — se fechar antes, repete.
2. **Caminho de apresentação da surface.** Padrão do ATL é
   `GtkGraphicsOffload` (FBO + blit/composite extra a 720p na HD 3000).
   `ATL_DIRECT_EGL` (subsurface Wayland direto) existia só como A/B
   desligado. Doc do ATL: menos CPU/latência p/ SurfaceView.
3. **Flood de log — startup, não caminho quente.** Log VM
   (`test-vm-workaround3.log`): 4.692 linhas/522 KB, `apkenv_reloc` =
   4.431 (94%), último na linha 4.575, **antes do 1º frame**. É `printf`
   do `libdl_bio` (bionic_linker) — **sem env p/ desligar na origem**
   (conferido nos binários: nenhum `ATL_*`/`BERBERIS_*` de log; só
   `ANDROID_LOG_TAGS` no liblog). Custo do pipe tee+grep medido na VM:
   ~0,1 s no startup. Não é o que deixa o gameplay lento; é I/O/legibilidade.
4. **CPU de tradução + JS (teto estrutural).** SpiderMonkey v22 dentro da
   `.so` ARM64 traduzida pelo Digitalis (cache de tradução em memória,
   por processo — warmup a cada abertura/tela nova). Sem env documentada
   de cache/AOT do Digitalis; não inventar flag. Resolução menor só ajuda
   se o gargalo for fill — menu já oferece 1024×576 (−44% px) e 854×480.
5. **Surface real menor que o pedido:** log VM `onSurfaceChanged(1270,664)`
   p/ janela 1280×720 (titlebar do ATL come ~56 px). Menos fill (ajuda),
   aspecto 1,91 vs 1,78 (o Cocos escala). Não mexido: trocar titlebar é
   via `settings.json` do apk-starter, fora do escopo e sem ganho claro.
6. **Vsync/frame pacing:** já correto — Wayland/Niri manda no ritmo a
   60 Hz, `vblank_mode=1`, sem `GDK_DEBUG=no-vsync` (100% CPU). Vulkan já
   não é sondado (`GDK_DISABLE=vulkan`, 0 linhas no log VM; tema 483→0).

## O que mudou em `runtime/run-game.sh`

- **Symlink estável do runtime (patch da frente C, aplicado):** se `ROOT`
  é mount temporário, `ROOT` vira `~/.cache/nhne-runtime-root` (symlink
  atômico `ln -sfn`+`mv -Tf`; se falhar, segue o mount direto = 0.2.0).
  Prefixo idêntico entre aberturas ⇒ boot image/ghax **não recompilam**,
  `STATE_DIR` (loaders/Digitalis) também estabiliza. Junto: limpeza dos
  `.oat` órfãos `tmp@.mount*` (só quando o symlink deu certo; o caminho
  estável nunca gera esse nome; unlink de mapeado é seguro).
- **`ATL_DIRECT_EGL=1` por padrão** (`NHNE_DIRECT_EGL=0` reverte p/ 0.2.0).
  Risco conhecido: View Android sobre a surface (diálogo de login/anúncio)
  pode sumir — é o 1º item do reteste; se sumir, reverter é 1 env.
- **Log filtrado antes de gravar** (padrão): um `grep` só, sem tee+grep.
  Medido no log VM: 522 KB/4.691 linhas → **18 KB/153 linhas**, linhas de
  sinal preservadas (`onSurfaceChanged`, diagnóstico do fim intacto).
  `NHNE_LOG_FULL=1` volta ao log cru.
- **`ANDROID_LOG_TAGS=*:I`** (corta D/V do liblog; `*:W` esconderia o
  `I/...: System.exit called` do diagnóstico). `NHNE_LOG_TAGS` sobrescreve.
- **`GTK_A11Y=none`+`NO_AT_BRIDGE=1`** na janela do ATL (menos D-Bus/CPU).
- **Cache Mesa garantido:** `MESA_SHADER_CACHE_DISABLE=0` + `mkdir -p` do
  cache (persiste sob o XDG redirecionado, como dex2oat do app).
- **Aviso** se `LIBGL_ALWAYS_SOFTWARE` vier herdado (software = lento).
- **Opt-in A/B:** `NHNE_GLTHREAD=1` → `mesa_glthread=true` (dispatch GL em
  thread separada; 2 núcleos, pode ajudar ou atrapalhar — não é padrão).

Não mexido de propósito: `MESA_NO_ERROR` (UB com GL inválido), override de
versão GL/GLES, driver iris/zink (sem Vulkan), nice negativo (sem
privilégio), governor, `vblank_mode=0`.

## Ganho medido / não medível na VM

- Medido: log 522→18 KB; pipe ~0,1 s; symlink+limpeza simulados OK
  (`sh -n`, `--help`/APK inexistente OK). Boot completo na VM segue com o
  bloqueio conhecido de libs velhas — **FPS não medível aqui** (llvmpipe
  ≠ crocus). Ganho esperado maior é qualitativo: 2ª abertura sem
  "Preparing the Android runtime…" nem dex2oat do runtime, e um composite
  a menos por frame com Direct EGL. Número honesto só no reteste.

## Patches exatos p/ outros donos (não aplicados aqui)

1. **Mouse-como-toque quebrado por construção:** `launch.py:build_env`
   faz `env.pop("ATL_MOUSE_AS_TOUCH")` e só religa via `settings.json`
   (`mouse_as_touch`). Nosso `NHNE_MOUSE_AS_TOUCH=1` nunca chega ao ATL.
   Correção no empacotamento (`runtime/appdir/.../apk_starter/launch.py`):
   ```python
   # trocar o pop+if por: respeitar env já definido
   if app.mouse_as_touch:
       env["ATL_MOUSE_AS_TOUCH"] = "1"
   ```
   (remover a linha `env.pop("ATL_MOUSE_AS_TOUCH", None)`), ou o menu
   semear `settings.json` com `{"apps":{"com.nextgen.nh":{"mouse_as_touch":true}}}`.
2. **WebView forçada:** `launch.py:98` `env["ATL_UGLY_ENABLE_WEBVIEW"]="1"`
   incondicional — WebKitGTK pesado p/ 2 núcleos, só carrega sob demanda.
   Se o login não precisar: `env.setdefault("ATL_UGLY_ENABLE_WEBVIEW","1")`
   e exportarmos `0` no run-game.sh. Testar login antes de desligar.

## Reteste do Yuri (fish, curto) — o que só ele confirma

```fish
# abrir 2x seguidas: a 2a NAO pode mostrar "Preparing the Android runtime"
time ./NinjaHeroesNewEra-Linux-x86_64.AppImage
du -sh ~/.cache/io.github.Jimbambuli.ApkStarter/art
ls ~/.cache/io.github.Jimbambuli.ApkStarter/art/x86_64 | grep -c mount  # esperado: 0
```

Checklist: 1) 2ª abertura bem mais rápida? 2) login/diálogo aparece com
Direct EGL (se sumir: `NHNE_DIRECT_EGL=0` e avisar)? 3) fluidez em batalha
vs 0.2.0, mesma resolução; se ainda lento, testar 1024×576 no menu —
se não melhorar, é CPU/tradução (teto), não GPU. 4) áudio sem picote.
