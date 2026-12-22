# Ninja Heroes New Era — Windows (0.4.0)

Projeto comunitário de preservação, **sem afiliação oficial** com a
Kageherostudio, Google ou Microsoft. O jogo roda de verdade (o APK original,
login Facebook e patch do servidor original) — nada de demo ou simulação.

## Como jogar

1. Baixe **`NinjaHeroesNewEra-Windows-0.4.0.exe`** e abra — é um exe
   único e portátil, sem instalar e sem extrair zip. (O
   `NinjaHeroesNewEra-Windows-0.4.0.zip` continua como alternativa, com
   o mesmo launcher e os textos soltos.) Ajuda e licenças também estão
   dentro do app, no botão **Sobre, ajuda e licenças**.
2. **Importar APK**: selecione o APK do jogo que você já tem
   (`com.nextgen.nh`, precisa ser o APK completo com `arm64-v8a`).
   O launcher valida e guarda uma cópia.
3. **JOGAR**: na primeira vez ele pede consentimento e baixa o runtime
   oficial do Google (~2 GB, uma vez só — ver abaixo). Depois o Android
   abre **em tela cheia na resolução nativa do seu monitor** e o jogo
   entra sozinho. Não tem modo janela.
4. No jogo: **F1** mostra/esconde o FPS (clean, canto superior esquerdo),
   **F2** abre as configurações. Para sair, feche a janela do jogo
   (Alt+F4).

## Requisitos

- Windows 10 (1803+) ou 11, 64 bits; ~8 GB de disco livres; 8 GB de RAM
  recomendados (o Android usa 4 GB por padrão, ajustável no F2).
- **Virtualização ligada na BIOS** e **Plataforma do Hipervisor do
  Windows (WHPX)** ativada: Configurações → Aplicativos → Recursos
  opcionais → Mais recursos do Windows → marcar "Plataforma do Hipervisor
  do Windows" → reiniciar. Sem isso o emulador oficial fica inviável —
  o launcher avisa antes de abrir.
- Internet na primeira execução (download do runtime + patch do jogo).

## O que é baixado, e por quê (transparência)

Este exe contém **só o launcher** (código nosso, MIT). Ele **não**
embute o APK nem nenhum runtime proprietário, porque as licenças não
permitem redistribuir. Na primeira execução, com o seu consentimento, o
launcher baixa **direto do servidor oficial do Google**
(`dl.google.com`), conferindo o SHA-1 publicado no manifesto oficial:

- Android Emulator oficial (~450 MB);
- imagem Android 14 **Google APIs x86_64** (~1,5 GB) — é ela que traz a
  tradução ARM64→x86_64 do Google (`libndk_translation`), que faz a
  biblioteca ARM do jogo rodar no PC x86_64;
- platform-tools (`adb`, pequeno).

Ao aceitar, você aceita os Termos do Android SDK:
https://developer.android.com/studio/terms
Tudo fica em `%LOCALAPPDATA%\NinjaHeroesNewEra\` e pode ser apagado
quando quiser (apagar a pasta remove runtime, dados e patch).

## Dados, patch e login

Persistentes em `%LOCALAPPDATA%\NinjaHeroesNewEra\avd\NHNE.avd\`
(disco do Android virtual). Fechar e reabrir **não** rebaixa o patch nem
desloga. Atualizar o launcher também não apaga nada. Só apaga se você
excluir a pasta acima manualmente.

## Configurações (F2)

GPU `host` (placa de vídeo real, padrão) ou `software` (se a tela ficar
preta/estranha no seu driver), RAM do Android (2/4/6 GB), núcleos de CPU
(2/4/6) e overlay de FPS ligado/desligado. Valem na próxima abertura.
A resolução é sempre a nativa do monitor principal — sem opção de janela.

## Problemas comuns

- **"Aceleração WHPX não disponível"**: ative a Plataforma do Hipervisor
  do Windows e a virtualização na BIOS (acima) e reinicie.
- **Tela preta no jogo**: F2 → GPU `software` → reabra. Atualizar o
  driver de vídeo também ajuda.
- **Primeira abertura lenta**: download (~2 GB) + primeiro boot do
  Android + patch do jogo. As próximas são bem mais rápidas.
- **Login Facebook**: é o do próprio jogo/servidor original; se o
  servidor sair do ar, não há o que o launcher faça (não recriamos
  servidor nem contornamos autenticação).

## Alternativa manual (emuladores de terceiros)

BlueStacks, LDPlayer e MuMu Player também rodam o APK no Windows e são
produtos de consumo feitos para jogar — mas são proprietários, com
anúncios/contas próprias, e não podem ser embutidos nem redistribuídos
por nós. Se preferir um deles, instale pelo site oficial do fabricante e
instale o seu APK por lá; o launcher oficial acima é o caminho
suportado por este projeto.

## Código-fonte

`src/main_win.c` + `src/nhne_core.c` (MIT). Build cross a partir do
Linux: `./build.sh` (mingw-w64). Pesquisa de rotas/licenças:
`../research/WINDOWS.md`.
