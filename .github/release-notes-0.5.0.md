# Ninja Heroes New Era 0.5.0 — EXPERIMENTAL Native (Linux + Windows)

> ⚠️ **Versão experimental.** A **0.4.0 continua sendo a versão estável recomendada** para jogar. Esta 0.5.0 é um teste do novo runtime nativo e pode parar na tela de loading ou na tela de login.

Port comunitário de **preservação**, sem afiliação oficial com a Kageherostudio. **Nenhum APK ou arquivo do jogo é distribuído** — cada pessoa importa o seu próprio APK (`com.nextgen.nh`), obtido por meios legítimos. Não há remake, demo, servidor recriado nem contorno de autenticação: login/patch/progresso dependem dos servidores originais estarem no ar.

## O que é o "Native"

Diferente da 0.4.0, esta versão **não usa emulador Android nem tradução ARM→x86**. O motor original do jogo (Cocos2d-JS / cocos2d-x 2.2.6) foi compilado nativamente para Linux x86_64 e Windows, e roda os scripts/assets do APK que você importar.

## Estado atual (honesto)

- ✅ Compila e abre nos dois sistemas, importa o APK e chega até a **cena de loading do jogo** (provado em VM Linux e via Wine para o Windows).
- ⚠️ **Login ainda não confirmado**: no ambiente de teste, o servidor de versão do jogo não respondeu, então não foi possível confirmar a passagem do loading para a tela de login. Na sua rede pode funcionar — ou não. Relatos ajudam!
- ⚠️ Login Facebook/Google depende de redirect liberado pelo dono do app original; sem isso, o login pode retornar indisponível. Não há contorno de autenticação.

## Linux — `NinjaHeroesNewEra-0.5.0-EXPERIMENTAL-Native-x86_64.AppImage`

```fish
chmod +x NinjaHeroesNewEra-0.5.0-EXPERIMENTAL-Native-x86_64.AppImage
./NinjaHeroesNewEra-0.5.0-EXPERIMENTAL-Native-x86_64.AppImage --import /caminho/do/seu.apk
./NinjaHeroesNewEra-0.5.0-EXPERIMENTAL-Native-x86_64.AppImage
```

Tela cheia na resolução do monitor, **F1** = FPS clean. Nenhuma entrada é criada sozinha no menu do sistema.

SHA-256: `7d4755d1c28e94e2ca70c736fbaa84612b29c5e838be24ac320d8800384e048a`

## Windows — `NinjaHeroesNewEra-0.5.0-EXPERIMENTAL-Native-windows.zip`

1. Extraia o zip numa pasta.
2. Abra o `.exe` e importe o seu APK quando pedido.
3. Sem instalar emulador, sem baixar runtime do Google — é só o jogo nativo.

SHA-256: `ac54a20f94aea4f39c952aba5ef055ab4b7393e8fa26fc92926be5549c5b2740`

## Conferir os downloads

Os arquivos `.sha256` acompanham os assets. No Linux (fish): `sha256sum -c NinjaHeroesNewEra-0.5.0-EXPERIMENTAL-Native-x86_64.AppImage.sha256`

No Windows (PowerShell): `Get-FileHash .\NinjaHeroesNewEra-0.5.0-EXPERIMENTAL-Native-windows.zip -Algorithm SHA256`

## Remover a experimental

Linux (fish) — apaga só a experimental, sem tocar na 0.4.0 nem no seu APK:

```fish
rm -f ~/Downloads/NinjaHeroesNewEra-0.5.0-EXPERIMENTAL-Native-x86_64.AppImage
rm -rf ~/.local/share/ninja-heroes-new-era-experimental ~/.config/ninja-heroes-new-era-experimental
```

Windows (PowerShell) — apaga a pasta extraída e os dados da experimental:

```powershell
Remove-Item -Recurse -Force "$env:LOCALAPPDATA\NinjaHeroesNewEraExperimental" -ErrorAction SilentlyContinue
# e apague a pasta onde você extraiu o zip
```

Código-fonte dos dois builds acompanha a release (`*-source.tar.gz`).
