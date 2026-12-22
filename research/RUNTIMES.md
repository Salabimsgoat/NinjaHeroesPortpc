# Ninja Heroes New Era — Avaliação de runtimes Android → Linux x86_64

**Data da pesquisa:** 2026-12-22 · **Frente 2 (runtimes)**
**Alvo:** `com.nextgen.nh` (Kageherostudio v1.1.1, arm64-v8a + armeabi-v7a, ~65 MB, min Android 4.0.3 / target 12L, engine ainda desconhecida)
**Hardware:** i5-2450M (Sandy Bridge, x86-64-v2: tem AVX, **não** tem AVX2/BMI2/FMA), HD Graphics 3000 (Gen6, Mesa crocus, **OpenGL 3.3 / GLES 3.0, sem Vulkan, sem GLES 3.1+**), 8 GB RAM, CachyOS, Niri (Wayland), 1366×768.
**Restrições:** evitar emulador Android completo se der; AppImage **não** embute o APK nem binários proprietários (libhoudini/libndk_translation proibidos de embutir/redistribuir — no máximo o usuário instala por conta própria); o AppImage importa o APK do usuário.

> ⚠️ **Aviso de época:** quase tudo que mudou o jogo aqui é **muito novo** (out–dez/2026): Digitalis (backend ARM64 aberto pro Berberis), apklayer, ACL, Shiraz e o suporte ARM do APK Starter. São projetos de semanas/meses, vários declaradamente "vibe coded". As afirmações abaixo são as dos READMEs/releases consultados em 2026-12-22 — **nenhuma foi testada por nós ainda**. Tratar como hipótese a validar com spike, não como fato.

---

## 1. O problema, em 3 camadas

Rodar esse APK no x86_64 exige resolver três coisas distintas — confundir as camadas é o erro clássico:

1. **CPU:** código nativo ARM (`.so` arm64/armeabi-v7a) → traduzir p/ x86_64 (ou o APK ser só DEX — não é o caso, ele tem libs ARM).
2. **Bionic/framework nativo:** as `.so` linkam contra a libc do Android (Bionic) e APIs NDK (`libandroid`, EGL/GLES, OpenSL ES/AAudio, `AAssetManager`, looper…) — glibc sozinha não resolve.
3. **Framework Java/Kotlin:** DEX rodando em ART/JVM + implementação das APIs `android.*` (Activity, SurfaceView/GLSurfaceView, input, áudio, rede, SharedPreferences, WebView, Play Services…).

E um teto duro de hardware: **qualquer caminho que exija Vulkan ou GLES 3.1+ está morto na HD 3000.** O jogo (minSdk 4.0.3, target 12L) quase certamente é GLES 2.0/3.0 — bom sinal. O risco gráfico não é o jogo, é o **runtime** exigir GLES moderno (HWUI/Skia modernos, GTK4/GSK, ANGLE, gfxstream).

Outro teto: **x86-64-v3 (AVX2) = SIGILL no i5-2450M.** Qualquer binário pré-compilado precisa ser baseline/v2. Verificar isso é item nº 1 de qualquer spike.

---

## 2. Tabela comparativa

| Runtime | Licença | Maturidade (2026-12-22) | ARM→x86_64? Como | Kernel (binder/ashmem) | GPU / Wayland-X11 | AppImage? | HD 3000 / CachyOS | Esforço |
|---|---|---|---|---|---|---|---|---|
| **ATL upstream** (GitLab) | GPL-3.0-or-later (+ partes Apache-2.0) | Desde 2021, ativo (última atividade 19/12/2026, ~1.300 commits), sem releases/tags | **Não.** `.so` precisa ser da arch do host | Nenhum | GTK4/EGL, GLES do host; Wayland e X11 (X11: forçar EGL) | Possível (fork já faz) | Leve, GLES direto — mas inútil p/ APK ARM | — |
| **APK Starter** (fork ATL + Digitalis) | GPL-3.0-or-later; Digitalis Apache-2.0 | 0.9.6 (dez/2026), projeto novo, "vibe coded" declarado | **Sim** (desde ~0.9.6): Digitalis/Berberis JIT | Nenhum, sem root | GTK4, EGL/GLES host; Wayland/X11 | **Já existe** AppImage x86_64 ~212 MB + Flatpak | Provável, **se** binários forem v2 e Mesa embutida não brigar com crocus (ver §3.2) | Baixo p/ testar; médio p/ virar base própria |
| **apklayer** (erfanoabdi) | **AGPL-3.0-or-later** (licença comercial à parte) | Criado 25/10/2026; 47 releases, ~4.545 commits em <2 meses; 0.5.22; x86_64/amd64 marcado **experimental** | **Sim:** Berberis/Digitalis (arm64) + Dynarmic (armeabi-v7a) | Nenhum (binder em userspace próprio); sem root | SurfaceFlinger/HWUI reais → dmabuf → Wayland; EGL/GLES + Vulkan opcional; X11 via 12to11/weston aninhado | Não (deb/rpm/**.pkg.tar.zst Arch**/Flatpak/Nix); empacotar = trabalho nosso + AGPL | Duvidoso: JVM + userspace Android real é pesado p/ 8 GB/Sandy; HWUI moderno pode pedir GLES >3.0; issue aberta 21/12/2026 de serviços não subindo no Arch x86_64 | Alto |
| **reveny ACL** | MIT (bundle redistribui terceiros nos termos deles) | Criado 20/10/2026; **6 commits**, release 0.1.0; autor: "very early, app support very limited" | **Sim:** ARM64→x86_64 AOT via LLVM ou JIT; DEX em ART x86_64 | Nenhum | Wayland only; Vulkan **ou** GLES | Bundle tar.gz ~350 MB; AppImage viável | GLES ok em tese; LLVM "sometimes crashes on big libraries"; sem binder/WebView/MediaCodec | Baixo p/ testar, alto risco de não rodar o jogo |
| **Shiraz** (spectre-oss) | GPL-3.0-only | Criado 21/10/2026; v0.375.1 (06/12/2026), 33 stars, experimental | Sim, via Digitalis (CLI `--digitalis`; bases pré-compiladas do builder ainda sem) | Nenhum (Landlock/seccomp, namespaces) | SDL2 + EGL/GLES, Wayland/X11 | **Builder de AppImage por app** (mas embute o APK — não usar assim) | Leve em tese; imaturo | Baixo-médio p/ testar |
| **Waydroid + libndk** (usuário instala) | Waydroid GPL-3.0; **libndk_translation proprietário (Google)**; waydroid_script GPL-3.0-only | Waydroid desde 2021, 1.6.3 (28/05/2026), imagem LineageOS 20/Android 13, ~12,7k stars — o mais maduro da lista | Sim, via libndk (proprietário) ou libhoudini (**expirado em 31/08/2026**, não usar) | **Binder obrigatório** (+ memfd/ashmem) — **CachyOS já traz binder embutido e configurado** | Mesa do Android → Wayland only (Niri ok); Intel é o GPU "works best/out of the box" | **Não** como self-contained: precisa serviço de container root, imagem de sistema, binder. AppImage só como launcher/detector | Melhor chance de rodar de verdade; RAM ~1–2 GB do Android; confirmar Mesa da imagem com crocus/Gen6 | Baixo p/ Yuri testar; médio como "produto" (instalação guiada) |
| **Android Emulator oficial** | Proprietário (SDK/Google APIs; tradução licenciada p/ dev/debug, não redistribuir) | Maduro, mantido pela Google | Sim, só em imagem **Google APIs/Play x86_64** (libndk embutido nela); imagem AOSP pura não tem bridge | KVM (VT-x) | gfxstream/ANGLE → host GL/Vulkan; `-gpu host/swiftshader`; SwiftShader = CPU | Não (licença + tamanho) | Ruim: pesado (RAM/disco), caminho gráfico moderno, HD 3000 sem Vulkan; no máximo diagnóstico em PC forte | Alto, e não vira produto |
| **Genymotion Desktop** | Proprietário (grátis só uso pessoal) | Maduro, comercial | **Não distribui** tradução ARM (hack manual, pode "brick" a VM) | QEMU/KVM | Exige OpenGL 3.3, Intel 6ª gen+, **16 GB RAM**, 1920×1080; Arch não suportado oficialmente | Não | Não: CPU/RAM abaixo do requisito | — |
| **Bliss OS / Android-x86** | AOSP Apache-2.0/GPL misto + tradução proprietária nas ISOs | Android-x86 parado (9.0-r2 mar/2020; 8.1-r6 jun/2021); Bliss com imagens públicas **pausadas desde ago/2026**, builds legadas sem suporte | libndk (Bliss 16/17) / libhoudini (15), embutidos na ISO | É o próprio SO (dual-boot/VM) | Mesa própria | Não — é outro sistema operacional | Não atende "AppImage no CachyOS" | — |
| **Anbox** | GPL-3.0 | **Morto:** depreciado 03/02/2023, repo arquivado 13/02/2024, Android 7.1.1 | Não nativamente | binder/ashmem (módulos DKMS arquivados) | — | — | Não | — |
| **QEMU user-mode + Bionic** | QEMU GPL-2.0 | Maduro p/ ELF Linux | Traduz CPU, mas `.so` de APK não é executável: falta linker Bionic, JNI, framework, EGL — montar isso = reinventar o ATL, com TCG lento e sem thunk de GPU | — | Sem GPU | — | Não | Altíssimo |
| **FEX / Box64** | MIT (ambos) | Maduros e ativos | **Direção errada:** rodam x86/x86_64 Linux em host **ARM64**; não revertem, e miram glibc/Linux, não Bionic/Android | — | — | — | Não servem (ver §3.7) | — |
| **libhybris** | Apache-2.0 | Maduro no nicho Halium/Sailfish | Não é runtime de app: carrega **drivers** Android (Bionic) em processo glibc; pressupõe userspace Android ao lado | binder p/ HALs | EGL Android→Wayland (drivers de celular) | — | Não resolve APK | — |
| **Cassowary** (casualsnek) | GPL-2.0 | Último push mar/2024 | Não é Android: é **Windows** em VM via FreeRDP/RemoteApp | — | — | — | Irrelevante | — |

---

## 3. Análise por candidato

### 3.1 Digitalis — a peça que mudou o cenário
Berberis (framework de tradução binária do AOSP, Apache-2.0) só publicava backend RISC-V→x86_64; o backend ARM64 da Google (`libndk_translation.so`) é fechado e só vem dentro das imagens Google APIs do emulador. O **Digitalis** (DigitalisX64, Apache-2.0, sobre AOSP 16/API 36, prebuilts publicados em releases datadas, ex. nov/2026) é um backend ARM64→x86_64 **aberto** pro mesmo framework. É ele que permite ATL/APK Starter, apklayer e Shiraz traduzirem ARM sem binário proprietário — e portanto **embutível num AppImage legalmente** (com notices Apache-2.0). Sem Digitalis, toda rota "leve" morreria na restrição de não embutir libndk/houdini.

### 3.2 ATL upstream × APK Starter (fork)
- **Upstream** (gitlab.com/android_translation_layer, GPL-3.0-or-later, desde 2021, ativo em dez/2026, sem releases — só snapshots): ART standalone + `bionic_translation` + APIs `android.*` reimplementadas sobre GTK4. Leve, sem binder/root/container, GLES direto no host, Wayland e X11. **Mas não traduz CPU:** `.so` ARM não roda em x86_64. Sozinho, não serve pra este jogo.
- **APK Starter** (Jimbambuli, GPL-3.0-or-later) é um fork/pacote do ATL que adicionou **Digitalis** — até a 0.9.3 era "x86_64 APKs only" (post de nov/2026); a **0.9.6 (dez/2026)** anuncia ARM-only traduzido on-the-fly (screenshot Angry Birds 2) e publica **AppImage x86_64 (~212 MB, glibc ≥2.41)** e Flatpak próprio. Autor declara "vibe coded" (IA sob direção dele, testado em apps reais; 150/151 apps livres num teste scriptado curto na 0.9.3 — teste curto ≠ jogo funciona).
- **Riscos específicos p/ Yuri:** (a) AppImage traz **Mesa própria** — lição do NexaObs: Mesa embutida brigando com crocus/i965 do host quebra justamente na HD 3000; provavelmente teremos que forçar a pilha gráfica do host ou rebuildar sem Mesa. (b) Baseline de CPU dos binários (v2 vs v3) não documentada — verificar com `objdump`/teste. (c) Framework reimplementado = cobertura de API incompleta; se o jogo usa Play Services, WebView, MediaCodec ou APIs não implementadas, para aí. (d) Sem sandbox no AppImage (app roda como o usuário) — aceitável p/ APK do próprio Yuri, declarar.
- **Veredito:** é a única rota que já entrega o formato pedido (AppImage, importa APK, sem proprietário, sem binder). Base primária — **condicionada a spike** (§5).

### 3.3 apklayer
Arquitetura mais "Android de verdade" sem container: DEX→JVM (`dex2jvm`), framework AOSP não modificado (`android-all` + shadows Robolectric), libs nativas reais de um build LineageOS 24 `gsi_arm64` via `bionic_translation`, SurfaceFlinger/HWUI como processos do host, binder em userspace (sem root/módulo), dmabuf→Wayland, PipeWire/GStreamer. Traduz arm64 via Berberis/Digitalis (com modo "lite" p/ cena 3D quebrada) e armeabi-v7a via Dynarmic. ~60 apps reais listados, incluindo jogos Unity. Pacote **Arch `.pkg.tar.zst` x86_64** existe; amd64 marcado experimental no site.
Problemas p/ nós: **AGPL-3.0-or-later** (copyleft forte — distribuir AppImage derivado exige fonte correspondente e atenção à cláusula de rede; licença comercial existe, mas é custo/negociação); projeto de **<2 meses** com milhares de commits (velocidade de IA, estabilidade desconhecida; issue de 21/12/2026: serviços Android não sobem no Arch x86_64); peso (JVM + userspace Android) num Sandy Bridge com 8 GB; HWUI/SurfaceFlinger modernos podem exigir GLES acima de 3.0 — não documentado p/ Gen6; runtime baixado no setup (auditoria de licença do bundle Lineage necessária antes de redistribuir qualquer coisa). **Veredito:** acompanhar e, se sobrar tempo, testar o pacote Arch na máquina do Yuri como experimento — não como base do produto agora.

### 3.4 reveny/Android-Compatibility-Layer (ACL)
MIT, ideia boa (DEX em ART x86_64, ARM64 AOT via LLVM ou JIT, framework reimplementado, Wayland, Vulkan ou GLES, sandbox seccomp/Landlock), mas **6 commits, 0.1.0, autor avisa suporte muito limitado**, sem binder/IPC, WebView, MediaCodec, ARM32; LLVM crasha em libs grandes. Bundle tar.gz pronto facilita um teste de 30 min. **Veredito:** teste oportunista barato; não apostar o projeto.

### 3.5 Shiraz
GPL-3.0-only, ART standalone + SDL2/EGL/GLES, sem binder/root, builder de AppImage/Flatpak por app, Digitalis via CLI. Experimental, 33 stars, criado out/2026. O builder embute o APK no AppImage — incompatível com nossa restrição (teríamos que usar o runtime importando APK em runtime). **Veredito:** mesma categoria do ACL — plano de observação/teste, não base.

### 3.6 Waydroid (+ tradução ARM pelo usuário)
O caminho maduro: Android 13 completo (LineageOS 20) em container LXC sobre o kernel do host, Wayland, GPU Intel "works best/out of the box" segundo ArchWiki, 1.6.3 (mai/2026). No **CachyOS o binder já vem embutido e configurado** no kernel — o maior atrito histórico some. ARM só com tradutor proprietário instalado à parte: **libhoudini expirou em 31/08/2026** (builds disponíveis têm validade compilada; apps ARM travam/fecham) — hoje é **libndk via waydroid_script** (GPL-3.0-only o script; o payload continua proprietário da Google, baixado pelo usuário, fora do nosso AppImage). Custos: não é AppImage self-contained (serviço root, imagem de ~GBs, init), Android inteiro na RAM, Niri precisa expor os protocolos que o Waydroid espera (testar; alternativa é compositor aninhado cage/weston, com custo). Confirmar que a Mesa da imagem suporta crocus/Gen6 e GLES 3.0 — se a imagem só trouxer iris, cai pra software rendering e o jogo morre. **Veredito:** plano B com maior probabilidade de o jogo abrir de verdade; produto = AppImage launcher/importador que detecta, guia a instalação e abre o jogo, sem embutir imagem nem libndk.

### 3.7 Por que FEX/Box64, QEMU user, libhybris e Cassowary não servem
- **FEX (MIT) e Box64 (MIT)** traduzem **x86/x86_64 → ARM64** (host ARM rodando programa de PC). Precisamos do inverso. Além disso miram binários **Linux/glibc** (com thunks p/ libs do host), não Bionic/framework Android. Reverter = escrever outro emulador.
- **QEMU user-mode** traduz CPU e syscalls de um ELF Linux, mas a `.so` do jogo não é um executável: precisa de linker Bionic, ART/JNI, `android.*`, EGL/Surface, input, áudio. Montar essa pilha sobre QEMU = reinventar ATL/apklayer com TCG (lento) e sem aceleração de GPU. Serve, no máximo, p/ rodar um binário ARM solto em diagnóstico.
- **libhybris (Apache-2.0)** carrega drivers Android Bionic dentro de processo glibc (mundo Halium/Sailfish, GPU de celular). Não executa APK nem fornece framework.
- **Cassowary (GPL-2.0)** é RemoteApp de **Windows** em VM. Nome parecido, problema diferente.

### 3.8 Emulador oficial, Genymotion, Bliss/Android-x86, Anbox
- **Android Emulator:** imagem Google APIs x86_64 já traz libndk (ARM64 traduzido, gráficos nativos x86 via gfxstream/ANGLE). Mas é VM completa, pesada, licença de dev/debug sem redistribuição, e o caminho gráfico moderno + HD 3000 sem Vulkan tende a cair em SwiftShader (CPU) — injogável. Útil só como referência de comportamento num PC forte, se um dia precisarmos comparar.
- **Genymotion:** proprietário, requisitos (6ª gen+, 16 GB, GL 3.3, distros suportadas sem Arch) acima da máquina, e não distribui tradução ARM.
- **Bliss/Android-x86:** outro SO (dual-boot/VM), Android-x86 parado desde 2021, Bliss com imagens públicas pausadas e builds legadas sem suporte; tradução proprietária embutida nas ISOs. Não é AppImage no CachyOS.
- **Anbox:** arquivado/morto; o sucessor é o Waydroid.

---

## 4. Recomendação

### Rota primária (produto): ATL + Digitalis, a partir do APK Starter
Forkar/empacotar sobre a base **APK Starter/ATL (GPL-3.0-or-later) + Digitalis (Apache-2.0)**, AppImage que **importa o APK do Yuri** (nada de APK nem proprietário dentro), GLES 2.0/3.0 direto na crocus, janela Wayland no Niri (fallback Xwayland), resolução/touch→mouse-teclado configuráveis.
Por quê: é a única rota que satisfaz simultaneamente *sem emulador/container*, *sem binder/root*, *sem binário proprietário*, *formato AppImage já provado pelo upstream* e *leve o bastante* p/ Sandy Bridge + 8 GB. O preço é cobertura de framework incompleta e imaturidade do fork — risco real, mitigado pelo spike antes de investir (§5) e pelo plano B.
Obrigações: publicar fonte correspondente (GPL), manter notices (ATL/ART/bionic_translation/Digitalis), não embutir microG/GApps/APK (download opcional pelo usuário, se um dia precisar).

### Plano B (funcionar de verdade): Waydroid + libndk instalado pelo usuário
Se o jogo não abrir/jogar na rota primária (API faltando, cena quebrada, performance), o AppImage vira **launcher/importador**: detecta Waydroid, guia instalação no CachyOS (binder já vem no kernel), o usuário instala o libndk pelo waydroid_script por conta própria (nós não embutimos nem redistribuímos), e o launcher instala/abre o APK dele no Waydroid. É "Android completo em container" — contra a preferência inicial, mas é o que tem maior chance de rodar um jogo ARM fechado hoje, com GPU Intel bem suportada.

### Observação ativa
apklayer (se amadurecer e o peso/GLES permitirem; AGPL a avaliar), ACL e Shiraz (testes baratos). Revisitar em ~1–2 meses — esse ecossistema está se movendo rápido demais pra decisão definitiva.

---

## 5. O que dá pra testar numa VM sem binder/GPU — e o que não dá

**Dá (VM x86_64 comum, llvmpipe):**
- Baixar e abrir o AppImage do APK Starter; checar baseline de CPU dos binários (procurar AVX2/BMI2 → se tiver, nem adianta no i5-2450M), dependências, glibc.
- Instalar/importar um APK ARM de teste e depois o do Yuri: DEX carrega? `.so` arm64 traduz via Digitalis sem crash? Quais classes/métodos `android.*` faltam (log do ATL)? Chega na tela inicial/login com renderização por software (llvmpipe expõe GLES 3.2+)?
- ACL bundle e Shiraz: mesmo teste de fumaça.
- Rede/login do jogo (se o servidor ainda responder), salvamento local, áudio (PipeWire dummy), mapeamento de input.
- Empacotamento: rebuild do AppImage sem Mesa embutida / forçando pilha do host, importador de APK, persistência de dados.

**Não dá (só na máquina do Yuri):**
- Performance e correção gráfica na **HD 3000/crocus GLES 3.0** (llvmpipe esconde exatamente o teto que importa; Mesa embutida × host também só aparece lá).
- Waydroid de verdade (sem binder e sem GPU a VM não sobe Android — confirmado por relatos de VM sem `/dev/binder`/`/dev/dri`).
- Niri real (protocolos Wayland, fullscreen 1366×768, input), VAAPI, temperatura/throttling do Sandy Bridge.

**Ordem do spike sugerida:** (1) VM: APK Starter AppImage + APK ARM conhecido + APK do Yuri, logs; (2) se passar, mesmo teste na máquina do Yuri (fish, §6.1); (3) em paralelo, Waydroid+libndk na máquina dele como referência do "funciona?" (§6.2). Decidir a base com esses três resultados, não com README.

---

## 6. Comandos (CachyOS/Arch, sintaxe fish — p/ Yuri)

### 6.1 Rota primária — testar o APK Starter (Flatpak oficial do projeto ou AppImage da release)
```fish
# Opção Flatpak (repo próprio do projeto, assinado; runtime GNOME vem do Flathub)
flatpak install --user https://jimbambuli.github.io/apk-starter/io.github.Jimbambuli.ApkStarter.flatpakref
flatpak run io.github.Jimbambuli.ApkStarter
```
AppImage: baixar `ApkStarter-0.9.6-x86_64.AppImage` da página de releases do GitHub do projeto, depois:
```fish
chmod +x ApkStarter-0.9.6-x86_64.AppImage
./ApkStarter-0.9.6-x86_64.AppImage
echo $status
```
Dentro dele: importar o APK do jogo (botão + / arrastar). Se abrir quebrado na HD 3000, anotar o log — a suspeita nº 1 é a Mesa embutida; a correção é nossa (rebuild forçando a pilha do host), não dele.

### 6.2 Plano B — Waydroid + libndk (usuário instala o tradutor; não vai no AppImage)
```fish
# 1) Conferir binder (CachyOS já traz embutido; =y é o esperado)
zgrep -E 'CONFIG_ANDROID_BINDER|CONFIG_ANDROID_BINDERFS' /proc/config.gz

# 2) Instalar e inicializar (vanilla primeiro; GAPPS só se o jogo exigir Play Services)
sudo pacman -Syu waydroid
sudo waydroid init
sudo systemctl enable --now waydroid-container

# 3) Sessão (dentro do Niri/Wayland) e interface
waydroid session start
waydroid show-full-ui
```
Tradutor ARM (proprietário da Google — instalação por conta do usuário, fora do nosso pacote; **não usar libhoudini, expirado em 31/08/2026**). Ler o script antes de rodar como root:
```fish
git clone --depth=1 https://github.com/casualsnek/waydroid_script
cd waydroid_script
python3 -m venv venv
venv/bin/pip install -r requirements.txt
sudo venv/bin/python3 main.py install libndk
```
Instalar e abrir o jogo:
```fish
waydroid app install ~/caminho/para/o-jogo.apk
waydroid app launch com.nextgen.nh
echo $status
```

### 6.3 Experimento opcional — apklayer no Arch
Baixar o `.pkg.tar.zst` x86_64 da release no GitHub do projeto e:
```fish
sudo pacman -U ./apklayer-*.pkg.tar.zst
apklayer setup
apklayer install ~/caminho/para/o-jogo.apk
```
(x86_64 é experimental no projeto; se os serviços não subirem, é bug conhecido em aberto — não insistir.)

---

## 7. Fontes principais (consultadas em 2026-12-22)

- ATL: https://aur.archlinux.org/packages/android_translation_layer-git · upstream https://gitlab.com/android_translation_layer/android_translation_layer (via AUR/mirrors)
- APK Starter: https://github.com/Jimbambuli/apk-starter · https://jimbambuli.github.io/apk-starter/
- apklayer: https://github.com/erfanoabdi/apklayer · https://erfanoabdi.github.io/apklayer/ · issue Arch: https://github.com/erfanoabdi/apklayer/issues/14
- ACL: https://github.com/reveny/Android-Compatibility-Layer
- Digitalis: https://github.com/DigitalisX64/digitalis · https://github.com/DigitalisX64/digitalis_prebuilts
- Shiraz: https://github.com/spectre-oss/shiraz · https://shiraz.foo/compare/
- Waydroid: https://github.com/waydroid/waydroid · https://wiki.archlinux.org/index.php?title=Waydroid · CachyOS kernel/binder: https://wiki.cachyos.org/features/kernel/
- waydroid_script / expiração do libhoudini: https://github.com/casualsnek/waydroid_script · fork mantido: https://github.com/alphalawless/waydroid_script/blob/HEAD/README.md
- Anbox (arquivado): https://github.com/anbox/anbox
- Bliss/Android-x86 (pausado/parado): https://www.androidhire.com/best-android-emulator-for-linux
- Genymotion requisitos: https://docs.genymotion.com/quickstart/desktop_install/?utm_source=direct&utm_medium=rozz-geo&utm_content=qna:do-i-need-to-install-genymotion&rz=0e95873b6685709b
- Android Emulator / tradução: https://developer.android.com/studio/run/emulator-acceleration.html · https://androidlab.it/en/arm64-apps-x86-pc-android-17-libndk-translation/
- FEX: https://github.com/FEX-Emu/FEX · Box64: https://github.com/ptitSeb/box64
- libhybris: https://en.wikipedia.org/wiki/Hybris_(software)
- Cassowary: https://github.com/casualsnek/cassowary
- HD 3000 / crocus / GLES 3.0 sem Vulkan: https://wiki.archlinux.org/title/Mesa · https://wiki.gentoo.org/index.php?title=Intel&oldid=1047401
