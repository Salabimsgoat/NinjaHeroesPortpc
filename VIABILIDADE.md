# Ninja Heroes New Era — Relatório de viabilidade (2026-12-22)

Estado v2 (0.2.0): **AppImage único com menu nativo + runtime embutido; o jogo
renderizou a tela inicial na VM** após corrigir o `No config chosen` que o matava
antes do 1º frame no teste real do Yuri. Boot/login/performance na HD 3000 dele
ainda aguardam reteste. Nada aqui é demo/remake/simulação: a rota é executar o
APK original importado do usuário.

Detalhes: `analysis/RELATORIO-APK.md` (APK) e `research/RUNTIMES.md` (runtimes).

## O que o APK revelou (baixado e analisado de verdade)

Duas cópias de análise (só no workspace, fora do pacote, sem redistribuir):
oficial universal do site (v1.1.1, versionCode 4, 68.856.528 B, sha256
`08775bed…8982`) e bundle Play via APKPure (versionCode 5 + splits arm64).
`classes.dex` e `libcocos2djs.so` arm64 idênticos byte a byte nas duas.

- **Engine: Cocos2d-x 2.2.6 + Cocos2d-JS + SpiderMonkey v22** (não Unity/Cocos
  Creator/libGDX). Lógica em `assets/UI/main.jsc` (bytecode XDR), UI `.ccbi`,
  armatures CocoStudio, atlas plist/PNG, 171 MP3, sem OBB.
- **Única `.so`: `libcocos2djs.so`** — arm64-v8a (15,9 MB) e armeabi-v7a
  (13,2 MB), tudo estático (libcurl, OpenSSL, libwebsockets, Chipmunk).
  `DT_NEEDED` só libs do sistema Android (GLESv2, log, z, dl, stdc++, m, c).
- **OpenGL ES 2.0** obrigatório (`glEsVersion=0x20000`) → confortável na
  HD Graphics 3000 via OpenGL desktop/Mesa crocus, sem Vulkan.
- **Áudio**: sem OpenSL/AAudio/FMOD/Wwise — CocosDenshion via JNI p/
  MediaPlayer + SoundPool. Runtime precisa prover essas APIs Java.
- **Manifest**: minSdk 15, target/compile 32, landscape, activity principal
  `com.tips.learning.colors.MyGame`, 0 services, 17 permissões.
- **Rede/auth originais (só identificados, nada contornado)**: patch em
  `patch.kageherostudio.com`, host `kageherostudio.com`, HTTP (libcurl) +
  WebSocket; login **Facebook**; progresso é do servidor. Sem servidor/login
  originais respondendo, o cliente não joga — isso é limitação declarada,
  não algo a simular ou recriar.
- **Ads/IAP/analytics**: AdMob + Pokkt, Play Billing 5.0.0, AppsFlyer,
  GA legado, TalkingData, FB AppEvents. No desktop essas SDKs podem falhar
  ou ficar inertes conforme o runtime; compra/anúncio não são prometidos.

## Estratégia escolhida

Ordem do Yuri: port nativo (sem fonte autorizado = inviável; e a lógica é
bytecode SpiderMonkey v22, incompatível com motores atuais) → **camada de
compatibilidade** → tradução ARM → runtime mínimo; evitar emulador completo.

**Rota primária: APK Starter (fork do Android Translation Layer) + Digitalis.**
ATL (GPL-3.0-or-later) roda ART + APIs `android.*` reimplementadas sobre
GTK4/EGL, sem binder/root/container; o Digitalis (Apache-2.0, backend
ARM64→x86_64 aberto pro Berberis) traduz a `libcocos2djs.so` arm64 — sem
binário proprietário, embutível legalmente com notices. GLES direto no host
combina com a HD 3000. Riscos: projeto novo (0.9.6, dez/2026, "vibe coded"
declarado), cobertura de API incompleta (MediaPlayer/SoundPool/Facebook/
AdMob podem faltar), Mesa embutida pode brigar com a crocus (lição do
NexaObs: forçar pilha gráfica do host no build próprio).

**Plano B: Waydroid + libndk instalado pelo próprio usuário** (nunca
embutido/redistribuído; libhoudini expirou em 31/08/2026). Mais maduro e o
CachyOS já traz binder, mas não é AppImage self-contained (serviço root +
imagem Android). Nosso AppImage vira launcher/importador guiado p/ ele.

Descartados com justificativa em `research/RUNTIMES.md`: apklayer (AGPL,
x86_64 experimental, pesado p/ Sandy Bridge), ACL/Shiraz (imaturos),
Android Emulator/Genymotion (proprietários/pesados, sem Vulkan na HD 3000),
Bliss/Android-x86 (outro SO), Anbox (arquivado), QEMU+Bionic, FEX/Box64
(direção errada), libhybris, Cassowary.

## O que já funciona (testado na VM)

`packaging/NinjaHeroesNewEra-Linux-x86_64.AppImage` (935 KB, sha256
`203dff70…a480`, **zero APK dentro** — trava no build) com launcher Python
stdlib (`launcher/`, módulos runtime/render/audio/input/network/platform
separados; Windows = stub honesto):

- `import` do APK oficial real: validado (parser AXML próprio) —
  `com.nextgen.nh` 1.1.1 code 4, ABIs arm64+v7a, sha256 confere; arquivo
  inválido e pacote errado recusados com exit 1.
- `doctor`, `credits`, `config` (resolução default 1366x768, FPS, volume,
  mapeamento teclado/mouse→toque, tudo persistido e validado), single-instance
  com PID, logs com timestamp, GUI tkinter.
- `play` detecta runtime real (apk-starter → waydroid → ATL → apklayer) e
  lança de verdade (`apk-starter --size <resolução> <apk importado>`);
  sem runtime, erro claro pt-BR exit 1 — nunca simula o jogo.

## Spike do runtime (VM, 2026-12-22) — onde parou

Baixado o APK Starter 0.9.6 x86_64 oficial (212 MB, em `spike/`, fora do
nosso pacote) e tentado o boot do APK oficial sob Xvfb/llvmpipe:
ele reconheceu o jogo, avisou "código só p/ ARM: roda traduzido" e preparou
o runtime — mas o binário ATL morreu nas libs velhas da VM
(`MOUNT_2_40 not found` no libmount do host; removendo libs embutidas,
cascata `libgcrypt`/`vaMapBuffer2`). A VM é Ubuntu glibc 2.39; o CachyOS
(rolling) tem libs atuais, então esse bloqueio específico **não** deve se
repetir lá — mas só o teste na máquina do Yuri confirma. Sem screenshot de
janela do jogo: ele não chegou a abrir aqui. Logs em `spike/boot*.log`.
Baseline: sem instruções AVX2/YMM no binário principal do ATL (bom sinal
p/ i5-2450M, não é prova p/ todas as libs).

## Limitações honestas

- Boot/login/batalha **não confirmados** em lugar nenhum ainda; performance
  na HD 3000 só o reteste do Yuri diz.
- Facebook Login, AdMob/Pokkt e Play Billing dependem de APIs que o ATL pode
  não prover; servidor original precisa estar no ar.
- Resolução é aplicada via `--size` do runtime; FPS/volume/mapeamento são
  persistidos e aplicados conforme suporte do runtime (injeção de toque
  depende dele) — não declarar além disso.
- Distribuição pública só com autorização da Kageherostudio; créditos em
  `docs/CREDITOS.md`.

## v2 — 0.2.0 (2026-12-22, após o teste real do Yuri)

O teste dele revelou duas coisas: (1) o importador v1 dependia do
Python/tkinter do host e deu erro na máquina dele — falha nossa;
(2) o ApkStarter subiu, traduziu a lib, mas o jogo **morreu antes do
1º frame** com `No config chosen` no GLSurfaceView (o Cocos2d-x pede
EGL RGB565 exato `5,6,5,0,16,8`; Mesa moderno só oferece 8888/8880).
Análise completa do log em `research/V2-PERF.md`.

Correções e entrega v2 (`packaging/NinjaHeroesNewEra-Linux-x86_64.AppImage`,
~204 MB, **sem APK do jogo dentro** — trava no build):

- **Menu nativo C/SDL2** preto/roxo pt-BR (JOGAR verde, IMPORTAR APK
  com validação real em C, CONFIGURAÇÕES 1280×720 padrão/1366×768
  monitor, CONTROLES, DIAGNÓSTICO que reconhece o `No config chosen`,
  CRÉDITOS), zero Python do host, single-instance com PID.
- **Runtime ATL+Digitalis embutido** (conteúdo do APK Starter 0.9.6
  oficial podado, GPL-3.0-or-later/Apache-2.0 com notices e oferta de
  fonte em `runtime/licenses/SOURCE-OFFER.md`); pilha gráfica é a do
  host (nenhum Mesa/GL/EGL/Vulkan embutido).
- **Shim EGL RGB565→888** (`runtime/shim/nhne-egl565.c`, fonte GPL):
  reescreve o pedido 5/6/5 p/ 8/8/8 e reporta 5/6/5 ao chooser.
  Provado: sem shim reproduz o erro do Yuri (exit 10); com shim o
  jogo criou surface/contexto ES2 e **renderizou a tela inicial na
  VM** (X11/llvmpipe, com contorno só-de-teste p/ libs velhas da VM;
  sem contorno para em `MOUNT_2_40 not found`, bloqueio só da VM).
- Perfil HD 3000: `GSK_RENDERER=gl`, `GDK_DISABLE=vulkan`, tema GTK
  controlado (flood libadwaita 483→0), log filtrado no terminal e
  completo em arquivo, caches dex2oat/shader preservados.
- Limitações: login Facebook/servidor original precisam estar no ar;
  FPS/volume/controles salvos e passados ao runtime, aplicação
  interna depende dele; performance/áudio na HD 3000 só o reteste diz.

## Próximo passo (Yuri, CachyOS, fish) — um comando

```fish
chmod +x NinjaHeroesNewEra-Linux-x86_64.AppImage
./NinjaHeroesNewEra-Linux-x86_64.AppImage
echo $status
```

No menu: IMPORTAR APK → `NinjaHeroesNewEraRelease.apk` → JOGAR.
Mandar de volta: screenshot do que abrir (menu do jogo/login) ou,
se fechar, o arquivo
`~/.local/state/ninja-heroes-new-era/logs/ultimo-jogo.log`.

## v3 0.3.0 (2026-12-22) — jogo completo confirmado pelo Yuri

Yuri testou a 0.2.0: jogo completo e liso na HD 3000 (spinner era o
patch baixando; servidor/login OK). A 0.3.0 foca AppImage/menu, sem
otimização arriscada no caminho do jogo:
- Padrão instalação nova: tela cheia na resolução nativa do monitor
  detectada (1366x768 dele, sem borda); config antiga preservada,
  fullscreen antigo 1280x720 abre na resolução do monitor. Opção
  "Janela sem borda" (ATL_DISABLE_WINDOW_DECORATIONS=1).
- Overlays dentro do jogo: F1 monitor (FPS real por swaps, frame
  time, CPU/RAM; sem %GPU fingida), F2 configurações no mesmo
  config.ini (FPS/volume ao vivo; resolução/tela cheia/controles na
  próxima abertura, avisado na tela). NHNE_OVERLAY=0 desliga.
- Abertura rápida: symlink estável ~/.cache/nhne-runtime-root evita
  recompilar dex2oat do runtime a cada abertura (mount aleatório
  mudava o nome dos .oat) + limpeza de órfãos; log filtrado.
- Dados/patch/login persistem em
  ~/.local/share/io.github.Jimbambuli.ApkStarter/data/com.nextgen.nh/
  (ver research/DADOS-PATCH.md); Diagnóstico mostra pasta+tamanho.
- Direct EGL continua DESLIGADO por padrão (caminho 0.2.0 que roda
  perfeito); NHNE_DIRECT_EGL=1 liga por conta e risco.

## v4 0.4.0 (2026-12-22) — fullscreen-only, F1 clean, sem entrada no menu

Pedido do Yuri após confirmar o jogo completo/liso na 0.3.0:
- **Modo janela removido**: menu e overlay F2 sem janela/borderless/
  resolução manual. Jogo sempre em tela cheia na resolução nativa
  detectada do monitor (1366x768 dele); config antiga (ex.
  1280x720+fullscreen=0+borderless=1) é migrada e regravada
  (fullscreen=1, width/height=nativa, sem chave borderless) tanto
  pelo menu quanto pelo save do overlay. Menu continua janela.
- **F1 clean**: só FPS grande (contagem real de swaps) + frame time
  pequeno; CPU/RAM/GPU/resolução saíram. F2 mantém FPS/volume ao
  vivo e controles p/ próxima abertura. Falha de overlay continua
  desligando o overlay sem derrubar o jogo (NHNE_OVERLAY=0 idem).
- **Fora do menu do Niri/Noctalia**: a entrada vinha do apk-starter,
  que escreve a `.desktop` em `APK_STARTER_MENU_DIR` ao instalar o
  APK (1ª abertura). Agora esse diretório é uma pasta privada
  (`~/.local/state/ninja-heroes-new-era/menu-entries`), fora do
  caminho de busca XDG — import/JOGAR/1ª abertura não criam entrada
  nenhuma (nem Ninja Heroes, nem ApkStarter; sem portal
  DynamicLauncher). Entrada só pelo botão explícito em
  Configurações / `--menu-entry add|remove|status`, desligado por
  padrão; remover apaga entradas ninja/apkstarter + ícones e roda
  update-desktop-database. Limpeza manual em `docs/USO.md`/README.
- **Do zero**: sem dados da 0.3.0, importar o APK → JOGAR baixa o
  patch e loga igual à 0.3.0 (runtime/shim/pilha do host intactos).
