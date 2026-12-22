/* Ninja Heroes New Era - launcher Windows x86_64 (0.4.0)
 * Projeto comunitario de preservacao, sem afiliacao oficial. MIT.
 *
 * Como funciona (honesto, sem fingir):
 *  - O APK e do proprio usuario (importado e validado aqui; nunca embutido).
 *  - O runtime e o Android Emulator OFICIAL do Google + imagem Google APIs
 *    x86_64 (Android 14), que traz a traducao ARM64->x86_64 do Google
 *    (libndk_translation). Nada disso e redistribuido neste pacote: na
 *    primeira execucao, com consentimento explicito, o launcher baixa os
 *    componentes direto de dl.google.com e confere o SHA-1 do manifesto
 *    oficial. Os termos sao os do Android SDK (link no menu).
 *  - Jogo sempre em tela cheia na resolucao nativa do monitor principal.
 *  - F1: overlay FPS clean (medido via SurfaceFlinger/adb, sem injecao).
 *    F2: configuracoes. Dados/patch persistem em %LOCALAPPDATA%.
 */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <wininet.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commdlg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "nhne_core.h"

#define VERSION "0.4.0"
#define REPO_MAIN "https://dl.google.com/android/repository/repository2-3.xml"
#define REPO_SYSIMG "https://dl.google.com/android/repository/sys-img/google_apis/sys-img2-3.xml"
#define REPO_BASE "https://dl.google.com/android/repository/"
#define TERMS_URL "https://developer.android.com/studio/terms"

static HWND g_wnd, g_overlay;
static char g_data[MAX_PATH], g_sdk[MAX_PATH], g_avd_home[MAX_PATH];
static char g_apk_path[MAX_PATH];       /* copia persistente do APK */
static char g_status[1024] = "Pronto.";
static int g_progress = -1;             /* 0..100, -1 escondido */
static int g_busy = 0, g_game_running = 0, g_show_config = 0;
static int g_overlay_on = 1, g_ram_mb = 4096, g_cores = 4;
static char g_gpu[32] = "host";
static char g_fps_text[128] = "FPS: --";
static HANDLE g_emu_proc = NULL;

static void set_status(const char *fmt, ...){
    va_list ap; va_start(ap, fmt);
    vsnprintf(g_status, sizeof g_status, fmt, ap); va_end(ap);
    if(g_wnd) InvalidateRect(g_wnd, NULL, FALSE);
}
static void log_line(const char *fmt, ...){
    char path[MAX_PATH]; snprintf(path, sizeof path, "%s\\logs\\launcher.log", g_data);
    FILE *f = fopen(path, "a"); if(!f) return;
    va_list ap; va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
    fputc('\n', f); fclose(f);
}
static int file_exists(const char *p){ DWORD a = GetFileAttributesA(p); return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY); }
static void mkdirs(const char *path){
    char tmp[MAX_PATH]; snprintf(tmp, sizeof tmp, "%s", path);
    for(char *p = tmp + 3; *p; p++) if(*p == '\\'){ *p = 0; CreateDirectoryA(tmp, NULL); *p = '\\'; }
    CreateDirectoryA(tmp, NULL);
}
static void init_paths(void){
    char local[MAX_PATH];
    if(!SHGetFolderPathA(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, local))
        snprintf(local, sizeof local, "C:\\Users\\Public");
    snprintf(g_data, sizeof g_data, "%s\\NinjaHeroesNewEra", local);
    snprintf(g_sdk, sizeof g_sdk, "%s\\sdk", g_data);
    snprintf(g_avd_home, sizeof g_avd_home, "%s\\avd", g_data);
    snprintf(g_apk_path, sizeof g_apk_path, "%s\\game.apk", g_data);
    char d[MAX_PATH];
    snprintf(d, sizeof d, "%s\\logs", g_data); mkdirs(d);
    snprintf(d, sizeof d, "%s\\downloads", g_data); mkdirs(d);
    mkdirs(g_sdk); mkdirs(g_avd_home);
}
/* config.ini simples chave=valor */
static void cfg_path(char *out, size_t n){ snprintf(out, n, "%s\\config.ini", g_data); }
static int cfg_get(const char *key, char *out, size_t n){
    char p[MAX_PATH]; cfg_path(p, sizeof p);
    FILE *f = fopen(p, "r"); if(!f) return 0;
    char line[1024]; size_t kl = strlen(key); int found = 0;
    while(fgets(line, sizeof line, f)){
        if(!strncmp(line, key, kl) && line[kl] == '='){
            snprintf(out, n, "%s", line + kl + 1);
            out[strcspn(out, "\r\n")] = 0; found = 1; break;
        }
    }
    fclose(f); return found;
}
static void cfg_set(const char *key, const char *val){
    char p[MAX_PATH], tmp[MAX_PATH]; cfg_path(p, sizeof p);
    snprintf(tmp, sizeof tmp, "%s.tmp", p);
    FILE *in = fopen(p, "r"), *out = fopen(tmp, "w");
    if(!out){ if(in) fclose(in); return; }
    int done = 0; size_t kl = strlen(key); char line[1024];
    if(in) while(fgets(line, sizeof line, in)){
        if(!strncmp(line, key, kl) && line[kl] == '='){
            if(!done){ fprintf(out, "%s=%s\n", key, val); done = 1; }
        } else fputs(line, out);
    }
    if(!done) fprintf(out, "%s=%s\n", key, val);
    if(in) fclose(in); fclose(out);
    MoveFileExA(tmp, p, MOVEFILE_REPLACE_EXISTING);
}
static void load_config(void){
    char v[64];
    if(cfg_get("ram_mb", v, sizeof v)) g_ram_mb = atoi(v);
    if(cfg_get("cores", v, sizeof v)) g_cores = atoi(v);
    if(cfg_get("gpu", g_gpu, sizeof g_gpu) && strcmp(g_gpu,"host") && strcmp(g_gpu,"software"))
        snprintf(g_gpu, sizeof g_gpu, "host");
    if(cfg_get("overlay", v, sizeof v)) g_overlay_on = atoi(v);
    if(g_ram_mb < 2048) g_ram_mb = 2048; if(g_ram_mb > 8192) g_ram_mb = 8192;
    if(g_cores < 2) g_cores = 2; if(g_cores > 8) g_cores = 8;
}
static void monitor_size(int *w, int *h){
    *w = GetSystemMetrics(SM_CXSCREEN); *h = GetSystemMetrics(SM_CYSCREEN);
    if(*w < 640) *w = 1366; if(*h < 480) *h = 768;
}
static int runtime_ready(void){
    char p[MAX_PATH];
    snprintf(p, sizeof p, "%s\\emulator\\emulator.exe", g_sdk);
    if(!file_exists(p)) return 0;
    snprintf(p, sizeof p, "%s\\platform-tools\\adb.exe", g_sdk);
    if(!file_exists(p)) return 0;
    snprintf(p, sizeof p, "%s\\system-images\\android-%d\\google_apis\\x86_64\\system.img", g_sdk, NHNE_API_LEVEL);
    return file_exists(p);
}

/* ---------- download (WinINet) com progresso ---------- */
static int download_file(const char *url, const char *dest, const char *label){
    HINTERNET net = InternetOpenA("NinjaHeroesNewEra/" VERSION, INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
    if(!net) return -1;
    HINTERNET req = InternetOpenUrlA(net, url, NULL, 0,
        INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_SECURE, 0);
    if(!req){ InternetCloseHandle(net); return -1; }
    DWORD total = 0, tlen = sizeof total;
    HttpQueryInfoA(req, HTTP_QUERY_CONTENT_LENGTH | HTTP_QUERY_FLAG_NUMBER, &total, &tlen, NULL);
    char part[MAX_PATH]; snprintf(part, sizeof part, "%s.part", dest);
    FILE *f = fopen(part, "wb");
    if(!f){ InternetCloseHandle(req); InternetCloseHandle(net); return -1; }
    unsigned char buf[262144]; DWORD got; unsigned long long done = 0; int ok = 1;
    while(InternetReadFile(req, buf, sizeof buf, &got)){
        if(got == 0) break;
        if(fwrite(buf, 1, got, f) != got){ ok = 0; break; }
        done += got;
        if(total){
            g_progress = (int)(done * 100 / total);
            set_status("Baixando %s... %d%% (%.0f de %.0f MB)", label, g_progress,
                       done / 1048576.0, total / 1048576.0);
        }
    }
    fclose(f); InternetCloseHandle(req); InternetCloseHandle(net);
    g_progress = -1;
    if(!ok || (total && done != total)){ DeleteFileA(part); return -1; }
    DeleteFileA(dest);
    return MoveFileA(part, dest) ? 0 : -1;
}
static char *download_text(const char *url){
    HINTERNET net = InternetOpenA("NinjaHeroesNewEra/" VERSION, INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
    if(!net) return NULL;
    HINTERNET req = InternetOpenUrlA(net, url, NULL, 0,
        INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_SECURE, 0);
    if(!req){ InternetCloseHandle(net); return NULL; }
    size_t cap = 1 << 20, len = 0; char *buf = malloc(cap);
    DWORD got;
    while(buf && InternetReadFile(req, buf + len, (DWORD)(cap - len - 1), &got) && got){
        len += got;
        if(cap - len < 65536){ cap *= 2; buf = realloc(buf, cap); }
    }
    InternetCloseHandle(req); InternetCloseHandle(net);
    if(buf) buf[len] = 0;
    return buf;
}
static int run_hidden_wait(char *cmdline, char *out, size_t out_cap, DWORD timeout_ms){
    SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
    HANDLE rd = NULL, wr = NULL;
    if(out){ CreatePipe(&rd, &wr, &sa, 0); SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0); }
    STARTUPINFOA si; PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = wr ? wr : GetStdHandle(STD_OUTPUT_HANDLE);
    si.hStdError = si.hStdOutput;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    if(!CreateProcessA(NULL, cmdline, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)){
        if(rd) CloseHandle(rd); if(wr) CloseHandle(wr); return -1;
    }
    if(wr) CloseHandle(wr);
    size_t len = 0;
    if(out && rd){
        DWORD avail; char chunk[4096];
        DWORD start = GetTickCount();
        for(;;){
            if(PeekNamedPipe(rd, NULL, 0, NULL, &avail, NULL) && avail){
                DWORD r = 0;
                if(ReadFile(rd, chunk, sizeof chunk, &r, NULL) && r){
                    size_t take = r; if(len + take >= out_cap) take = out_cap - len - 1;
                    memcpy(out + len, chunk, take); len += take;
                }
            }
            if(WaitForSingleObject(pi.hProcess, 50) == WAIT_OBJECT_0){
                /* drena o resto */
                DWORD r = 0;
                while(ReadFile(rd, chunk, sizeof chunk, &r, NULL) && r){
                    size_t take = r; if(len + take >= out_cap) take = out_cap - len - 1;
                    memcpy(out + len, chunk, take); len += take;
                }
                break;
            }
            if(GetTickCount() - start > timeout_ms){ TerminateProcess(pi.hProcess, 1); break; }
        }
        out[len] = 0; CloseHandle(rd);
    } else {
        if(WaitForSingleObject(pi.hProcess, timeout_ms) != WAIT_OBJECT_0)
            TerminateProcess(pi.hProcess, 1);
    }
    DWORD code = 1; GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    return (int)code;
}
static int extract_zip(const char *zip, const char *dest_dir){
    mkdirs(dest_dir);
    char cmd[2048];
    /* tar.exe (bsdtar) vem no Windows 10 1803+ e extrai zip */
    snprintf(cmd, sizeof cmd, "tar.exe -xf \"%s\" -C \"%s\"", zip, dest_dir);
    if(run_hidden_wait(cmd, NULL, 0, 600000) == 0) return 0;
    snprintf(cmd, sizeof cmd,
        "powershell.exe -NoProfile -Command \"Expand-Archive -LiteralPath '%s' -DestinationPath '%s' -Force\"",
        zip, dest_dir);
    return run_hidden_wait(cmd, NULL, 0, 600000) == 0 ? 0 : -1;
}

/* ---------- instalacao do runtime oficial (1a vez) ---------- */
static int fetch_component(const char *repo_url, const char *prefix, const char *url_base,
                           const char *label, const char *extract_to){
    set_status("Consultando o repositorio oficial do Google (%s)...", label);
    char *xml = download_text(repo_url);
    if(!xml){ set_status("Sem internet ou repositorio inacessivel (%s).", label); return -1; }
    char file[256], sha[64];
    int rc = nhne_pick_repo_file(xml, prefix, ".zip", file, sizeof file, sha, sizeof sha);
    free(xml);
    if(rc){ set_status("Nao achei %s no repositorio oficial.", label); return -1; }
    char url[1024], zip[MAX_PATH];
    snprintf(url, sizeof url, "%s%s", url_base, file);
    snprintf(zip, sizeof zip, "%s\\downloads\\%s", g_data, file);
    log_line("componente %s: %s sha1=%s", label, url, sha);
    if(download_file(url, zip, label)){ set_status("Download falhou: %s", label); return -1; }
    if(sha[0]){
        char real[41];
        set_status("Conferindo SHA-1 de %s...", label);
        if(nhne_sha1_file(zip, real) || strcmp(real, sha)){
            set_status("SHA-1 nao confere em %s - download descartado.", label);
            DeleteFileA(zip); return -1;
        }
    }
    set_status("Extraindo %s...", label);
    if(extract_zip(zip, extract_to)){ set_status("Extracao falhou: %s", label); return -1; }
    DeleteFileA(zip);
    return 0;
}
static int install_runtime(void){
    char dest[MAX_PATH];
    /* platform-tools: URL estavel oficial */
    snprintf(dest, sizeof dest, "%s\\platform-tools\\adb.exe", g_sdk);
    if(!file_exists(dest)){
        char zip[MAX_PATH];
        snprintf(zip, sizeof zip, "%s\\downloads\\platform-tools-latest-windows.zip", g_data);
        if(download_file(REPO_BASE "platform-tools-latest-windows.zip", zip, "platform-tools (adb)"))
            { set_status("Download do platform-tools falhou."); return -1; }
        set_status("Extraindo platform-tools...");
        if(extract_zip(zip, g_sdk)){ set_status("Extracao do platform-tools falhou."); return -1; }
        DeleteFileA(zip);
    }
    snprintf(dest, sizeof dest, "%s\\emulator\\emulator.exe", g_sdk);
    if(!file_exists(dest))
        if(fetch_component(REPO_MAIN, "emulator-windows_x64-", REPO_BASE,
                           "Android Emulator oficial (~450 MB)", g_sdk)) return -1;
    snprintf(dest, sizeof dest, "%s\\system-images\\android-%d\\google_apis\\x86_64\\system.img",
             g_sdk, NHNE_API_LEVEL);
    if(!file_exists(dest)){
        char to[MAX_PATH];
        snprintf(to, sizeof to, "%s\\system-images\\android-%d\\google_apis", g_sdk, NHNE_API_LEVEL);
        mkdirs(to);
        if(fetch_component(REPO_SYSIMG, "x86_64-34_r", REPO_BASE "sys-img/google_apis/",
                           "imagem Android 14 Google APIs x86_64 (~1,5 GB)", to)) return -1;
    }
    if(!runtime_ready()){ set_status("Runtime incompleto apos instalar. Veja logs\\launcher.log"); return -1; }
    set_status("Runtime oficial instalado.");
    return 0;
}
static int ask_consent(void){
    char v[8];
    if(cfg_get("sdk_terms_accepted", v, sizeof v) && v[0] == '1') return 1;
    int r = MessageBoxA(g_wnd,
        "Para rodar o jogo no Windows, o launcher precisa baixar o Android Emulator "
        "OFICIAL do Google e a imagem Android 14 (Google APIs x86_64, com a traducao "
        "ARM64 do Google) - cerca de 2 GB, direto de dl.google.com, uma unica vez.\n\n"
        "Nada disso vem embutido neste pacote (a licenca do Google nao permite "
        "redistribuir). Ao continuar, voce aceita os Termos do Android SDK:\n"
        TERMS_URL "\n\n"
        "Os arquivos ficam em %LOCALAPPDATA%\\NinjaHeroesNewEra e podem ser apagados "
        "quando quiser. Baixar agora?",
        "Ninja Heroes New Era - primeira execucao",
        MB_YESNO | MB_ICONINFORMATION);
    if(r == IDYES){ cfg_set("sdk_terms_accepted", "1"); return 1; }
    return 0;
}

/* ---------- AVD + jogo ---------- */
static void write_avd(void){
    int w, h; monitor_size(&w, &h);
    char avd_dir[MAX_PATH], ini[MAX_PATH], cfg[MAX_PATH];
    snprintf(avd_dir, sizeof avd_dir, "%s\\NHNE.avd", g_avd_home); mkdirs(avd_dir);
    snprintf(ini, sizeof ini, "%s\\NHNE.ini", g_avd_home);
    FILE *f = fopen(ini, "w");
    if(f){ fprintf(f, "avd.ini.encoding=UTF-8\npath=%s\npath.rel=avd\\NHNE.avd\ntarget=android-%d\n",
                   avd_dir, NHNE_API_LEVEL); fclose(f); }
    char sdk_fwd[MAX_PATH]; snprintf(sdk_fwd, sizeof sdk_fwd, "%s", g_data);
    for(char *p = sdk_fwd; *p; p++) if(*p == '\\') *p = '/';
    char buf[4096];
    if(nhne_avd_config(buf, sizeof buf, w, h, g_ram_mb, g_cores, g_gpu, sdk_fwd) == 0){
        snprintf(cfg, sizeof cfg, "%s\\config.ini", avd_dir);
        f = fopen(cfg, "w"); if(f){ fputs(buf, f); fclose(f); }
    }
    /* resolucao mudou => snapshot antigo nao serve */
    char last[64], cur[64];
    snprintf(cur, sizeof cur, "%dx%d-%s-%d-%d", w, h, g_gpu, g_ram_mb, g_cores);
    if(!cfg_get("avd_profile", last, sizeof last) || strcmp(last, cur)){
        char snap[MAX_PATH];
        snprintf(snap, sizeof snap, "%s\\snapshots", avd_dir);
        char cmd[1024];
        snprintf(cmd, sizeof cmd, "cmd.exe /c rmdir /s /q \"%s\"", snap);
        run_hidden_wait(cmd, NULL, 0, 30000);
        cfg_set("avd_profile", cur);
    }
}
static void adb_cmd(char *out, size_t n, const char *args){
    snprintf(out, n, "\"%s\\platform-tools\\adb.exe\" -s emulator-5554 %s", g_sdk, args);
}
static int wait_boot(void){
    char cmd[1024], out[256];
    for(int i = 0; i < 120; i++){
        adb_cmd(cmd, sizeof cmd, "shell getprop sys.boot_completed");
        out[0] = 0;
        run_hidden_wait(cmd, out, sizeof out, 15000);
        if(out[0] == '1') return 0;
        set_status("Android iniciando... (%ds) - a primeira vez demora mais.", i * 3);
        Sleep(3000);
        if(g_emu_proc && WaitForSingleObject(g_emu_proc, 0) == WAIT_OBJECT_0){
            set_status("O emulador fechou sozinho. Ative a virtualizacao/WHPX (veja Diagnostico) e tente de novo.");
            return -1;
        }
    }
    set_status("O Android nao terminou de iniciar (timeout). Veja logs\\launcher.log");
    return -1;
}
static void fullscreen_emulator(void){
    /* Alt+Enter e o atalho de tela cheia do emulador oficial; se a janela
     * nao cobrir o monitor, forcamos sem borda na resolucao nativa. */
    for(int i = 0; i < 20; i++){
        HWND w = FindWindowA(NULL, "Android Emulator - NHNE:5554");
        if(!w) w = FindWindowA(NULL, "Android Emulator - NHNE");
        if(w){
            SetForegroundWindow(w); Sleep(300);
            keybd_event(VK_MENU, 0, 0, 0);
            keybd_event(VK_RETURN, 0, 0, 0);
            keybd_event(VK_RETURN, 0, KEYEVENTF_KEYUP, 0);
            keybd_event(VK_MENU, 0, KEYEVENTF_KEYUP, 0);
            Sleep(1200);
            RECT r; GetWindowRect(w, &r);
            int mw, mh; monitor_size(&mw, &mh);
            if(r.right - r.left < mw - 4 || r.bottom - r.top < mh - 4){
                LONG style = GetWindowLongA(w, GWL_STYLE);
                SetWindowLongA(w, GWL_STYLE, style & ~(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU));
                SetWindowPos(w, HWND_TOP, 0, 0, mw, mh, SWP_FRAMECHANGED | SWP_SHOWWINDOW);
            }
            return;
        }
        Sleep(1000);
    }
}
static DWORD WINAPI play_thread(LPVOID unused){
    (void)unused;
    g_busy = 1;
    nhne_apk_info info;
    if(nhne_validate_apk(g_apk_path, &info)){
        set_status("APK invalido: %s. Importe o APK do jogo primeiro.", info.error);
        g_busy = 0; return 0;
    }
    if(!runtime_ready()){
        if(!ask_consent()){ set_status("Download cancelado. Sem o runtime oficial o jogo nao roda no Windows."); g_busy = 0; return 0; }
        if(install_runtime()){ g_busy = 0; return 0; }
    }
    write_avd();
    /* aceleracao WHPX */
    char cmd[4096], out[1024];
    snprintf(cmd, sizeof cmd, "\"%s\\emulator\\emulator.exe\" -accel-check", g_sdk);
    out[0] = 0; run_hidden_wait(cmd, out, sizeof out, 30000);
    log_line("accel-check: %s", out);
    if(!strstr(out, "usable")){
        int r = MessageBoxA(g_wnd,
            "A aceleracao por hardware (WHPX) nao esta disponivel. Sem ela o jogo "
            "fica inviavel. Ative em: Configuracoes > Aplicativos > Recursos opcionais "
            "> Plataforma do Hipervisor do Windows (e virtualizacao na BIOS), reinicie "
            "e tente de novo.\n\nTentar abrir mesmo assim?",
            "Ninja Heroes New Era - virtualizacao", MB_YESNO | MB_ICONWARNING);
        if(r != IDYES){ set_status("Ative o WHPX e tente de novo (veja o README)."); g_busy = 0; return 0; }
    }
    set_status("Abrindo o Android em tela cheia...");
    char emu[MAX_PATH];
    snprintf(emu, sizeof emu, "%s\\emulator\\emulator.exe", g_sdk);
    snprintf(cmd, sizeof cmd,
        "\"%s\" -avd NHNE -gpu %s -no-boot-anim -netdelay none -netspeed full -port 5554",
        emu, g_gpu);
    SetEnvironmentVariableA("ANDROID_SDK_ROOT", g_sdk);
    SetEnvironmentVariableA("ANDROID_AVD_HOME", g_avd_home);
    STARTUPINFOA si; PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof si); si.cb = sizeof si;
    if(!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, 0, NULL, g_sdk, &si, &pi)){
        set_status("Nao consegui abrir o emulador (erro %lu).", GetLastError());
        g_busy = 0; return 0;
    }
    g_emu_proc = pi.hProcess; CloseHandle(pi.hThread);
    if(wait_boot()){ g_busy = 0; return 0; }
    /* instala/atualiza o APK se mudou */
    char cur_sha[41] = "", saved[64] = "";
    nhne_sha1_file(g_apk_path, cur_sha);
    cfg_get("apk_sha1", saved, sizeof saved);
    adb_cmd(cmd, sizeof cmd, "shell pm path " NHNE_PACKAGE);
    out[0] = 0; run_hidden_wait(cmd, out, sizeof out, 30000);
    if(!strstr(out, "package:") || strcmp(saved, cur_sha)){
        set_status("Instalando o jogo no Android (seus dados/patch sao mantidos)...");
        snprintf(cmd, sizeof cmd, "\"%s\\platform-tools\\adb.exe\" -s emulator-5554 install -r \"%s\"",
                 g_sdk, g_apk_path);
        static char iout[8192]; iout[0] = 0;
        run_hidden_wait(cmd, iout, sizeof iout, 300000);
        log_line("adb install: %s", iout);
        if(!strstr(iout, "Success")){
            set_status("Instalacao falhou: %.200s", iout);
            g_busy = 0; return 0;
        }
        cfg_set("apk_sha1", cur_sha);
    }
    set_status("Abrindo o jogo...");
    adb_cmd(cmd, sizeof cmd, "shell monkey -p " NHNE_PACKAGE " -c android.intent.category.LAUNCHER 1");
    run_hidden_wait(cmd, NULL, 0, 60000);
    Sleep(2500);
    fullscreen_emulator();
    g_game_running = 1;
    RegisterHotKey(g_wnd, 1, 0, VK_F1);
    RegisterHotKey(g_wnd, 2, 0, VK_F2);
    set_status("Jogando em tela cheia. F1 = FPS, F2 = configuracoes. Feche a janela do jogo para sair.");
    g_busy = 0;
    /* espera o emulador fechar */
    WaitForSingleObject(g_emu_proc, INFINITE);
    CloseHandle(g_emu_proc); g_emu_proc = NULL;
    g_game_running = 0;
    UnregisterHotKey(g_wnd, 1); UnregisterHotKey(g_wnd, 2);
    ShowWindow(g_overlay, SW_HIDE);
    ShowWindow(g_wnd, SW_SHOW); SetForegroundWindow(g_wnd);
    set_status("Jogo fechado. Dados e patch continuam salvos.");
    return 0;
}

/* ---------- overlay FPS (F1) ---------- */
static DWORD WINAPI fps_thread(LPVOID unused){
    (void)unused;
    char cmd[1024]; static char out[65536];
    while(g_game_running){
        if(g_overlay_on && IsWindowVisible(g_overlay)){
            /* camada do jogo no SurfaceFlinger */
            adb_cmd(cmd, sizeof cmd, "shell dumpsys SurfaceFlinger --list");
            out[0] = 0; run_hidden_wait(cmd, out, sizeof out, 10000);
            char layer[256] = "";
            char *p = out;
            while(p && *p){
                char *eol = strchr(p, '\n'); if(eol) *eol = 0;
                if(strstr(p, NHNE_PACKAGE) && (strstr(p, "SurfaceView") || strstr(p, "BLAST"))){
                    snprintf(layer, sizeof layer, "%s", p);
                    layer[strcspn(layer, "\r")] = 0;
                }
                p = eol ? eol + 1 : NULL;
            }
            double fps = -1;
            if(layer[0]){
                snprintf(cmd, sizeof cmd,
                    "\"%s\\platform-tools\\adb.exe\" -s emulator-5554 shell dumpsys SurfaceFlinger --latency \"%s\"",
                    g_sdk, layer);
                out[0] = 0; run_hidden_wait(cmd, out, sizeof out, 10000);
                long long ts[256]; int n = 0;
                char *line = strtok(out, "\n");
                int first = 1;
                while(line && n < 256){
                    if(first){ first = 0; line = strtok(NULL, "\n"); continue; }
                    long long a, b, c;
                    if(sscanf(line, "%lld %lld %lld", &a, &b, &c) == 3 && b > 0 && b < (1LL << 62))
                        ts[n++] = b;
                    line = strtok(NULL, "\n");
                }
                fps = nhne_fps_from_timestamps(ts, n);
            }
            if(fps >= 0) snprintf(g_fps_text, sizeof g_fps_text, "FPS %.0f", fps);
            else snprintf(g_fps_text, sizeof g_fps_text, "FPS --");
            InvalidateRect(g_overlay, NULL, TRUE);
        }
        Sleep(1000);
    }
    return 0;
}
static LRESULT CALLBACK overlay_proc(HWND w, UINT m, WPARAM wp, LPARAM lp){
    if(m == WM_PAINT){
        PAINTSTRUCT ps; HDC dc = BeginPaint(w, &ps);
        RECT r; GetClientRect(w, &r);
        HBRUSH bg = CreateSolidBrush(RGB(10, 6, 18));
        FillRect(dc, &r, bg); DeleteObject(bg);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(196, 141, 255));
        HFONT font = CreateFontA(20, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET,
                                 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
        SelectObject(dc, font);
        DrawTextA(dc, g_fps_text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        DeleteObject(font);
        EndPaint(w, &ps);
        return 0;
    }
    return DefWindowProcA(w, m, wp, lp);
}

/* ---------- janela principal (preto/roxo) ---------- */
typedef struct { RECT r; const char *label; int id; } Button;
static Button g_btns[16]; static int g_nbtns = 0;
enum { B_PLAY=1, B_IMPORT, B_RUNTIME, B_CONFIG, B_DIAG, B_TERMS,
       B_GPU, B_RAM, B_CORES, B_OVERLAY, B_BACK, B_ABOUT };
static void add_btn(int x,int y,int w,int h,const char *label,int id){
    if(g_nbtns >= 16) return;
    g_btns[g_nbtns].r = (RECT){ x, y, x + w, y + h };
    g_btns[g_nbtns].label = label; g_btns[g_nbtns].id = id; g_nbtns++;
}
static void layout(void){
    g_nbtns = 0;
    if(!g_show_config){
        add_btn(280, 300, 400, 64, "JOGAR  (tela cheia)", B_PLAY);
        add_btn(280, 380, 195, 44, "Importar APK", B_IMPORT);
        add_btn(485, 380, 195, 44, "Runtime oficial", B_RUNTIME);
        add_btn(280, 436, 195, 44, "Configuracoes (F2)", B_CONFIG);
        add_btn(485, 436, 195, 44, "Diagnostico", B_DIAG);
        add_btn(280, 488, 400, 36, "Sobre, ajuda e licencas", B_ABOUT);
    } else {
        add_btn(280, 250, 400, 44, "GPU: host / software", B_GPU);
        add_btn(280, 306, 400, 44, "RAM do Android: 2 / 4 / 6 GB", B_RAM);
        add_btn(280, 362, 400, 44, "Nucleos de CPU: 2 / 4 / 6", B_CORES);
        add_btn(280, 418, 400, 44, "Overlay FPS (F1): ligado/desligado", B_OVERLAY);
        add_btn(280, 486, 400, 44, "Voltar", B_BACK);
    }
}
static void paint_main(HWND w){
    PAINTSTRUCT ps; HDC dc = BeginPaint(w, &ps);
    RECT r; GetClientRect(w, &r);
    HBRUSH bg = CreateSolidBrush(RGB(8, 5, 14));
    FillRect(dc, &r, bg); DeleteObject(bg);
    /* faixa roxa */
    RECT band = { 0, 0, r.right, 6 };
    HBRUSH purple = CreateSolidBrush(RGB(124, 58, 237));
    FillRect(dc, &band, purple); DeleteObject(purple);
    SetBkMode(dc, TRANSPARENT);
    HFONT title = CreateFontA(44, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
    HFONT sub = CreateFontA(19, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
    HFONT small = CreateFontA(16, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
    RECT tr = { 0, 56, r.right, 120 };
    SelectObject(dc, title); SetTextColor(dc, RGB(237, 233, 255));
    DrawTextA(dc, "NINJA HEROES", -1, &tr, DT_CENTER | DT_SINGLELINE);
    tr.top = 108; tr.bottom = 150;
    SetTextColor(dc, RGB(167, 139, 250));
    DrawTextA(dc, "N E W   E R A   -   Windows", -1, &tr, DT_CENTER | DT_SINGLELINE);
    SelectObject(dc, sub); SetTextColor(dc, RGB(180, 170, 205));
    int mw, mh; monitor_size(&mw, &mh);
    char line[512];
    if(g_show_config)
        snprintf(line, sizeof line, "GPU: %s   |   RAM: %d MB   |   Nucleos: %d   |   Overlay F1: %s",
                 g_gpu, g_ram_mb, g_cores, g_overlay_on ? "ligado" : "desligado");
    else
        snprintf(line, sizeof line, "Tela cheia na resolucao do seu monitor: %dx%d   |   APK: %s   |   Runtime: %s",
                 mw, mh, file_exists(g_apk_path) ? "importado" : "nao importado",
                 runtime_ready() ? "instalado" : "baixa na 1a vez (~2 GB)");
    RECT sr = { 40, 180, r.right - 40, 230 };
    DrawTextA(dc, line, -1, &sr, DT_CENTER | DT_WORDBREAK);
    layout();
    for(int i = 0; i < g_nbtns; i++){
        int primary = g_btns[i].id == B_PLAY;
        HBRUSH bb = CreateSolidBrush(primary ? RGB(124, 58, 237) : RGB(26, 18, 43));
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(124, 58, 237));
        SelectObject(dc, bb); SelectObject(dc, pen);
        RoundRect(dc, g_btns[i].r.left, g_btns[i].r.top, g_btns[i].r.right, g_btns[i].r.bottom, 14, 14);
        DeleteObject(bb); DeleteObject(pen);
        SelectObject(dc, primary ? title : sub);
        if(primary){ /* fonte menor no botao grande */
            HFONT bf = CreateFontA(28, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
            SelectObject(dc, bf);
            SetTextColor(dc, RGB(255, 255, 255));
            DrawTextA(dc, g_btns[i].label, -1, &g_btns[i].r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            DeleteObject(bf);
        } else {
            SetTextColor(dc, RGB(221, 214, 254));
            DrawTextA(dc, g_btns[i].label, -1, &g_btns[i].r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    }
    if(g_progress >= 0){
        RECT pr = { 180, 520, r.right - 180, 536 };
        HBRUSH pb = CreateSolidBrush(RGB(38, 28, 64)); FillRect(dc, &pr, pb); DeleteObject(pb);
        RECT pf = pr; pf.right = pr.left + (pr.right - pr.left) * g_progress / 100;
        HBRUSH pfg = CreateSolidBrush(RGB(167, 139, 250)); FillRect(dc, &pf, pfg); DeleteObject(pfg);
    }
    SelectObject(dc, small); SetTextColor(dc, RGB(196, 181, 253));
    RECT str = { 60, 545, r.right - 60, 600 };
    DrawTextA(dc, g_status, -1, &str, DT_CENTER | DT_WORDBREAK);
    DeleteObject(title); DeleteObject(sub); DeleteObject(small);
    EndPaint(w, &ps);
}
static void do_import(void){
    OPENFILENAMEA ofn; char file[MAX_PATH] = "";
    memset(&ofn, 0, sizeof ofn); ofn.lStructSize = sizeof ofn;
    ofn.hwndOwner = g_wnd;
    ofn.lpstrFilter = "APK do jogo (*.apk)\0*.apk\0Todos\0*.*\0";
    ofn.lpstrFile = file; ofn.nMaxFile = sizeof file;
    ofn.lpstrTitle = "Selecione o APK do Ninja Heroes New Era (o seu arquivo)";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if(!GetOpenFileNameA(&ofn)) return;
    nhne_apk_info info;
    if(nhne_validate_apk(file, &info)){
        MessageBoxA(g_wnd, info.error, "APK invalido", MB_OK | MB_ICONERROR);
        set_status("APK recusado: %s", info.error);
        return;
    }
    if(!CopyFileA(file, g_apk_path, FALSE)){
        set_status("Nao consegui copiar o APK (erro %lu).", GetLastError());
        return;
    }
    cfg_set("apk_sha1", ""); /* forca reinstalar por cima, mantendo dados */
    set_status("APK importado e validado (%.0f MB, arm64). Agora e so JOGAR.",
               info.file_size / 1048576.0);
    InvalidateRect(g_wnd, NULL, FALSE);
}
static DWORD WINAPI runtime_thread(LPVOID u){
    (void)u; g_busy = 1;
    if(runtime_ready()) set_status("Runtime oficial ja instalado em %%LOCALAPPDATA%%\\NinjaHeroesNewEra\\sdk");
    else if(ask_consent()) install_runtime();
    else set_status("Download cancelado.");
    g_busy = 0; InvalidateRect(g_wnd, NULL, FALSE);
    return 0;
}
static void do_diag(void){
    int mw, mh; monitor_size(&mw, &mh);
    nhne_apk_info info; int apk_ok = !nhne_validate_apk(g_apk_path, &info);
    char msg[2048];
    snprintf(msg, sizeof msg,
        "Versao do launcher: %s\nMonitor (tela cheia): %dx%d\n"
        "APK: %s\nRuntime oficial: %s\nGPU: %s | RAM: %d MB | Nucleos: %d\n"
        "Dados/patch/login: %%LOCALAPPDATA%%\\NinjaHeroesNewEra\\avd\\NHNE.avd\n"
        "  (persistem entre aberturas e versoes; apagar essa pasta apaga o save local)\n"
        "Log: %%LOCALAPPDATA%%\\NinjaHeroesNewEra\\logs\\launcher.log\n\n"
        "Requisitos: Windows 10 1803+/11 x64, virtualizacao ligada na BIOS e\n"
        "Plataforma do Hipervisor do Windows (WHPX) ativada.\n"
        "Login Facebook e patch sao do servidor original do jogo.",
        VERSION, mw, mh,
        apk_ok ? "importado e valido (arm64)" : "nao importado ou invalido",
        runtime_ready() ? "instalado" : "ainda nao baixado",
        g_gpu, g_ram_mb, g_cores);
    MessageBoxA(g_wnd, msg, "Diagnostico", MB_OK | MB_ICONINFORMATION);
}
/* Documentos embutidos no exe unico (recursos RCDATA em app.rc):
 * extrai LEIA-ME/licencas para %LOCALAPPDATA%\NinjaHeroesNewEra\docs\
 * e abre o LEIA-ME. Sem depender de arquivos ao lado do exe. */
static int extract_resource(int id, const char *dest){
    HRSRC res = FindResourceA(NULL, MAKEINTRESOURCEA(id), RT_RCDATA);
    if(!res) return -1;
    HGLOBAL h = LoadResource(NULL, res);
    DWORD size = SizeofResource(NULL, res);
    const void *data = h ? LockResource(h) : NULL;
    if(!data || !size) return -1;
    FILE *f = fopen(dest, "wb");
    if(!f) return -1;
    int ok = fwrite(data, 1, size, f) == size;
    fclose(f);
    return ok ? 0 : -1;
}
static void do_about(void){
    char dir[MAX_PATH], readme[MAX_PATH], path[MAX_PATH];
    snprintf(dir, sizeof dir, "%s\\docs", g_data); mkdirs(dir);
    snprintf(readme, sizeof readme, "%s\\LEIA-ME.md", dir);
    int ok = extract_resource(101, readme) == 0;
    snprintf(path, sizeof path, "%s\\LICENSE", dir);
    extract_resource(102, path);
    snprintf(path, sizeof path, "%s\\NOTICES.txt", dir);
    extract_resource(103, path);
    MessageBoxA(g_wnd,
        "Ninja Heroes New Era " VERSION " - Windows\n"
        "Projeto comunitario de preservacao, sem afiliacao oficial com a\n"
        "Kageherostudio, Google ou Microsoft. Licenca MIT.\n\n"
        "Este exe e portatil: nao precisa instalar nem extrair zip.\n"
        "O APK e seu (importado no menu); o runtime oficial do Google e\n"
        "baixado na primeira execucao, com o seu consentimento.\n\n"
        "Ajuda completa (LEIA-ME), LICENSE e NOTICES foram salvos em\n"
        "%LOCALAPPDATA%\\NinjaHeroesNewEra\\docs\\ e o LEIA-ME sera aberto.",
        "Sobre", MB_OK | MB_ICONINFORMATION);
    if(ok) ShellExecuteA(g_wnd, "open", readme, NULL, dir, SW_SHOWNORMAL);
    else set_status("Nao consegui extrair o LEIA-ME embutido.");
}
static void on_button(int id){
    char v[32];
    switch(id){
    case B_PLAY:
        if(g_busy) return;
        if(!file_exists(g_apk_path)){ do_import(); if(!file_exists(g_apk_path)) return; }
        CreateThread(NULL, 0, play_thread, NULL, 0, NULL);
        CreateThread(NULL, 0, fps_thread, NULL, 0, NULL);
        break;
    case B_IMPORT: if(!g_busy) do_import(); break;
    case B_RUNTIME: if(!g_busy) CreateThread(NULL, 0, runtime_thread, NULL, 0, NULL); break;
    case B_CONFIG: g_show_config = 1; InvalidateRect(g_wnd, NULL, FALSE); break;
    case B_BACK: g_show_config = 0; InvalidateRect(g_wnd, NULL, FALSE); break;
    case B_DIAG: do_diag(); break;
    case B_ABOUT: do_about(); break;
    case B_GPU:
        snprintf(g_gpu, sizeof g_gpu, "%s", strcmp(g_gpu, "host") ? "host" : "software");
        cfg_set("gpu", g_gpu);
        set_status("GPU: %s (vale na proxima abertura do jogo)", g_gpu);
        InvalidateRect(g_wnd, NULL, FALSE); break;
    case B_RAM:
        g_ram_mb = g_ram_mb == 2048 ? 4096 : g_ram_mb == 4096 ? 6144 : 2048;
        snprintf(v, sizeof v, "%d", g_ram_mb); cfg_set("ram_mb", v);
        InvalidateRect(g_wnd, NULL, FALSE); break;
    case B_CORES:
        g_cores = g_cores == 2 ? 4 : g_cores == 4 ? 6 : 2;
        snprintf(v, sizeof v, "%d", g_cores); cfg_set("cores", v);
        InvalidateRect(g_wnd, NULL, FALSE); break;
    case B_OVERLAY:
        g_overlay_on = !g_overlay_on;
        cfg_set("overlay", g_overlay_on ? "1" : "0");
        InvalidateRect(g_wnd, NULL, FALSE); break;
    }
}
static LRESULT CALLBACK main_proc(HWND w, UINT m, WPARAM wp, LPARAM lp){
    switch(m){
    case WM_PAINT: paint_main(w); return 0;
    case WM_LBUTTONUP: {
        POINT pt = { LOWORD(lp), HIWORD(lp) };
        layout();
        for(int i = 0; i < g_nbtns; i++)
            if(PtInRect(&g_btns[i].r, pt)){ on_button(g_btns[i].id); break; }
        return 0; }
    case WM_HOTKEY:
        if(wp == 1 && g_game_running){
            if(IsWindowVisible(g_overlay)) ShowWindow(g_overlay, SW_HIDE);
            else if(g_overlay_on){
                SetWindowPos(g_overlay, HWND_TOPMOST, 12, 12, 150, 40, SWP_SHOWWINDOW | SWP_NOACTIVATE);
            }
        } else if(wp == 2){
            g_show_config = 1;
            ShowWindow(g_wnd, SW_SHOW); SetForegroundWindow(g_wnd);
            InvalidateRect(g_wnd, NULL, FALSE);
        }
        return 0;
    case WM_KEYDOWN:
        if(wp == VK_F2){ g_show_config = !g_show_config; InvalidateRect(g_wnd, NULL, FALSE); }
        if(wp == VK_ESCAPE && g_show_config){ g_show_config = 0; InvalidateRect(g_wnd, NULL, FALSE); }
        return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcA(w, m, wp, lp);
}
int WINAPI WinMain(HINSTANCE inst, HINSTANCE prev, LPSTR cmdline, int show){
    (void)prev; (void)cmdline;
    /* DPI real: sem isso o Windows mente a resolucao do monitor */
    HMODULE user32 = GetModuleHandleA("user32.dll");
    typedef BOOL (WINAPI *SetCtx)(HANDLE);
    SetCtx set_ctx = (SetCtx)(void*)GetProcAddress(user32, "SetProcessDpiAwarenessContext");
    if(set_ctx) set_ctx((HANDLE)-4); /* PER_MONITOR_AWARE_V2 */
    init_paths(); load_config();
    WNDCLASSA wc; memset(&wc, 0, sizeof wc);
    wc.lpfnWndProc = main_proc; wc.hInstance = inst;
    wc.lpszClassName = "NHNEWindow";
    wc.hIcon = LoadIconA(inst, MAKEINTRESOURCEA(1));
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(RGB(8, 5, 14));
    RegisterClassA(&wc);
    g_wnd = CreateWindowExA(0, "NHNEWindow",
        "Ninja Heroes New Era " VERSION " - Windows",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, 960, 640, NULL, NULL, inst, NULL);
    WNDCLASSA oc; memset(&oc, 0, sizeof oc);
    oc.lpfnWndProc = overlay_proc; oc.hInstance = inst;
    oc.lpszClassName = "NHNEOverlay";
    oc.hbrBackground = CreateSolidBrush(RGB(10, 6, 18));
    RegisterClassA(&oc);
    g_overlay = CreateWindowExA(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED,
        "NHNEOverlay", "", WS_POPUP, 12, 12, 150, 40, NULL, NULL, inst, NULL);
    SetLayeredWindowAttributes(g_overlay, 0, 215, LWA_ALPHA);
    ShowWindow(g_wnd, show); UpdateWindow(g_wnd);
    MSG msg;
    while(GetMessageA(&msg, NULL, 0, 0) > 0){
        TranslateMessage(&msg); DispatchMessageA(&msg);
    }
    return 0;
}
