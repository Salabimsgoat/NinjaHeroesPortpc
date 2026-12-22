# Licenças e oferta de código-fonte do runtime embutido

Este pacote redistribui, sem modificação de código (só remoção de arquivos
listada em `../RUNTIME.md`), o conteúdo do AppImage oficial
**APK Starter 0.9.6 x86_64**
(`ApkStarter-0.9.6-x86_64.AppImage`, sha256
`ed2dc08867ff1bb2d24554b3934955476651a0d7601816e367bf43f139789997`),
mais um shim próprio (`shim/nhne-egl565.c`, GPL-3.0-or-later, fonte incluído).

## Componentes e licenças

- **APK Starter 0.9.6** — GPL-3.0-or-later.
  Fonte: https://github.com/Jimbambuli/apk-starter (tag/release 0.9.6;
  download oficial usado:
  https://github.com/Jimbambuli/apk-starter/releases/download/0.9.6/ApkStarter-0.9.6-x86_64.AppImage).
  Texto da GPL-3.0 no pacote:
  `usr/lib/apk-starter/share/licenses/io.github.Jimbambuli.ApkStarter/atl-doctor-LICENSE`.
- **Android Translation Layer (ATL)** — GPL-3.0-or-later, commit exato do
  build embutido (`usr/lib/apk-starter/share/apk-starter/build-info`):
  `atl_commit=2a45291ee8731053d97c8895f9f358775b058cef`,
  `art_commit=6189dc16117a247cfe55ca70f310b13903144dc0`,
  `bionic_commit=68fdc917b2020919ee51cf4982cf8bc2c415a26f`,
  `atl_doctor_commit=fe27011f2201d289e4f5590ba64223ff6b7a7551`,
  `wolfssl=v5.9.4-stable` (wolfSSL: GPL-3.0/comercial, ver
  `usr/lib/apk-starter/share/doc/wolfssl/`).
  Upstream ATL: https://gitlab.com/android_translation_layer/android_translation_layer
- **Digitalis / Berberis** (tradução ARM64→x86_64) — Apache-2.0.
  `digitalis_commit=81c34d5`, `digitalis_bundle=eaa900f` (build-info).
  Licença, NOTICE, NOTICES/ e BUILD-INFO com as revisões exatas do AOSP no
  pacote: `usr/lib/apk-starter/share/licenses/digitalis/`.
  Fonte: https://github.com/DigitalisX64/digitalis e os forks citados no
  NOTICE (`Jimbambuli/digitalis` branch `atl-digitalis-3`,
  `Jimbambuli/platform_frameworks_libs_binary_translation` branch
  `atl-digitalis-threads2`).
- **Bibliotecas do sistema embutidas** (GTK 4.18.6, GLib, WebKitGTK 6.0,
  FFmpeg 7.x/libavcodec 61, Python 3.13, ICU 76, GStreamer, etc., empacotadas
  a partir do Debian pelo APK Starter): cada uma com seu copyright/licença em
  `usr/share/doc/<pacote>/copyright` (187 pacotes, mantidos integralmente).
  São majoritariamente LGPL-2.1+/MIT/BSD/Apache-2.0; alguns componentes de
  mídia são GPL (ex.: FFmpeg com componentes GPL — ver o copyright dele).
- **Shim EGL565** (`usr/lib/nhne/libnhne-egl565.so`): código nosso,
  GPL-3.0-or-later, fonte em `shim/nhne-egl565.c` ao lado deste arquivo na
  árvore do projeto (incluir o `.c` no pacote final).

## Como cumprir ao redistribuir (GPL-3.0 §6)

1. Manter todos os avisos de copyright/licença acima dentro do pacote
   (não remover `usr/share/doc/`, `usr/lib/apk-starter/share/licenses/`
   nem este arquivo).
2. Oferecer o código-fonte correspondente: as URLs + versões/commits exatos
   acima são a oferta para APK Starter/ATL/Digitalis; para as bibliotecas
   Debian, a fonte correspondente está em https://sources.debian.org/
   (pacote e versão identificáveis pelo `usr/share/doc/<pacote>/copyright`
   e pelos sonames, ex.: `libgtk-4.so.1` = GTK 4.18.6). Se a distribuição
   for pública/comercial, o caminho seguro é também espelhar os tarballs/
   commits exatos junto do download, válido por pelo menos 3 anos.
3. Declarar as modificações: as únicas são as remoções de arquivos e o shim
   adicional, documentadas em `../RUNTIME.md`. Nenhum binário do upstream
   foi alterado.
4. O jogo (APK `com.nextgen.nh`) **não** faz parte deste pacote e não é
   redistribuído: é importado pelo próprio usuário.
