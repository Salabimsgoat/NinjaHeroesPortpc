# Release v0.4.0 — notas prontas + passo a passo

> Por que este arquivo existe: o conector GitHub da Muse publica fonte
> (commit), mas **não tem ferramenta de criar Release nem de subir asset
> binário** (só leitura: `list_releases`, `get_latest_release`,
> `get_release_by_tag`), e o `gh` CLI nesta máquina não está logado na
> conta. Então a Release v0.4.0 é criada com poucos cliques no navegador,
> colando as notas abaixo. **Nunca** cole senha/token no chat para isso.

## Arquivos para anexar (4)

| Arquivo | Tamanho | SHA-256 |
|---|---|---|
| `NinjaHeroesNewEra-Linux-x86_64.AppImage` | 213.228.024 bytes (~204 MiB) | `5007624860bdf0af3c66fbbc88ce8e1f9105ca3c57c33900f43a5461eda83c1b` |
| `NinjaHeroesNewEra-Linux-x86_64.AppImage.sha256` | — | (arquivo de hash do AppImage) |
| `NinjaHeroesNewEra-Windows-0.4.0.zip` | 57.386 bytes | `b40cb4cad7d56c17b342c7f19f7d22d7b54413462189fa18e837245d904404ba` |
| `NinjaHeroesNewEra-Windows-0.4.0.zip.sha256` | — | (arquivo de hash do zip) |

## Passo a passo (cliques exatos)

1. Tenha os 4 arquivos acima baixados no seu PC.
2. Abra https://github.com/Salabimsgoat/NinjaHeroesPortpc/releases
   logado na sua conta.
3. Clique em **Draft a new release** (ou **Create a new release**).
4. Em **Choose a tag**, digite `v0.4.0` e clique em
   **Create new tag: v0.4.0 on publish**. Target: `main`.
5. Em **Release title**, cole: `Ninja Heroes New Era 0.4.0 (Linux + Windows)`
6. Em **Describe this release**, cole o bloco de notas abaixo
   (do título `## Ninja Heroes...` até o fim, sem as cercas ```).
7. Arraste os 4 arquivos para a área **Attach binaries by dropping them
   here or selecting them** (ou clique e selecione os 4). Espere o
   upload do AppImage terminar (é o arquivo grande).
8. Confira: tag `v0.4.0`, título, notas e os 4 assets listados.
   Não marque "Set as a pre-release".
9. Clique em **Publish release**.
10. Abra a página da Release publicada e confira se os 4 assets
    aparecem para download.

---

## Notas da Release (copiar daqui para baixo)

```markdown
## Ninja Heroes New Era 0.4.0 — Linux + Windows

Port comunitário de **preservação**, sem afiliação oficial com a
Kageherostudio. **Nenhum APK ou arquivo do jogo é distribuído** — cada
pessoa importa o seu próprio APK (`com.nextgen.nh`), obtido por meios
legítimos. Não há remake, demo, servidor recriado nem contorno de
autenticação: o jogo verdadeiro roda, e login/patch/progresso dependem
dos servidores originais estarem no ar.

### Linux — `NinjaHeroesNewEra-Linux-x86_64.AppImage`

1. Baixe o AppImage, dê permissão e abra (fish):
   `chmod +x NinjaHeroesNewEra-Linux-x86_64.AppImage` e
   `./NinjaHeroesNewEra-Linux-x86_64.AppImage`
2. No menu: **IMPORTAR APK** → escolha o seu APK → **JOGAR**.
3. O jogo abre **sempre em tela cheia na resolução nativa do monitor**,
   sem borda — não há modo janela.
4. **F1** = monitor clean de FPS · **F2** = configurações.
5. Nenhuma entrada é criada sozinha no menu do sistema (Niri/Noctalia
   etc.) — entrada só se você pedir em Configurações. Para remover
   entradas antigas de versões anteriores, veja "Limpeza completa" no
   README do repositório.
6. Dados/patch/login persistem entre versões (trocar de AppImage não
   rebaixa o patch): `~/.local/share/io.github.Jimbambuli.ApkStarter/`.
   Config em `~/.config/ninja-heroes-new-era/config.ini`.
7. Funciona em hardware antigo (Intel HD Graphics 3000, sem Vulkan):
   a pilha gráfica é a Mesa/OpenGL do seu sistema.

SHA-256: `5007624860bdf0af3c66fbbc88ce8e1f9105ca3c57c33900f43a5461eda83c1b`

### Windows — `NinjaHeroesNewEra-Windows-0.4.0.zip`

1. Extraia o zip e abra `NinjaHeroesNewEra.exe` (sem instalar).
2. **Importar APK** (o seu, completo com `arm64-v8a`) → **JOGAR**.
3. Na primeira vez, com o seu consentimento, o launcher baixa o runtime
   oficial do Google (~2 GB, uma vez só) direto de `dl.google.com` —
   o zip traz só o launcher, nenhum APK/runtime proprietário.
4. Tela cheia na resolução nativa do monitor, sem modo janela.
   **F1** = FPS clean · **F2** = configurações · Alt+F4 sai.
5. Requer Windows 10/11 64 bits, virtualização na BIOS e Plataforma do
   Hipervisor do Windows (WHPX) ativada — detalhes em `windows/README.md`
   no repositório.
6. Dados/patch/login persistem em `%LOCALAPPDATA%\NinjaHeroesNewEra\`.

SHA-256: `b40cb4cad7d56c17b342c7f19f7d22d7b54413462189fa18e837245d904404ba`

### Conferir os downloads

Os arquivos `.sha256` acompanham os assets. No Linux (fish):
`sha256sum -c NinjaHeroesNewEra-Linux-x86_64.AppImage.sha256`
```
