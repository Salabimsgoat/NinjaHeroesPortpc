# Dados/patch — onde ficam, persistem? (frente C, v3 0.3.0)

Resposta curta: **o patch/dados do jogo persistem** entre aberturas e entre
versões do AppImage — nada no nosso caminho apaga a pasta do app. O que
**recria a cada abertura** (e provavelmente é parte da lentidão) é o cache
dex2oat do *runtime* (boot image + jars do ATL), porque o nome dos arquivos
de cache embute o caminho de montagem do AppImage, que muda a cada execução.
Correção pronta no fim deste arquivo (symlink de caminho estável).

## Mapa real (com.nextgen.nh)

Base (definida em `runtime/run-game.sh`, réplica do apprun oficial):
`XDG_DATA_HOME` → `~/.local/share/io.github.Jimbambuli.ApkStarter` e
`XDG_CACHE_HOME` → `~/.cache/io.github.Jimbambuli.ApkStarter`
(se o usuário tiver `XDG_DATA_HOME`/`XDG_CACHE_HOME` próprios, é
`$XDG_DATA_HOME/io.github.Jimbambuli.ApkStarter` etc.).
É a **mesma pasta do APK Starter oficial** — se o Yuri rodou o jogo pelo
ApkStarter avulso antes, instalação/login/patch foram reaproveitados.

```
~/.local/share/io.github.Jimbambuli.ApkStarter/
  apps/
    com.nextgen.nh.apk        cópia instalada do APK (66 MB) — é ESTA que roda
    com.nextgen.nh.json/.png/.started
  data/com.nextgen.nh/        = ANDROID_APP_DATA_DIR (launch.py: build_env)
    apk-starter.json          tamanho de janela lembrado
    com.nextgen.nh.apk_/      pasta de dados do app Android (ATL: <apk>_ )
      files/                  getFilesDir() — patch/hot-update do Cocos cai aqui
      cache/                  getCacheDir() (ex.: berberis_extract)
      code_cache/  databases/ (jsb.sqlite)  shared_prefs/ (login FB etc.)
      lib/libcocos2djs.so     .so extraída do APK (extract_natives)
      res/                    ícone/recursos extraídos
  settings.json, window.json, logs/
~/.cache/io.github.Jimbambuli.ApkStarter/
  art/x86_64/*.oat/.vdex/.art cache dex2oat (dalvik-cache) — ver problema abaixo
  apk-starter/                locks, apkinfo, estado do dexopt (json)
  mesa_shader_cache/          shaders Mesa (persiste, 1,6 MB na VM)
  atl/window-icons/
~/.config/ninja-heroes-new-era/config.ini     nosso menu (APK importado etc.)
~/.local/state/ninja-heroes-new-era/logs/     nosso log
$XDG_RUNTIME_DIR/nhne-loaders-*.cache, nhne-digitalis-*   STATE_DIR (tmpfs,
                              some no logout; recriar é barato: symlinks+sed)
```

Evidência: estrutura conferida no código (`paths.py`, `launch.py`,
`dexopt.py`, `cli.py` em `runtime/appdir/.../apk_starter/`) e na árvore real
do teste de VM (`runtime/.vm-home/...`, jogo chegou à tela inicial):
`apps/` 66 MB, `data/` 16 MB (quase tudo a `.so` extraída), `art/` 182 MB.
Na VM o patch **não** foi baixado (sem login/interação), então o subdiretório
exato do patch dentro de `files/` não foi observado — é o destino padrão do
hot-update do Cocos2d-x (writable path = `getFilesDir()`). Confirmar na
máquina do Yuri (fish):

```fish
du -sh ~/.local/share/io.github.Jimbambuli.ApkStarter/data/com.nextgen.nh/com.nextgen.nh.apk_/*
du -sh ~/.cache/io.github.Jimbambuli.ApkStarter/*
```

## Persiste ou rebaixa?

- **Patch/dados/login: persistem.** Nenhum código nosso ou do apk-starter
  apaga `data/com.nextgen.nh` no caminho normal. Só apaga se chamarem
  explicitamente `--remove`/clear-data da GUI do apk-starter (não usamos).
- **Entre versões do AppImage: persistem.** A pasta é fora do AppImage e o
  nome não muda com a nossa versão. Trocar 0.2.0 → 0.3.0 não rebaixa patch.
- **Reimportar o mesmo APK: não reinstala.** O menu passa o APK original
  (ex.: `~/Downloads/...`) a cada JOGAR; `cli.py:_start` compara
  `version_code`/`version_name` com o instalado — igual ⇒ roda a cópia de
  `apps/` direto, sem recopiar nem mexer nos dados.
- **APK de versão diferente: reinstala por cima** (copia p/ `apps/`,
  dexopt QUICK + FULL em background, reextrai `.so` se mais nova), mas
  **`data/` fica intacta** — patch/login sobrevivem (o jogo pode, por conta
  própria, invalidar patch antigo ao trocar de versão; isso é dele).
- Se o jogo mostra "baixando patch" toda vez mesmo assim, aí é o próprio
  jogo não marcando o patch como concluído (ex.: fechar no meio, ou ele
  checa versão no servidor a cada abertura e baixa só o delta) — não é
  apagamento nosso. O `du` acima antes/depois de abrir confirma.

## O que recria a cada abertura (suspeito da lentidão)

Cache dex2oat do runtime. Em `dexopt.py`, o nome do arquivo de cache é o
caminho absoluto do jar com `/`→`@`
(`cache_file()`), e os jars do runtime vivem sob o prefixo
`$ROOT/usr/lib/apk-starter`, onde `$ROOT` é a montagem do AppImage
(`/tmp/.mountNinjaXXXXXX`, **aleatória a cada execução**). Logo:

- `runtime_ready()` exige os `.oat` com o nome do mount atual ⇒ **falha
  toda abertura** ⇒ `ensure_runtime()` roda `dalvikvm` (gera boot image) +
  dex2oat do `ghax.jar` **antes do jogo abrir**, toda vez.
- Os `.oat` dos mounts antigos **nunca são limpos** (só tmp `.apk-starter-*`
  >1 h): cada abertura deixa ~100 MB+ órfãos em `~/.cache/.../art/x86_64/`
  (na VM, um único prefixo = 182 MB incluindo o app).
- O dexopt **do jogo** (`apps/com.nextgen.nh.apk`, caminho estável) persiste
  e não recompila; mas o boot image novo pode invalidar o oat do app na
  prática (ART confere checksum/localização) e o FULL em background
  (SCHED_IDLE+nice 19) compete no i5-2450M de 2 núcleos durante o jogo.
- Idem, menor: `STATE_DIR` (loaders.cache + raiz Digitalis) é chaveado por
  `cksum` do caminho do mount ⇒ recria symlinks a cada abertura (barato).

Ou seja: não é o patch rebaixando; é compilação dex2oat do runtime repetida
+ acúmulo de cache. Isso pesa na abertura e pode vazar pro início do jogo.

## Correção p/ integração (NÃO aplicada — fora do meu escopo de edição)

### 1) `runtime/run-game.sh`: caminho estável via symlink

Logo após o bloco que define `ROOT`/`PREFIX` (e antes de qualquer uso),
apontar `ROOT` pra um symlink de nome fixo. Testei na VM que `dladdr()`
devolve o caminho do symlink (não o resolvido) quando a lib é carregada via
`LD_LIBRARY_PATH` com symlink — é disso que o nome do cache do ART depende
(comentário em `dexopt.py`: jars achados via `dladdr()` + `/../java/dex`).
Com isso prefixo, `BERBERIS_SYSTEM_ROOT`, loaders.cache e nomes de `.oat`
ficam idênticos entre aberturas e versões (enquanto o build-info do runtime
for o mesmo; se o runtime mudar, `runtime_key` muda e recompila uma vez, que
é o comportamento certo).

```sh
# Caminho estável p/ o runtime: o mount do AppImage muda a cada abertura e
# o nome do cache dex2oat embute o caminho dos jars — sem isto o boot image
# + ghax recompilam TODA abertura e os .oat antigos acumulam em ~/.cache.
# Symlink de nome fixo => prefixo idêntico sempre (dladdr devolve o caminho
# do symlink). Só quando ROOT é mount temporário; no repo fica como está.
case $ROOT in
    /tmp/.mount*|"${TMPDIR:-/tmp}"/.mount*)
        _stable=${XDG_CACHE_HOME:-$HOME/.cache}/nhne-runtime-root
        mkdir -p "$(dirname "$_stable")" 2>/dev/null
        if ln -sfn "$ROOT" "$_stable.tmp.$$" 2>/dev/null && \
           mv -Tf "$_stable.tmp.$$" "$_stable" 2>/dev/null; then
            ROOT=$_stable
            PREFIX=$ROOT/usr/lib/apk-starter
        else
            rm -f "$_stable.tmp.$$"
        fi
        ;;
esac
```

Notas: `SELF` continua resolvido (`readlink -f`) — callbacks
`APK_STARTER_PROGRAM` seguem apontando pro `run-game.sh` real, ok.
Validar na VM/máquina do Yuri: abrir 2× e conferir que a 2ª não imprime
"Preparing the Android runtime…" e que `ls ~/.cache/io.github.../art/x86_64`
não ganha arquivos novos. Se o ART canonicalizar o caminho em algum ponto e
continuar recompilando, plano B é extrair `usr/` uma vez p/
`~/.local/share/ninja-heroes-new-era/runtime-<build-info>/` (544 MB, cópia
única) e rodar de lá.

Limpeza única dos órfãos já acumulados (rodar com o jogo fechado; pode ir
no run-game.sh atrás de marcador, ou só orientar o Yuri):

```fish
rm -f ~/.cache/io.github.Jimbambuli.ApkStarter/art/x86_64/tmp@.mount*
```

### 2) `menu/src/main.c`: Diagnóstico mostrar pasta + tamanho dos dados

Helper (perto de `file_size`, linha ~47; `dirent.h`/`sys/stat.h` já incluídos):

```c
static long long dir_size(const char *path){
    DIR *d=opendir(path); if(!d) return -1;
    long long total=0; struct dirent *e;
    while((e=readdir(d))){
        if(!strcmp(e->d_name,".")||!strcmp(e->d_name,"..")) continue;
        char p[PATH_MAX]; snprintf(p,sizeof p,"%s/%s",path,e->d_name);
        struct stat st; if(lstat(p,&st)!=0) continue;
        if(S_ISDIR(st.st_mode)){ long long s=dir_size(p); if(s>0) total+=s; }
        else total+=st.st_size;
    }
    closedir(d); return total;
}
```

Em `doctor_lines()`, antes de `ADD("Config: ...")`:

```c
    { const char *dh=getenv("XDG_DATA_HOME"), *ch=getenv("XDG_CACHE_HOME");
      char data[PATH_MAX], cache[PATH_MAX];
      snprintf(data,sizeof data,"%s/io.github.Jimbambuli.ApkStarter/data/com.nextgen.nh",
               (dh&&*dh)?dh:"");
      if(!dh||!*dh) snprintf(data,sizeof data,
          "%s/.local/share/io.github.Jimbambuli.ApkStarter/data/com.nextgen.nh",home);
      snprintf(cache,sizeof cache,"%s/io.github.Jimbambuli.ApkStarter",
               (ch&&*ch)?ch:"");
      if(!ch||!*ch) snprintf(cache,sizeof cache,
          "%s/.cache/io.github.Jimbambuli.ApkStarter",home);
      long long ds=dir_size(data), cs=dir_size(cache);
      if(ds>=0) ADD("Dados/patch do jogo: %.1f MB (persistem entre aberturas)",
                    ds/1048576.0);
      else ADD("Dados/patch do jogo: ainda nao baixados");
      ADD("     %s",data);
      if(cs>=0) ADD("Cache do runtime (dex2oat/shaders): %.1f MB",cs/1048576.0);
    }
```

E subir o teto de linhas de 24 p/ 32 nos três lugares:
`cmd_doctor` (`char lines[24][256]` + `doctor_lines(...,24)`),
`draw_doctor` (idem) — conferir se a tela do Diagnóstico rola/cabe.
