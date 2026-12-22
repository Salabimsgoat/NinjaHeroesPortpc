/*
 * nhne-overlay.c — overlays F1 (FPS clean) e F2 (configuracoes) dentro
 * da janela do jogo, incluidos no fim de nhne-egl565.c (mesmo .so, mesmo
 * LD_PRELOAD; nenhum arquivo novo p/ o build empacotar).
 *
 * Como funciona (tudo medido/verificado, nada fingido):
 *  - Desenho: intercepta eglSwapBuffers (chamada via PLT pelo
 *    libandroid.so do ATL a cada quadro do GLSurfaceView; GTK/WebKit usam
 *    epoxy/dlsym e NAO passam aqui). Antes do swap real, desenha com
 *    GLES2 no framebuffer do jogo, salvando/restaurando todo o estado GL
 *    que toca. F1 clean (0.4.0): so o FPS grande (contagem real de
 *    swaps) + frame time pequeno (relogio monotonico entre swaps).
 *    Nada de CPU/RAM/GPU/resolucao poluindo a tela.
 *  - Teclas: intercepta wl_proxy_add_listener (chamada via PLT pelo
 *    libgtk-4 embutido) e embrulha SO os listeners wl_keyboard/wl_pointer,
 *    observando os eventos. Fechado: tudo e repassado intacto, exceto
 *    F1/F2 (que o jogo nao usa). F2 aberto: as teclas/cliques sao do
 *    overlay e nao chegam ao jogo; ao abrir, releases sinteticos sao
 *    enviados p/ teclas que estavam apertadas (nada fica "preso" no jogo).
 *    Sem Wayland (backend X11), fallback por polling XQueryKeymap.
 *  - Config: le/grava o MESMO config.ini do menu (NHNE_CONFIG, que o menu
 *    ja passa; senao ~/.config/ninja-heroes-new-era/config.ini),
 *    preservando chaves desconhecidas, escrita atomica (tmp+rename).
 *    Limite de FPS <= 50 aplica ao vivo (pacing no swap; 60 = vsync do
 *    monitor, sem pacing p/ nao arriscar cair p/ 30). Volume tenta aplicar
 *    ao vivo via pactl (sink-input do processo) e sempre salva.
 *    Controles: salvam e valem na proxima abertura (avisado na tela).
 *    0.4.0: sem resolucao/modo janela no F2 — o jogo e sempre tela
 *    cheia na resolucao nativa do monitor; o save forca fullscreen=1,
 *    grava width/height da superficie real e apaga a chave legada
 *    borderless se existir.
 *
 * Seguranca (o jogo roda liso; overlay nao pode estragar):
 *  - Nasce escondido. NHNE_OVERLAY=0 desliga tudo (passthrough puro).
 *  - Qualquer falha (sem simbolos GL, erro de shader/GL, config
 *    ilegivel) desliga o overlay pelo resto da sessao, em silencio,
 *    e o jogo segue igual a 0.2.0.
 *  - Fechado, o custo por quadro e um clock_gettime + contadores
 *    (necessario p/ o FPS ser real quando abrir); sem desenho, sem
 *    alocacao, sem IO.
 *  - NHNE_OVERLAY_FORCE=1|2|3 forca monitor/config/ambos visiveis
 *    (teste/diagnostico). NHNE_OVERLAY_SHOT=/caminho.ppm grava um PPM
 *    do quadro com overlay (uma vez) p/ diagnostico.
 *  - nhne_overlay_inject_key(code,pressed) exportado p/ teste automatizado.
 *
 * GPL-3.0-or-later, codigo nosso; nao modifica ATL nem o jogo.
 */
#include <fcntl.h>
#include <limits.h>
#include <math.h>
#include <stdatomic.h>
#include <time.h>
#include <unistd.h>

#include "nhne-font.h"

/* ---------- estado global ---------- */
static _Atomic int ov_monitor;   /* F1 visivel */
static _Atomic int ov_config;    /* F2 visivel */
static _Atomic int ov_dead;      /* falha -> passthrough p/ sempre */
static int ov_env_checked, ov_env_off, ov_force;
static pthread_mutex_t ov_cfg_lock = PTHREAD_MUTEX_INITIALIZER;

#define OV_NCONTROLS 8
static const char *ov_ctrl_ini[OV_NCONTROLS] = {
    "toque_centro","cima","baixo","esquerda","direita","confirmar","voltar","menu"};
static const char *ov_ctrl_label[OV_NCONTROLS] = {
    "Toque no centro","Mover p/ cima","Mover p/ baixo","Mover p/ esquerda",
    "Mover p/ direita","Confirmar / toque","Voltar","Menu do jogo"};

typedef struct {
    int width, height, fullscreen, fps_limit, volume;
    char controls[OV_NCONTROLS][64];
    int loaded;
    char path[PATH_MAX];
} OvCfg;
static OvCfg ov_cfg = {1366,768,1,60,80,{"Space","W","S","A","D","Return","Escape","F3"},0,""};

static _Atomic int ov_fps_limit_live = 60;
static int ov_sel;               /* linha selecionada no F2 */
static int ov_capture = -1;      /* controle aguardando tecla, -1 = nao */
static char ov_notice[128];      /* aviso temporario no F2 */
static double ov_notice_until;

/* estatisticas reais */
static _Atomic unsigned long long ov_frames;
static double ov_last_swap, ov_fps, ov_ms_avg, ov_ms_max, ov_win_start;
static unsigned long long ov_win_frames;
static int ov_surf_w, ov_surf_h;

static double ov_now(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}
static int ov_enabled(void) {
    if (!ov_env_checked) {
        ov_env_checked = 1;
        const char *v = getenv("NHNE_OVERLAY");
        ov_env_off = (v && v[0] == '0' && !v[1]);
        const char *f = getenv("NHNE_OVERLAY_FORCE");
        if (f) { ov_force = atoi(f);
            if (ov_force & 1) atomic_store(&ov_monitor, 1);
            if (ov_force & 2) atomic_store(&ov_config, 1); }
    }
    return !ov_env_off && !atomic_load(&ov_dead);
}

/* ---------- config.ini (mesmo do menu) ---------- */
static void ov_cfg_path(void) {
    if (ov_cfg.path[0]) return;
    const char *e = getenv("NHNE_CONFIG");
    if (e && *e) { snprintf(ov_cfg.path, sizeof ov_cfg.path, "%s", e); return; }
    const char *home = getenv("HOME"); if (!home) home = "";
    snprintf(ov_cfg.path, sizeof ov_cfg.path,
             "%s/.config/ninja-heroes-new-era/config.ini", home);
}
static void ov_cfg_load_locked(void) {
    if (ov_cfg.loaded) return;
    ov_cfg.loaded = 1; ov_cfg_path();
    FILE *f = fopen(ov_cfg.path, "r");
    if (f) {
        char line[PATH_MAX + 128];
        while (fgets(line, sizeof line, f)) {
            char *eq = strchr(line, '='); if (!eq) continue; *eq = 0;
            char *key = line, *val = eq + 1;
            val[strcspn(val, "\r\n")] = 0;
            while (*key == ' ' || *key == '\t') key++;
            if (!strcmp(key,"width")) ov_cfg.width = atoi(val);
            else if (!strcmp(key,"height")) ov_cfg.height = atoi(val);
            else if (!strcmp(key,"fullscreen")) ov_cfg.fullscreen = atoi(val) ? 1 : 0;
            else if (!strcmp(key,"fps_limit")) ov_cfg.fps_limit = atoi(val);
            else if (!strcmp(key,"volume")) ov_cfg.volume = atoi(val);
            else for (int i = 0; i < OV_NCONTROLS; i++) {
                char kk[80]; snprintf(kk, sizeof kk, "controle_%s", ov_ctrl_ini[i]);
                if (!strcmp(key, kk)) snprintf(ov_cfg.controls[i], 64, "%s", val);
            }
        }
        fclose(f);
    }
    ov_cfg.fullscreen = 1; /* 0.4.0: fullscreen nativo, sem excecao */
    /* env que o menu ja passa tem prioridade p/ os valores "ao vivo" */
    const char *e;
    if ((e = getenv("NHNE_FPS_LIMIT")) && *e) ov_cfg.fps_limit = atoi(e);
    if ((e = getenv("NHNE_VOLUME")) && *e) ov_cfg.volume = atoi(e);
    if (ov_cfg.volume < 0) ov_cfg.volume = 0;
    if (ov_cfg.volume > 100) ov_cfg.volume = 100;
    atomic_store(&ov_fps_limit_live, ov_cfg.fps_limit);
    if (ov_cfg.width < 320) ov_cfg.width = 1366;
    if (ov_cfg.height < 240) ov_cfg.height = 768;
}
/* grava preservando linhas/chaves que nao sao nossas; atomico */
static int ov_cfg_save_locked(void) {
    ov_cfg_path();
    ov_cfg.fullscreen = 1;
    if (ov_surf_w >= 320 && ov_surf_h >= 240) {
        ov_cfg.width = ov_surf_w; ov_cfg.height = ov_surf_h;
    }
    char keys[16][80], vals[16][80]; int nk = 0;
    #define OVKV(k, ...) do { snprintf(keys[nk],80,"%s",k); \
        snprintf(vals[nk],80,__VA_ARGS__); nk++; } while (0)
    OVKV("width","%d",ov_cfg.width); OVKV("height","%d",ov_cfg.height);
    OVKV("fullscreen","%d",ov_cfg.fullscreen);
    OVKV("fps_limit","%d",ov_cfg.fps_limit);
    OVKV("volume","%d",ov_cfg.volume);
    for (int i = 0; i < OV_NCONTROLS; i++) {
        char kk[80]; snprintf(kk,sizeof kk,"controle_%s",ov_ctrl_ini[i]);
        OVKV(kk,"%s",ov_cfg.controls[i]);
    }
    #undef OVKV
    char tmp[PATH_MAX]; snprintf(tmp, sizeof tmp, "%s.ovtmp", ov_cfg.path);
    FILE *in = fopen(ov_cfg.path, "r");
    FILE *out = fopen(tmp, "w");
    if (!out) { if (in) fclose(in); return -1; }
    int done[16] = {0};
    if (in) {
        char line[PATH_MAX + 128];
        while (fgets(line, sizeof line, in)) {
            char probe[PATH_MAX + 128]; snprintf(probe, sizeof probe, "%s", line);
            char *eq = strchr(probe, '=');
            int replaced = 0;
            if (eq) { *eq = 0; char *key = probe;
                while (*key == ' ' || *key == '\t') key++;
                if (!strcmp(key, "borderless")) continue; /* legado: apaga */
                for (int i = 0; i < nk; i++)
                    if (!done[i] && !strcmp(key, keys[i])) {
                        fprintf(out, "%s=%s\n", keys[i], vals[i]);
                        done[i] = 1; replaced = 1; break;
                    }
            }
            if (!replaced) fputs(line, out);
        }
        fclose(in);
    }
    for (int i = 0; i < nk; i++)
        if (!done[i]) fprintf(out, "%s=%s\n", keys[i], vals[i]);
    if (fclose(out) != 0) { unlink(tmp); return -1; }
    return rename(tmp, ov_cfg.path);
}
static void ov_notice_set(const char *s) {
    snprintf(ov_notice, sizeof ov_notice, "%s", s);
    ov_notice_until = ov_now() + 4.0;
}
/* volume ao vivo, melhor esforco: sink-input do nosso processo via pactl.
 * Roda em filho destacado; qualquer falha e silenciosa (valor ja salvo). */
static void ov_volume_live(int vol) {
    pid_t pid = fork();
    if (pid != 0) return; /* pai (ou erro): segue */
    /* filho: sem stdio, sem herdar locks — so exec */
    int fd = open("/dev/null", O_RDWR);
    if (fd >= 0) { dup2(fd,0); dup2(fd,1); dup2(fd,2); }
    char cmd[512];
    snprintf(cmd, sizeof cmd,
        "idx=$(pactl list sink-inputs 2>/dev/null | awk "
        "'/Sink Input #/{i=substr($3,2)} /application.process.id = \"%d\"/{print i; exit}');"
        "[ -n \"$idx\" ] && pactl set-sink-input-volume \"$idx\" %d%% 2>/dev/null",
        (int)getppid(), vol);
    execl("/bin/sh", "sh", "-c", cmd, (char*)NULL);
    _exit(127);
}

/* ---------- nomes de tecla (formato do menu/SDL) ---------- */
static const char *ov_key_name(int code, char *buf, size_t n) {
    static const struct { int c; const char *s; } tab[] = {
        {1,"Escape"},{14,"Backspace"},{15,"Tab"},{28,"Return"},{29,"Left Ctrl"},
        {42,"Left Shift"},{54,"Right Shift"},{56,"Left Alt"},{57,"Space"},
        {87,"F11"},{88,"F12"},{97,"Right Ctrl"},{100,"Right Alt"},
        {102,"Home"},{103,"Up"},{104,"PageUp"},{105,"Left"},{106,"Right"},
        {107,"End"},{108,"Down"},{109,"PageDown"},{110,"Insert"},{111,"Delete"},
        {125,"Left Super"},{126,"Right Super"}};
    for (size_t i = 0; i < sizeof tab/sizeof tab[0]; i++)
        if (tab[i].c == code) return tab[i].s;
    if (code >= 59 && code <= 68) { snprintf(buf,n,"F%d",code-58); return buf; }
    static const char rows[] = "\0\0" "1234567890-=\0\0" "QWERTYUIOP[]\0\0ASDFGHJKL;'`\0\\ZXCVBNM,./";
    if (code >= 2 && code < (int)sizeof rows - 1 && rows[code]) {
        snprintf(buf,n,"%c",rows[code]); return buf;
    }
    snprintf(buf,n,"Key%d",code); return buf;
}

/* ---------- acoes do F2 ---------- */
#define OV_ROWS (2 + OV_NCONTROLS) /* FPS, volume, controles: sem janela/resolucao */
static void ov_row_action(int row, int dir) { /* dir: -1 esquerda, +1 direita/enter */
    pthread_mutex_lock(&ov_cfg_lock);
    ov_cfg_load_locked();
    if (row == 0) {
        static const int fps[] = {30, 60, 0};
        int cur = 1; for (int i=0;i<3;i++) if (fps[i]==ov_cfg.fps_limit) cur=i;
        cur = (cur + dir + 3) % 3; ov_cfg.fps_limit = fps[cur];
        atomic_store(&ov_fps_limit_live, ov_cfg.fps_limit);
        ov_notice_set(ov_cfg.fps_limit==30 ? "Limite de 30 FPS aplicado agora."
                    : ov_cfg.fps_limit==60 ? "60 FPS = vsync do monitor, aplicado agora."
                    : "Sem limite (só vsync), aplicado agora.");
    } else if (row == 1) {
        ov_cfg.volume += dir * 5;
        if (ov_cfg.volume < 0) ov_cfg.volume = 0;
        if (ov_cfg.volume > 100) ov_cfg.volume = 100;
        ov_volume_live(ov_cfg.volume);
        ov_notice_set("Volume salvo (ao vivo se o áudio permitir).");
    } else if (row >= 2 && dir > 0) {
        ov_capture = row - 2;
        ov_notice_set("Aperte a tecla nova (Esc cancela)...");
        pthread_mutex_unlock(&ov_cfg_lock);
        return; /* ainda nao salva */
    } else { pthread_mutex_unlock(&ov_cfg_lock); return; }
    if (ov_cfg_save_locked() != 0)
        ov_notice_set("Não consegui gravar o config.ini (permissão?).");
    pthread_mutex_unlock(&ov_cfg_lock);
}

/* retorna 1 se a tecla foi consumida pelo overlay */
static int ov_key(int code, int pressed) {
    if (!ov_enabled()) return 0;
    if (code == 59 || code == 60) { /* F1 / F2 */
        if (pressed) {
            if (code == 59) atomic_store(&ov_monitor, !atomic_load(&ov_monitor));
            else {
                int open = !atomic_load(&ov_config);
                atomic_store(&ov_config, open);
                if (open) { pthread_mutex_lock(&ov_cfg_lock);
                            ov_cfg_load_locked(); pthread_mutex_unlock(&ov_cfg_lock);
                            ov_capture = -1; }
            }
        }
        return 1;
    }
    if (!atomic_load(&ov_config)) return 0; /* fechado: zero roubo */
    if (!pressed) return 1;                 /* consome releases tambem */
    if (ov_capture >= 0) {
        if (code != 1) { /* Esc cancela */
            char buf[64]; const char *name = ov_key_name(code, buf, sizeof buf);
            pthread_mutex_lock(&ov_cfg_lock);
            snprintf(ov_cfg.controls[ov_capture], 64, "%s", name);
            ov_cfg_save_locked();
            pthread_mutex_unlock(&ov_cfg_lock);
            ov_notice_set("Controle salvo — vale na próxima abertura.");
        }
        ov_capture = -1;
        return 1;
    }
    switch (code) {
    case 103: ov_sel = (ov_sel + OV_ROWS - 1) % OV_ROWS; break; /* cima */
    case 108: ov_sel = (ov_sel + 1) % OV_ROWS; break;           /* baixo */
    case 105: ov_row_action(ov_sel, -1); break;                 /* esquerda */
    case 106: case 28: case 57: ov_row_action(ov_sel, +1); break;
    case 1: atomic_store(&ov_config, 0); break;                 /* Esc fecha */
    default: break;
    }
    return 1;
}
/* p/ teste automatizado e diagnostico */
void nhne_overlay_inject_key(int code, int pressed) { ov_key(code, pressed); }

/* repeticao de navegacao segurando a tecla (Wayland repete no cliente,
 * e nos consumimos o press — entao repetimos aqui, no swap) */
static int ov_held_code; static double ov_held_since, ov_held_last;
static void ov_repeat_tick(void) {
    if (!ov_held_code || !atomic_load(&ov_config) || ov_capture >= 0) return;
    double t = ov_now();
    if (t - ov_held_since > 0.42 && t - ov_held_last > 0.09) {
        ov_held_last = t; ov_key(ov_held_code, 1);
    }
}

/* ---------- teclado/mouse Wayland (observacao via listener) ---------- */
struct ov_wl_iface { const char *name; int version; };
typedef struct ov_wl_iface *(*ov_get_iface_fn)(void *);
typedef int (*ov_add_listener_fn)(void *, void (**)(void), void *);
static ov_add_listener_fn ov_real_add_listener;
static ov_get_iface_fn ov_real_get_iface;
static _Atomic int ov_saw_wl_keyboard;

typedef void (*ov_kb_keymap_fn)(void*,void*,unsigned,int,unsigned);
typedef void (*ov_kb_enter_fn)(void*,void*,unsigned,void*,void*);
typedef void (*ov_kb_leave_fn)(void*,void*,unsigned,void*);
typedef void (*ov_kb_key_fn)(void*,void*,unsigned,unsigned,unsigned,unsigned);
typedef void (*ov_kb_mod_fn)(void*,void*,unsigned,unsigned,unsigned,unsigned,unsigned);
typedef void (*ov_kb_rep_fn)(void*,void*,int,int);
typedef struct { ov_kb_keymap_fn keymap; ov_kb_enter_fn enter; ov_kb_leave_fn leave;
                 ov_kb_key_fn key; ov_kb_mod_fn modifiers; ov_kb_rep_fn repeat_info; } OvKbListener;
typedef struct { OvKbListener orig; void *data; void *proxy;
                 unsigned char down[256]; } OvKbWrap;

static void ov_kb_keymap(void*d,void*k,unsigned f,int fd,unsigned s){
    OvKbWrap*w=d; if(w->orig.keymap) w->orig.keymap(w->data,k,f,fd,s); }
static void ov_kb_enter(void*d,void*k,unsigned ser,void*surf,void*keys){
    OvKbWrap*w=d; if(w->orig.enter) w->orig.enter(w->data,k,ser,surf,keys); }
static void ov_kb_leave(void*d,void*k,unsigned ser,void*surf){
    OvKbWrap*w=d; memset(w->down,0,sizeof w->down);
    if(w->orig.leave) w->orig.leave(w->data,k,ser,surf); }
static void ov_kb_key(void*d,void*k,unsigned ser,unsigned time,unsigned key,unsigned state){
    OvKbWrap*w=d;
    int was_config = atomic_load(&ov_config);
    int consumed = ov_enabled() ? ov_key((int)key, state==1) : 0;
    if (key < 256) {
        if (!consumed && state==1) w->down[key]=1;
        if (state==0) w->down[key]=0;
    }
    if (state==1 && (key==103||key==108||key==105||key==106)) {
        ov_held_code=(int)key; ov_held_since=ov_held_last=ov_now();
    } else if (state==0 && ov_held_code==(int)key) ov_held_code=0;
    if (!consumed) {
        if (w->orig.key) w->orig.key(w->data,k,ser,time,key,state);
        return;
    }
    /* acabou de abrir o F2: solta no jogo o que estava apertado */
    if (!was_config && atomic_load(&ov_config) && w->orig.key) {
        for (int i=0;i<256;i++) if (w->down[i]) {
            w->orig.key(w->data,k,ser,time,(unsigned)i,0); w->down[i]=0;
        }
    }
}
static void ov_kb_mod(void*d,void*k,unsigned ser,unsigned dep,unsigned lat,unsigned lock,unsigned grp){
    OvKbWrap*w=d; if(w->orig.modifiers) w->orig.modifiers(w->data,k,ser,dep,lat,lock,grp); }
static void ov_kb_rep(void*d,void*k,int rate,int delay){
    OvKbWrap*w=d; if(w->orig.repeat_info) w->orig.repeat_info(w->data,k,rate,delay); }
static const OvKbListener ov_kb_listener = {
    ov_kb_keymap, ov_kb_enter, ov_kb_leave, ov_kb_key, ov_kb_mod, ov_kb_rep };

typedef void (*ov_pt_enter_fn)(void*,void*,unsigned,void*,int,int);
typedef void (*ov_pt_leave_fn)(void*,void*,unsigned,void*);
typedef void (*ov_pt_motion_fn)(void*,void*,unsigned,int,int);
typedef void (*ov_pt_button_fn)(void*,void*,unsigned,unsigned,unsigned,unsigned);
typedef void (*ov_pt_axis_fn)(void*,void*,unsigned,unsigned,int);
typedef void (*ov_pt_frame_fn)(void*,void*);
typedef void (*ov_pt_axis_src_fn)(void*,void*,unsigned);
typedef void (*ov_pt_axis_stop_fn)(void*,void*,unsigned,unsigned);
typedef void (*ov_pt_axis_disc_fn)(void*,void*,unsigned,int);
typedef void (*ov_pt_axis120_fn)(void*,void*,unsigned,int);
typedef void (*ov_pt_axis_rel_fn)(void*,void*,unsigned,unsigned);
typedef struct { ov_pt_enter_fn enter; ov_pt_leave_fn leave; ov_pt_motion_fn motion;
    ov_pt_button_fn button; ov_pt_axis_fn axis; ov_pt_frame_fn frame;
    ov_pt_axis_src_fn axis_source; ov_pt_axis_stop_fn axis_stop;
    ov_pt_axis_disc_fn axis_discrete; ov_pt_axis120_fn axis_value120;
    ov_pt_axis_rel_fn axis_relative_direction; } OvPtListener;
typedef struct { OvPtListener orig; void *data; } OvPtWrap;
static _Atomic int ov_mouse_x, ov_mouse_y;
static void ov_pt_enter(void*d,void*p,unsigned s,void*surf,int x,int y){
    OvPtWrap*w=d; atomic_store(&ov_mouse_x,x>>8); atomic_store(&ov_mouse_y,y>>8);
    if(w->orig.enter) w->orig.enter(w->data,p,s,surf,x,y); }
static void ov_pt_leave(void*d,void*p,unsigned s,void*surf){
    OvPtWrap*w=d; if(w->orig.leave) w->orig.leave(w->data,p,s,surf); }
static void ov_pt_motion(void*d,void*p,unsigned t,int x,int y){
    OvPtWrap*w=d; atomic_store(&ov_mouse_x,x>>8); atomic_store(&ov_mouse_y,y>>8);
    if(w->orig.motion) w->orig.motion(w->data,p,t,x,y); }
/* retangulos das linhas do F2 (preenchidos no desenho) */
static int ov_row_rect[OV_ROWS][4]; static _Atomic int ov_rows_valid;
static void ov_pt_button(void*d,void*p,unsigned ser,unsigned t,unsigned btn,unsigned state){
    OvPtWrap*w=d;
    if (ov_enabled() && atomic_load(&ov_config)) {
        if (state==1 && btn==272 /*BTN_LEFT*/ && atomic_load(&ov_rows_valid)) {
            int mx=atomic_load(&ov_mouse_x), my=atomic_load(&ov_mouse_y);
            for (int i=0;i<OV_ROWS;i++) {
                int *r=ov_row_rect[i];
                if (mx>=r[0]&&mx<r[0]+r[2]&&my>=r[1]&&my<r[1]+r[3]) {
                    if (ov_sel==i) ov_row_action(i, mx < r[0]+r[2]/3 ? -1 : +1);
                    else ov_sel=i;
                    break;
                }
            }
        }
        return; /* clique e do overlay, nao do jogo */
    }
    if(w->orig.button) w->orig.button(w->data,p,ser,t,btn,state);
}
static void ov_pt_axis(void*d,void*p,unsigned t,unsigned ax,int v){
    OvPtWrap*w=d; if(ov_enabled()&&atomic_load(&ov_config)) return;
    if(w->orig.axis) w->orig.axis(w->data,p,t,ax,v); }
static void ov_pt_frame(void*d,void*p){ OvPtWrap*w=d; if(w->orig.frame) w->orig.frame(w->data,p); }
static void ov_pt_asrc(void*d,void*p,unsigned s){ OvPtWrap*w=d; if(w->orig.axis_source) w->orig.axis_source(w->data,p,s); }
static void ov_pt_astop(void*d,void*p,unsigned t,unsigned ax){ OvPtWrap*w=d; if(w->orig.axis_stop) w->orig.axis_stop(w->data,p,t,ax); }
static void ov_pt_adisc(void*d,void*p,unsigned ax,int v){ OvPtWrap*w=d; if(w->orig.axis_discrete) w->orig.axis_discrete(w->data,p,ax,v); }
static void ov_pt_a120(void*d,void*p,unsigned ax,int v){ OvPtWrap*w=d; if(w->orig.axis_value120) w->orig.axis_value120(w->data,p,ax,v); }
static void ov_pt_arel(void*d,void*p,unsigned ax,unsigned dir){ OvPtWrap*w=d; if(w->orig.axis_relative_direction) w->orig.axis_relative_direction(w->data,p,ax,dir); }
static const OvPtListener ov_pt_listener = {
    ov_pt_enter, ov_pt_leave, ov_pt_motion, ov_pt_button, ov_pt_axis, ov_pt_frame,
    ov_pt_asrc, ov_pt_astop, ov_pt_adisc, ov_pt_a120, ov_pt_arel };

int wl_proxy_add_listener(void *proxy, void (**implementation)(void), void *data) {
    if (!ov_real_add_listener)
        ov_real_add_listener = (ov_add_listener_fn)dlsym(RTLD_NEXT, "wl_proxy_add_listener");
    if (!ov_real_add_listener) return -1;
    if (!ov_enabled() || !implementation || !proxy)
        return ov_real_add_listener(proxy, implementation, data);
    if (!ov_real_get_iface)
        ov_real_get_iface = (ov_get_iface_fn)dlsym(RTLD_NEXT, "wl_proxy_get_interface");
    const char *name = NULL;
    if (ov_real_get_iface) {
        struct ov_wl_iface *iface = ov_real_get_iface(proxy);
        if (iface) name = iface->name;
    }
    if (name && !strcmp(name, "wl_keyboard")) {
        OvKbWrap *w = calloc(1, sizeof *w);
        if (!w) return ov_real_add_listener(proxy, implementation, data);
        memcpy(&w->orig, implementation, sizeof w->orig);
        w->data = data; w->proxy = proxy;
        atomic_store(&ov_saw_wl_keyboard, 1);
        fprintf(stderr, "[nhne] overlay: teclado Wayland observado (F1/F2)\n");
        return ov_real_add_listener(proxy, (void (**)(void))&ov_kb_listener, w);
    }
    if (name && !strcmp(name, "wl_pointer")) {
        OvPtWrap *w = calloc(1, sizeof *w);
        if (!w) return ov_real_add_listener(proxy, implementation, data);
        memcpy(&w->orig, implementation, sizeof w->orig);
        w->data = data;
        return ov_real_add_listener(proxy, (void (**)(void))&ov_pt_listener, w);
    }
    return ov_real_add_listener(proxy, implementation, data);
}

/* ---------- fallback X11 (backend x11 / sem Wayland) ----------
 * Polling numa thread propria: XQueryKeymap e roundtrip e NUNCA pode
 * travar a thread de render/swap. */
static void *ov_x11_thread(void *arg) {
    (void)arg;
    void *lib = dlopen("libX11.so.6", RTLD_NOW|RTLD_LOCAL);
    if (!lib) return NULL;
    void *(*open_dpy)(const char*) = dlsym(lib, "XOpenDisplay");
    int (*query_keymap)(void*, char*) = dlsym(lib, "XQueryKeymap");
    if (!open_dpy || !query_keymap) return NULL;
    void *dpy = open_dpy(NULL);
    if (!dpy) return NULL;
    fprintf(stderr, "[nhne] overlay: teclado via X11 (polling)\n");
    unsigned char prev[32] = {0};
    static const int watch[] = {59,60,103,108,105,106,28,1,57};
    for (;;) {
        char keys[32];
        if (query_keymap(dpy, keys)) {
            for (size_t i = 0; i < sizeof watch/sizeof watch[0]; i++) {
                int kc = watch[i] + 8; /* evdev -> X11 */
                int down = (keys[kc/8] >> (kc%8)) & 1;
                int was = (prev[kc/8] >> (kc%8)) & 1;
                if (down && !was) {
                    ov_key(watch[i], 1);
                    if (watch[i]>=103) { ov_held_code=watch[i];
                                         ov_held_since=ov_held_last=ov_now(); }
                } else if (!down && was && ov_held_code==watch[i]) ov_held_code=0;
            }
            memcpy(prev, keys, 32);
        }
        struct timespec ts = {0, 30*1000*1000};
        nanosleep(&ts, NULL);
    }
    return NULL;
}
static void ov_x11_poll(void) {
    static int tried;
    if (tried || atomic_load(&ov_saw_wl_keyboard)) return;
    const char *backend = getenv("GDK_BACKEND");
    if (getenv("WAYLAND_DISPLAY") && !(backend && !strcmp(backend,"x11"))) return;
    if (!getenv("DISPLAY")) return;
    tried = 1;
    pthread_t th;
    if (pthread_create(&th, NULL, ov_x11_thread, NULL) == 0)
        pthread_detach(th);
}

/* ---------- desenho GLES2 ---------- */
typedef unsigned int OvGLuint; typedef int OvGLint; typedef unsigned char OvGLubyte;
#define OV_GL_TRIANGLES 4
#define OV_GL_FLOAT 0x1406
#define OV_GL_BLEND 0x0BE2
#define OV_GL_DEPTH_TEST 0x0B71
#define OV_GL_STENCIL_TEST 0x0B90
#define OV_GL_SCISSOR_TEST 0x0C11
#define OV_GL_CULL_FACE 0x0B44
#define OV_GL_TEXTURE_2D 0x0DE1
#define OV_GL_ALPHA 0x1906
#define OV_GL_UNSIGNED_BYTE 0x1401
#define OV_GL_LINEAR 0x2601
#define OV_GL_CLAMP_TO_EDGE 0x812F
#define OV_GL_SRC_ALPHA 0x0302
#define OV_GL_ONE_MINUS_SRC_ALPHA 0x0303
#define OV_GL_ONE 1
#define OV_GL_ARRAY_BUFFER 0x8892
#define OV_GL_ELEMENT_ARRAY_BUFFER 0x8893
#define OV_GL_CURRENT_PROGRAM 0x8B8D
#define OV_GL_VIEWPORT 0x0BA2
#define OV_GL_ACTIVE_TEXTURE 0x84E0
#define OV_GL_TEXTURE_BINDING_2D 0x8069
#define OV_GL_ARRAY_BUFFER_BINDING 0x8894
#define OV_GL_ELEMENT_ARRAY_BUFFER_BINDING 0x8895
#define OV_GL_COLOR_WRITEMASK 0x0C23
#define OV_GL_VERTEX_ATTRIB_ARRAY_ENABLED 0x8622
#define OV_GL_VERTEX_ATTRIB_ARRAY_SIZE 0x8623
#define OV_GL_VERTEX_ATTRIB_ARRAY_STRIDE 0x8624
#define OV_GL_VERTEX_ATTRIB_ARRAY_TYPE 0x8625
#define OV_GL_VERTEX_ATTRIB_ARRAY_NORMALIZED 0x886A
#define OV_GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING 0x889F
#define OV_GL_VERTEX_SHADER 0x8B31
#define OV_GL_FRAGMENT_SHADER 0x8B30
#define OV_GL_COMPILE_STATUS 0x8B81
#define OV_GL_LINK_STATUS 0x8B82
#define OV_GL_RENDERER 0x1F01
#define OV_GL_VERSION 0x1F02
#define OV_GL_TEXTURE0 0x84C0
#define OV_GL_TEXTURE_MIN_FILTER 0x2801
#define OV_GL_TEXTURE_MAG_FILTER 0x2800
#define OV_GL_TEXTURE_WRAP_S 0x2802
#define OV_GL_TEXTURE_WRAP_T 0x2803

static struct {
    OvGLuint (*createShader)(OvGLuint); void (*shaderSource)(OvGLuint,int,const char*const*,const OvGLint*);
    void (*compileShader)(OvGLuint); void (*getShaderiv)(OvGLuint,OvGLuint,OvGLint*);
    OvGLuint (*createProgram)(void); void (*attachShader)(OvGLuint,OvGLuint);
    void (*bindAttribLocation)(OvGLuint,OvGLuint,const char*);
    void (*linkProgram)(OvGLuint); void (*getProgramiv)(OvGLuint,OvGLuint,OvGLint*);
    void (*useProgram)(OvGLuint); OvGLint (*getUniformLocation)(OvGLuint,const char*);
    void (*uniform2f)(OvGLint,float,float); void (*uniform1i)(OvGLint,OvGLint);
    void (*genTextures)(int,OvGLuint*); void (*bindTexture)(OvGLuint,OvGLuint);
    void (*texImage2D)(OvGLuint,int,int,int,int,int,OvGLuint,OvGLuint,const void*);
    void (*texParameteri)(OvGLuint,OvGLuint,OvGLint);
    void (*activeTexture)(OvGLuint);
    void (*enable)(OvGLuint); void (*disable)(OvGLuint);
    OvGLubyte (*isEnabled)(OvGLuint);
    void (*blendFuncSeparate)(OvGLuint,OvGLuint,OvGLuint,OvGLuint);
    void (*viewport)(int,int,int,int); void (*scissor)(int,int,int,int);
    void (*colorMask)(OvGLubyte,OvGLubyte,OvGLubyte,OvGLubyte);
    void (*getIntegerv)(OvGLuint,OvGLint*); void (*getBooleanv)(OvGLuint,OvGLubyte*);
    void (*bindBuffer)(OvGLuint,OvGLuint);
    void (*enableVertexAttribArray)(OvGLuint); void (*disableVertexAttribArray)(OvGLuint);
    void (*vertexAttribPointer)(OvGLuint,int,OvGLuint,OvGLubyte,int,const void*);
    void (*getVertexAttribiv)(OvGLuint,OvGLuint,OvGLint*);
    void (*getVertexAttribPointerv)(OvGLuint,OvGLuint,void**);
    void (*drawArrays)(OvGLuint,int,int);
    OvGLuint (*getError)(void); const OvGLubyte *(*getString)(OvGLuint);
    void (*readPixels)(int,int,int,int,OvGLuint,OvGLuint,void*);
    void (*deleteTextures)(int,const OvGLuint*); void (*deleteProgram)(OvGLuint);
    void (*deleteShader)(OvGLuint);
    int ready; void *ctx; OvGLuint prog, tex; OvGLint u_res, u_tex;
} ovgl;

static void *ov_glsym(const char *name) {
    typedef void *(*proc_fn)(const char *);
    static proc_fn getproc; static int tried;
    if (!tried) { tried = 1;
        getproc = (proc_fn)dlsym(RTLD_NEXT, "eglGetProcAddress");
        if (!getproc) getproc = (proc_fn)dlsym(RTLD_DEFAULT, "eglGetProcAddress");
    }
    void *p = getproc ? getproc(name) : NULL;
    if (!p) p = dlsym(RTLD_DEFAULT, name);
    if (!p) { /* GLES pode estar RTLD_LOCAL; abrir pelo nome resolve */
        static void *lib; static int lib_tried;
        if (!lib_tried) { lib_tried = 1;
            lib = dlopen("libGLESv2.so.2", RTLD_NOW|RTLD_LOCAL);
            if (!lib) lib = dlopen("libGL.so.1", RTLD_NOW|RTLD_LOCAL); }
        if (lib) p = dlsym(lib, name);
    }
    return p;
}
#define OV_SYM(field, name) do { ovgl.field = ov_glsym(name); if (!ovgl.field) return -1; } while (0)
static OvGLuint ov_shader(OvGLuint type, const char *src) {
    OvGLuint s = ovgl.createShader(type); if (!s) return 0;
    ovgl.shaderSource(s, 1, &src, NULL); ovgl.compileShader(s);
    OvGLint ok = 0; ovgl.getShaderiv(s, OV_GL_COMPILE_STATUS, &ok);
    if (!ok) { ovgl.deleteShader(s); return 0; }
    return s;
}
static int ov_gl_init(void *ctx) {
    memset(&ovgl, 0, sizeof ovgl);
    OV_SYM(createShader,"glCreateShader"); OV_SYM(shaderSource,"glShaderSource");
    OV_SYM(compileShader,"glCompileShader"); OV_SYM(getShaderiv,"glGetShaderiv");
    OV_SYM(createProgram,"glCreateProgram"); OV_SYM(attachShader,"glAttachShader");
    OV_SYM(bindAttribLocation,"glBindAttribLocation"); OV_SYM(linkProgram,"glLinkProgram");
    OV_SYM(getProgramiv,"glGetProgramiv"); OV_SYM(useProgram,"glUseProgram");
    OV_SYM(getUniformLocation,"glGetUniformLocation"); OV_SYM(uniform2f,"glUniform2f");
    OV_SYM(uniform1i,"glUniform1i"); OV_SYM(genTextures,"glGenTextures");
    OV_SYM(bindTexture,"glBindTexture"); OV_SYM(texImage2D,"glTexImage2D");
    OV_SYM(texParameteri,"glTexParameteri"); OV_SYM(activeTexture,"glActiveTexture");
    OV_SYM(enable,"glEnable"); OV_SYM(disable,"glDisable"); OV_SYM(isEnabled,"glIsEnabled");
    OV_SYM(blendFuncSeparate,"glBlendFuncSeparate"); OV_SYM(viewport,"glViewport");
    OV_SYM(scissor,"glScissor"); OV_SYM(colorMask,"glColorMask");
    OV_SYM(getIntegerv,"glGetIntegerv"); OV_SYM(getBooleanv,"glGetBooleanv");
    OV_SYM(bindBuffer,"glBindBuffer");
    OV_SYM(enableVertexAttribArray,"glEnableVertexAttribArray");
    OV_SYM(disableVertexAttribArray,"glDisableVertexAttribArray");
    OV_SYM(vertexAttribPointer,"glVertexAttribPointer");
    OV_SYM(getVertexAttribiv,"glGetVertexAttribiv");
    OV_SYM(getVertexAttribPointerv,"glGetVertexAttribPointerv");
    OV_SYM(drawArrays,"glDrawArrays"); OV_SYM(getError,"glGetError");
    OV_SYM(getString,"glGetString"); OV_SYM(readPixels,"glReadPixels");
    OV_SYM(deleteTextures,"glDeleteTextures"); OV_SYM(deleteProgram,"glDeleteProgram");
    OV_SYM(deleteShader,"glDeleteShader");
    while (ovgl.getError()) {}
    static const char *vs_gles =
        "attribute vec2 a_pos; attribute vec2 a_uv; attribute vec4 a_col;\n"
        "uniform vec2 u_res; varying vec2 v_uv; varying vec4 v_col;\n"
        "void main(){ v_uv=a_uv; v_col=a_col;\n"
        " gl_Position=vec4(a_pos.x/u_res.x*2.0-1.0, 1.0-a_pos.y/u_res.y*2.0, 0.0, 1.0); }\n";
    static const char *fs_gles =
        "precision mediump float;\n"
        "uniform sampler2D u_font; uniform int u_tex;\n"
        "varying vec2 v_uv; varying vec4 v_col;\n"
        "void main(){ float a = u_tex==1 ? texture2D(u_font,v_uv).a : 1.0;\n"
        " gl_FragColor = vec4(v_col.rgb, v_col.a*a); }\n";
    static const char *fs_gl = /* desktop GL (so p/ teste na VM) */
        "uniform sampler2D u_font; uniform int u_tex;\n"
        "varying vec2 v_uv; varying vec4 v_col;\n"
        "void main(){ float a = u_tex==1 ? texture2D(u_font,v_uv).a : 1.0;\n"
        " gl_FragColor = vec4(v_col.rgb, v_col.a*a); }\n";
    OvGLuint vs = ov_shader(OV_GL_VERTEX_SHADER, vs_gles);
    OvGLuint fs = ov_shader(OV_GL_FRAGMENT_SHADER, fs_gles);
    if (!fs) fs = ov_shader(OV_GL_FRAGMENT_SHADER, fs_gl);
    if (!vs || !fs) return -1;
    ovgl.prog = ovgl.createProgram(); if (!ovgl.prog) return -1;
    ovgl.attachShader(ovgl.prog, vs); ovgl.attachShader(ovgl.prog, fs);
    ovgl.bindAttribLocation(ovgl.prog, 0, "a_pos");
    ovgl.bindAttribLocation(ovgl.prog, 1, "a_uv");
    ovgl.bindAttribLocation(ovgl.prog, 2, "a_col");
    ovgl.linkProgram(ovgl.prog);
    OvGLint ok = 0; ovgl.getProgramiv(ovgl.prog, OV_GL_LINK_STATUS, &ok);
    ovgl.deleteShader(vs); ovgl.deleteShader(fs);
    if (!ok) return -1;
    ovgl.u_res = ovgl.getUniformLocation(ovgl.prog, "u_res");
    ovgl.u_tex = ovgl.getUniformLocation(ovgl.prog, "u_tex");
    /* atlas 4bpp -> ALPHA 8bpp */
    unsigned char *alpha = malloc(NHNE_FONT_AW * NHNE_FONT_AH);
    if (!alpha) return -1;
    for (int i = 0; i < NHNE_FONT_AW*NHNE_FONT_AH; i++) {
        unsigned char b = nhne_font_atlas[i/2];
        alpha[i] = (unsigned char)(((i%2) ? (b & 15) : (b >> 4)) * 17);
    }
    ovgl.genTextures(1, &ovgl.tex);
    OvGLint prev_tex = 0, prev_active = OV_GL_TEXTURE0;
    ovgl.getIntegerv(OV_GL_ACTIVE_TEXTURE, &prev_active);
    ovgl.activeTexture(OV_GL_TEXTURE0);
    ovgl.getIntegerv(OV_GL_TEXTURE_BINDING_2D, &prev_tex);
    ovgl.bindTexture(OV_GL_TEXTURE_2D, ovgl.tex);
    ovgl.texParameteri(OV_GL_TEXTURE_2D, OV_GL_TEXTURE_MIN_FILTER, OV_GL_LINEAR);
    ovgl.texParameteri(OV_GL_TEXTURE_2D, OV_GL_TEXTURE_MAG_FILTER, OV_GL_LINEAR);
    ovgl.texParameteri(OV_GL_TEXTURE_2D, OV_GL_TEXTURE_WRAP_S, OV_GL_CLAMP_TO_EDGE);
    ovgl.texParameteri(OV_GL_TEXTURE_2D, OV_GL_TEXTURE_WRAP_T, OV_GL_CLAMP_TO_EDGE);
    ovgl.texImage2D(OV_GL_TEXTURE_2D, 0, OV_GL_ALPHA, NHNE_FONT_AW, NHNE_FONT_AH,
                    0, OV_GL_ALPHA, OV_GL_UNSIGNED_BYTE, alpha);
    free(alpha);
    ovgl.bindTexture(OV_GL_TEXTURE_2D, (OvGLuint)prev_tex);
    ovgl.activeTexture((OvGLuint)prev_active);
    if (ovgl.getError()) return -1;
    ovgl.ctx = ctx; ovgl.ready = 1;
    fprintf(stderr, "[nhne] overlay pronto (F1 FPS, F2 configuracoes)\n");
    return 0;
}

/* batch de vertices: x,y,u,v,r,g,b,a */
#define OV_MAXV 24576
static float ov_verts_rect[OV_MAXV*8], ov_verts_text[OV_MAXV*8];
static int ov_nrect, ov_ntext;
typedef struct { float r,g,b,a; } OvCol;
static const OvCol C_BG={0.04f,0.02f,0.09f,0.90f}, C_BORDER={0.55f,0.25f,0.95f,1},
    C_ACCENT={0.78f,0.48f,1.0f,1}, C_TEXT={0.96f,0.94f,1.0f,1},
    C_MUTED={0.72f,0.66f,0.85f,1}, C_SEL={0.42f,0.18f,0.75f,0.55f},
    C_OK={0.45f,0.95f,0.60f,1};
static void ov_quad(float *buf, int *n, float x,float y,float w,float h,
                    float u0,float v0,float u1,float v1, OvCol c) {
    if (*n + 6 > OV_MAXV) return;
    float *p = buf + (*n)*8;
    float xs[6]={x,x+w,x, x+w,x+w,x}, ys[6]={y,y,y+h, y,y+h,y+h};
    float us[6]={u0,u1,u0, u1,u1,u0}, vs[6]={v0,v0,v1, v0,v1,v1};
    for (int i=0;i<6;i++){ p[0]=xs[i];p[1]=ys[i];p[2]=us[i];p[3]=vs[i];
        p[4]=c.r;p[5]=c.g;p[6]=c.b;p[7]=c.a; p+=8; }
    *n += 6;
}
static void ov_rect(float x,float y,float w,float h,OvCol c){
    ov_quad(ov_verts_rect,&ov_nrect,x,y,w,h,0,0,0,0,c); }
static void ov_panel(float x,float y,float w,float h){
    ov_rect(x,y,w,h,C_BG);
    ov_rect(x,y,w,2,C_BORDER); ov_rect(x,y+h-2,w,2,C_BORDER);
    ov_rect(x,y,2,h,C_BORDER); ov_rect(x+w-2,y,2,h,C_BORDER);
}
static int ov_glyph(unsigned cp){
    for (int i=0;i<NHNE_FONT_N;i++) if (nhne_font_codepoints[i]==cp) return i;
    return -1;
}
static unsigned ov_utf8_next(const unsigned char **pp){
    const unsigned char *p=*pp; unsigned cp=*p++;
    if ((cp&0xE0)==0xC0 && (*p&0xC0)==0x80) cp=((cp&0x1F)<<6)|(*p++&0x3F);
    else if ((cp&0xF0)==0xE0 && (*p&0xC0)==0x80 && ((p[1])&0xC0)==0x80){
        cp=((cp&0x0F)<<12)|((p[0]&0x3F)<<6)|(p[1]&0x3F); p+=2; }
    *pp=p; return cp;
}
static float ov_text_w(const char *s, float scale){
    float w=0; const unsigned char *p=(const unsigned char*)s;
    while(*p){ int g=ov_glyph(ov_utf8_next(&p));
        w += (g>=0?nhne_font_advance[g]:8) * scale; }
    return w;
}
static void ov_text(float x,float y,const char*s,OvCol c,float scale){
    float cx=x;
    for (const unsigned char*p=(const unsigned char*)s;*p;){
        int g=ov_glyph(ov_utf8_next(&p));
        if (g>=0){
            float u0=(float)((g%NHNE_FONT_COLS)*NHNE_FONT_CW)/NHNE_FONT_AW;
            float v0=(float)((g/NHNE_FONT_COLS)*NHNE_FONT_CH)/NHNE_FONT_AH;
            float u1=u0+(float)(nhne_font_advance[g]+3)/NHNE_FONT_AW;
            float v1=v0+(float)NHNE_FONT_CH/NHNE_FONT_AH;
            ov_quad(ov_verts_text,&ov_ntext,cx,y,(nhne_font_advance[g]+3)*scale,NHNE_FONT_CH*scale,
                    u0,v0,u1,v1,c);
        }
        cx += (g>=0?nhne_font_advance[g]:8)*scale;
    }
}

static void ov_build_monitor(int W,int H){
    /* F1 clean (0.4.0): so FPS grande + frame time pequeno, canto
     * superior esquerdo. FPS real (swaps contados), ms real. */
    (void)W; (void)H;
    char num[16], ms[32];
    if (ov_fps > 0) snprintf(num,sizeof num,"%.0f",ov_fps);
    else snprintf(num,sizeof num,"--");
    snprintf(ms,sizeof ms,"%.1f ms",ov_fps>0?1000.0/ov_fps:ov_ms_avg);
    float sc_num = 1.9f, sc_lab = 0.72f, sc_ms = 0.62f;
    float num_w = ov_text_w(num,sc_num);
    float lab_w = ov_text_w("FPS",sc_lab);
    float ms_w  = ov_text_w(ms,sc_ms);
    float inner = num_w + 10 + lab_w;
    if (ms_w > inner) inner = ms_w;
    float w = inner + 32, h = 84;
    float x = 14, y = 14;
    ov_rect(x,y,w,h,(OvCol){0.03f,0.015f,0.07f,0.72f});
    ov_rect(x,y,w,2,C_BORDER);
    ov_text(x+16,y+8,num,C_TEXT,sc_num);
    ov_text(x+16+num_w+10,y+34,"FPS",C_ACCENT,sc_lab);
    ov_text(x+16,y+58,ms,C_MUTED,sc_ms);
}
static void ov_build_config(int W,int H){
    pthread_mutex_lock(&ov_cfg_lock); ov_cfg_load_locked(); OvCfg c=ov_cfg;
    pthread_mutex_unlock(&ov_cfg_lock);
    char rows[OV_ROWS][192], hint[OV_ROWS][96];
    snprintf(rows[0],192,"Limite de FPS:  %s",
             c.fps_limit?({static char b[16];snprintf(b,16,"%d",c.fps_limit);b;}):"sem limite");
    snprintf(hint[0],96,"ao vivo");
    snprintf(rows[1],192,"Volume:  %d%%",c.volume);
    snprintf(hint[1],96,"ao vivo se der");
    for(int i=0;i<OV_NCONTROLS;i++){
        snprintf(rows[2+i],192,"%s:  %s",ov_ctrl_label[i],
                 ov_capture==i?"aperte uma tecla...":c.controls[i]);
        snprintf(hint[2+i],96,"próxima abertura");
    }
    float sc = W>=1100?0.85f:0.7f, lh=NHNE_FONT_CH*sc+7;
    float w=640*sc+120; if(w>W-28)w=W-28;
    float h=64 + OV_ROWS*lh + 58; if(h>H-28){h=H-28;}
    float x=(W-w)/2, y=(H-h)/2; if(y<14)y=14;
    ov_panel(x,y,w,h);
    ov_text(x+24,y+16,"CONFIGURAÇÕES  (F2 fecha)",C_ACCENT,sc*1.1f);
    float ry=y+56;
    for(int i=0;i<OV_ROWS;i++){
        ov_row_rect[i][0]=(int)(x+12); ov_row_rect[i][1]=(int)ry;
        ov_row_rect[i][2]=(int)(w-24); ov_row_rect[i][3]=(int)lh;
        if(i==ov_sel) ov_rect(x+12,ry,w-24,lh,C_SEL);
        ov_text(x+24,ry+3,rows[i], i==ov_sel?C_TEXT:C_MUTED, sc);
        float hw=ov_text_w(hint[i],sc*0.8f);
        ov_text(x+w-24-hw,ry+5,hint[i],C_BORDER,sc*0.8f);
        ry+=lh;
    }
    atomic_store(&ov_rows_valid,1);
    if (ov_notice[0] && ov_now()<ov_notice_until)
        ov_text(x+24,ry+8,ov_notice,C_OK,sc*0.85f);
    ov_text(x+24,y+h-30,"↑↓ navegar   ←→ alterar   Enter confirmar   clique também funciona",
            C_MUTED,sc*0.8f);
}

static void ov_draw(int W,int H){
    ov_nrect=ov_ntext=0;
    if (atomic_load(&ov_monitor)) ov_build_monitor(W,H);
    if (atomic_load(&ov_config)) ov_build_config(W,H);
    else atomic_store(&ov_rows_valid,0);
    if (!ov_nrect && !ov_ntext) return;
    /* salvar estado */
    OvGLint prog=0, abuf=0, ebuf=0, active=OV_GL_TEXTURE0, tex0=0, vp[4]={0,0,W,H};
    ovgl.getIntegerv(OV_GL_CURRENT_PROGRAM,&prog);
    ovgl.getIntegerv(OV_GL_ARRAY_BUFFER_BINDING,&abuf);
    ovgl.getIntegerv(OV_GL_ELEMENT_ARRAY_BUFFER_BINDING,&ebuf);
    ovgl.getIntegerv(OV_GL_ACTIVE_TEXTURE,&active);
    ovgl.getIntegerv(OV_GL_VIEWPORT,vp);
    ovgl.activeTexture(OV_GL_TEXTURE0);
    ovgl.getIntegerv(OV_GL_TEXTURE_BINDING_2D,&tex0);
    int blend=ovgl.isEnabled(OV_GL_BLEND), depth=ovgl.isEnabled(OV_GL_DEPTH_TEST),
        stencil=ovgl.isEnabled(OV_GL_STENCIL_TEST), scissor=ovgl.isEnabled(OV_GL_SCISSOR_TEST),
        cull=ovgl.isEnabled(OV_GL_CULL_FACE);
    OvGLubyte cmask[4]={1,1,1,1}; ovgl.getBooleanv(OV_GL_COLOR_WRITEMASK,cmask);
    struct { OvGLint en,size,type,norm,stride,buf; void *ptr; } attr[3];
    for(int i=0;i<3;i++){
        ovgl.getVertexAttribiv(i,OV_GL_VERTEX_ATTRIB_ARRAY_ENABLED,&attr[i].en);
        ovgl.getVertexAttribiv(i,OV_GL_VERTEX_ATTRIB_ARRAY_SIZE,&attr[i].size);
        ovgl.getVertexAttribiv(i,OV_GL_VERTEX_ATTRIB_ARRAY_TYPE,&attr[i].type);
        ovgl.getVertexAttribiv(i,OV_GL_VERTEX_ATTRIB_ARRAY_NORMALIZED,&attr[i].norm);
        ovgl.getVertexAttribiv(i,OV_GL_VERTEX_ATTRIB_ARRAY_STRIDE,&attr[i].stride);
        ovgl.getVertexAttribiv(i,OV_GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING,&attr[i].buf);
        attr[i].ptr=NULL;
        ovgl.getVertexAttribPointerv(i,0x8645 /*GL_VERTEX_ATTRIB_ARRAY_POINTER*/,&attr[i].ptr);
    }
    while (ovgl.getError()) {}
    /* desenhar */
    ovgl.viewport(0,0,W,H);
    ovgl.disable(OV_GL_DEPTH_TEST); ovgl.disable(OV_GL_STENCIL_TEST);
    ovgl.disable(OV_GL_SCISSOR_TEST); ovgl.disable(OV_GL_CULL_FACE);
    ovgl.enable(OV_GL_BLEND);
    ovgl.blendFuncSeparate(OV_GL_SRC_ALPHA,OV_GL_ONE_MINUS_SRC_ALPHA,OV_GL_ONE,OV_GL_ONE_MINUS_SRC_ALPHA);
    ovgl.colorMask(1,1,1,1);
    ovgl.useProgram(ovgl.prog);
    ovgl.uniform2f(ovgl.u_res,(float)W,(float)H);
    ovgl.bindBuffer(OV_GL_ARRAY_BUFFER,0);
    ovgl.bindTexture(OV_GL_TEXTURE_2D,ovgl.tex);
    for(int pass=0;pass<2;pass++){
        float *buf = pass?ov_verts_text:ov_verts_rect;
        int n = pass?ov_ntext:ov_nrect; if(!n) continue;
        ovgl.uniform1i(ovgl.u_tex,pass);
        ovgl.enableVertexAttribArray(0); ovgl.enableVertexAttribArray(1);
        ovgl.enableVertexAttribArray(2);
        ovgl.vertexAttribPointer(0,2,OV_GL_FLOAT,0,32,buf);
        ovgl.vertexAttribPointer(1,2,OV_GL_FLOAT,0,32,buf+2);
        ovgl.vertexAttribPointer(2,4,OV_GL_FLOAT,0,32,buf+4);
        ovgl.drawArrays(OV_GL_TRIANGLES,0,n);
    }
    OvGLuint err = ovgl.getError();
    /* restaurar estado */
    for(int i=0;i<3;i++){
        ovgl.bindBuffer(OV_GL_ARRAY_BUFFER,(OvGLuint)attr[i].buf);
        if (attr[i].size>0)
            ovgl.vertexAttribPointer(i,attr[i].size,(OvGLuint)attr[i].type,
                                     (OvGLubyte)attr[i].norm,attr[i].stride,attr[i].ptr);
        if (attr[i].en) ovgl.enableVertexAttribArray(i);
        else ovgl.disableVertexAttribArray(i);
    }
    ovgl.bindBuffer(OV_GL_ARRAY_BUFFER,(OvGLuint)abuf);
    ovgl.bindBuffer(OV_GL_ELEMENT_ARRAY_BUFFER,(OvGLuint)ebuf);
    ovgl.bindTexture(OV_GL_TEXTURE_2D,(OvGLuint)tex0);
    ovgl.activeTexture((OvGLuint)active);
    ovgl.useProgram((OvGLuint)prog);
    ovgl.viewport(vp[0],vp[1],vp[2],vp[3]);
    if(!blend) ovgl.disable(OV_GL_BLEND);
    /* blend func do jogo (Cocos usa SRC_ALPHA,1-SRC_ALPHA): restaurar padrao */
    ovgl.blendFuncSeparate(OV_GL_SRC_ALPHA,OV_GL_ONE_MINUS_SRC_ALPHA,OV_GL_ONE,OV_GL_ONE_MINUS_SRC_ALPHA);
    if(depth) ovgl.enable(OV_GL_DEPTH_TEST);
    if(stencil) ovgl.enable(OV_GL_STENCIL_TEST);
    if(scissor) ovgl.enable(OV_GL_SCISSOR_TEST);
    if(cull) ovgl.enable(OV_GL_CULL_FACE);
    ovgl.colorMask(cmask[0],cmask[1],cmask[2],cmask[3]);
    if (err) { /* nunca insistir num caminho que erra */
        atomic_store(&ov_dead,1);
        fprintf(stderr,"[nhne] overlay desligado (erro GL %u); jogo segue normal\n",err);
    }
}
static void ov_shot(int W,int H){
    static int done; if(done || atomic_load(&ov_frames)<90) return;
    const char *path=getenv("NHNE_OVERLAY_SHOT"); if(!path||!*path) return;
    done=1;
    unsigned char *px=malloc((size_t)W*H*4); if(!px) return;
    ovgl.readPixels(0,0,W,H,0x1908 /*GL_RGBA*/,OV_GL_UNSIGNED_BYTE,px);
    FILE*f=fopen(path,"wb");
    if(f){ fprintf(f,"P6\n%d %d\n255\n",W,H);
        for(int y=H-1;y>=0;y--) for(int x=0;x<W;x++){
            unsigned char*p=px+((size_t)y*W+x)*4; fwrite(p,1,3,f); }
        fclose(f); fprintf(stderr,"[nhne] overlay: screenshot em %s\n",path); }
    free(px);
}

/* ---------- eglSwapBuffers: contar, limitar, desenhar ---------- */
typedef EGLBoolean (*ov_swap_fn)(EGLDisplay, void *);
typedef EGLBoolean (*ov_query_surface_fn)(EGLDisplay, void *, EGLint, EGLint *);
typedef void *(*ov_get_ctx_fn)(void);
#define OV_EGL_WIDTH 0x3057
#define OV_EGL_HEIGHT 0x3056
static void *ov_primary_surface; static double ov_primary_last;

EGLBoolean eglSwapBuffers(EGLDisplay display, void *surface) {
    static ov_swap_fn real_fn;
    if (!real_fn) real_fn = (ov_swap_fn)dlsym(RTLD_NEXT, "eglSwapBuffers");
    if (!real_fn) return EGL_FALSE;
    if (!ov_enabled()) return real_fn(display, surface);
    double t = ov_now();
    /* superficie principal = a grande que esta trocando quadros; outras
     * superficies (video, dialogo) passam intactas */
    int is_primary = (surface == ov_primary_surface);
    if (!is_primary) {
        static ov_query_surface_fn qs;
        if (!qs) qs = (ov_query_surface_fn)dlsym(RTLD_NEXT,"eglQuerySurface");
        EGLint w=0,h=0;
        if (qs) { qs(display,surface,OV_EGL_WIDTH,&w); qs(display,surface,OV_EGL_HEIGHT,&h); }
        if (w>=640 && h>=360 && t-ov_primary_last>1.0) {
            ov_primary_surface=surface; ov_surf_w=w; ov_surf_h=h; is_primary=1;
            pthread_mutex_lock(&ov_cfg_lock); ov_cfg_load_locked();
            pthread_mutex_unlock(&ov_cfg_lock);
        } else return real_fn(display, surface);
    }
    ov_primary_last = t;
    atomic_fetch_add(&ov_frames, 1);
    /* FPS/frame-time reais, janela de 0,5 s */
    if (ov_last_swap > 0) {
        double dt = (t-ov_last_swap)*1000.0;
        if (dt < 250.0) /* ignora hitch de startup/compilacao */
            ov_ms_avg = ov_ms_avg ? ov_ms_avg*0.9 + dt*0.1 : dt;
        if (dt > ov_ms_max) ov_ms_max = dt;
    }
    ov_last_swap = t;
    if (!ov_win_start) { ov_win_start=t; ov_win_frames=0; }
    ov_win_frames++;
    if (t-ov_win_start >= 0.5 || (ov_fps==0 && t-ov_win_start >= 0.25)) {
        ov_fps = ov_win_frames/(t-ov_win_start);
        ov_win_start=t; ov_win_frames=0; ov_ms_max=0;
    }
    ov_x11_poll();
    ov_repeat_tick();
    int visible = atomic_load(&ov_monitor) || atomic_load(&ov_config);
    if (visible) {
        static ov_query_surface_fn qs2; static ov_get_ctx_fn get_ctx;
        if (!qs2) qs2=(ov_query_surface_fn)dlsym(RTLD_NEXT,"eglQuerySurface");
        if (!get_ctx) get_ctx=(ov_get_ctx_fn)dlsym(RTLD_NEXT,"eglGetCurrentContext");
        EGLint w=ov_surf_w,h=ov_surf_h;
        if (qs2) { qs2(display,surface,OV_EGL_WIDTH,&w); qs2(display,surface,OV_EGL_HEIGHT,&h); }
        if (w>=320 && h>=240) {
            ov_surf_w=w; ov_surf_h=h;
            void *ctx = get_ctx ? get_ctx() : surface;
            if (!ovgl.ready || ovgl.ctx != ctx) {
                ovgl.ready=0;
                if (ov_gl_init(ctx)!=0) {
                    atomic_store(&ov_dead,1);
                    fprintf(stderr,"[nhne] overlay indisponivel (GL); jogo segue normal\n");
                }
            }
            if (ovgl.ready) {
                if (getenv("NHNE_OVERLAY_DEBUG")) {
                    static double acc; static int cnt; double d0=ov_now();
                    ov_draw(w,h); acc+=ov_now()-d0;
                    if(++cnt>=20){ fprintf(stderr,"[nhne] overlay desenho medio %.2f ms/quadro\n",acc/cnt*1000); acc=0;cnt=0; }
                } else ov_draw(w,h);
                ov_shot(w,h);
            }
        }
    }
    /* limite de FPS ao vivo: pacing so p/ limites abaixo do vsync
     * (30 no menu). 60/sem limite = vsync puro, zero interferencia. */
    int limit = atomic_load(&ov_fps_limit_live);
    if (limit>0 && limit<=50) {
        static double last_present;
        double interval=1.0/limit, now=ov_now();
        double target = last_present + interval;
        if (last_present>0 && target>now && target-now<0.1) {
            struct timespec ts; ts.tv_sec=(time_t)target;
            ts.tv_nsec=(long)((target-ts.tv_sec)*1e9);
            clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &ts, NULL);
        }
        last_present = ov_now();
    }
    return real_fn(display, surface);
}
