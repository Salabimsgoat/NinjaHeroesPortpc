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

### Windows — `NinjaHeroesNewEra-Windows-0.4.0.exe` (recomendado)

1. Baixe o **`.exe`** e abra — é um arquivo único e portátil, sem
   instalar e sem extrair zip. Ajuda e licenças estão dentro do app,
   no botão **Sobre, ajuda e licenças**. (O
   `NinjaHeroesNewEra-Windows-0.4.0.zip` continua como alternativa,
   com o mesmo launcher e os textos soltos.)
2. **Importar APK** (o seu, completo com `arm64-v8a`) → **JOGAR**.
3. Na primeira vez, com o seu consentimento, o launcher baixa o runtime
   oficial do Google (~2 GB, uma vez só) direto de `dl.google.com` —
   o exe traz só o launcher, nenhum APK/runtime proprietário.
4. Tela cheia na resolução nativa do monitor, sem modo janela.
   **F1** = FPS clean · **F2** = configurações · Alt+F4 sai.
5. Requer Windows 10/11 64 bits, virtualização na BIOS e Plataforma do
   Hipervisor do Windows (WHPX) ativada — detalhes em `windows/README.md`
   no repositório.
6. Dados/patch/login persistem em `%LOCALAPPDATA%\NinjaHeroesNewEra\`.

SHA-256 do exe: `63844839df7b48d6daa172f4b90fa2678b72913b7c6f21175240ac1f75894694`
SHA-256 do zip (alternativa): `b40cb4cad7d56c17b342c7f19f7d22d7b54413462189fa18e837245d904404ba`

### Conferir os downloads

Os arquivos `.sha256` acompanham os assets. No Linux (fish):
`sha256sum -c NinjaHeroesNewEra-Linux-x86_64.AppImage.sha256`
No Windows (PowerShell):
`Get-FileHash .\NinjaHeroesNewEra-Windows-0.4.0.exe -Algorithm SHA256`
