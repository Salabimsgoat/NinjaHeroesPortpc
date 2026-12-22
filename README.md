# Ninja Heroes New Era — Community Preservation Project

![Menu do launcher](docs/screenshot-menu.svg)

Port comunitário de **preservação** para rodar o *Ninja Heroes New Era*
original no PC (Linux x86_64, AppImage) — inclusive em hardware antigo
como Intel HD Graphics 3000, sem Vulkan.

> **Sem afiliação oficial.** O jogo é da **Kageherostudio**
> (pacote Android `com.nextgen.nh`); todos os direitos sobre jogo, arte,
> nomes e marcas pertencem aos respectivos detentores. Esta é uma
> iniciativa de fãs, sem reivindicar nenhuma propriedade intelectual.
> **Nenhum APK ou arquivo do jogo é distribuído aqui** — cada pessoa
> importa o **seu próprio** APK, obtido por meios legítimos. Não há
> remake, demo, servidor recriado nem contorno de autenticação: o jogo
> verdadeiro roda via runtime Android open source embutido
> (ATL/APK Starter + Digitalis, tradução ARM64→x86_64), e login/patch/
> progresso dependem dos servidores originais estarem no ar.

## Baixar e jogar (Linux)

1. Baixe `NinjaHeroesNewEra-Linux-x86_64.AppImage` na página de
   [**Releases**](https://github.com/Salabimsgoat/NinjaHeroesPortpc/releases)
   deste repositório. (O AppImage **não** fica no git; ele é asset da
   Release. Se ainda não houver Release publicada, veja
   [compilar da fonte](#compilar-a-partir-da-fonte).)
2. Dê permissão de execução e abra (exemplo em fish):

   ```fish
   chmod +x NinjaHeroesNewEra-Linux-x86_64.AppImage
   ./NinjaHeroesNewEra-Linux-x86_64.AppImage
   ```

3. No menu preto/roxo: **IMPORTAR APK** → escolha o seu
   `NinjaHeroesNewEraRelease.apk` → **JOGAR**.

Não precisa instalar Python nem runtime: o AppImage é autossuficiente
(menu nativo em C/SDL2 + runtime embutido, com licenças e oferta de
fonte dentro do pacote). A pilha gráfica é a do seu sistema (Mesa/
OpenGL do host), de propósito — é o que faz funcionar na HD 3000.

### Como o jogo abre

- **Tela cheia na resolução nativa do monitor**, sem borda — é o único
  modo de exibição (sem modo janela).
- **F1** dentro do jogo: monitor clean de FPS (FPS real medido).
- **F2** dentro do jogo: configurações (limite de FPS e volume aplicam
  ao vivo; o resto vale na próxima abertura, avisado na tela).
- A primeira abertura baixa o patch do servidor original — a tela de
  carregamento pode demorar; não feche. Nas próximas, abre direto.

### Onde ficam os dados (persistem entre versões)

- `~/.config/ninja-heroes-new-era/config.ini` — configurações e o APK
  importado (caminho + sha256; o APK não é copiado para o pacote).
- `~/.local/share/io.github.Jimbambuli.ApkStarter/data/com.nextgen.nh/`
  — dados do jogo: patch baixado, login e progresso local. Trocar de
  versão do AppImage **não** rebaixa o patch. Apagar essa pasta =
  começar do zero.
- `~/.local/state/ninja-heroes-new-era/logs/ultimo-jogo.log` — log da
  última sessão (é o arquivo para mandar se algo der errado; o menu
  tem uma tela **DIAGNÓSTICO** que reconhece os erros conhecidos).

Guia completo: [`docs/USO.md`](docs/USO.md) ·
Créditos: [`docs/CREDITOS.md`](docs/CREDITOS.md)

## Limpeza completa (remover entradas do menu do sistema/Niri)

A 0.4.0 **não instala** entrada `.desktop` no launcher automaticamente
— nada aparece sozinho no menu do Niri/Noctalia (nem no import, nem
no JOGAR, nem na primeira abertura; a entrada que o runtime criaria
vai p/ uma pasta privada fora do caminho de busca). Entrada só se
você clicar em Configurações → "Adicionar ao menu do sistema"
(o mesmo botão remove depois; também `--menu-entry add|remove|status`). Se versões antigas
(ou o APK Starter oficial) deixaram entradas "Ninja Heroes"/
"ApkStarter" no menu, apague as entradas e os ícones correspondentes e
atualize o banco de aplicativos:

```fish
rm -f ~/.local/share/applications/*ninja* ~/.local/share/applications/*Ninja* ~/.local/share/applications/*apkstarter* ~/.local/share/applications/*ApkStarter*
rm -f ~/.local/share/icons/hicolor/*/apps/*ninja* ~/.local/share/icons/hicolor/*/apps/*Ninja* ~/.local/share/icons/hicolor/*/apps/*apkstarter* ~/.local/share/icons/hicolor/*/apps/*ApkStarter*
update-desktop-database ~/.local/share/applications
```

Isso remove só os atalhos do menu — não apaga o AppImage, o APK
importado nem os dados/patch do jogo. Para remover tudo de verdade,
apague também o AppImage e as pastas listadas em
[Onde ficam os dados](#onde-ficam-os-dados-persistem-entre-versões).

## Windows

A 0.4.0 traz também o launcher Windows como **exe único e portátil**
(`NinjaHeroesNewEra-Windows-0.4.0.exe` na página de
[Releases](https://github.com/Salabimsgoat/NinjaHeroesPortpc/releases);
o `.zip` continua como alternativa): baixe e abra o exe, importe o seu
APK e jogue em **tela cheia na resolução nativa do monitor** (sem modo
janela), com **F1** = FPS clean e **F2** = configurações. O exe traz
só o launcher (código em [`windows/`](windows/README.md), ajuda e
licenças no botão **Sobre, ajuda e licenças**); na primeira
execução, com o seu consentimento, ele baixa o runtime oficial do
Google (emulador Android + imagem Google APIs x86_64, ~2 GB) direto
de `dl.google.com` — nenhum APK nem runtime proprietário é
redistribuído. Requisitos (virtualização/WHPX etc.) e detalhes:
[`windows/README.md`](windows/README.md).

## Compilar a partir da fonte

Requisitos: gcc, headers SDL2/zlib (menu), `appimagetool` e o runtime
upstream — a árvore binária do runtime **não** fica neste git
(ver [`docs/PUBLICACAO.md`](docs/PUBLICACAO.md)); ela é extraída do
AppImage oficial **APK Starter 0.9.6 x86_64**
(https://github.com/Jimbambuli/apk-starter/releases) conforme
[`runtime/RUNTIME.md`](runtime/RUNTIME.md), que documenta a poda e as
travas (nenhum APK do jogo, nenhuma pilha gráfica embutida).

```sh
menu/build.sh                          # menu nativo C/SDL2
make -C runtime/shim                   # shim EGL RGB565→888 + overlays F1/F2
packaging/build-appimage-v2.sh         # monta o AppImage final
```

Estrutura do repositório:

| Pasta | O quê |
|---|---|
| `menu/` | Launcher nativo C/SDL2 preto/roxo pt-BR (fonte, notices, licença da fonte) |
| `runtime/` | `run-game.sh`, shim EGL/overlays, patch upstream, licenças/oferta de fonte |
| `packaging/` | Scripts de build do AppImage, `.desktop`, ícone |
| `config/` | Perfil de tuning para HD Graphics 3000 |
| `docs/` | Uso, créditos, publicação/auditoria |
| `analysis/`, `research/`, `VIABILIDADE.md` | Análise do APK (só o relatório) e notas técnicas |
| `launcher/` | Importador Python da v1 (legado, fora do pacote atual) |
| `windows/` | Launcher Windows 0.4.0 (fonte C, README, build) |

## Licenças

- **APK Starter / Android Translation Layer (ATL)** — GPL-3.0-or-later.
- **Digitalis / Berberis** (tradução ARM64→x86_64) — Apache-2.0.
- **Shim EGL/overlay deste projeto** — GPL-3.0-or-later (fonte em
  `runtime/shim/`).
- SDL2 (zlib), stb_image/stb_truetype (domínio público/MIT),
  DejaVu Sans (licença própria em `menu/assets/DejaVu-LICENSE.txt`).
- Bibliotecas embutidas no AppImage: copyrights mantidos dentro do
  pacote (`usr/share/doc/<pacote>/copyright`).

Versões, commits exatos e a oferta de código-fonte correspondente:
[`runtime/licenses/SOURCE-OFFER.md`](runtime/licenses/SOURCE-OFFER.md).
O jogo em si **não** é open source nem é redistribuído — ver o aviso
no topo.

## Estado

Linux: jogo completo confirmado rodando liso em Intel HD Graphics 3000
(CachyOS/Niri), com patch/login do servidor original. A 0.4.0 foca
tela cheia nativa sem borda e overlay de FPS clean no F1. Limitações
honestas (login Facebook, anúncios/compras e servidor dependem dos
serviços originais) estão em [`docs/USO.md`](docs/USO.md) e
[`VIABILIDADE.md`](VIABILIDADE.md).
