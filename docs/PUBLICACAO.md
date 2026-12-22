# Publicação no GitHub — auditoria (2026-12-22)

Repositório: https://github.com/Salabimsgoat/NinjaHeroesPortpc
Regra: **fonte + docs no git; AppImage (~204 MB) como asset de Release,
nunca no git; APK/arquivos do jogo nunca, em lugar nenhum.**

## O que sobe (fonte/docs/scripts/licenças)

- `README.md`, `.gitignore`, `VIABILIDADE.md`
- `menu/` — fonte C (`src/main.c`, stb), `Makefile`, `build.sh`,
  `README.md`, `assets/NOTICES.txt`, `assets/DejaVu-LICENSE.txt`
- `runtime/` — `run-game.sh`, `RUNTIME.md`, `shim/` (fonte C/H,
  Makefile, testes), `patches/`, `licenses/SOURCE-OFFER.md`
  (GPL ATL/APK Starter + Apache-2.0 Digitalis, commits exatos e
  oferta de fonte)
- `packaging/` — scripts de build, `.desktop`, ícone `.svg`
- `config/perfil-hd3000.ini`, `docs/` (uso, créditos, esta auditoria,
  screenshot do menu em SVG), `launcher/` (Python legado v1)
- `analysis/RELATORIO-APK.md` (só o relatório; segredos do manifest
  constatados e **não** reproduzidos), `research/*.md`

Créditos de preservação sem afiliação: topo do `README.md`,
`docs/CREDITOS.md` e tela CRÉDITOS do menu. Conferido: nenhum token,
senha ou segredo no conjunto publicável (busca por padrões de
credencial em 2026-12-22; só ocorrências são nomes de variáveis/código
upstream de redação).

## O que fica fora e por quê

| Fora | Motivo |
|---|---|
| `analysis/apk/`, `analysis/work/` (APKs, XAPK, `classes.dex`, `main.jsc`, `libcocos2djs.so`, strings extraídas) | Arquivos proprietários do jogo (Kageherostudio) — nunca redistribuir; strings podem conter tokens do manifest |
| `packaging/*.AppImage`, `packaging/parts/*.part*`, `*.bak` | Binário de ~204 MB vai como asset de Release; partes eram só transporte |
| `runtime/appdir/`, `packaging/AppDir*/` (~800 MB) | Árvore binária vendorizada do APK Starter 0.9.6; fonte/oferta em `runtime/licenses/SOURCE-OFFER.md`, obtenção em `runtime/RUNTIME.md` |
| `spike/` (APK Starter oficial baixado) | Binário upstream de terceiros, só para teste |
| `menu/nhne-menu`, `menu/libs/*.so`, `runtime/shim/*.so`, `packaging/tools/` | Binários compilados/ferramentas — recompiláveis da fonte |
| `menu/assets/*.ttf`, `background.jpg`, `menu/screenshots/*.png`, `packaging/*.png`, `media-generation-*` | Assets binários (fonte, fundo, screenshots, conceito); vão dentro do AppImage. Screenshot do README está em `docs/screenshot-menu.svg`. Se um dia versionar binário, usar Git LFS e tirar do `.gitignore` |
| `*.log`, `runtime/.vm-home/`, `runtime/.vm-test-libs/`, `__pycache__/` | Logs/caches locais, podem conter dados pessoais |
| `.env*`, `*secret*`, `*.pem`, `*.key` | Segredos — nunca pelo git/chat |

O `.gitignore` na raiz codifica esta tabela.

## Release (AppImage)

O AppImage final de cada versão sobe como **asset** da Release da tag
correspondente (ex.: `v0.4.0`), junto do sha256. Passo exato para o
coordenador, com o arquivo final pronto:

1. GitHub → repositório → **Releases** → **Draft a new release**.
2. Tag `v0.4.0` (criar nova), título `Ninja Heroes New Era 0.4.0 (Linux)`.
3. Anexar `NinjaHeroesNewEra-Linux-x86_64.AppImage` (+ arquivo
   `.sha256`), notas com: importar o próprio APK, tela cheia nativa,
   F1/F2, onde ficam dados/patch, limpeza do menu do Niri (README),
   estado do Windows e aviso de preservação sem afiliação.
4. Publicar e conferir o download/asset na página da Release.

Não criar Release duplicada/confusa de versão antiga só para ocupar
espaço: a primeira Release pública é a da versão final vigente.

## Limpeza do menu do sistema/Niri

A 0.4.0 não instala entrada `.desktop` no launcher automaticamente.
Para remover entradas antigas Ninja Heroes/ApkStarter do menu
(Niri/Noctalia ou outro), ver a seção "Limpeza completa" do
`README.md` (apagar `~/.local/share/applications/*ninja*` etc., ícones
em `~/.local/share/icons/hicolor/*/apps/` e rodar
`update-desktop-database ~/.local/share/applications`).
