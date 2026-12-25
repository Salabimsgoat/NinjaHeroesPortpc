# Ninja Heroes New Era 0.5.0 Stable — Native (Linux + Windows)

Port nativo de verdade: motor cocos2d-x 2.2.6 + SpiderMonkey v22
(XDR 141) rodando os scripts/assets do **seu** APK. Sem emulador
Android, sem tradução ARM. Nenhum arquivo do jogo vem nos pacotes —
o launcher importa o seu APK (`com.nextgen.nh`) e o jogo baixa o
patch oficial 1.1.1 → 2.6.4 do CDN do próprio jogo, como no Android.

## Downloads
- **Linux**: `NinjaHeroesNewEra-0.5.0-Stable-Native-x86_64.AppImage`
  Rode, importe seu APK, JOGAR. Tela cheia na resolução do monitor
  (detector de resolução), sem entrada automática no menu.
- **Windows**: `NinjaHeroesNewEra-0.5.0-Stable-Native-windows.zip`
  Extraia tudo numa pasta e abra `NinjaHeroesNewEra-Launcher.exe`.
- **Fontes**: `NinjaHeroesNewEra-0.5.0-Stable-Native-source.tar.gz`
- Hashes em `SHA256SUMS.txt`.

## Correções desta versão (reteste do Yuri)
- **Linux: launcher fechava com erro 127 (libapparmor.so.1)** — o
  SDL2 embutido arrastava libpulse→libapparmor, inexistente no
  CachyOS/Arch. Agora o launcher usa SDL2 estático mínimo (só
  vídeo X11/XWayland, sem PulseAudio/Wayland/libdecor/libXss);
  do host só vêm glibc, libstdc++, GL do driver e ALSA. Cliente
  X11 viaja no AppImage. Trava no build impede a regressão.
- **Windows: login não clicava / resolução bugada** — DPI
  per-monitor v2, frame sincronizado com o client real
  (WM_SIZE/WM_DPICHANGED/WM_GETMINMAXINFO), clique sem gate de
  viewport (igual ao Linux), foco/foreground garantidos e launcher
  minimizando ao jogar.
- **Detector de resolução** nos dois sistemas: detecta o monitor
  (EnumDisplaySettings/XRandR), design 1280×720 com escala uniforme
  sem distorção em qualquer resolução (1366×768, 1920×1080, 4:3…).
- **Linux: tela preta na HD 3000/Niri** — AppImage não embute mais a
  pilha gráfica do host (libgbm/wayland/decor/libstdc++…), launcher
  via XWayland no Wayland, splash roxo com barra durante o patch,
  fullscreen EWMH sem XRandR/override-redirect, fallback de
  FBConfig e log em arquivo — nunca preto mudo.
- **Dados corrompidos por CRLF**: `A1` (versão do patch) acumulava
  `\r` a cada boot no Windows e quebrava a checagem de patch;
  leitura/gravação corrigidas e valor antigo se auto-cura.
- **Patch não estoura mais memória**: extração do zip de 281 MB
  em streaming (antes carregava tudo na RAM e crashava no
  processo 32-bit).
- **Mouse preso no Linux** (fullscreen X11): cursor não é mais
  capturado/recentrado; clique chega onde você clica.
- Base da integração anterior: crash do campo de texto do login,
  crash do curl após checkClientVersion, patch Windows via WinHTTP
  (TLS do sistema), WebSocket atrás de proxy, áudio/F1/ESC/foco.

## Provado (VM Xvfb 1366×768 + Wine, servidor oficial)
Launcher → importar APK → patch oficial → login clicável
(digitar/máscara) → conta → Server → PLAY → batalha, nos dois
sistemas, com screenshots de cada marco. Windows real e
HD 3000/Niri: reteste do Yuri é o juiz final.

A 0.4.0 (Linux, tradução ARM) continua intacta como versão anterior.

## Correção Windows — caía direto no server sem conta / spinner infinito
- Sessão salva herdada da experimental (mesma pasta de dados) fazia o
  jogo pular o login e travar no PLAY. Agora: na primeira abertura
  desta versão a sessão antiga é quarentenada (sem apagar) e abre no
  login; sessão inválida/adulterada é descartada antes do jogo.
- Sem spinner infinito: timeout de conexão do WebSocket (20 s) e
  watchdog com tela de recuperação (**Limpar login e voltar** /
  **Tentar de novo**) se o server não responder.
- Launcher: **CONFIGURACOES > Trocar conta / limpar login** apaga só
  o login salvo (patch/assets ficam).
- Reimportar o APK reaplica o patch corretamente; manifesto
  PerMonitorV2, ícone/VERSIONINFO e janela do launcher limitada à
  área útil da tela.
- Provado em Wine/Xvfb com cliques reais (dados limpos, sessão
  herdada e sessão adulterada até a batalha). Windows real: reteste
  do Yuri é o juiz — Wine não prova o hardware dele.

## Correção Windows — "OpenGL 1.5 or higher / atualize seus drivers"
- No Windows 11 sem driver OpenGL da Intel (HD 3000 cai no genérico
    Microsoft 1.1), o jogo abortava pedindo OpenGL 1.5+.
- Agora o launcher testa o OpenGL do sistema antes de abrir: se for
    < 2.0 ou genérico, ativa sozinho o fallback Mesa llvmpipe
    (pasta `mesa/`, software, licenças em
    `mesa/THIRD-PARTY-NOTICES.txt`) só pra este jogo. Com driver bom,
    usa o OpenGL do sistema e o fallback fica desligado.
- Zip maior (+~18 MB) por causa do Mesa. Linux/AppImage intacto.

## Correção Windows — sem "EXPERIMENTAL", trava de abertura e texturas/viewport
- O exe do jogo no zip agora se chama
  `NinjaHeroesNewEra-0.5.0-Stable-Native.exe` (sem EXPERIMENTAL) e o
  `README-EXPERIMENTAL.txt` saiu do pacote.
- **Abra pelo `NinjaHeroesNewEra-Launcher.exe`.** Se abrir o exe do
  jogo direto, ele não cai mais no erro de OpenGL: ele relança o
  launcher da mesma pasta sozinho (e, se não achar o launcher, mostra
  o aviso "Abra pelo NinjaHeroesNewEra-Launcher.exe"). Quem prepara
  import do APK e o fallback OpenGL Mesa é o launcher.
- **Texturas/viewport da vila**: a design resolution do Windows era
  1280×720, mas o jogo foi desenhado em 1136×640 — a vila ocupava só
  ~83% da altura (faixa preta embaixo, ícones cortados na direita,
  balões vazios). Agora o Windows usa 1136×640 (FixedHeight, escala
  uniforme): mapa, chat e ícones preenchem a tela sem distorcer.
  Linux/AppImage intacto.
- Fallback Mesa mais robusto: um `opengl32.dll` antigo solto na pasta
  (sem marcador nosso) não bloqueia mais o fallback em silêncio —
  ele é guardado como `opengl32.dll.bak-nh` e o Mesa é ativado.
- Provado em Wine/Xvfb: abertura direta relança o launcher
  (screenshot), launcher → JOGAR com fallback Mesa → jogo em
  design 1139×640 tela cheia. Vila no Windows real: reteste do Yuri
  é o juiz (no Wine a entrada no server travou no proxy da VM).


## Correção Windows — texturas/personagens da vila não apareciam
- **Loaders assíncronos perdiam o sinal de acordar** (textura e
  armature/personagem): a thread de carga dormia numa condição com o
  mutex errado e o sinal podia se perder — o item ficava na fila e o
  personagem nunca aparecia. Condição corrigida (mutex da fila +
  predicate), sinal sob o mutex, nos dois loaders e no HttpClient.
- **Drenagem 1 item/frame** virou até 8 itens ou ~8 ms/frame: no
  Mesa llvmpipe a poucos fps, dezenas de texturas levavam segundos.
- **Falha honesta**: decode/upload que falha agora avisa quem pediu
  (antes o callback sumia e vazava), não cacheia textura quebrada
  (dá pra retentar) e loga `[NH-tex] FALHOU arquivo LxA motivo`.
  Upload GL confere `glGetError` (OOM no llvmpipe não vira mais
  textura invisível cacheada pra sempre).
- **Memória**: exe agora é large-address-aware (processo 32-bit usa
  até ~4 GB de espaço de endereçamento no Windows 64-bit, em vez de
  2 GB) — atlas 2048×2048 no llvmpipe respira.
- **Overlay falso "Não entrou no server" sobre a vila**: o wrapper
  do WebSocket nunca instalava (global somente-leitura; a atribuição
  falhava em silêncio), então o watchdog de 90 s nunca cancelava.
  Agora instala via `defineProperty`, cancela na primeira mensagem
  e nunca mostra overlay depois de entrar no jogo.
- Log de boot com vendor/renderer/versão OpenGL e limite de textura
  (`[NH-GL] ... maxTexture=...`) pra diagnóstico.
- Provado em Wine/Xvfb 1366×768 com fallback Mesa llvmpipe forçado
  (condição do Yuri): launcher → JOGAR → PLAY → vila tela cheia sem
  faixa, ícones/chat inteiros, diálogo com personagem (Sakura)
  aparecendo, sem overlay falso; estresse do loader com a
  pthreadVCE2 do pacote: 20.000/20.000 callbacks, 0 perdidos.
  NPCs específicos da vila nível 14: só o reteste no Windows real
  confirma (a conta de teste é nível 1, sem esses NPCs).
  Linux/AppImage e 0.4.0 intactos.
