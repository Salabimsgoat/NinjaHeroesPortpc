# Overlays F1/F2 dentro do jogo (frente E, v3 0.3.0)

Pedido do Yuri: *"adcionar overlay de fps tbm monitor que ativa na tecla f1
e um overlay de config que abre no f2"* — dentro da janela do jogo,
fullscreen inclusive, sem arriscar o jogo que já roda liso.

## O que foi implementado (só `runtime/shim/`)

Tudo no **mesmo `.so` do shim EGL565** que já vai por `LD_PRELOAD`
(`nhne-egl565.c` inclui `nhne-overlay.c` no fim; fonte bitmap gerada da
DejaVuSans do menu em `nhne-font.h`). Nenhum processo/janela nova, nenhum
patch no ATL, nada de Vulkan — GLES2 puro, preto/roxo do menu.

- **F1 — monitor**: FPS real (contagem de `eglSwapBuffers` do jogo),
  frame time médio/pior da janela de 0,5 s, resolução real da superfície
  (`eglQuerySurface`), CPU do processo (`/proc/self/stat`, % de 1 núcleo),
  RAM (`VmRSS`) e renderer (`glGetString`). **GPU só aparece se o kernel
  deixar ler sem root** (`gpu_busy_percent`, amdgpu); na HD 3000/i915 não
  deixa, então a linha não existe — sem número fingido.
- **F2 — configurações**: resolução da janela, tela cheia/janela, limite
  de FPS, volume e os 8 controles (Enter captura a tecla nova). Navegação
  ↑↓ ←→/Enter/Esc **e clique do mouse**. Lê/grava o **mesmo `config.ini`
  do menu** (`NHNE_CONFIG`, que o menu já passa; escrita atômica,
  preservando chaves que não são do overlay, ex. `apk_path`).
  - **Ao vivo**: limite de FPS (pacing no swap p/ limites ≤50, ex. 30;
    60 = vsync puro, sem pacing p/ não arriscar cair p/ 30) e volume
    (melhor esforço via `pactl` no sink-input do processo; se não der,
    fica salvo — a tela avisa "ao vivo se der").
  - **Próxima abertura** (avisado na tela, por linha): resolução, tela
    cheia e controles.
- **Input**: fechado, zero roubo — tudo é repassado intacto, exceto F1/F2
  (que o jogo não usa). F2 aberto, teclas/cliques são do overlay e não
  chegam ao jogo; ao abrir, releases sintéticos soltam no jogo o que
  estava apertado (nada fica preso). Segurar ↑↓←→ repete a navegação.

## Como funciona (caminhos verificados, não chute)

- **Desenho**: `libandroid.so` (ATL) chama `eglSwapBuffers` via PLT a cada
  quadro do GLSurfaceView — interceptado no shim; desenha antes do swap
  real no framebuffer do jogo (funciona fullscreen e com
  `ATL_DIRECT_EGL=1`, é a superfície do jogo), salvando/restaurando todo o
  estado GL que toca (programa, buffers, textura, viewport, blend,
  depth/stencil/scissor/cull, color mask, attribs 0–2 com ponteiros).
  GTK/WebKit usam epoxy/dlsym e **não** passam pelo hook. Só a superfície
  principal grande (≥640×360) é tratada; outras passam intactas.
  Funções GL resolvidas via `eglGetProcAddress` (fallback `dlopen`
  libGLESv2/libGL) — o shim não ganha dependência nova.
- **Teclas Wayland** (caminho do Yuri, Niri): `libgtk-4` embutido chama
  `wl_proxy_add_listener` via PLT — o shim embrulha **só** os listeners
  `wl_keyboard`/`wl_pointer` (identificados pelo nome da interface) e
  observa/consome conforme acima. Sem evdev (permissão), sem janela
  overlay separada (Wayland/Niri não deixaria focar direito), sem patch
  no ATL.
- **Teclas X11** (backend x11): fallback por polling `XQueryKeymap` numa
  **thread própria** (roundtrip nunca trava o render).
- Alternativas descartadas: janela overlay separada (foco/layer no Niri),
  evdev (permissão de grupo `input`), patch no ATL/dex (binário, risco),
  MangoHud (dependência externa, config própria, sem F2 nosso).

## Segurança (regra: nada arriscado no caminho do jogo)

- Nasce **escondido**; `NHNE_OVERLAY=0` desliga tudo (passthrough puro,
  shim 565 continua).
- Qualquer falha (símbolo GL ausente, shader/erro GL, config ilegível)
  **desliga o overlay pelo resto da sessão em silêncio** e o jogo segue
  igual à 0.2.0 (log: `[nhne] overlay desligado/indisponível...`).
- Fechado, custo por quadro = `clock_gettime` + contadores (p/ o FPS ser
  real ao abrir). Medido na VM: fechado 44,0 fps × baseline 40,3 fps
  (ruído do llvmpipe; sem custo mensurável). Desenho visível: ~0,6 ms de
  CPU/quadro na VM (llvmpipe); na HD 3000 é GPU, fração disso.
- Diagnóstico: `NHNE_OVERLAY_FORCE=1|2|3` força monitor/config/ambos;
  `NHNE_OVERLAY_SHOT=/caminho.ppm` grava screenshot do quadro com overlay;
  `NHNE_OVERLAY_DEBUG=1` loga o custo médio do desenho.

## Prova (VM) e o que só o Niri dele confirma

Harness reproduzível em `runtime/shim/test/run-test.sh` (Xvfb + llvmpipe,
"jogo" falso com cena colorida + stub EGL, teclas injetadas):
F1+F2 desenhados sobre a cena (`test/shot-both.png`, FPS/CPU/RAM/renderer
reais), navegação + mudança de FPS/volume/captura de controle gravadas no
`config.ini` preservando `apk_path` (`test/shot-keys.png`; resultado:
`fps_limit=30 volume=85 controle_toque_centro=X`), fechado sem custo
mensurável, `NHNE_OVERLAY=0` passthrough.

**Não provado na VM**: o jogo real — a VM atual não tem `libEGL.so.1` do
host (`android-translation-layer: error while loading shared libraries:
libEGL.so.1`), então nem o contorno documentado em `runtime/RUNTIME.md`
sobe aqui nesta sessão. Só o reteste do Yuri confirma: F1/F2 no
Niri/Wayland + crocus/HD 3000 fullscreen 1366×768, consumo de F1/F2 sem
efeito no jogo, volume ao vivo via PipeWire dele, e FPS real em jogo.
Se algo falhar lá, `NHNE_OVERLAY=0` volta ao comportamento 0.2.0 e o log
(`~/.cache/.../nhne-game.log`, linhas `[nhne] overlay...`) diz onde parou.

## Patches pendentes de integração (fora do meu escopo de edição)

1. **Build do shim** (obrigatório p/ entrar no AppImage):
   `make -C runtime/shim install` — compila e copia p/
   `runtime/appdir/usr/lib/nhne/libnhne-egl565.so` (hoje lá está o .so
   antigo, só com o 565). Fonte nova já entra no pacote sozinha
   (`build-appimage-v2.sh` copia `runtime/shim/` inteiro).
2. **Menu — conflito F1** (`menu/src/main.c:191`): o padrão de "Menu do
   jogo" é `F1`, que agora é o monitor. Trocar o padrão p/ `F3`:
   ```c
   const char *d[N_CONTROLS]={"Space","W","S","A","D","Return","Escape","F3"};
   ```
   (só afeta instalação nova; quem já salvou F1 troca no F2/menu).
3. **Menu — documentar** (tela Controles, `draw_controls`, após a linha
   do mouse; e/ou Configurações): adicionar
   ```c
   draw_text(64,y+72,"Dentro do jogo: F1 = monitor de FPS, F2 = configurações (mesmo config.ini).",16,0,C_MUTED);
   ```
   E corrigir a nota honesta de FPS/volume em `draw_config` (agora o
   runtime aplica: limite ≤50 e volume ao vivo via overlay).
4. **run-game.sh** (opcional, só documentação no cabeçalho):
   ```
   #   NHNE_OVERLAY=0          desliga os overlays F1/F2 (monitor/config)
   #   NHNE_OVERLAY_FORCE=1|2|3  força overlay visível (diagnóstico)
   ```
   Nenhuma mudança funcional: o menu já passa `NHNE_CONFIG/NHNE_FPS_LIMIT/
   NHNE_VOLUME` e o shim já vai no `LD_PRELOAD`.
5. **docs/USO.md**: seção curta "Dentro do jogo: F1 monitor, F2
   configurações (↑↓←→/Enter ou clique; resolução/tela cheia/controles
   valem na próxima abertura)".

## Limitações honestas

- Sem % de GPU na HD 3000 (kernel não expõe sem root) — linha ausente.
- Volume ao vivo depende de `pactl` + sink-input do processo existir
  (PipeWire-Pulse); sem isso, só salva. Não testado no áudio real do ATL.
- Controles/resolução/fullscreen não aplicam ao vivo (superfície do ATL
  não redimensiona por fora com segurança) — avisado na tela do F2.
- Mouse no F2 assume coordenadas da janela = área do jogo (exato em
  fullscreen; em janela com decoração pode deslocar pelo título — teclado
  sempre funciona).
- Repetição de tecla do overlay é própria (400 ms + 90 ms); a do sistema
  não chega porque o press é consumido com o F2 aberto.
