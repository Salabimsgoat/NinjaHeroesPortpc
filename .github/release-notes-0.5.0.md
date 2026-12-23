# Ninja Heroes New Era 0.5.0 Stable — Native (Linux + Windows)

Port nativo de verdade: motor cocos2d-x 2.2.6 + SpiderMonkey v22
(XDR 141) rodando os scripts/assets do **seu** APK. Sem emulador
Android, sem tradução ARM. Nenhum arquivo do jogo vem nos pacotes —
o launcher importa o seu APK (`com.nextgen.nh`) e o jogo baixa o
patch oficial 1.1.1 → 2.6.4 do CDN do próprio jogo, como no Android.

## Downloads
- **Linux**: `NinjaHeroesNewEra-0.5.0-Stable-Native-x86_64.AppImage`
  (launcher preto/roxo + runtime). Rode, importe seu APK, JOGAR.
  Tela cheia na resolução do monitor, sem entrada automática no menu.
- **Windows**: `NinjaHeroesNewEra-0.5.0-Stable-Native-windows.zip`
  Extraia tudo numa pasta e abra `NinjaHeroesNewEra-Launcher.exe`.
- **Fontes**: `NinjaHeroesNewEra-0.5.0-Stable-Native-source.tar.gz`
- Hashes em `SHA256SUMS.txt`.

## Provado (VM Xvfb 1366×768, servidor oficial)
Boot → patch oficial 281 MB → `checkClientVersion` 200 → tela de
login → digitar conta/senha (senha mascarada) → criar conta → lista
de servidores → PLAY → websocket do jogo → batalha de história
(Jiraiya × Tobi) jogável. Login salvo entre aberturas.
Windows: exe PE32 recompilado com tudo; sob Wine o patch baixou
100% via WinHTTP (TLS do sistema). Gameplay no Windows real e na
HD 3000/Niri: reteste do Yuri pendente.

## Correções desta integração
- Crash `CCEditBox::create` ao montar o login (Linux sem impl de
  EditBox): campo de texto desktop inline nos dois sistemas.
- Crash em `curl_easy_cleanup` após o checkClientVersion:
  `CURLINFO_RESPONSE_CODE` escrevia `long` num `int*`.
- Patch no Windows via WinHTTP (libcurl antiga não negociava TLS
  com o CDN; redirect http→https morria com erro 35).
- WebSocket respeita `http_proxy` (CONNECT com auth, HTTP/1.1 200).
- Bindings Win32: `JS_AlreadyHasOwnProperty` (build fechando).
- Gameplay: pump fora da cena, ESC/F1, foco/alt-tab, áudio, saída limpa.
- Login: conta própria/FAST do próprio jogo; Facebook OAuth com
  `fbconnect://` usando o app id lido do seu APK; Google exige
  cliente OAuth Desktop configurado (sem contornar autenticação).

A 0.4.0 (Linux, tradução ARM) continua intacta como versão anterior.
