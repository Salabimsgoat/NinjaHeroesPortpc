# Ninja Heroes New Era — Relatório de análise do APK (Frente 1)

Data: 2026-12-22. Escopo: somente `~/workspace/ninja-heroes-new-era/analysis/`.
Cópias obtidas apenas para análise local, **sem redistribuição, sem mod, sem contornar autenticação**.
Segredos/tokens presentes no manifest (ex.: ClientToken do Facebook, TD_APP_ID) foram
apenas constatados como presentes e **não** são reproduzidos aqui.

## 1. Resumo executivo

- **Download: CONSEGUIDO, por duas rotas independentes**, e os dois artefatos se
  confirmam mutuamente (mesmo `classes.dex`, mesma `libcocos2djs.so` arm64, byte a byte).
  1. **APK oficial universal** direto do site que o Yuri indicou
     (`https://www.ninjaheroesnewera.com/download/NinjaHeroesNewEraRelease.apk`,
     link "DOWNLOAD" da página inicial): 68.856.528 bytes, versionName 1.1.1,
     **versionCode 4**, contém **arm64-v8a + armeabi-v7a**.
  2. **Bundle da Play Store via APKPure** (XAPK): base APK versionCode **5** +
     splits de idioma/densidade + `config.arm64_v8a.apk`. É a variante que estava
     na Play Store (saiu em jan/2023).
- **Engine: Cocos2d-x 2.2.6 com bindings JavaScript (Cocos2d-JS) + SpiderMonkey v22.**
  Não é Unity, não é Cocos Creator, não é libGDX/GameMaker/Construct.
  A lógica do jogo é JavaScript compilado em `assets/UI/main.jsc`
  (bytecode XDR do SpiderMonkey, 3.493.630 bytes).
- **Nativa única: `libcocos2djs.so`** (tudo estático dentro dela: engine, SpiderMonkey,
  libcurl 7.52.1, OpenSSL, libwebsockets, Chipmunk, libpng 1.6.16, tinyxml2, sqlite JSB).
  - arm64-v8a: 15.952.848 bytes, ELF64 AArch64, stripped.
  - armeabi-v7a: 13.222.296 bytes, ELF32 ARM EABI5, VFPv3 + NEONv1, Thumb-2, stripped.
- **Gráficos: OpenGL ES 2.0** (`glEsVersion=0x00020000`, required=true; `DT_NEEDED libGLESv2.so`;
  131 símbolos `gl*` importados, todos GLES2 clássicos). Sem Vulkan, sem GLES3.
  → Na HD Graphics 3000 isso mapeia para OpenGL desktop 3.3/GLSL 1.40 sem compute — viável.
- **Áudio: sem OpenSL ES / AAudio / FMOD / Wwise.** CocosDenshion `SimpleAudioEngine`
  nativo chama via JNI as classes Java `org.cocos2dx.lib.Cocos2dxMusic` (MediaPlayer,
  música) e `Cocos2dxSound` (SoundPool, efeitos). 171 MP3 em `assets/sound/`.
- **Rede do jogo:** `assets/VERSION` =
  `{"v":"1.1.1","c":"patch.kageherostudio.com","s":"kageherostudio.com","ch":"108","d":"false"}`
  → servidor de patch `patch.kageherostudio.com`, host principal `kageherostudio.com`,
  canal 108. Transporte nativo: libcurl (HTTP) + libwebsockets (WebSocket exposto ao JS,
  `jsb_websocket`). Endpoints finos de login/gameplay ficam dentro do `main.jsc`
  compilado (não legíveis por `strings`).
- **Auth/salvamento (só identificação):** login **Facebook** (SDK completo:
  `com.facebook.LoginActivity`, `UserFacebook`, `ChannelCall.onLoginResult` JNI) e
  callbacks de canal AnySDK/CocosPlay (`nativeOnUserResult`, `getLoginServerIP/ID`).
  Sem Firebase Auth, sem Play Games sign-in como fluxo principal (classes GMS games/plus
  existem no dex como dependência transitiva antiga, sem activity de login no manifest).
  Salvamento é do lado do servidor (jogo online); local há SharedPreferences (SDKs).
- **SDKs:** Facebook (login/share/gamingservices/appevents), AdMob (GMS Ads,
  `AdActivity` + `InAppPurchaseActivity`), **Pokkt** (vídeo ads,
  `com.app.pokktsdk.*`, `ChannelCall.onPlayPokktAd`), **AppsFlyer 6.3.2**,
  Google Analytics + Tag Manager (legado), **TalkingData** (`TD_APP_ID`/`TD_CHANNEL_ID`),
  AnySDK/CocosPlay (stubs de canal), **Google Play Billing 5.0.0**
  (`billing.properties`, `ProxyBillingActivity`). **Sem** Firebase (só 5 menções
  incidentais), sem Unity Ads/AppLovin/ironSource/Vungle/Chartboost, sem Crashlytics.
- **Manifest:** minSdk **15** (Android 4.0.3), target/compileSdk **32** (Android 12),
  landscape, activity principal `com.tips.learning.colors.MyGame`
  (subclasse de `org.cocos2dx.lib.Cocos2dxActivity`), **nenhum `<service>`**,
  10 activities, 6 receivers, 2 providers (ambos Facebook), 17 permissões.
- **Assets em formatos abertos/clássicos do Cocos2d-x 2.x:** 1.469 PNG (47,5 MB),
  288 plist (atlas TexturePacker), 184 `.ccbi` (CocosBuilder, magic `ibcc`),
  145 `.ExportJson` (armatures CocoStudio, 16,7 MB), 171 MP3, XMLs de armature.
  Nada de OBB, nada de asset bundle proprietário fechado.

## 2. Tentativas de download (evidência)

| Rota | Resultado |
|---|---|
| `https://apkpure.net/ninja-heroes-newera/com.nextgen.nh/download` | **403** Cloudflare challenge (`Cf-Mitigated: challenge`) |
| `https://apkpure.com/ninja-heroes-newera/com.nextgen.nh[/download]` | **403** Cloudflare challenge |
| `https://d.apkpure.com/b/APK/com.nextgen.nh?version=latest` | **403** Cloudflare challenge |
| `https://d.cdnpure.com/b/APK/com.nextgen.nh?version=latest` | **302 → 200**, 56.429.172 bytes (base split, sem `lib/`) |
| `https://d.cdnpure.com/b/XAPK/com.nextgen.nh?version=latest` | **302 → 200**, 73.704.380 bytes (base + 19 splits, incl. arm64) |
| `https://ninja-heroes-newera.en.uptodown.com/android[/download]` | 200 na página (59,88 MB, SHA256 publicado `c6f58bd9…b953`, arm64), mas botão exige Turnstile — não baixado por essa rota |
| `https://ninja-heroes-newera.apkcafe.pt/download/latest` | 200; metadados completos (arm64 59,88 MB / v7a 59,89 MB, MD5 e certificado publicados); CDN `s-03.filesincloud.com` respondeu **403** (nginx/Cloudflare) mesmo com token fresco |
| `https://apkcombo.com/ninja-heroes-new-era/com.nextgen.nh/` | **410 Gone** |
| `https://www.apkmirror.com/apk/kageherostudio/ninja-heroes-new-era/` | conexão encerrada (curl exit 52) |
| `https://apkfab.com/...`, `apkmonk`, `apkgk`, `apk.support` | 403/404/sem o app |
| `https://www.pgyer.com/apk/apk/com.nextgen.nh/download` | 200 mas página anti-bot JS (cookie `acw_sc__v2`), sem arquivo |
| **`https://www.ninjaheroesnewera.com/`** | **200**; HTML contém link oficial `/download/NinjaHeroesNewEraRelease.apk` |
| **`https://www.ninjaheroesnewera.com/download/NinjaHeroesNewEraRelease.apk`** | **200**, `application/vnd.android.package-archive`, 68.856.528 bytes, Last-Modified 2022-08-30 |

Nenhum APK mod foi usado (resultados "mod/unlimited money" da busca foram ignorados).

### Arquivos salvos em `analysis/apk/` (fora de qualquer pacote)

| Arquivo | Bytes | SHA-256 |
|---|---:|---|
| `NinjaHeroesNewEraRelease-official.apk` | 68.856.528 | `08775bed61c85fbcf05c9df7282dbf98cd0f4f5ffec728944809eced99818982` |
| `Ninja_Heroes_NewEra_1.1.1_APKPure.apk` (base split) | 56.429.172 | `21e70493ccfe47184e5706ff522f3f111529a9a15e7fa4c99e8c5e08f821cb4c` |
| `Ninja_Heroes_NewEra_1.1.1_APKPure.xapk` | 73.704.380 | `abdf74becfd13651f9a2fc8cdf708e2d15fb5f51d69697471ef9cdacf8044d3e` |

### Autenticidade / conferência cruzada

- `classes.dex` idêntico nos dois: SHA-256
  `9d3d80f563c834a1ea886826ea43b85f9ebd4a27725da5cb0f33b0d179528d73` (4.855.624 bytes).
- `lib/arm64-v8a/libcocos2djs.so` idêntica nos dois: SHA-256
  `9ffaaeba892cb81697fdd8a55d92497ae639e49fad78cf99f27ca7bd669885c7`.
- Bundle APKPure assinado com a chave de distribuição do Google Play
  (subject `CN=Android, O=Google Inc.`, SHA-256 do certificado
  `1EFC2285D695FD68F23E918B3B3552E9E9303D4B72617D4E6D57A33485421D97`,
  confere com o publicado pelo apkcafe; `META-INF/BNDLTOOL.*`, `stamp-cert-sha256`,
  `res/xml/splits0.xml`, `isSplitRequired=true`).
- APK oficial do site assinado com chave própria de distribuição direta
  (subject/issuer `CN=nh`, válido 2022-06-27 → 2047-06-21, SHA-256
  `F9E45728525D9C45E019211D330BC786E52233F325339A741E0F845B10E37B0E`).
  Mesmo conteúdo de jogo, versionCode 4 (o bundle da Play é o 5) — ou seja,
  o site distribui a build universal anterior ao último upload da Play,
  mas dex/nativo/assets são os mesmos da 1.1.1.

## 3. Estrutura do pacote

Base (bundle): 3.033 entradas, 80.211.196 bytes descompactados.
Oficial universal: 3.805 entradas, 110.911.218 bytes descompactados
(diferença = as duas `.so` + recursos de densidade/idioma embutidos).

Por extensão (base): PNG 1.469 (47,5 MB), XML 411, plist 288 (1,55 MB),
`.ccbi` 184 (0,30 MB), MP3 171 (4,04 MB), `.ExportJson` 145 (16,75 MB),
`.jsc` 1 (3,49 MB), dex 1 (4,86 MB), `resources.arsc` 196 KB, resto AndroidX/Kotlin.

Assets: `assets/UI/image/**` 1.196 arquivos, `assets/UI/ccb/**` 184,
`assets/armatures/Export/**` 441, `assets/armatures/resXML-iphonehd/**` 324,
`assets/sound/*.mp3` 171, `assets/UI/main.jsc`, `assets/UI/fileLookup.plist`,
`assets/VERSION`. Maiores arquivos: `mainAction.ExportJson` 7,69 MB,
`classes.dex` 4,86 MB, `main.jsc` 3,49 MB, atlas PNG até 2048×2048.
Sem OBB, sem splits de asset além dos de idioma/densidade do bundle
(16 idiomas + `config.xhdpi` + `config.arm64_v8a` no XAPK; **o XAPK não traz
split armeabi-v7a** — a v7a só veio no APK oficial universal).

## 4. Engine e código do jogo

Evidências diretas nas strings da `.so` (caminhos de build vazados no binário):

```
/Users/wubin/myspace/workspace/client_build/cocos2d-x-2.2.6/projects/MyGame/
  proj.android.lyto.en.hl_reborn_colors.facebookshare/../../../cocos2dx/CCDirector.cpp
  .../extensions/CCBReader/CCBReader.cpp
  .../extensions/CocoStudio/Armature/CCArmature.cpp
  .../scripting/javascript/bindings/jsb_websocket.cpp
/Users/wubin/Downloads/Spidermonkey-v22-arm64/js/src/jsinfer.cpp
/Users/minggo/SourceCode/cocos2d-x-3rd-party-libs-src/contrib/install-android/arm64/...
```

- **Cocos2d-x 2.2.6** (2014) + **Cocos2d-JS** (bindings JSB) + **SpiderMonkey 22**.
  Projeto `MyGame`, variante `lyto.en.hl_reborn_colors.facebookshare`
  (herança do "Ninja Heroes Reborn"/Lyto; o pacote Java `com.tips.learning.colors`
  e classes `ChannelCall`/`NativeCall`/`MyGame` confirmam reuso de base antiga).
- Lógica em **`assets/UI/main.jsc`**: bytecode XDR do SpiderMonkey
  (entropia 4,54; primeira string legível é o caminho de origem
  `.../Resources/UI/main.js`). Não é JS em texto nem XXTEA óbvio por `strings`;
  endpoints/URLs do gameplay estão dentro dele.
- UI em **CocosBuilder** (`.ccbi`, magic `ibcc`, ex.: `MainScene.ccbi` com
  `CCLayer`, `anchorPoint`, `touchEnabled`) e animações **CocoStudio Armature**
  (`.ExportJson` + plist/PNG). Física **Chipmunk** compilada (bindings JSB).
- Compiladores (`.comment` da `.so`): GCC 4.9 / clang 3.5 / Android clang 5.0.300080.
  25.481 símbolos dinâmicos (não é totalmente "fechada": JNI e JSB exportados).

### JNI (exportados)

`JNI_OnLoad`, `Java_org_cocos2dx_lib_Cocos2dxRenderer_nativeInit/nativeRender/
nativeTouchesBegin/Move/End/Cancel/nativeKeyDown/nativeInsertText/nativeOnPause/Resume`,
`Cocos2dxHelper_nativeSetApkPath`, `Cocos2dxBitmap_nativeInitBitmapDC`,
`Cocos2dxAccelerometer_onSensorChanged`, `Cocos2dxETCLoader_nativeSetTextureInfo`,
`Java_com_tips_learning_colors_ChannelCall_onLoginResult/onPayResult/onPlayPokktAd/onShareSucc`,
`Java_com_jelly_hy_NativeCall_onPressExit`,
`Java_com_anysdk_framework_NativeInvoker_nativeOn{User,Pay,Ads,Share,Social,Push,REC,Custom}Result`
(+ `getLoginServerIP/ID`, `nativeGetFrameworkVersion`) e os espelhos
`Java_com_cocos_play_runtime_CocosRuntimeBridge_*` (stubs de 4 bytes — canal desligado).

### Dependências nativas (`readelf -d`, ambas ABIs)

`libGLESv2.so, liblog.so, libz.so, libdl.so, libstdc++.so, libm.so, libc.so`
— só isso. Sem `libEGL` (EGL vem do `GLSurfaceView` Java), sem OpenSL/AAudio,
sem Vulkan. Tudo o resto é estático: SpiderMonkey, libcurl 7.52.1, OpenSSL 1.1
(paths `engines-1.1`), libwebsockets, Chipmunk, libpng 1.6.16, tinyxml2, sqlite (JSB).

## 5. Manifest (parse binário próprio + conferência com androguard 4.1.4)

- package `com.nextgen.nh`, versionName `1.1.1`, versionCode **5** (bundle) / **4** (oficial),
  minSdk **15**, targetSdk **32**, compileSdk 32, `installLocation=auto`.
- `uses-feature glEsVersion=0x00020000 (OpenGL ES 2.0) required=true`.
- Application: `androidx.multidex.MultiDexApplication` (dex único de 4,86 MB;
  multidex é herança), `extractNativeLibs=false` no bundle.
- Activity principal: **`com.tips.learning.colors.MyGame`**, exported, landscape
  (`screenOrientation=0`), MAIN/LAUNCHER.
- Activities (10): MyGame, `com.facebook.LoginActivity`, `com.facebook.FacebookActivity`,
  `com.facebook.CustomTabActivity` (+Main, deep link `fbconnect://cct.com.nextgen.nh`),
  `com.google.android.gms.ads.AdActivity`,
  `com.google.android.gms.ads.purchase.InAppPurchaseActivity`,
  `com.app.pokktsdk.PokktManager`, `com.app.pokktsdk.PlayVideoCampaignActivity`,
  `com.android.billingclient.api.ProxyBillingActivity`.
- **Services: nenhum.** Receivers (6): `NotificationReceiver` (push legado C2DM),
  AppsFlyer/Analytics/AdMob install-referrer, 2 do Facebook (token).
  Providers (2): FacebookContentProvider + FacebookInitProvider.
- Meta-data: Facebook ApplicationId + ClientToken (presentes, redigidos aqui),
  `TD_APP_ID`/`TD_CHANNEL_ID` (TalkingData), `videoDelegate=PokktCustomEventInterstitial`,
  `com.google.android.play.billingclient.version`, `android_NH_EN` (canal).
- Permissões (17): INTERNET, ACCESS_NETWORK_STATE, ACCESS_WIFI_STATE, WAKE_LOCK,
  VIBRATE, READ/WRITE_EXTERNAL_STORAGE, GET_TASKS, RESTART_PACKAGES,
  KILL_BACKGROUND_PROCESSES, ACCESS_SURFACE_FINGER, GET_ACCOUNTS, USE_CREDENTIALS,
  `com.android.vending.BILLING`, `com.google.android.c2dm.permission.RECEIVE`,
  `com.google.android.gms.permission.AD_ID`,
  `com.google.android.finsky.permission.BIND_GET_INSTALL_REFERRER_SERVICE`.

## 6. Rede, auth, ads, IAP (identificação apenas)

- **Servidores do jogo:** `patch.kageherostudio.com` (patch/atualização) e
  `kageherostudio.com` (principal), canal `108`, via `assets/VERSION`.
  Transporte: HTTP (libcurl+OpenSSL) e **WebSocket** (libwebsockets, binding JS).
  URLs legíveis na `.so` são só banners/news
  (`kageherostudio.com/news/`, `mobilegameupdate.net/images/banner*`,
  `redgamestudio.com/...`) — gameplay/login estão no `main.jsc`.
  Site oficial também expõe `kageherostudio.com/payment/login.php` (pagamento web).
- **Auth:** Facebook Login (SDK + `UserFacebook` + `ChannelCall.onLoginResult`);
  canal AnySDK/CocosPlay presente mas com stubs (provável legado desligado).
  Sem Firebase Auth; GMS `games`/`plus`/`auth` no dex são dependência antiga do
  Play Services monolítico, sem fluxo no manifest. Conta/progresso: servidor.
- **Ads:** AdMob (GMS Ads, 144 classes `gms/ads`, AD_ID) + Pokkt vídeo
  (`onPlayPokktAd`). Sem Unity Ads/AppLovin/ironSource/Vungle/Chartboost.
- **Analytics/atribuição:** AppsFlyer **6.3.2** (string de versão no dex),
  Google Analytics + Tag Manager (legado, receivers INSTALL_REFERRER),
  TalkingData, Facebook AppEvents. Sem Crashlytics/Firebase Analytics.
- **IAP:** Google Play Billing **5.0.0** (`billing.properties: version=5.0.0`),
  `ProxyBillingActivity`, permissão BILLING, `ChannelCall.onPayResult`.

## 7. Implicações para o port (HD 3000 / Linux x86_64)

1. **Não há código ARM de gameplay "fechado" além do JS**: a lógica é JavaScript
   (SpiderMonkey 22) sobre Cocos2d-x 2.2.6 — engine open source antiga, GLES2,
   assets em PNG/plist/ccbi/ExportJson/MP3. Um runtime x86_64 reimplementado/
   adaptado do Cocos2d-x 2.x + interpretador JS compatível é o caminho natural;
   tradução ARM só seria necessária para rodar a `.so` original como está.
2. GLES 2.0 → OpenGL desktop na HD 3000 é tranquilo (sem compute/Vulkan).
   Áudio MP3 via MediaPlayer/SoundPool → qualquer backend desktop serve.
3. O gargalo real é **servidor/autenticação**: patch/login/gameplay dependem de
   `kageherostudio.com`/`patch.kageherostudio.com` e login Facebook, com protocolo
   dentro do `main.jsc` compilado. Sem servidor, o cliente abre mas não joga —
   isso precisa ser declarado, não simulado.
4. SDKs de ads/analytics/IAP são removíveis/isoláveis num port de preservação
   (nenhum é necessário para renderizar o jogo).

## 8. Ferramentas e artefatos de trabalho

- Ferramentas: curl, python3 (zipfile + parser AXML próprio), unzip, readelf,
  strings, file, sha256sum, openssl (certificados), androguard 4.1.4
  (pip `--target work/pylibs`, removido após o uso; conferiu package/versões/
  activities/services/permissões). Sem aapt/jadx/apktool na VM — não fizeram falta.
- `analysis/work/`: extrações (`official/`, `base/`, `arm64/`, `xapk/`) e
  `so-strings.txt`, `dex-strings.txt`, `mainjsc-strings.txt` para as outras frentes.
- Metadados públicos conferidos: Uptodown (1.1.1, arm64, 59,88 MB, Android 4.0.3+),
  apkcafe (duas variantes, certificado Play), AppBrain (Play: ago/2022 →
  removido 2023-01-18, 1M+ installs), APKPure (70,3 MB ≈ XAPK).
