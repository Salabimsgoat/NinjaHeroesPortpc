# Ninja Heroes New Era v2 — Performance / "rodar bem" (Frente 3/3)

Data: 2026-12-22 · Hardware-alvo: i5-2450M (2 núcleos/4 threads, sem AVX2),
HD Graphics 3000 (Mesa crocus, GLES 2.0/3.0, **sem Vulkan**), 8 GB,
CachyOS/Niri (Wayland), 1366×768@60.
Jogo: Cocos2d-x 2.2.6 + Cocos2d-JS/SpiderMonkey v22, GLES2, áudio JNI
MediaPlayer/SoundPool, login Facebook, `patch.kageherostudio.com`.
Rota: ATL (APK Starter 0.9.6) + Digitalis/Berberis traduzindo ARM64.
Perfil aplicável: `config/perfil-hd3000.ini` (nesta frente).

> **Veredito em uma frase:** o log do Yuri **não é boot confirmado** — o jogo
> morreu antes do primeiro frame, na escolha da config EGL
> (`No config chosen` → `System.exit 10`). Tuning nenhum conserta isso;
> a correção é da frente runtime. O que esta frente entrega é: leitura
> honesta do log, os ajustes seguros p/ aplicar já, os experimentos A/B
> p/ testar com o Yuri e o que **não** mexer.

---

## 1. Análise do log real do Yuri (`~/workspace/user/files/ninja-log.txt`)

5600 linhas, 560 KB. Janela total com timestamp: **10:50:42.092 →
10:50:48.337 (~6,2 s)**. Dois processos: `android-translation-layer`
(pid 29654, o jogo) e `apk-starter` (pid 29637, o pai/launcher).

### 1.1 Ruído × sinal (contagem real)

| Categoria | Linhas | % | Leitura |
|---|---:|---:|---|
| `apkenv_reloc_library with packed reloc` | 4431 | 79,1% | Ruído de debug do bionic_translation relocando libs. Não é erro. |
| `Gtk-WARNING … Theme parser error: libadwaita.css … Unknown @ rule` | 483 (=161×3) | 8,6% | Ruído: CSS libadwaita mais novo que o parser GTK do bundle. 3 parses (2 no processo do jogo, 1 no pai ao final), ~40 ms cada pelos timestamps. |
| Linhas em branco / separadores `\0` | ~486 | 8,7% | Formatação do log Android. |
| **Sinal de verdade** | **~200** | **~3,6%** | É só isso que importa — detalhado abaixo. |

Custo do ruído: não é CPU de jogo (acontece no startup), é **I/O e
legibilidade** — 560 KB por tentativa, terminal renderizando flood num
Sandy Bridge, e o erro real enterrado na linha 5269 de 5600. Silenciar
isso é o ajuste nº 1 (§3).

### 1.2 Linha do tempo (o que de fato aconteceu)

1. **10:50:42.092–42.132** — 161 warnings de tema Gtk (processo do jogo).
   A janela GTK do ATL está subindo.
2. **Linhas 323–336** — `DexFile … boot class path but is not in a known
   location` (10 jars do ART) e bionic_linker carregando
   `libberberis_arm64.so` + `libc++.so` ("not a prelinked library").
   Ruído conhecido de ART host; não é falha.
3. **Linhas 337–4330** — 3989 linhas de `apkenv_reloc` em dois blocos,
   interrompidos por 9× `symbol may need to be wrapped: pthread_*`
   (2442–2446, 4331–4334). É a relocação das libs nativas do runtime.
4. **Linha 4335 — `JVM launched successfully`.** ART subiu. ✅
5. **4336** — `I/wolfssljni: Unable to set FIPS callback without wolfCrypt
   FIPS code`. Informativo: wolfSSL sem modo FIPS. Não bloqueia TLS
   (ver item 11: o Facebook respondeu HTTPS).
6. **4337–4366** — `SystemProperties` devolvendo `unknown` p/ tudo
   (`ro.product.model`, `ro.build.fingerprint`, abilist…). O jogo/SDKs
   enxergam um aparelho genérico. Relevante p/ Facebook/AppsFlyer, não
   p/ performance.
7. **4366–4368** — `native bridge: …/libberberis_arm64.so runs arm64 code`
   e **`I/berberis: Initialized Berberis (aarch64)`**. ✅ A tradução
   ARM64 inicializou. Antes, 4367: `Failed to bind-mount ./cpuinfo as
   /proc/cpuinfo: Operation not permitted` — o app pode enxergar o
   cpuinfo x86 do host; não foi fatal aqui, anotar se algum SDK
   detectar arquitetura errada depois.
8. **4373–4439** — proxies do Berberis (`libberberis_proxy_libc/libm`),
   mais `pthread_join` p/ wrap. **4441–4761** — segundo parse de tema
   Gtk (161 warnings, 10:50:42.991–43.033): criação da janela do app.
9. **4762–4787 — dex2oat compilando o jogo:**
   `Compiling dex file: …/apps/com.nextgen.nh.apk` →
   **`dex2oat took 3.396s (9.222s cpu) (threads: 4)`**.
   É **mais da metade do tempo total** da tentativa. Cache em
   `~/.cache/io.github.Jimbambuli.ApkStarter/art/x86_64/…` — ou seja,
   custo de **primeira vez** (ou pós-update do APK Starter); a doc do
   projeto confirma: compila na instalação, cache apagável e refeito.
   `Unexpected register location` ×12 e `ClassLoaderContext classpath
   size mismatch` são ruído do compilador ART, não falha.
10. **4788–4800** — MultiDex, providers do Facebook carregados
    (`FacebookContentProvider`, `FacebookInitProvider`), PackageParser,
    e **`ActivityIntentInfo{… com.nextgen.nh/com.tips.learning.colors.MyGame}`**:
    a activity principal do jogo foi resolvida e lançada. ✅
11. **4801–5187** — proxies gráficos do Berberis carregando
    (`libnativewindow`, `libEGL`, `libGLESv2`) com mais `apkenv_reloc`
    entre eles; 3× `STRAWTOGRASP: GetFieldID(… delegate,
    Ljava/net/SocketImpl;) returning NULL` — stub do ATL devolvendo
    null p/ interno de socket Java. Não foi fatal (rede funcionou,
    item 13), mas é candidato a quebrar algum caminho de rede Java
    depois. O código nativo do jogo **não** aparece nominalmente no
    log (zero ocorrências de `cocos`/`libcocos2djs`): não dá p/ afirmar
    que a `.so` do jogo chegou a executar `JNI_OnLoad`/`nativeInit`.
12. **5189/5191 — 10:50:47.187** — Gdk sondando Vulkan e falhando:
    `Failed to detect any valid GPUs` / `VK_ERROR_INITIALIZATION_FAILED`.
    Esperado na HD 3000 (sem Vulkan); o GTK 4.15+ tenta o renderer
    Vulkan por padrão no Wayland e cai p/ GL. Custa uma sondagem e
    suja o log; **não é a causa da morte** (a morte é o item 14), mas
    desligar a sondagem é grátis (§3).
13. **5192–5263** — ciclo de vida Android rodando:
    `onCreate → onContentChanged → onStart → onPostCreate → onResume →
    onWindowFocusChanged (hasFocus: true)`. AppsFlyer inicializou,
    `Google Play services is missing` ×5 (esperado sem microG — AdMob/
    GAID inertes), `Couldn't find any tzdata file!` (fuso/hora do jogo
    podem vir errados; menor), e **Facebook respondeu**:
    `E/com.facebook.GraphResponse {HttpStatus: 403, … Application
    request limit reached}` ×2. Ou seja: **rede + TLS do lado Java
    funcionaram** e o SDK do Facebook bateu no limite de requisições
    do app — isso é inicialização de SDK, **não é login**, e nada de
    `patch.kageherostudio.com` aparece no log.
14. **5195–5274 — a morte.** `GLThread starting`, surface perdida/
    aguardando (`mWidth: 0 mHeight: 0`), depois
    `surfaceCreated` + `surfaceView surface acquired` (5264–5265) —
    **a janela/surface existiu e teve foco** — mas o GLThread sai na
    hora:
    ```
    hacky_uncaught_exception_handler: Thread: GLThread 24, Exception:
    java.lang.IllegalArgumentException: No config chosen
        at android.opengl.GLSurfaceView$BaseConfigChooser.chooseConfig
        at android.opengl.GLSurfaceView$EglHelper.start
    I/android-translation-layer: System.exit called, status: 10
    ```
    `No config chosen` = o `eglChooseConfig` devolveu configs, mas
    **nenhuma passou no filtro do `ComponentSizeChooser`** do jogo
    (RGB/alpha exatos + depth/stencil mínimos). No Cocos2d-x 2.x o
    pedido clássico é `setEGLConfigChooser(5,6,5,0,16,8)` (stencil 8
    p/ clipping) ou variantes `8,8,8,8,16,0/8` — qual exatamente este
    jogo pede não está no log; o que falta é a lista de configs que o
    ATL/Mesa expôs. **Nenhum frame foi renderizado**: sem contexto EGL,
    sem `nativeRender`, sem menu, sem login, sem áudio (zero
    ocorrências de `MediaPlayer`/`SoundPool`/`Audio`).
15. **5276–5600 — 10:50:48.102–48.337** — o processo pai
    (`apk-starter:29637`) reparseia o tema (161 warnings) e sonda
    Vulkan de novo, falhando igual. O log para aí, sem linha de saída
    do pai.

### 1.3 Onde o log para — o que isso sugere

- **Janela abriu?** Quase certamente sim, por instantes: houve criação
  de janela GTK, `onWindowFocusChanged hasFocus: true` e
  `surfaceCreated`. Mas **sem conteúdo**: o GL morreu antes do
  primeiro frame, então o Yuri no máximo viu janela preta/vazia
  piscando e fechando em ~1 s (47.187 → 48.102).
- **Travou?** Não. Não há hang nem segfault (zero `SIG*`/`Fatal`):
  exceção Java tratada pelo handler do ATL → `System.exit(10)`,
  processo do jogo encerrado de forma limpa.
- **Ele fechou?** O jogo se fechou sozinho (exit 10). O pai voltou a
  desenhar (parse de tema + sondagem Vulkan às 48.102–48.337) e o log
  simplesmente acaba — captura encerrada ou janela do APK Starter
  fechada por ele depois. Não dá p/ distinguir, e não importa.
- **Boot/login/jogabilidade: NÃO confirmados.** Confirmados: ART,
  Berberis inicializado, dex2oat do APK, activity lançada, rede Java
  até o Facebook. Não confirmados: código nativo do jogo executando,
  qualquer pixel do jogo, áudio, patch server, login.

### 1.4 Sinais p/ vigiar no próximo log

- `pthread_* may need to be wrapped` (10×): o bionic_translation
  avisa que símbolos de thread podem precisar de wrap entre guest/
  host. Não quebrou nada aqui; se aparecer crash estranho de thread
  (GC do SpiderMonkey usa threads), este é um suspeito nomeado.
- `STRAWTOGRASP … SocketImpl delegate NULL` (3×): stub incompleto;
  vigiar se algum login/rede Java falhar sem explicação.
- `Failed to bind-mount ./cpuinfo`: app vendo cpuinfo do host.
- `Couldn't find any tzdata file!`: relógio/fuso dentro do jogo.
- Facebook 403 "Application request limit reached": limite do app
  Facebook, não do runtime — pode voltar na hora do login de verdade.

---

## 2. Gargalos esperados (quando o EGL deixar o jogo abrir)

Ordem provável de impacto neste caminho específico:

1. **CPU de tradução + JS (o gargalo nº 1).** A lógica inteira é
   JavaScript (SpiderMonkey v22) rodando dentro da `.so` ARM64
   traduzida pelo Digitalis. São duas camadas de JIT/interpretação
   sobre 2 núcleos Sandy Bridge sem AVX2: SpiderMonkey compilando JS
   → código ARM64 → Digitalis traduzindo p/ x86_64 (tier "lite"
   single-pass com cache em processo; regiões quentes podem ser
   retransuzidas pelo otimizador "heavy"; o resto cai p/
   interpretador). Consequências práticas:
   - **Warmup/stutter no começo** de cada sessão e ao entrar em tela/
     batalha nova (tradução sob demanda). O cache de tradução do
     Berberis é **em memória, por processo** — não achei env nem doc
     de cache persistente/AOT no Digitalis; cada abertura repaga o
     warmup. Não inventar flag p/ isso.
   - Frame time dominado por CPU, não por GPU: draw calls do
     Cocos2d-x 2.2.6 (batching fraco p/ padrões atuais, muitos nós
     `.ccbi`/armatures CocoStudio) viram chamadas GLES2 através de
     proxies do Berberis — cada `gl*` cruza guest→host.
2. **GPU/fill-rate (secundário, controlável por resolução).** GLES2
   simples, atlas PNG até 2048×2048, 288 plists. A HD 3000 aguenta o
   shader trivial do Cocos; o custo é fill + blending de sprites
   grandes semi-transparentes e upload de textura nas trocas de tela.
   Resolução menor ajuda aqui e no compositor (§4), mas **não**
   conserta gargalo de CPU/JS — se o FPS não subir baixando a
   resolução, é CPU, e aí o teto é o que é.
3. **Startup.** dex2oat 3,4 s (9,2 s de CPU) na primeira vez; depois,
   cache ART + cache de shaders da Mesa amortizam. Manter `HOME`/
   `XDG_CACHE_HOME` estáveis e persistentes no AppImage (nada de
   HOME temporário) é ajuste de performance real.
4. **Áudio.** 171 MP3 via MediaPlayer (música) + SoundPool (efeitos)
   por JNI. Decode MP3 é barato; o risco é **latência/xrun** se o
   backend do ATL (desconhecido até abrir) pedir quantum pequeno do
   PipeWire com a CPU saturada pela tradução. Estabilidade > latência
   neste jogo (RPG por turnos, não é jogo de ritmo).
5. **Memória.** 8 GB p/ ART + tradução + atlas é confortável; vigiar
   RSS no reteste, sem tuning preventivo.

---

## 3. Aplicar já (seguros, sem depender de teste)

Estes vão no perfil (`config/perfil-hd3000.ini`) como padrão:

1. **Silenciar o flood de log no modo normal.** Filtrar na saída do
   launcher as linhas `apkenv_reloc_library` e `Theme parser error`
   (manter modo debug com log cru). Ganho: startup sem 4.900 linhas
   de I/O/terminal, log legível, erro real visível. Na frente runtime,
   o ideal é desligar o print de debug do `apkenv_reloc` no build —
   zero risco funcional. (Não existe env documentada do ATL p/ isso;
   `ANDROID_LOG_TAGS` só filtra o `liblog` Android, não esses dois.)
2. **`GSK_RENDERER=gl` + `GDK_DISABLE=vulkan` no processo do jogo.**
   GTK4 no Wayland tenta Vulkan por padrão; na HD 3000 isso é uma
   sondagem condenada a cada abertura (2× no log do Yuri). `gl` é o
   renderer OpenGL clássico, o recomendado p/ hardware antigo, e
   `GDK_DISABLE=vulkan` impede a sondagem. Só afeta a janela GTK do
   ATL (decoração/UI), não o GLES do jogo. Documentado na doc do GTK.
3. **Resolução padrão 1280×720 em janela** (não fullscreen nativo de
   cara). 921.600 px = **−12% de fill** vs 1366×768, 16:9 exato (o
   jogo é landscape 16:9; 1366×768 é 1,7786, quase). Via `--size`
   do APK Starter / `-w -h` do ATL, que fixa a surface antes da
   activity — importante porque app Android antigo não gosta de
   resize em runtime. Fullscreen nativo continua opção no menu;
   note que fullscreen faz a surface virar 1366×768 e anula a
   economia, e que janela menor **não** ganha direct scanout no Niri
   (scanout direto exige cobrir a saída, sem escala, opaco) — a
   troca é: menos fill do jogo × uma composição do Niri, que neste
   tamanho é barata. Se o gargalo for CPU, tanto faz; se for fill,
   720p ganha.
4. **Não limpar caches; HOME/cache persistentes.** dex2oat e shader
   cache da Mesa são os dois caches que existem de verdade. Launcher
   não deve apagar `~/.cache/.../art` nem usar HOME descartável.
5. **WebView continua stub** (não setar `ATL_UGLY_ENABLE_WEBVIEW`):
   WebKitGTK é pesado p/ 2 núcleos e o jogo só usaria WebView p/
   ads/login web. Se o login Facebook exigir, vira teste (§4), não
   padrão. Idem: não setar `ATL_VALIDATE_CERTS` (a própria doc do
   ATL avisa que adiciona segundos ao startup) nem `JDWP_LISTEN`.

## 4. Testar com o Yuri (A/B, um de cada vez, marcados experimentais)

Na ordem — os dois primeiros também são **diagnóstico do
`No config chosen`**, porque mudam o caminho de surface/EGL:

1. **`ATL_DIRECT_EGL=1`** — troca o padrão `GtkGraphicsOffload` por
   subsurface Wayland direto: a doc do ATL promete **menos CPU e
   menos latência** p/ SurfaceView (é exatamente o nosso caso),
   ao custo de nenhuma View poder desenhar **sobre** a surface
   (overlay de anúncio/login pode sumir). É o candidato a maior
   ganho real de frame pacing. Testar: abre? overlay/login ok?
   fluidez melhor?
2. **`GDK_BACKEND=x11` + `GDK_DEBUG=gl-egl`** (Xwayland) — só como
   diagnóstico: muda a pilha EGL inteira; se o `No config chosen`
   sumir no Xwayland, o problema está no caminho Wayland/offload.
   Não é modo de uso (Xwayland adiciona composição e latência).
3. **1024×576** (−44% de pixels) se 720p ficar abaixo de ~30 FPS
   percebidos; e **1366×768 fullscreen** p/ comparar (direct scanout
   possível). Medir os três na mesma cena.
4. **`mesa_glthread=true`** — crocus é Gallium, então o glthread se
   aplica em princípio (dispatch GL em thread separada). Mas aqui a
   CPU já é o gargalo e são 2 núcleos: pode ajudar (tira trabalho da
   thread do jogo) ou atrapalhar (contenção). Só A/B medido; não é
   padrão. Se ligar, observar crash/instabilidade (histórico de
   bugs com glthread em alguns apps).
5. **`PIPEWIRE_LATENCY=1024/48000`** (~21 ms) **se** houver xrun/
   picote de áudio: quantum maior = mais folga p/ CPU saturada.
   Não baixar latência (256/48000) neste hardware/jogo. Ressalva: só
   funciona se o backend de áudio do ATL falar PipeWire nativo;
   via compat PulseAudio o env pode não chegar — por isso é teste,
   não padrão.
6. **`gamemoderun`** se o Yuri já tiver o GameMode instalado:
   governor `performance` temporário + prioridade de I/O, revertendo
   ao sair. Não exigir instalação nem grupo `gamemode` (renice
   precisa do grupo); é bônus, não requisito.
7. **`GTK_THEME=Adwaita`** só se o flood de tema persistir após o
   filtro de log e incomodar: é variável de debug do GTK e pode
   quebrar visual de app libadwaita; o ATL é GTK4 puro, então o
   risco é baixo, mas o ganho é só cosmético — o filtro do item 3.1
   já resolve.

## 5. Não mexer (e por quê)

- **`vblank_mode=0` / desligar vsync:** em Wayland nativo quem manda
  no ritmo é o compositor (frame callbacks do Niri a 60 Hz); o
  `vblank_mode` é opção drirc da era X11/GLX e tende a não fazer
  nada aqui, e `GDK_DEBUG=no-vsync` a própria doc do GTK avisa:
  repaint imediato a 100% de CPU. Vsync ligado a 60 Hz é o teto
  certo p/ este monitor e poupa CPU/bateria.
- **`MESA_NO_ERROR=1`:** desliga checagem de erro GL (ganho de CPU
  pequeno) ao preço de comportamento indefinido se o jogo/proxy
  fizer chamada inválida — com Cocos de 2014 + proxies traduzidos,
  é pedir crash silencioso. Só reconsiderar depois de estável e
  medido, como experimento isolado. Fica fora do perfil padrão.
- **`MESA_GL_VERSION_OVERRIDE` / `MESA_GLES_VERSION_OVERRIDE` /
  `LIBGL_ALWAYS_SOFTWARE` / `MESA_LOADER_DRIVER_OVERRIDE=iris|zink`:**
  o jogo pede GLES2 e a crocus entrega; forjar versão ou trocar
  driver só quebra. Zink exige Vulkan — não existe na HD 3000.
- **`nice -n -5` / renice negativo:** sem privilégio não aplica
  (`RLIMIT_NICE` padrão é 0); launcher pedindo sudo está fora de
  questão. `ionice` best-effort é inofensivo mas irrelevante depois
  do cache quente — disco não é o gargalo.
- **Governor permanente / `cpupower`:** mexer no sistema do Yuri por
  um jogo, não. GameMode temporário (§4.6) é o limite aceitável.
- **microG p/ "completar" o Play Services:** adiciona processo e
  peso p/ servir AdMob/GAID, que não queremos. `Google Play
  services is missing` é o estado desejado aqui.
- **Flags inventadas de cache/AOT do Digitalis:** não há env
  documentada; o cache de tradução é em processo. Qualquer
  `BERBERIS_*`/`DIGITALIS_*` sem fonte é chute — fora do perfil.
- **`-Xusejit:false` / `-Xnoimage-dex2oat`** (sugeridos no README do
  ATL p/ Apple Silicon): forçam interpretador no ART — direção
  oposta à performance. Só como diagnóstico se AOT quebrar.

## 6. O que é mensurável no reteste (fish, curto)

Sem prometer FPS exato: MangoHud pode não injetar neste caminho
(hook OpenGL/EGL + processo do ATL; se aparecer, ótimo, se não, não
insistir). O que dá p/ medir de verdade:

```fish
# tempo até abrir (comparar 1ª vez × 2ª vez, cache quente)
time ./NinjaHeroesNewEra-Linux-x86_64.AppImage play

# CPU/RAM durante o jogo (outro terminal)
btop
# ou, sem btop:
top -o %CPU

# log limpo da tentativa (p/ mandar pra gente)
./NinjaHeroesNewEra-Linux-x86_64.AppImage play 2>&1 | tee ~/ninja-teste.log
echo $status
```

E o relato dele, que vale mais que número: tempo até a tela do jogo,
fluidez percebida (liso / engasga no começo e melhora / engasga
sempre), áudio sim/não e com picote ou não, e screenshot da tela do
jogo/login. Checklist completo no §7.

## 7. Checklist de reteste do Yuri

1. Abrir o jogo e **cronometrar** até aparecer a tela do jogo (não a
   janela vazia). Repetir uma 2ª vez seguida — a 2ª tem que ser mais
   rápida (cache dex2oat). Anotar os dois tempos.
2. **Screenshot** da primeira tela do jogo que aparecer (menu ou
   login). Se fechar sozinho, screenshot do que der + o log.
3. Ficar 2–3 min na tela inicial/menu e, se der, entrar numa batalha:
   fluidez é lisa, engasga só no começo (warmup da tradução) ou
   engasga sempre? Piora em batalha?
4. **Áudio:** tem música/efeito? Picota, atrasa ou some?
5. Se travar/fechar: rodar pelo terminal com o comando do §6 e
   mandar o `~/ninja-teste.log` + `echo $status`.
6. Dizer a resolução usada (720p padrão) e se testou fullscreen.

## 8. Fontes

- Log real: `~/workspace/user/files/ninja-log.txt` (análise §1, contagens por grep/python).
- APK Starter — uso/CLI/`--size`/cache dex2oat: https://github.com/Jimbambuli/apk-starter/blob/main/docs/USAGE.md
- APK Starter — README (AppImage traz Mesa própria; Digitalis): https://github.com/Jimbambuli/apk-starter
- ATL — envs (`ATL_DIRECT_EGL`, `ATL_FORCE_FULLSCREEN`, `ATL_UGLY_ENABLE_WEBVIEW`, `ATL_VALIDATE_CERTS`, `ANDROID_LOG_TAGS`, `GDK_DEBUG=gl-egl`): https://deepwiki.com/killerdevildog/android_translation_layer/4.1-environment-variables-reference (secundária, gerada do `doc/Envs.md` do ATL — **confirmar no fonte do fork** na frente runtime antes de depender)
- ATL — `-w/-h`, `--sdk-int`, `-Xusejit:false`: https://github.com/killerdevildog/android_translation_layer/blob/HEAD/README.md
- GTK — `GSK_RENDERER`, `GDK_DISABLE=vulkan`, `GDK_DEBUG=no-vsync`, `GTK_THEME` (debug): https://docs.gtk.org/gtk4/running.html
- Mesa — `MESA_NO_ERROR`, cache de shaders: https://docs.mesa3d.org/envvars.html
- Mesa — crocus = Gen4–7 Gallium: https://wiki.archlinux.org/title/Mesa
- `mesa_glthread` em driver Intel/Gallium: https://www.phoronix.com/news/Intel-Lands-i965-Threaded-GL
- PipeWire — `PIPEWIRE_LATENCY`: https://docs.pipewire.org/1.2/page_man_pipewire_1.html
- Niri — direct scanout (fullscreen, sem escala, opaco): https://deepwiki.com/niri-wm/niri/2.3-graphics-and-display-pipeline (secundária)
- GameMode — governor/renice/grupo: https://man.archlinux.org/man/gamemoded.8.en.txt
- Cocos2d-x — `setEGLConfigChooser(5,6,5,0,16,8)` clássico: https://forum.cocosengine.org/t/how-to-use-ccclippingnode/5086
- Histórico do projeto: `VIABILIDADE.md`, `research/RUNTIMES.md`, `analysis/RELATORIO-APK.md`
