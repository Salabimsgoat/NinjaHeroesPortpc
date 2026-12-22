# Uso — Ninja Heroes New Era no Linux (AppImage 0.4.0)

AppImage único e autossuficiente: menu nativo + runtime Android
(ATL/APK Starter + Digitalis) embutidos. **Não contém o jogo** — você
importa o seu próprio APK (`com.nextgen.nh`). Não precisa instalar
Python nem runtime nenhum; só kernel/glibc/Mesa do seu sistema
(pilha gráfica é a do host — HD Graphics 3000 sem Vulkan OK, OpenGL).

## Abrir (fish)

```fish
chmod +x NinjaHeroesNewEra-Linux-x86_64.AppImage
./NinjaHeroesNewEra-Linux-x86_64.AppImage
echo $status
```

Abre o menu: **JOGAR · IMPORTAR APK · CONFIGURAÇÕES · CONTROLES ·
DIAGNÓSTICO · CRÉDITOS**. Na primeira vez, IMPORTAR APK (começa em
`~/Downloads`), escolha seu `NinjaHeroesNewEraRelease.apk`, depois
JOGAR. O jogo abre **sempre em tela cheia na resolução nativa do
monitor** (ex.: 1366×768), sem borda — não há modo janela nem
resolução manual. O menu em si é uma janela normal.

## Linha de comando (opcional)

```fish
./NinjaHeroesNewEra-Linux-x86_64.AppImage --import ~/Downloads/NinjaHeroesNewEraRelease.apk
./NinjaHeroesNewEra-Linux-x86_64.AppImage --doctor
./NinjaHeroesNewEra-Linux-x86_64.AppImage --play
./NinjaHeroesNewEra-Linux-x86_64.AppImage --menu-entry status
echo $status
```

## Onde ficam os dados

- `~/.config/ninja-heroes-new-era/config.ini` — APK importado
  (caminho + sha256; o APK não é copiado), FPS, volume, controles.
  Config antiga com janela/resolução manual é migrada sozinha p/
  tela cheia na resolução nativa do monitor.
- `~/.local/state/ninja-heroes-new-era/logs/ultimo-jogo.log` — log
  completo da última sessão do jogo (é esse arquivo que você manda
  se der erro).
- `~/.local/share/io.github.Jimbambuli.ApkStarter/` — onde o jogo
  de verdade mora (mesma pasta do APK Starter oficial):
  `apps/com.nextgen.nh.apk` é a cópia instalada do seu APK e
  `data/com.nextgen.nh/com.nextgen.nh.apk_/files/` é onde ele guarda
  o **patch baixado**, dados e login. Isso **persiste entre
  aberturas e entre versões do AppImage** — trocar de versão não
  rebaixa o patch. Apagar essa pasta = jogo do zero (rebaixa tudo e
  pede login de novo).
- `~/.cache/io.github.Jimbambuli.ApkStarter/` — caches do runtime
  (dex2oat/shaders). Pode apagar se precisar de espaço; só faz a
  próxima abertura demorar mais um pouco. A 1ª abertura demora
  mais, as seguintes são rápidas.

## Se algo der errado

Abra **DIAGNÓSTICO** no menu (ele reconhece os erros conhecidos,
inclusive o `No config chosen` da v1, já corrigido) e mande o
`ultimo-jogo.log` + screenshot do que apareceu.

## Limitações honestas

- Login Facebook, anúncios, compras e o servidor original dependem
  dos serviços da Kageherostudio estarem no ar — nada é simulado nem
  contornado.
- Limite de FPS, volume e mapeamento de controles são salvos e
  passados ao runtime; a aplicação dentro do jogo depende dele
  (avisado nas telas).
- Distribuição pública só com autorização da desenvolvedora.
  Projeto comunitário de preservação, sem afiliação oficial.

## Dentro do jogo (0.4.0)

- **F1**: FPS clean — só o FPS grande (real, medido) + frame time
  pequeno no canto. Aperte de novo p/ esconder.
- **F2**: configurações (limite de FPS, volume, controles — sem
  janela/resolução). FPS/volume aplicam ao vivo; controles valem na
  próxima abertura (a tela avisa).
- **Menu do sistema**: por padrão **nenhuma** entrada é criada no
  launcher (Niri/Noctalia etc.), nem do Ninja Heroes nem do
  ApkStarter — nem no import, nem no JOGAR, nem na 1ª abertura.
  Se quiser, Configurações → "Adicionar ao menu do sistema"
  (e o mesmo botão remove depois).
- Primeira abertura baixa o patch do servidor: a bolinha girando com
  música pode demorar; não feche o jogo. Nas próximas, os dados já
  estão salvos e abre direto.

## Limpeza completa (menu do sistema/Niri)

A 0.4.0 não instala entrada `.desktop` no launcher automaticamente.
Para remover entradas antigas Ninja Heroes/ApkStarter do menu
(Niri/Noctalia ou outro) e os ícones correspondentes:

```fish
rm -f ~/.local/share/applications/*ninja* ~/.local/share/applications/*Ninja* ~/.local/share/applications/*apkstarter* ~/.local/share/applications/*ApkStarter*
rm -f ~/.local/share/icons/hicolor/*/apps/*ninja* ~/.local/share/icons/hicolor/*/apps/*Ninja* ~/.local/share/icons/hicolor/*/apps/*apkstarter* ~/.local/share/icons/hicolor/*/apps/*ApkStarter*
update-desktop-database ~/.local/share/applications
```

Isso remove só os atalhos do menu; não apaga AppImage, APK importado
nem dados/patch do jogo.
