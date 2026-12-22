# Windows x86_64 — rotas, licenças e decisão (frente 2, 0.4.0)

**Data:** 2026-12-22 · **Alvo:** `com.nextgen.nh` v1.1.1 (Cocos2d-x 2.2.6+JS,
GLES2, `libcocos2djs.so` arm64-v8a + armeabi-v7a, login Facebook,
patch.kageherostudio.com). No Linux já roda via ATL/APK Starter+Digitalis.
**Restrições do Yuri:** menu preto/roxo pt-BR, importa o APK do usuário
(nunca embutir APK/proprietário), só tela cheia na resolução nativa,
overlay FPS clean no F1 (F2 config), dados/patch persistentes, sem
simulação, sem contornar autenticação/recriar servidor, sem embutir
libhoudini ou similar sem licença.

## Decisão (resumo)

**Android Emulator oficial do Google + imagem Google APIs x86_64
(Android 14/API 34), baixados pelo próprio usuário na 1ª execução, com
consentimento explícito, direto de `dl.google.com`, com SHA-1 conferido
contra o manifesto oficial.** O pacote distribui só o nosso launcher
(MIT). É a única rota que ao mesmo tempo: (a) roda o APK ARM64 de
verdade no Windows x86_64 hoje, (b) não exige redistribuir binário
proprietário, (c) não depende de produto descontinuado, (d) dá controle
de resolução/fullscreen/dados persistentes via AVD nosso.

Ressalva honesta de licença: os Termos do Android SDK licenciam o uso
"solely to develop applications for compatible implementations of
Android" (§3.1) e proíbem redistribuir (§3.4). Nós não redistribuímos
nada e o usuário baixa/aceita os termos ele mesmo — o mesmo fluxo do
Android Studio/sdkmanager. Usar o emulador para jogar (em vez de
desenvolver) é uma zona cinzenta do texto da licença; declaramos isso
em vez de fingir que não existe. Quem preferir um produto de consumo
feito para jogar pode usar BlueStacks/LDPlayer/MuMu instalados por
conta própria (documentado no README; não embutimos nem automatizamos
esses, por serem proprietários com termos próprios).

## Rotas avaliadas

### 1. Android Emulator oficial (SDK) + imagem Google APIs x86_64 — ESCOLHIDA
- Desde o Android 11, as imagens **Google APIs / Google Play x86_64**
  trazem tradução ARM→x86 embutida (`libndk_translation`, backend ARM64
  fechado do Google sobre o framework Berberis aberto); imagens AOSP
  puras **não** trazem. Nosso APK tem arm64-v8a → coberto. (Tradução
  armeabi-v7a vem sendo retirada das imagens novas; não precisamos.)
- Aceleração no Windows: **WHPX** (Windows 10 1803+), `-accel-check`
  confere; GPU `-gpu host` (gfxstream/ANGLE sobre o driver do host) ou
  `software` como fallback. Fullscreen: atalho Alt+Enter do emulador +
  reforço Win32 (janela sem borda na resolução nativa) no launcher.
- Distribuição: **proibido redistribuir** o SDK/imagens (Termos §3.4).
  Logo: download pelo usuário do repositório oficial
  (`repository2-3.xml` / `sys-img/google_apis/sys-img2-3.xml`), que é
  exatamente o que o sdkmanager faz — sem exigir Java/JDK (sdkmanager
  exigiria JDK 17+ e ~130 MB de cmdline-tools; resolvemos os mesmos
  zips oficiais pelo manifesto, com SHA-1).
- Verificado em 2026-12-22 no manifesto vivo: emulador Windows atual
  `emulator-windows_x64-17187113.zip`; imagem API 34
  `x86_64-34_r14.zip` (SHA-1 `e0f6c9a0691aa27bd597d0deb1bcfdc943ac8ca7`
  segundo índice público do mesmo repositório). O launcher resolve a
  versão mais nova do manifesto a cada instalação, não fixa build.
- API 34 (Android 14) escolhido em vez de 35/36/37: mais perto do
  target do jogo (12L), imagem estável/madura, WebView/Play Services
  modernos o bastante p/ login Facebook. Trocar é 1 constante
  (`NHNE_API_LEVEL`) + prefixo do zip.
- Custo: ~2 GB de download, boot de Android completo (mais pesado que
  o ATL no Linux), exige WHPX/virtualização. É o preço da rota legal
  no Windows hoje.

### 2. WSA (Windows Subsystem for Android) — MORTO
Microsoft encerrou o suporte em **5 de março de 2025**; WSA e Amazon
Appstore saíram da Microsoft Store, sem instalação nova oficial, sem
patches. Instalações antigas podem até abrir, mas é beco sem saída e
não dá para distribuir. Descartado.

### 3. Google Play Games on PC — NÃO SERVE
Cliente de consumo só com catálogo curado (jogos que o desenvolvedor
inscreveu no programa); **não instala APK arbitrário** no cliente do
usuário final (sideload só no "Developer Emulator", voltado a quem
desenvolve o próprio jogo). Nosso jogo não está no catálogo. Descartado.

### 4. BlueStacks / LDPlayer / MuMu Player — ALTERNATIVA MANUAL
Emuladores de consumo proprietários (fechados), com tradução ARM,
keymapping e fullscreen próprios; rodam esse tipo de APK. Mas: termos
próprios, anúncios/contas, **sem licença de redistribuição** — não
podemos embutir, nem baixar/instalar silenciosamente por eles de forma
limpa, e automatizar a UI deles é frágil. Ficam como alternativa
documentada p/ o usuário instalar pelo site oficial. Não é a rota do
produto.

### 5. ATL/APK Starter no Windows/WSL — NÃO É PRODUTO WINDOWS
ATL é Linux (GTK4/Wayland/X11, ART sobre glibc). Rodar via WSL2/WSLg
exigiria instalar uma distro Linux dentro do Windows, com GPU/input
mediados — é o port Linux disfarçado, não um app Windows nativo, e
pior para o usuário. Digitalis é Apache-2.0 e um dia pode viabilizar
uma camada nativa Windows, mas hoje não existe port Windows do ATL.
Descartado nesta rodada; é a rota de longo prazo mais interessante.

### 6. Android-x86/BlissOS em VM (VirtualBox/QEMU), Genymotion — NÃO
Imagem Android completa em VM genérica: tradução ARM dependeria de
libhoudini (proprietário, proibido embutir) ou de extrair
libndk_translation da imagem do Google (redistribuição proibida);
Genymotion é comercial/licença própria e sem tradução ARM de fábrica.
Mais pesado e menos legal que a rota 1. Descartado.

## O que foi construído (`windows/`)

- `src/main_win.c` — launcher Win32 nativo (sem dependências além do
  Windows), preto/roxo pt-BR: importar/validar APK (cópia persistente),
  consentimento + download oficial com progresso e SHA-1, extração via
  `tar.exe` do próprio Windows (fallback PowerShell), AVD gerado com
  `hw.lcd` = resolução nativa do monitor (DPI-aware), checagem WHPX,
  boot → `adb install -r` (mantém dados) → abre o jogo → fullscreen
  (Alt+Enter + reforço sem borda), **F1 overlay FPS clean** (janela
  topmost translúcida; FPS medido de verdade via
  `dumpsys SurfaceFlinger --latency` por adb, sem injeção no processo;
  sem dados mostra `--`, nunca número fingido), **F2 configurações**
  (GPU host/software, RAM, núcleos, overlay). Dados em
  `%LOCALAPPDATA%\NinjaHeroesNewEra\` (sdk/, avd/, config.ini, logs/).
- `src/nhne_core.c/.h` — núcleo portátil testável no Linux: validação
  de APK (diretório central do zip), SHA-1 próprio, parser do
  manifesto do Google, gerador de config do AVD, cálculo de FPS.
- `tests/test_core.c` — testes (SHA-1 vetores, parser com formato real
  do manifesto, AVD 1366×768, FPS, APK real do projeto).
- `build.sh` — cross-compile mingw-w64 → `dist/` + zip portátil.
- `README.md` (LEIA-ME no zip), `LICENSE` (MIT, só o launcher),
  `NOTICES.txt` (o que não vem no pacote e por quê).

## Fontes (consultadas em 2026-12-22)

- Termos do Android SDK (texto vivo dentro do próprio manifesto
  oficial): https://dl.google.com/android/repository/repository2-3.xml
  (§3.1 uso p/ desenvolver, §3.4 proibido redistribuir) e
  https://developer.android.com/studio/terms
- Tradução ARM nas imagens Google APIs/Play x86_64 (libndk_translation
  fechado; AOSP sem bridge): https://mas.owasp.org/MASTG/0x05b-Android-Security-Testing/
  e https://github.com/DigitalisX64/digitalis
- Emulador: flags `-gpu host`, `-accel-check`, WHPX no Windows:
  https://developer.android.com/studio/run/emulator-commandline.html
  e https://developer.android.com/studio/run/emulator-acceleration.html
- WSA fim de suporte 2025-03-05: https://windowsforum.com/news/windows-subsystem-for-android-support-ended-what-happens-to-existing-apps.457986/
- Play Games on PC sem sideload no cliente final:
  https://developer.android.com/games/playgames/pg-emulator
- BlueStacks/LDPlayer/MuMu proprietários:
  https://emulation.gametechwiki.com/index.php/Android e termos em
  https://www.bluestacks.com/terms-and-privacy.html
- Arquivos oficiais do repositório (nomes/SHA-1 da imagem API 34):
  https://modavd.github.io/en/guide/faq (índice público dos mesmos
  arquivos de dl.google.com) + manifesto vivo acima.
