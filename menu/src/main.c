/* Ninja Heroes New Era - menu/launcher nativo (C + SDL2, sem Python)
 * Projeto comunitário de preservação, sem afiliação oficial.
 * Licença deste código: MIT. Bibliotecas: ver assets/NOTICES.txt
 */
#define _GNU_SOURCE
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdint.h>
#include <stdarg.h>
#include <ctype.h>
#include <math.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <limits.h>
#include <dirent.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <sys/statvfs.h>
#include <zlib.h>

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

#define VERSION "0.4.0"
#define WIN_W 1366
#define WIN_H 768

/* ---------------- util ---------------- */
static char *xstrdup(const char *s){ char *p=strdup(s?s:""); if(!p){perror("strdup");exit(1);} return p; }
static void mkdirs(const char *path){
    char tmp[PATH_MAX]; snprintf(tmp,sizeof tmp,"%s",path);
    for(char *p=tmp+1;*p;p++){ if(*p=='/'){*p=0; mkdir(tmp,0755); *p='/';} }
    mkdir(tmp,0755);
}
static void dir_of(const char *path,char *out,size_t n){
    snprintf(out,n,"%s",path); char *s=strrchr(out,'/'); if(s)*s=0; else snprintf(out,n,".");
}
static const char *base_of(const char *path){ const char *s=strrchr(path,'/'); return s?s+1:path; }
static int file_exists(const char *p){ struct stat st; return p&&*p&&stat(p,&st)==0&&S_ISREG(st.st_mode); }
static long long file_size(const char *p){ struct stat st; return (p&&stat(p,&st)==0)?(long long)st.st_size:-1; }
static long long dir_size(const char *path){
    DIR *d=opendir(path); if(!d) return -1;
    long long total=0; struct dirent *e;
    while((e=readdir(d))){
        if(!strcmp(e->d_name,".")||!strcmp(e->d_name,"..")) continue;
        char pp[PATH_MAX]; snprintf(pp,sizeof pp,"%s/%s",path,e->d_name);
        struct stat st; if(lstat(pp,&st)!=0) continue;
        if(S_ISDIR(st.st_mode)){ long long z=dir_size(pp); if(z>0) total+=z; }
        else total+=st.st_size;
    }
    closedir(d); return total;
}

static char g_exe_dir[PATH_MAX];
static char g_config_dir[PATH_MAX], g_state_dir[PATH_MAX], g_log_dir[PATH_MAX];
static char g_config_path[PATH_MAX], g_log_path[PATH_MAX];

static void init_paths(void){
    ssize_t k=readlink("/proc/self/exe",g_exe_dir,sizeof g_exe_dir-1);
    if(k>0){ g_exe_dir[k]=0; char d[PATH_MAX]; dir_of(g_exe_dir,d,sizeof d); snprintf(g_exe_dir,sizeof g_exe_dir,"%s",d); }
    else snprintf(g_exe_dir,sizeof g_exe_dir,".");
    const char *home=getenv("HOME"); if(!home||!*home) home="/tmp";
    const char *cd=getenv("NHNE_CONFIG_DIR");
    if(cd&&*cd) snprintf(g_config_dir,sizeof g_config_dir,"%s",cd);
    else snprintf(g_config_dir,sizeof g_config_dir,"%s/.config/ninja-heroes-new-era",home);
    const char *sd=getenv("NHNE_STATE_DIR");
    if(sd&&*sd) snprintf(g_state_dir,sizeof g_state_dir,"%s",sd);
    else snprintf(g_state_dir,sizeof g_state_dir,"%s/.local/state/ninja-heroes-new-era",home);
    snprintf(g_log_dir,sizeof g_log_dir,"%s/logs",g_state_dir);
    snprintf(g_config_path,sizeof g_config_path,"%s/config.ini",g_config_dir);
    snprintf(g_log_path,sizeof g_log_path,"%s/ultimo-jogo.log",g_log_dir);
}
static void ensure_dirs(void){ mkdirs(g_config_dir); mkdirs(g_log_dir); }

/* ---------------- SHA-256 (implementacao propria) ---------------- */
typedef struct{ uint32_t h[8]; uint64_t len; unsigned char buf[64]; size_t buflen; } sha256_ctx;
static const uint32_t K256[64]={
0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
#define ROR(x,n) (((x)>>(n))|((x)<<(32-(n))))
static void sha256_block(sha256_ctx*c,const unsigned char*p){
    uint32_t w[64]; for(int i=0;i<16;i++) w[i]=(p[i*4]<<24)|(p[i*4+1]<<16)|(p[i*4+2]<<8)|p[i*4+3];
    for(int i=16;i<64;i++){ uint32_t s0=ROR(w[i-15],7)^ROR(w[i-15],18)^(w[i-15]>>3);
        uint32_t s1=ROR(w[i-2],17)^ROR(w[i-2],19)^(w[i-2]>>10); w[i]=w[i-16]+s0+w[i-7]+s1; }
    uint32_t a=c->h[0],b=c->h[1],d=c->h[3],e=c->h[4],f=c->h[5],g=c->h[6],h=c->h[7],cc=c->h[2];
    for(int i=0;i<64;i++){ uint32_t S1=ROR(e,6)^ROR(e,11)^ROR(e,25);
        uint32_t ch=(e&f)^(~e&g); uint32_t t1=h+S1+ch+K256[i]+w[i];
        uint32_t S0=ROR(a,2)^ROR(a,13)^ROR(a,22); uint32_t mj=(a&b)^(a&cc)^(b&cc);
        uint32_t t2=S0+mj; h=g;g=f;f=e;e=d+t1;d=cc;cc=b;b=a;a=t1+t2; }
    c->h[0]+=a;c->h[1]+=b;c->h[2]+=cc;c->h[3]+=d;c->h[4]+=e;c->h[5]+=f;c->h[6]+=g;c->h[7]+=h;
}
static void sha256_init(sha256_ctx*c){
    static const uint32_t H0[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    memcpy(c->h,H0,sizeof H0); c->len=0; c->buflen=0;
}
static void sha256_update(sha256_ctx*c,const unsigned char*data,size_t n){
    c->len+=n;
    while(n){ size_t take=64-c->buflen; if(take>n)take=n;
        memcpy(c->buf+c->buflen,data,take); c->buflen+=take; data+=take; n-=take;
        if(c->buflen==64){ sha256_block(c,c->buf); c->buflen=0; } }
}
static void sha256_final(sha256_ctx*c,unsigned char out[32]){
    uint64_t bits=c->len*8; unsigned char pad=0x80; sha256_update(c,&pad,1);
    unsigned char z=0; while(c->buflen!=56) sha256_update(c,&z,1);
    unsigned char lb[8]; for(int i=0;i<8;i++) lb[i]=(bits>>(56-8*i))&0xff;
    /* update sem contar no len: grava direto */
    memcpy(c->buf+56,lb,8); sha256_block(c,c->buf);
    for(int i=0;i<8;i++){ out[i*4]=c->h[i]>>24; out[i*4+1]=c->h[i]>>16; out[i*4+2]=c->h[i]>>8; out[i*4+3]=c->h[i]; }
}
static int sha256_file(const char*path,char hex[65]){
    FILE*f=fopen(path,"rb"); if(!f)return -1;
    sha256_ctx c; sha256_init(&c); unsigned char buf[65536]; size_t n;
    while((n=fread(buf,1,sizeof buf,f))>0) sha256_update(&c,buf,n);
    fclose(f); unsigned char d[32]; sha256_final(&c,d);
    for(int i=0;i<32;i++) sprintf(hex+i*2,"%02x",d[i]); hex[64]=0; return 0;
}

/* ---------------- config ---------------- */
#define N_CONTROLS 8
typedef struct{
    char apk_path[PATH_MAX];
    char apk_sha256[65];
    int width,height,fullscreen,borderless,fps_limit,volume;
    char controls[N_CONTROLS][64];
} Config;
static const char *CONTROL_ACTIONS[N_CONTROLS]={
    "Toque no centro da tela","Mover para cima","Mover para baixo",
    "Mover para a esquerda","Mover para a direita","Confirmar / toque",
    "Voltar","Menu do jogo"};
static const char *CONTROL_KEYS_INI[N_CONTROLS]={
    "toque_centro","cima","baixo","esquerda","direita","confirmar","voltar","menu"};
static Config g_cfg;
/* Resolucao real do monitor (maior display). Sem isso, tela cheia com a
 * resolucao da janela (ex.: 1280x720 num monitor 1366x768) faz o ATL abrir
 * a superficie Android menor que a janela fullscreen -> moldura preta
 * (borda) em volta do jogo. NHNE_MONITOR=WxH forca (teste/escape). */
static int detect_monitor(int *mw,int *mh){
    static int cache_w=0,cache_h=0,cache_done=0;
    if(cache_done){ *mw=cache_w; *mh=cache_h; return cache_w>0; }
    cache_done=1; *mw=0; *mh=0;
    const char *env=getenv("NHNE_MONITOR");
    if(env&&sscanf(env,"%dx%d",&cache_w,&cache_h)==2&&cache_w>=320&&cache_h>=240){
        *mw=cache_w; *mh=cache_h; return 1;
    }
    cache_w=cache_h=0;
    if(!getenv("DISPLAY")&&!getenv("WAYLAND_DISPLAY"))return 0;
    int own_init=0;
    if(!SDL_WasInit(SDL_INIT_VIDEO)){
        if(SDL_InitSubSystem(SDL_INIT_VIDEO)!=0)return 0;
        own_init=1;
    }
    int n=SDL_GetNumVideoDisplays();
    for(int i=0;i<n;i++){
        SDL_Rect b;
        if(SDL_GetDisplayBounds(i,&b)==0&&b.w>=320&&b.h>=240&&
           (long long)b.w*b.h>(long long)cache_w*cache_h){
            cache_w=b.w; cache_h=b.h;
        }
    }
    if(own_init)SDL_QuitSubSystem(SDL_INIT_VIDEO);
    *mw=cache_w; *mh=cache_h;
    return cache_w>0;
}
/* 0.4.0: o jogo SO abre em tela cheia na resolucao nativa do monitor
 * (modo janela removido a pedido do Yuri). Tamanho que vai pro
 * run-game.sh = monitor detectado; sem monitor detectavel nesta
 * sessao, usa a resolucao salva (que a migracao mantem = nativa). */
static void effective_size(int *w,int *h){
    *w=g_cfg.width; *h=g_cfg.height;
    int mw,mh;
    if(detect_monitor(&mw,&mh)){ *w=mw; *h=mh; }
}
static void config_defaults(void){
    memset(&g_cfg,0,sizeof g_cfg);
    int mw,mh;
    if(detect_monitor(&mw,&mh)){ g_cfg.width=mw; g_cfg.height=mh; }
    else { g_cfg.width=1366; g_cfg.height=768; }
    g_cfg.fullscreen=1; /* 0.4.0: tela cheia nativa e o UNICO modo do
                         * jogo (sem janela, sem borderless, sem
                         * resolucao manual). O menu segue janela. */
    g_cfg.borderless=0; /* legado: nao existe mais; so p/ migracao */
    g_cfg.fps_limit=60; g_cfg.volume=80;
    const char *d[N_CONTROLS]={"Space","W","S","A","D","Return","Escape","F3"};
    for(int i=0;i<N_CONTROLS;i++) snprintf(g_cfg.controls[i],64,"%s",d[i]);
}
static int config_save(void);
static void config_load(void){
    config_defaults();
    FILE*f=fopen(g_config_path,"r"); if(!f)return;
    char line[PATH_MAX+128];
    while(fgets(line,sizeof line,f)){
        char *eq=strchr(line,'='); if(!eq)continue; *eq=0;
        char *key=line,*val=eq+1;
        val[strcspn(val,"\r\n")]=0;
        while(*key==' '||*key=='\t')key++;
        if(!strcmp(key,"apk_path")) snprintf(g_cfg.apk_path,sizeof g_cfg.apk_path,"%s",val);
        else if(!strcmp(key,"apk_sha256")) snprintf(g_cfg.apk_sha256,sizeof g_cfg.apk_sha256,"%s",val);
        else if(!strcmp(key,"width")) g_cfg.width=atoi(val);
        else if(!strcmp(key,"height")) g_cfg.height=atoi(val);
        else if(!strcmp(key,"fullscreen")) g_cfg.fullscreen=atoi(val)?1:0;
        else if(!strcmp(key,"borderless")) g_cfg.borderless=atoi(val)?1:0;
        else if(!strcmp(key,"fps_limit")) g_cfg.fps_limit=atoi(val);
        else if(!strcmp(key,"volume")) g_cfg.volume=atoi(val);
        else for(int i=0;i<N_CONTROLS;i++){
            char kk[80]; snprintf(kk,sizeof kk,"controle_%s",CONTROL_KEYS_INI[i]);
            if(!strcmp(key,kk)) snprintf(g_cfg.controls[i],64,"%s",val);
        }
    }
    fclose(f);
    if(g_cfg.width<320)g_cfg.width=1366; if(g_cfg.height<240)g_cfg.height=768;
    if(g_cfg.volume<0)g_cfg.volume=0; if(g_cfg.volume>100)g_cfg.volume=100;
    /* Migracao 0.4.0: config antiga (janela/borderless/resolucao manual,
     * ex. 1280x720+fullscreen=0) e forcada p/ tela cheia na resolucao
     * nativa detectada do monitor, e regravada assim. Sem monitor
     * detectavel nesta sessao, mantem a resolucao salva mas forca
     * fullscreen=1 (effective_size usa o monitor quando houver). */
    {
        int mw,mh,changed=0;
        if(!g_cfg.fullscreen||g_cfg.borderless)changed=1;
        g_cfg.fullscreen=1; g_cfg.borderless=0;
        if(detect_monitor(&mw,&mh)&&(g_cfg.width!=mw||g_cfg.height!=mh)){
            g_cfg.width=mw; g_cfg.height=mh; changed=1;
        }
        if(changed)config_save();
    }
}
static int config_save(void){
    ensure_dirs();
    char tmp[PATH_MAX]; snprintf(tmp,sizeof tmp,"%s.tmp",g_config_path);
    FILE*f=fopen(tmp,"w"); if(!f)return -1;
    fprintf(f,"# Ninja Heroes New Era - configuração do menu nativo v%s\n",VERSION);
    fprintf(f,"[jogo]\napk_path=%s\napk_sha256=%s\n",g_cfg.apk_path,g_cfg.apk_sha256);
    { int ew,eh; effective_size(&ew,&eh);
      fprintf(f,"[video]\nwidth=%d\nheight=%d\nfullscreen=1\nfps_limit=%d\n",
              ew,eh,g_cfg.fps_limit); }
    fprintf(f,"[audio]\nvolume=%d\n[controles]\n",g_cfg.volume);
    for(int i=0;i<N_CONTROLS;i++) fprintf(f,"controle_%s=%s\n",CONTROL_KEYS_INI[i],g_cfg.controls[i]);
    fclose(f);
    return rename(tmp,g_config_path);
}

/* ---------------- deteccao de sistema (real, sem inventar) ---------------- */
static void detect_gpu(char *out,size_t n){
    snprintf(out,n,"não detectada nesta sessão");
    DIR*d=opendir("/sys/class/drm"); if(!d)return;
    struct dirent*de;
    while((de=readdir(d))){
        if(strncmp(de->d_name,"card",4)||strchr(de->d_name,'-'))continue;
        char p[PATH_MAX],vbuf[64]={0},dbuf[64]={0};
        snprintf(p,sizeof p,"/sys/class/drm/%s/device/vendor",de->d_name);
        FILE*f=fopen(p,"r"); if(!f)continue;
        if(!fgets(vbuf,sizeof vbuf,f)){fclose(f);continue;} fclose(f);
        snprintf(p,sizeof p,"/sys/class/drm/%s/device/device",de->d_name);
        f=fopen(p,"r"); if(f){ if(!fgets(dbuf,sizeof dbuf,f))dbuf[0]=0; fclose(f); }
        unsigned vendor=strtoul(vbuf,NULL,0), dev=strtoul(dbuf,NULL,0);
        if(vendor==0x8086){
            const char *nome="Intel Graphics";
            if(dev==0x0116||dev==0x0126||dev==0x0102||dev==0x0112||dev==0x0122) nome="Intel HD Graphics 3000";
            else if(dev==0x0106||dev==0x011a||dev==0x012a) nome="Intel HD Graphics 2000";
            snprintf(out,n,"%s (8086:%04x) - OpenGL",nome,dev);
        }else if(vendor==0x10de) snprintf(out,n,"NVIDIA (10de:%04x)",dev);
        else if(vendor==0x1002) snprintf(out,n,"AMD/ATI (1002:%04x)",dev);
        else if(vendor==0x1af4||vendor==0x1b36) snprintf(out,n,"GPU virtual (VM) %04x:%04x",vendor,dev);
        else snprintf(out,n,"GPU %04x:%04x",vendor,dev);
        break;
    }
    closedir(d);
}
static void detect_session(char *out,size_t n){
    const char *wl=getenv("WAYLAND_DISPLAY"),*x=getenv("DISPLAY");
    const char *type=getenv("XDG_SESSION_TYPE");
    if(wl&&*wl) snprintf(out,n,"Wayland (%s)%s",wl,(x&&*x)?" + Xwayland":"");
    else if(x&&*x) snprintf(out,n,"X11 (%s)",x);
    else if(type&&*type) snprintf(out,n,"%s (sem display no ambiente)",type);
    else snprintf(out,n,"sem display detectado");
}
static void find_runtime(char *script,size_t n){
    script[0]=0;
    const char *env=getenv("NHNE_RUNTIME_DIR");
    char cand[PATH_MAX];
    if(env&&*env){ snprintf(cand,sizeof cand,"%s/run-game.sh",env);
        if(file_exists(cand)){snprintf(script,n,"%s",cand);return;} }
    snprintf(cand,sizeof cand,"%s/../runtime/run-game.sh",g_exe_dir);
    if(file_exists(cand)){snprintf(script,n,"%s",cand);return;}
    snprintf(cand,sizeof cand,"%s/runtime/run-game.sh",g_exe_dir);
    if(file_exists(cand)){snprintf(script,n,"%s",cand);return;}
    /* caminho esperado (p/ mensagem de erro honesta) */
    if(env&&*env) snprintf(script,n,"%s/run-game.sh",env);
    else snprintf(script,n,"%s/../runtime/run-game.sh",g_exe_dir);
}
static int runtime_present(void){ char s[PATH_MAX]; find_runtime(s,sizeof s); return file_exists(s); }

/* ---------------- validação do APK (ZIP de verdade) ---------------- */
static uint16_t rd16(const unsigned char*p){return p[0]|(p[1]<<8);}
static uint32_t rd32(const unsigned char*p){return p[0]|(p[1]<<8)|(p[2]<<16)|((uint32_t)p[3]<<24);}
/* retorna 0 ok; preenche err com motivo claro */
static int apk_validate(const char*path,char*err,size_t errn){
    FILE*f=fopen(path,"rb");
    if(!f){ snprintf(err,errn,"Não consegui abrir o arquivo: %s",strerror(errno)); return -1; }
    fseek(f,0,SEEK_END); long size=ftell(f);
    if(size<1024){ fclose(f); snprintf(err,errn,"Arquivo pequeno demais para ser um APK (%ld bytes).",size); return -1; }
    unsigned char magic[4]; fseek(f,0,SEEK_SET);
    if(fread(magic,1,4,f)!=4||magic[0]!='P'||magic[1]!='K'){
        fclose(f); snprintf(err,errn,"Não e um ZIP/APK (assinatura PK ausente)."); return -1; }
    /* acha o End Of Central Directory */
    long tail=size>66000?66000:size;
    unsigned char *buf=malloc(tail);
    fseek(f,size-tail,SEEK_SET);
    if(fread(buf,1,tail,f)!=(size_t)tail){fclose(f);free(buf);snprintf(err,errn,"Erro lendo o arquivo.");return -1;}
    long eocd=-1;
    for(long i=tail-22;i>=0;i--) if(rd32(buf+i)==0x06054b50){eocd=i;break;}
    if(eocd<0){fclose(f);free(buf);snprintf(err,errn,"ZIP inválido: diretório central não encontrado.");return -1;}
    int entries=rd16(buf+eocd+10);
    uint32_t cd_off=rd32(buf+eocd+16);
    free(buf);
    int has_manifest=0,has_dex=0,has_so=0;
    uint32_t man_local=0,man_csize=0; int man_method=-1;
    fseek(f,cd_off,SEEK_SET);
    for(int i=0;i<entries;i++){
        unsigned char hdr[46];
        if(fread(hdr,1,46,f)!=46||rd32(hdr)!=0x02014b50)break;
        int method=rd16(hdr+10);
        uint32_t csize=rd32(hdr+20);
        int nlen=rd16(hdr+28),elen=rd16(hdr+30),clen=rd16(hdr+32);
        uint32_t local=rd32(hdr+42);
        char name[1024]={0};
        if(nlen>1000){ fseek(f,nlen+elen+clen,SEEK_CUR); continue; }
        if(fread(name,1,nlen,f)!=(size_t)nlen)break;
        fseek(f,elen+clen,SEEK_CUR);
        if(!strcmp(name,"AndroidManifest.xml")){has_manifest=1;man_local=local;man_csize=csize;man_method=method;}
        else if(!strcmp(name,"classes.dex"))has_dex=1;
        else if(!strcmp(name,"lib/arm64-v8a/libcocos2djs.so"))has_so=1;
    }
    if(!has_manifest){fclose(f);snprintf(err,errn,"APK inválido: falta AndroidManifest.xml.");return -1;}
    if(!has_dex){fclose(f);snprintf(err,errn,"APK inválido: falta classes.dex.");return -1;}
    if(!has_so){fclose(f);snprintf(err,errn,"APK inválido: falta lib/arm64-v8a/libcocos2djs.so (não e o Ninja Heroes).");return -1;}
    /* le o manifest (stored ou deflate) e procura com.nextgen.nh */
    unsigned char lh[30]; fseek(f,man_local,SEEK_SET);
    if(fread(lh,1,30,f)!=30||rd32(lh)!=0x04034b50){fclose(f);snprintf(err,errn,"APK inválido: cabeçalho local do manifest quebrado.");return -1;}
    fseek(f,rd16(lh+26)+rd16(lh+28),SEEK_CUR);
    if(man_csize==0||man_csize>16*1024*1024){fclose(f);snprintf(err,errn,"APK inválido: manifest com tamanho estranho.");return -1;}
    unsigned char *cdata=malloc(man_csize);
    if(fread(cdata,1,man_csize,f)!=man_csize){fclose(f);free(cdata);snprintf(err,errn,"Erro lendo o manifest.");return -1;}
    fclose(f);
    unsigned char *data=NULL; size_t dlen=0;
    if(man_method==0){ data=cdata; dlen=man_csize; }
    else if(man_method==8){
        size_t cap=man_csize*20+65536; data=malloc(cap);
        z_stream zs; memset(&zs,0,sizeof zs);
        zs.next_in=cdata; zs.avail_in=man_csize; zs.next_out=data; zs.avail_out=cap;
        if(inflateInit2(&zs,-15)!=Z_OK){free(cdata);free(data);snprintf(err,errn,"Erro ao descomprimir o manifest.");return -1;}
        int r=inflate(&zs,Z_FINISH); dlen=zs.total_out; inflateEnd(&zs); free(cdata);
        if(r!=Z_STREAM_END&&r!=Z_OK&&r!=Z_BUF_ERROR){free(data);snprintf(err,errn,"Manifest corrompido (deflate falhou).");return -1;}
    }else{ free(cdata); snprintf(err,errn,"Manifest com método de compressão não suportado (%d).",man_method); return -1; }
    const char *pkg="com.nextgen.nh"; size_t plen=strlen(pkg); int found=0;
    for(size_t i=0;i+plen<=dlen&&!found;i++) if(!memcmp(data+i,pkg,plen))found=1;
    if(!found){ /* UTF-16LE */
        for(size_t i=0;i+plen*2<=dlen&&!found;i++){
            size_t j; for(j=0;j<plen;j++) if(data[i+j*2]!=(unsigned char)pkg[j]||data[i+j*2+1]!=0)break;
            if(j==plen)found=1;
        }
    }
    free(data);
    if(!found){ snprintf(err,errn,"Este APK não e o Ninja Heroes: pacote com.nextgen.nh não encontrado no manifest."); return -1; }
    return 0;
}
static int apk_import(const char*path,char*msg,size_t msgn){
    char abs[PATH_MAX];
    if(!realpath(path,abs)) snprintf(abs,sizeof abs,"%s",path);
    char err[512];
    if(apk_validate(abs,err,sizeof err)!=0){ snprintf(msg,msgn,"%s",err); return -1; }
    char hex[65];
    if(sha256_file(abs,hex)!=0){ snprintf(msg,msgn,"Não consegui calcular o SHA-256 do APK."); return -1; }
    snprintf(g_cfg.apk_path,sizeof g_cfg.apk_path,"%s",abs);
    snprintf(g_cfg.apk_sha256,sizeof g_cfg.apk_sha256,"%s",hex);
    if(config_save()!=0){ snprintf(msg,msgn,"APK válido, mas não consegui salvar a configuração."); return -1; }
    snprintf(msg,msgn,"APK importado com sucesso: %s (%.1f MB)",base_of(abs),file_size(abs)/1048576.0);
    return 0;
}

/* ---------------- entrada no menu do sistema (opt-in) ----------------
 * 0.4.0: por padrao NENHUMA entrada .desktop e criada (nem Ninja
 * Heroes, nem ApkStarter — o run-game.sh aponta o APK_STARTER_MENU_DIR
 * p/ pasta privada fora do caminho XDG). So o botao explicito em
 * Configuracoes (ou --menu-entry add) cria a nossa; remover apaga a
 * nossa e qualquer entrada antiga ninja/apkstarter conhecida. */
static void applications_dir(char *out,size_t n){
    const char *env=getenv("NHNE_APPLICATIONS_DIR");
    if(env&&*env){ snprintf(out,n,"%s",env); return; }
    const char *xd=getenv("XDG_DATA_HOME");
    const char *home=getenv("HOME"); if(!home||!*home)home="/tmp";
    if(xd&&*xd) snprintf(out,n,"%s/applications",xd);
    else snprintf(out,n,"%s/.local/share/applications",home);
}
static int is_our_desktop(const char *name){
    size_t len=strlen(name);
    if(len<8||strcasecmp(name+len-8,".desktop"))return 0;
    char low[256]; snprintf(low,sizeof low,"%s",name);
    for(char *p=low;*p;p++)*p=tolower((unsigned char)*p);
    return strstr(low,"ninja")||strstr(low,"apkstarter")||strstr(low,"com.nextgen.nh");
}
static int menu_entry_count(void){
    char dir[PATH_MAX]; applications_dir(dir,sizeof dir);
    DIR*d=opendir(dir); if(!d)return 0;
    int n=0; struct dirent*de;
    while((de=readdir(d))) if(is_our_desktop(de->d_name))n++;
    closedir(d); return n;
}
static void update_desktop_db(const char *dir){
    pid_t pid=fork();
    if(pid==0){
        int fd=open("/dev/null",O_RDWR);
        if(fd>=0){dup2(fd,0);dup2(fd,1);dup2(fd,2);}
        execlp("update-desktop-database","update-desktop-database",dir,(char*)NULL);
        _exit(127);
    }
    if(pid>0){ int st; while(waitpid(pid,&st,0)<0&&errno==EINTR){} }
}
static int menu_entry_add(char *msg,size_t msgn){
    char dir[PATH_MAX],path[PATH_MAX]; applications_dir(dir,sizeof dir);
    mkdirs(dir);
    snprintf(path,sizeof path,"%s/ninja-heroes-new-era.desktop",dir);
    const char *app=getenv("APPIMAGE");
    char exe[PATH_MAX];
    if(app&&*app) snprintf(exe,sizeof exe,"%s",app);
    else { ssize_t k=readlink("/proc/self/exe",exe,sizeof exe-1);
           if(k>0)exe[k]=0; else snprintf(exe,sizeof exe,"%s/nhne-menu",g_exe_dir); }
    /* icone: copia o svg do pacote se achar; senao icone generico */
    const char *icon="applications-games";
    { const char *cands[]={"%s/../share/icons/hicolor/scalable/apps/ninja-heroes-new-era.svg",
                           "%s/ninja-heroes-new-era.svg","%s/assets/ninja-heroes-new-era.svg"};
      for(int i=0;i<3;i++){
          char src[PATH_MAX]; snprintf(src,sizeof src,cands[i],g_exe_dir);
          const char *ad=getenv("APPDIR");
          if(i==1&&ad&&*ad)snprintf(src,sizeof src,"%s/ninja-heroes-new-era.svg",ad);
          if(!file_exists(src))continue;
          const char *home=getenv("HOME"); if(!home)home="/tmp";
          char idir[PATH_MAX],dst[PATH_MAX];
          snprintf(idir,sizeof idir,"%s/.local/share/icons/hicolor/scalable/apps",home);
          mkdirs(idir);
          snprintf(dst,sizeof dst,"%s/ninja-heroes-new-era.svg",idir);
          FILE*in=fopen(src,"rb"),*out=in?fopen(dst,"wb"):NULL;
          if(in&&out){ char buf[8192]; size_t r;
              while((r=fread(buf,1,sizeof buf,in))>0)fwrite(buf,1,r,out); }
          if(in)fclose(in); if(out)fclose(out);
          if(file_exists(dst))icon="ninja-heroes-new-era";
          break;
      } }
    FILE*f=fopen(path,"w");
    if(!f){ snprintf(msg,msgn,"Não consegui criar %s: %s",path,strerror(errno)); return -1; }
    fprintf(f,"[Desktop Entry]\nType=Application\n");
    fprintf(f,"Name=Ninja Heroes New Era (Preservação)\n");
    fprintf(f,"Comment=Launcher comunitário de preservação — importe seu próprio APK\n");
    fprintf(f,"Exec=\"");
    for(const char*p=exe;*p;p++){ if(strchr("\"\\$`",*p))fputc('\\',f); fputc(*p,f); }
    fprintf(f,"\"\nIcon=%s\nCategories=Game;\nTerminal=false\n",icon);
    fclose(f);
    update_desktop_db(dir);
    snprintf(msg,msgn,"Entrada criada no menu do sistema: %s",path);
    return 0;
}
static int menu_entry_remove(char *msg,size_t msgn){
    char dir[PATH_MAX]; applications_dir(dir,sizeof dir);
    int removed=0;
    DIR*d=opendir(dir);
    if(d){ struct dirent*de;
        while((de=readdir(d))){
            if(!is_our_desktop(de->d_name))continue;
            char p[PATH_MAX]; snprintf(p,sizeof p,"%s/%s",dir,de->d_name);
            if(unlink(p)==0)removed++;
        }
        closedir(d);
    }
    /* icones nossos em hicolor/<tamanho>/apps */
    const char *home=getenv("HOME"); if(!home)home="/tmp";
    char base[PATH_MAX];
    snprintf(base,sizeof base,"%s/.local/share/icons/hicolor",home);
    DIR*hd=opendir(base);
    if(hd){ struct dirent*de;
        while((de=readdir(hd))){
            if(de->d_name[0]=='.')continue;
            char adir[PATH_MAX];
            snprintf(adir,sizeof adir,"%s/%s/apps",base,de->d_name);
            DIR*ad=opendir(adir); if(!ad)continue;
            struct dirent*ae;
            while((ae=readdir(ad))){
                char low[256]; snprintf(low,sizeof low,"%s",ae->d_name);
                for(char*p=low;*p;p++)*p=tolower((unsigned char)*p);
                if(strstr(low,"ninja")||strstr(low,"apkstarter")){
                    char p[PATH_MAX]; snprintf(p,sizeof p,"%s/%s",adir,ae->d_name);
                    if(unlink(p)==0)removed++;
                }
            }
            closedir(ad);
        }
        closedir(hd);
    }
    update_desktop_db(dir);
    if(removed)snprintf(msg,msgn,"Removido do menu do sistema (%d arquivo(s)).",removed);
    else snprintf(msg,msgn,"Nenhuma entrada nossa no menu do sistema.");
    return 0;
}

/* ---------------- doctor / play / CLI ---------------- */
static void doctor_lines(char lines[][256],int *count,int max){
    int n=0; char gpu[128],sess[128],script[PATH_MAX];
    detect_gpu(gpu,sizeof gpu); detect_session(sess,sizeof sess); find_runtime(script,sizeof script);
    #define ADD(...) do{ if(n<max) snprintf(lines[n++],256,__VA_ARGS__); }while(0)
    ADD("Menu nativo v%s (C + SDL2, sem Python)",VERSION);
    if(g_cfg.apk_path[0]&&file_exists(g_cfg.apk_path)){
        char err[256];
        if(apk_validate(g_cfg.apk_path,err,sizeof err)==0)
            ADD("[OK] APK importado e válido: %s (%.1f MB)",base_of(g_cfg.apk_path),file_size(g_cfg.apk_path)/1048576.0);
        else ADD("[ERRO] APK importado mas inválido: %s",err);
        ADD("     Caminho: %s",g_cfg.apk_path);
        ADD("     SHA-256 salvo: %.16s...",g_cfg.apk_sha256);
    }else if(g_cfg.apk_path[0]) ADD("[ERRO] APK sumiu do caminho salvo: %s",g_cfg.apk_path);
    else ADD("[--] Nenhum APK importado ainda (use IMPORTAR APK).");
    if(file_exists(script)) ADD("[OK] Runtime encontrado: %s",script);
    else ADD("[ERRO] Runtime ausente: %s não existe.",script);
    ADD("GPU: %s",gpu);
    ADD("Sessão gráfica: %s",sess);
    { int ew,eh,mw,mh; effective_size(&ew,&eh);
      if(detect_monitor(&mw,&mh)) ADD("Monitor detectado: %dx%d",mw,mh);
      else ADD("Monitor: não detectado nesta sessão (tela cheia usa a resolução salva)");
      ADD("Resolução ao abrir: %dx%d (tela cheia, monitor, sem borda), FPS: %s, volume: %d%%",
        ew,eh,
        g_cfg.fps_limit?({static char b[16];snprintf(b,sizeof b,"%d",g_cfg.fps_limit);b;}):"sem limite",
        g_cfg.volume); }
    struct statvfs sv;
    const char *home=getenv("HOME"); if(!home)home="/tmp";
    if(statvfs(home,&sv)==0)
        ADD("Espaço livre em %s: %.1f GB",home,(double)sv.f_bavail*sv.f_frsize/1073741824.0);
    { FILE *lf=fopen(g_log_path,"r");
      if(lf){ char *all=NULL; size_t cap=0; ssize_t r; char chunk[8192];
        /* le so o fim do log (ultimos 256 KB) */
        fseek(lf,0,SEEK_END); long sz=ftell(lf);
        long start=sz>262144?sz-262144:0; fseek(lf,start,SEEK_SET);
        all=malloc(262145); cap=fread(all,1,262144,lf); all[cap]=0; fclose(lf);
        (void)r;(void)chunk;
        if(strstr(all,"No config chosen")){
            ADD("[ERRO] Último log: 'No config chosen' - o EGL não achou uma");
            ADD("       configuração gráfica compatível e o jogo morreu antes");
            ADD("       do primeiro frame. Causa provável: driver Mesa/i965 da");
            ADD("       HD 3000 sem config OpenGL ES compatível com o pedido do");
            ADD("       runtime. Não é o APK: é a pilha gráfica. Guarde o log:");
            ADD("       %s",g_log_path);
        }
        free(all);
      }
    }
    { const char *dh=getenv("XDG_DATA_HOME"), *ch=getenv("XDG_CACHE_HOME");
      char data[PATH_MAX], cache[PATH_MAX];
      if(dh&&*dh) snprintf(data,sizeof data,"%s/io.github.Jimbambuli.ApkStarter/data/com.nextgen.nh",dh);
      else snprintf(data,sizeof data,"%s/.local/share/io.github.Jimbambuli.ApkStarter/data/com.nextgen.nh",home);
      if(ch&&*ch) snprintf(cache,sizeof cache,"%s/io.github.Jimbambuli.ApkStarter",ch);
      else snprintf(cache,sizeof cache,"%s/.cache/io.github.Jimbambuli.ApkStarter",home);
      long long ds=dir_size(data), cs=dir_size(cache);
      if(ds>=0) ADD("Dados/patch do jogo: %.1f MB (persistem entre aberturas)",ds/1048576.0);
      else ADD("Dados/patch do jogo: ainda não baixados (1ª abertura baixa do servidor)");
      ADD("     %s",data);
      if(cs>=0) ADD("Cache do runtime (dex2oat/shaders): %.1f MB",cs/1048576.0);
      ADD("Primeira abertura baixa o patch: a bolinha girando com música pode demorar; não feche.");
    }
    { int mc=menu_entry_count();
      if(mc) ADD("Menu do sistema: %d entrada(s) nossa(s) presente(s) (remova em Configurações)",mc);
      else ADD("Menu do sistema: sem entrada (padrão; nada é instalado sozinho)"); }
    ADD("Config: %s",g_config_path);
    ADD("Log do jogo: %s",g_log_path);
    #undef ADD
    *count=n;
}
static int cmd_doctor(void){
    char lines[32][256]; int n=0; doctor_lines(lines,&n,32);
    printf("Diagnóstico - Ninja Heroes New Era\n");
    for(int i=0;i<n;i++)printf("  %s\n",lines[i]);
    return runtime_present()&&g_cfg.apk_path[0]&&file_exists(g_cfg.apk_path)?0:1;
}
static int play_game(char *msg,size_t msgn){
    if(!g_cfg.apk_path[0]||!file_exists(g_cfg.apk_path)){
        snprintf(msg,msgn,"Importe o APK do jogo primeiro (botao IMPORTAR APK)."); return -1; }
    char script[PATH_MAX]; find_runtime(script,sizeof script);
    if(!file_exists(script)){
        snprintf(msg,msgn,"Runtime não encontrado: %s não existe. O jogo não pode abrir.",script); return -1; }
    ensure_dirs();
    /* 0.4.0: jogo sempre tela cheia na resolucao nativa do monitor.
     * Nenhum caminho daqui lanca janela/borderless/resolucao manual. */
    int ew,eh; effective_size(&ew,&eh);
    char w[16],h[16],fps[16],vol[16];
    snprintf(w,sizeof w,"%d",ew); snprintf(h,sizeof h,"%d",eh);
    const char *fs="1";
    snprintf(fps,sizeof fps,"%d",g_cfg.fps_limit); snprintf(vol,sizeof vol,"%d",g_cfg.volume);
    unsetenv("ATL_DISABLE_WINDOW_DECORATIONS");
    { char md[PATH_MAX];
      snprintf(md,sizeof md,"%s/menu-entries",g_state_dir); mkdirs(md);
      setenv("APK_STARTER_MENU_DIR",md,1); /* nunca no launcher do sistema */ }
    setenv("NHNE_LOG",g_log_path,1);
    setenv("NHNE_FPS_LIMIT",fps,1);
    setenv("NHNE_VOLUME",vol,1);
    setenv("NHNE_CONFIG",g_config_path,1);
    pid_t pid=fork();
    if(pid<0){ snprintf(msg,msgn,"Não consegui iniciar o jogo: %s",strerror(errno)); return -1; }
    if(pid==0){
        int lf=open(g_log_path,O_WRONLY|O_CREAT|O_APPEND,0644);
        if(lf>=0){ dup2(lf,1); dup2(lf,2); if(lf>2)close(lf); }
        char *args[]={script,g_cfg.apk_path,w,h,fs,NULL};
        execv(script,args);
        /* sem permissão de execução: tenta via /bin/sh */
        char *args2[]={"/bin/sh",script,g_cfg.apk_path,w,h,fs,NULL};
        execv("/bin/sh",args2);
        _exit(127);
    }
    int status=0; while(waitpid(pid,&status,0)<0&&errno==EINTR){}
    if(WIFEXITED(status)&&WEXITSTATUS(status)==0){
        snprintf(msg,msgn,"Jogo fechado normalmente. Log: %s",g_log_path); return 0; }
    if(WIFEXITED(status))
        snprintf(msg,msgn,"O jogo saiu com código %d. Vejá o log: %s",WEXITSTATUS(status),g_log_path);
    else snprintf(msg,msgn,"O jogo foi encerrado por sinal %d. Vejá o log: %s",WTERMSIG(status),g_log_path);
    return 1;
}
static void print_help(void){
    printf("Ninja Heroes New Era - menu nativo v%s (C + SDL2, sem Python)\n\n",VERSION);
    printf("Uso: nhne-menu [opção]\n");
    printf("  (sem opção)      abre o menu gráfico\n");
    printf("  --import <apk>   valida e importa o APK do jogo (com.nextgen.nh)\n");
    printf("  --play           abre o jogo com a configuração salva\n");
    printf("  --doctor         diagnóstico no terminal\n");
    printf("  --config         mostra a configuração salva\n");
    printf("  --credits        créditos e licenças\n");
    printf("  --menu-entry add|remove|status\n");
    printf("                   entrada no menu do sistema (padrão: nenhuma)\n");
    printf("  --version        versão\n");
    printf("  --help           esta ajuda\n\n");
    printf("Ambiente: NHNE_RUNTIME_DIR, NHNE_ASSETS_DIR, NHNE_CONFIG_DIR,\n");
    printf("          NHNE_STATE_DIR, NHNE_SCREENSHOT=<arquivo.bmp>,\n");
    printf("          NHNE_SCREEN=principal|config|controles|diagnostico|creditos|importar\n");
}
static void print_credits(void){
    printf("Ninja Heroes New Era - Community Preservation Project\n");
    printf("Projeto comunitário de preservação, sem afiliação oficial.\n");
    printf("Jogo original: Ninja Heroes: New Era, de Kageherostudio.\n");
    printf("O APK é fornecido pelo próprio usuário e nunca vem embutido.\n\n");
    printf("Componentes livres usados:\n");
    printf("  Android Translation Layer (ATL) - GPL-3.0\n");
    printf("  Digitalis (tradução ARM64->x86_64) - licença do projeto\n");
    printf("  SDL2 - zlib license\n");
    printf("  stb_image / stb_truetype - domínio público / MIT\n");
    printf("  DejaVu Sans - licença DejaVu (livre)\n");
    printf("  zlib - zlib license\n");
    printf("Textos completos em assets/NOTICES.txt\n");
}

/* ---------------- SDL UI ---------------- */
static SDL_Window *g_win=NULL;
static SDL_Renderer *g_ren=NULL;
static SDL_Texture *g_bg=NULL;
static unsigned char *g_font_data=NULL,*g_fontb_data=NULL;
static stbtt_fontinfo g_font,g_fontb;
static int g_have_font=0,g_have_fontb=0;

typedef struct{ SDL_Texture*tex; int w,h,advance,bearx,beary; int cp,size,bold; } Glyph;
static Glyph g_glyphs[1024]; static int g_nglyphs=0;

static int utf8_decode(const char*s,int*cp){
    unsigned char c=(unsigned char)s[0];
    if(c<0x80){*cp=c;return 1;}
    if((c&0xE0)==0xC0&&s[1]){*cp=((c&0x1F)<<6)|((unsigned char)s[1]&0x3F);return 2;}
    if((c&0xF0)==0xE0&&s[1]&&s[2]){*cp=((c&0x0F)<<12)|(((unsigned char)s[1]&0x3F)<<6)|((unsigned char)s[2]&0x3F);return 3;}
    if((c&0xF8)==0xF0&&s[1]&&s[2]&&s[3]){*cp=((c&0x07)<<18)|(((unsigned char)s[1]&0x3F)<<12)|(((unsigned char)s[2]&0x3F)<<6)|((unsigned char)s[3]&0x3F);return 4;}
    *cp='?'; return 1;
}
static Glyph* glyph_get(int cp,int size,int bold){
    for(int i=0;i<g_nglyphs;i++)
        if(g_glyphs[i].cp==cp&&g_glyphs[i].size==size&&g_glyphs[i].bold==bold)return &g_glyphs[i];
    if(g_nglyphs>=1024)return NULL;
    stbtt_fontinfo *fi=(bold&&g_have_fontb)?&g_fontb:&g_font;
    float scale=stbtt_ScaleForPixelHeight(fi,(float)size);
    int adv,lsb; stbtt_GetCodepointHMetrics(fi,cp,&adv,&lsb);
    int x0,y0,x1,y1;
    unsigned char *bmp=stbtt_GetCodepointBitmap(fi,0,scale,cp,&x1,&y1,&x0,&y0);
    Glyph*g=&g_glyphs[g_nglyphs++];
    g->cp=cp;g->size=size;g->bold=bold;g->w=x1;g->h=y1;g->bearx=x0;g->beary=y0;
    g->advance=(int)(adv*scale+0.5f); if(g->advance<1)g->advance=size/2;
    g->tex=NULL;
    if(bmp&&x1>0&&y1>0){
        SDL_Surface*sur=SDL_CreateRGBSurfaceWithFormat(0,x1,y1,32,SDL_PIXELFORMAT_RGBA32);
        if(sur){
            Uint32 *px=sur->pixels;
            for(int i=0;i<x1*y1;i++) px[i]=((Uint32)bmp[i]<<24)|0x00FFFFFF;
            g->tex=SDL_CreateTextureFromSurface(g_ren,sur);
            if(g->tex)SDL_SetTextureBlendMode(g->tex,SDL_BLENDMODE_BLEND);
            SDL_FreeSurface(sur);
        }
    }
    if(bmp)stbtt_FreeBitmap(bmp,NULL);
    return g;
}
static int text_width(const char*s,int size,int bold){
    int w=0; while(*s){int cp;int n=utf8_decode(s,&cp);s+=n;
        Glyph*g=glyph_get(cp,size,bold); if(g)w+=g->advance;} return w;
}
static void draw_text(int x,int y,const char*s,int size,int bold,SDL_Color col){
    if(!g_have_font)return;
    int cx=x;
    while(*s){int cp;int n=utf8_decode(s,&cp);s+=n;
        Glyph*g=glyph_get(cp,size,bold); if(!g)continue;
        if(g->tex){
            SDL_SetTextureColorMod(g->tex,col.r,col.g,col.b);
            SDL_SetTextureAlphaMod(g->tex,col.a);
            SDL_Rect dst={cx+g->bearx,y+(int)(size*0.85f)+g->beary,g->w,g->h};
            SDL_RenderCopy(g_ren,g->tex,NULL,&dst);
        }
        cx+=g->advance;
    }
}
static void fill_rect(int x,int y,int w,int h,SDL_Color c){
    SDL_SetRenderDrawBlendMode(g_ren,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(g_ren,c.r,c.g,c.b,c.a);
    SDL_Rect r={x,y,w,h}; SDL_RenderFillRect(g_ren,&r);
}
static void stroke_rect(int x,int y,int w,int h,SDL_Color c){
    SDL_SetRenderDrawBlendMode(g_ren,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(g_ren,c.r,c.g,c.b,c.a);
    SDL_Rect r={x,y,w,h}; SDL_RenderDrawRect(g_ren,&r);
    SDL_Rect r2={x+1,y+1,w-2,h-2}; SDL_RenderDrawRect(g_ren,&r2);
}
static const SDL_Color C_WHITE={245,242,255,255},C_MUTED={190,175,220,255},
    C_PURPLE={168,85,247,255},C_GREEN={74,222,128,255},C_RED={248,113,113,255},
    C_PANEL={12,6,28,215},C_BTN={24,10,48,225},C_BTN_HOV={62,24,110,240};

enum{SCR_MAIN,SCR_CONFIG,SCR_CONTROLS,SCR_DOCTOR,SCR_CREDITS,SCR_IMPORT};
static int g_screen=SCR_MAIN;
static char g_msg[1024]=""; static int g_msg_err=0;
static int g_mouse_x=-1,g_mouse_y=-1;
static int g_focus=0; /* indice do botao focado na tela atual */

typedef struct{ SDL_Rect r; char label[128]; char sub[128]; int id; int green; } Button;
static Button g_btns[64]; static int g_nbtns=0;
static void add_btn(int x,int y,int w,int h,const char*label,const char*sub,int id,int green){
    if(g_nbtns>=64)return; Button*b=&g_btns[g_nbtns++];
    b->r=(SDL_Rect){x,y,w,h}; b->id=id; b->green=green;
    snprintf(b->label,sizeof b->label,"%s",label);
    snprintf(b->sub,sizeof b->sub,"%s",sub?sub:"");
}
static int btn_hover(Button*b){
    return g_mouse_x>=b->r.x&&g_mouse_x<b->r.x+b->r.w&&g_mouse_y>=b->r.y&&g_mouse_y<b->r.y+b->r.h;
}
static void draw_buttons(void){
    for(int i=0;i<g_nbtns;i++){
        Button*b=&g_btns[i];
        int hov=btn_hover(b)||i==g_focus;
        fill_rect(b->r.x,b->r.y,b->r.w,b->r.h,hov?C_BTN_HOV:C_BTN);
        SDL_Color edge=b->green?C_GREEN:C_PURPLE;
        if(!hov)edge.a=170;
        stroke_rect(b->r.x,b->r.y,b->r.w,b->r.h,edge);
        int has_sub=b->sub[0]!=0;
        int big=has_sub&&b->r.h>=70;
        int ty=b->r.y+(has_sub?(big?6:4):(b->r.h-24)/2);
        draw_text(b->r.x+22,ty,b->label,big?30:23,1,b->green?C_GREEN:C_WHITE);
        if(has_sub)draw_text(b->r.x+22,b->r.y+(big?44:32),b->sub,big?16:14,0,C_MUTED);
    }
}
static void draw_panel(int x,int y,int w,int h){
    fill_rect(x,y,w,h,C_PANEL); stroke_rect(x,y,w,h,(SDL_Color){124,58,237,200});
}
static void draw_header(const char*title){
    draw_text(64,40,"NINJA HEROES",44,1,C_WHITE);
    draw_text(64,92,"NEW ERA - COMMUNITY PRESERVATION",17,1,C_PURPLE);
    if(title)draw_text(64,128,title,26,1,C_GREEN);
}
static void draw_footer(void){
    draw_text(64,WIN_H-36,"Projeto comunitário de preservação - sem afiliação oficial",15,0,C_MUTED);
    char v[64]; snprintf(v,sizeof v,"menu v%s",VERSION);
    draw_text(WIN_W-64-text_width(v,15,0),WIN_H-36,v,15,0,C_MUTED);
    if(g_msg[0]){
        int w=text_width(g_msg,17,1)+36; if(w>WIN_W-128)w=WIN_W-128;
        fill_rect(64,WIN_H-92,w,44,(SDL_Color){10,5,24,235});
        stroke_rect(64,WIN_H-92,w,44,g_msg_err?C_RED:C_GREEN);
        draw_text(82,WIN_H-80,g_msg,17,1,g_msg_err?C_RED:C_GREEN);
    }
}

/* ids de botoes */
enum{ID_PLAY=1,ID_IMPORT,ID_CONFIG,ID_CONTROLS,ID_DOCTOR,ID_CREDITS,ID_BACK,
     ID_FPS,ID_VOL_DOWN,ID_VOL_UP,ID_MENU_ENTRY,ID_OPEN_LOGS,ID_CTRL_BASE=100,ID_FILE_BASE=200};

static void build_main(void){
    g_nbtns=0;
    int x=64,y=250,w=380;
    add_btn(x,y,w,74,"JOGAR","Entrar no jogo",ID_PLAY,1); y+=90;
    const char *labels[]={"IMPORTAR APK","CONFIGURAÇÕES","CONTROLES","DIAGNÓSTICO","CRÉDITOS"};
    int ids[]={ID_IMPORT,ID_CONFIG,ID_CONTROLS,ID_DOCTOR,ID_CREDITS};
    for(int i=0;i<5;i++){ add_btn(x,y,w,54,labels[i],"",ids[i],0); y+=66; }
}
static void draw_main(void){
    draw_header(NULL);
    /* painel de status real */
    int px=WIN_W-464,py=190,pw=400,ph=430;
    draw_panel(px,py,pw,ph);
    draw_text(px+26,py+22,"STATUS DO SISTEMA",20,1,C_WHITE);
    char gpu[128],sess[128]; detect_gpu(gpu,sizeof gpu); detect_session(sess,sizeof sess);
    int y=py+70;
    struct{const char*k;char v[256];SDL_Color c;} rows[6];
    snprintf(rows[0].v,256,"%s",g_cfg.apk_path[0]?base_of(g_cfg.apk_path):"nenhum - importe o APK");
    rows[0].k="APK:"; rows[0].c=g_cfg.apk_path[0]?C_GREEN:C_RED;
    { int ew,eh; effective_size(&ew,&eh);
      snprintf(rows[1].v,256,"%dx%d (tela cheia)",ew,eh); }
    rows[1].k="Resolução:"; rows[1].c=C_WHITE;
    snprintf(rows[2].v,256,"%s",g_cfg.fps_limit?({static char b[16];snprintf(b,sizeof b,"%d",g_cfg.fps_limit);b;}):"sem limite");
    rows[2].k="Limite de FPS:"; rows[2].c=C_WHITE;
    snprintf(rows[3].v,256,"%s",gpu); rows[3].k="GPU:"; rows[3].c=C_WHITE;
    snprintf(rows[4].v,256,"%s",sess); rows[4].k="Sessão:"; rows[4].c=C_WHITE;
    int rp=runtime_present();
    snprintf(rows[5].v,256,"%s",rp?"pronto":"ausente (ver Diagnóstico)");
    rows[5].k="Runtime:"; rows[5].c=rp?C_GREEN:C_RED;
    for(int i=0;i<6;i++){
        draw_text(px+26,y,rows[i].k,16,0,C_MUTED);
        /* quebra simples se passar do painel */
        char v[256]; snprintf(v,sizeof v,"%s",rows[i].v);
        while(text_width(v,18,1)>pw-52&&strlen(v)>4)v[strlen(v)-1]=0;
        draw_text(px+26,y+22,v,18,1,rows[i].c);
        y+=58;
    }
    draw_buttons();
}
static void build_config(void){
    /* 0.4.0: sem modo janela/borderless/resolucao manual — o jogo abre
     * sempre em tela cheia na resolucao nativa do monitor (ver painel
     * em draw_config). Aqui so FPS e volume. */
    g_nbtns=0; int x=64,y=210,w=640;
    char buf[160];
    snprintf(buf,sizeof buf,"Limite de FPS:  %s",g_cfg.fps_limit?({static char b[16];snprintf(b,sizeof b,"%d",g_cfg.fps_limit);b;}):"sem limite");
    add_btn(x,y,w,56,buf,"clique para trocar (30 / 60 / sem limite)",ID_FPS,0); y+=64;
    snprintf(buf,sizeof buf,"Volume:  %d%%",g_cfg.volume);
    add_btn(x,y,w-160,56,buf,"",ID_VOL_DOWN,0);
    add_btn(x+w-140,y,60,56,"-10","",ID_VOL_DOWN,0);
    add_btn(x+w-70,y,60,56,"+10","",ID_VOL_UP,0);
    y+=64;
    if(menu_entry_count())
        add_btn(x,y,w,56,"Remover do menu do sistema","apaga a entrada do launcher (Niri/Noctalia etc.)",ID_MENU_ENTRY,0);
    else
        add_btn(x,y,w,56,"Adicionar ao menu do sistema","desligado por padrão — só cria se você clicar aqui",ID_MENU_ENTRY,0);
    y+=84;
    add_btn(x,y,220,54,"VOLTAR","",ID_BACK,0);
}
static void draw_config(void){
    draw_header("CONFIGURAÇÕES");
    draw_buttons();
    int ew,eh; effective_size(&ew,&eh);
    char buf[160];
    draw_panel(64,492,760,168);
    snprintf(buf,sizeof buf,"Tela cheia:  %dx%d (resolução nativa do monitor)",ew,eh);
    draw_text(90,514,buf,20,1,C_GREEN);
    draw_text(90,546,"O jogo sempre abre assim, sem borda — não há modo janela.",16,0,C_MUTED);
    draw_text(90,572,"Dentro do jogo: F1 = FPS, F2 = configurações (mesmo config.ini).",16,0,C_MUTED);
    draw_text(90,598,"Limite de FPS (até 50) e volume aplicam ao vivo pelo F2.",16,0,C_MUTED);
    draw_text(90,628,"Salvo em: ",16,0,C_MUTED);
    draw_text(90+text_width("Salvo em: ",16,0),628,g_config_path,16,0,C_WHITE);
}
static int g_capturing=-1; /* indice de controle aguardando tecla */
static void build_controls(void){
    g_nbtns=0; int x=64,y=185,w=760;
    for(int i=0;i<N_CONTROLS;i++){
        char buf[200];
        if(g_capturing==i)snprintf(buf,sizeof buf,"%s:  pressione uma tecla... (Esc cancela)",CONTROL_ACTIONS[i]);
        else snprintf(buf,sizeof buf,"%s:  %s",CONTROL_ACTIONS[i],g_cfg.controls[i]);
        add_btn(x,y,w,42,buf,"",ID_CTRL_BASE+i,0); y+=48;
    }
    add_btn(x,y+8,220,54,"VOLTAR","",ID_BACK,0);
}
static void draw_controls(void){
    draw_header("CONTROLES");
    draw_buttons();
    int y=185+N_CONTROLS*48+8+62;
    draw_text(64,y,"Mouse: clique esquerdo = toque na tela. Clique num item e pressione a tecla nova.",16,0,C_MUTED);
    draw_text(64,y+24,"Nota honesta: o mapeamento fica salvo no config.ini e é passado ao runtime;",16,0,C_MUTED);
    draw_text(64,y+48,"a aplicação dentro do jogo depende do runtime (ATL).",16,0,C_MUTED);
    draw_text(64,y+72,"Dentro do jogo: F1 = monitor de FPS, F2 = configurações (mesmo config.ini).",16,0,C_MUTED);
}
static void build_doctor(void){
    g_nbtns=0;
    add_btn(64,WIN_H-170,320,54,"ABRIR PASTA DE LOGS","",ID_OPEN_LOGS,0);
    add_btn(404,WIN_H-170,220,54,"VOLTAR","",ID_BACK,0);
}
static void draw_doctor(void){
    draw_header("DIAGNÓSTICO");
    draw_panel(64,172,WIN_W-128,WIN_H-362);
    char lines[32][256]; int n=0; doctor_lines(lines,&n,32);
    int y=188;
    for(int i=0;i<n&&y<WIN_H-215;i++,y+=23){
        SDL_Color c=C_WHITE;
        if(!strncmp(lines[i],"[OK]",4))c=C_GREEN;
        else if(!strncmp(lines[i],"[ERRO]",6))c=C_RED;
        else if(!strncmp(lines[i],"[--]",4))c=(SDL_Color){251,191,36,255};
        char v[256]; snprintf(v,sizeof v,"%s",lines[i]);
        while(text_width(v,16,0)>WIN_W-190&&strlen(v)>4)v[strlen(v)-1]=0;
        draw_text(90,y,v,16,0,c);
    }
    draw_buttons();
}
static void build_credits(void){
    g_nbtns=0; add_btn(64,WIN_H-170,220,54,"VOLTAR","",ID_BACK,0);
}
static void draw_credits(void){
    draw_header("CRÉDITOS");
    draw_panel(64,180,WIN_W-128,WIN_H-380);
    const char *lines[]={
        "Ninja Heroes New Era - Community Preservation Project",
        "Projeto comunitário de preservação, sem afiliação oficial.",
        "",
        "Jogo original: Ninja Heroes: New Era, de Kageherostudio.",
        "O APK é fornecido pelo próprio usuário e nunca vem embutido",
        "neste programa. Nenhum arquivo do jogo e redistribuido aqui.",
        "",
        "Componentes livres:",
        "  Android Translation Layer (ATL) - GPL-3.0",
        "  Digitalis (tradução ARM64 para x86_64) - licença do projeto",
        "  SDL2 - zlib license",
        "  stb_image / stb_truetype - domínio público / MIT",
        "  DejaVu Sans - licença DejaVu (livre)",
        "  zlib - zlib license",
        "",
        "Menu nativo em C + SDL2 (sem Python), feito para hardware",
        "antigo como o Intel HD Graphics 3000. Textos completos das",
        "licenças em assets/NOTICES.txt.",
        NULL};
    int y=206;
    for(int i=0;lines[i];i++,y+=26) draw_text(90,y,lines[i],18,i==0,C_WHITE);
    draw_buttons();
}

/* navegador de arquivos p/ importar */
static char g_browse_dir[PATH_MAX]="";
static char g_entries[512][256]; static int g_entry_isdir[512]; static int g_nentries=0;
static int g_browse_scroll=0;
static int cmp_entry(const void*a,const void*b){
    int ia=*(const int*)a,ib=*(const int*)b;
    if(g_entry_isdir[ia]!=g_entry_isdir[ib])return g_entry_isdir[ib]-g_entry_isdir[ia];
    return strcasecmp(g_entries[ia],g_entries[ib]);
}
static void browse_load(void){
    g_nentries=0; g_browse_scroll=0;
    DIR*d=opendir(g_browse_dir); if(!d)return;
    struct dirent*de;
    while((de=readdir(d))&&g_nentries<512){
        if(de->d_name[0]=='.'&&strcmp(de->d_name,".."))continue;
        char full[PATH_MAX]; snprintf(full,sizeof full,"%s/%s",g_browse_dir,de->d_name);
        struct stat st; if(stat(full,&st)!=0)continue;
        int isdir=S_ISDIR(st.st_mode);
        if(!isdir){
            const char *ext=strrchr(de->d_name,'.');
            if(!ext||strcasecmp(ext,".apk"))continue;
        }
        snprintf(g_entries[g_nentries],256,"%s",de->d_name);
        g_entry_isdir[g_nentries]=isdir; g_nentries++;
    }
    closedir(d);
    int idx[512]; for(int i=0;i<g_nentries;i++)idx[i]=i;
    qsort(idx,g_nentries,sizeof(int),cmp_entry);
    static char tmp[512][256]; static int tmpd[512];
    for(int i=0;i<g_nentries;i++){snprintf(tmp[i],256,"%s",g_entries[idx[i]]);tmpd[i]=g_entry_isdir[idx[i]];}
    memcpy(g_entries,tmp,sizeof tmp); memcpy(g_entry_isdir,tmpd,sizeof tmpd);
}
#define BROWSE_ROWS 11
static void build_import(void){
    g_nbtns=0; int x=64,y=240,w=900;
    for(int i=0;i<BROWSE_ROWS;i++){
        int e=g_browse_scroll+i; if(e>=g_nentries)break;
        char buf[300];
        snprintf(buf,sizeof buf,"%s %s",g_entry_isdir[e]?"[pasta]":"[APK]  ",g_entries[e]);
        add_btn(x,y,w,38,buf,"",ID_FILE_BASE+e,0); y+=44;
    }
    add_btn(64,WIN_H-170,220,54,"VOLTAR","",ID_BACK,0);
}
static void draw_import(void){
    draw_header("IMPORTAR APK");
    draw_text(64,176,"Escolha o APK do Ninja Heroes (com.nextgen.nh). Ele fica onde esta;",17,0,C_MUTED);
    draw_text(64,200,"o menu so guarda o caminho. Pasta atual:",17,0,C_MUTED);
    draw_text(64+text_width("o menu so guarda o caminho. Pasta atual: ",17,0),200,g_browse_dir,17,1,C_WHITE);
    if(g_nentries==0)draw_text(64,260,"Nenhuma pasta ou arquivo .apk aqui.",18,0,C_RED);
    draw_buttons();
    if(g_nentries>BROWSE_ROWS){
        char buf[80]; snprintf(buf,sizeof buf,"mostrando %d-%d de %d (role com a roda do mouse)",
            g_browse_scroll+1,g_browse_scroll+BROWSE_ROWS>g_nentries?g_nentries:g_browse_scroll+BROWSE_ROWS,g_nentries);
        draw_text(64,WIN_H-200,buf,15,0,C_MUTED);
    }
}
static void build_screen(void){
    switch(g_screen){
        case SCR_MAIN:build_main();break;
        case SCR_CONFIG:build_config();break;
        case SCR_CONTROLS:build_controls();break;
        case SCR_DOCTOR:build_doctor();break;
        case SCR_CREDITS:build_credits();break;
        case SCR_IMPORT:build_import();break;
    }
    if(g_focus>=g_nbtns)g_focus=g_nbtns?g_nbtns-1:0;
}
static void render_frame(void){
    SDL_SetRenderDrawColor(g_ren,8,4,20,255);
    SDL_RenderClear(g_ren);
    if(g_bg){ SDL_Rect dst={0,0,WIN_W,WIN_H}; SDL_RenderCopy(g_ren,g_bg,NULL,&dst); }
    fill_rect(0,0,WIN_W,WIN_H,(SDL_Color){5,2,16,90});
    switch(g_screen){
        case SCR_MAIN:draw_main();break;
        case SCR_CONFIG:draw_config();break;
        case SCR_CONTROLS:draw_controls();break;
        case SCR_DOCTOR:draw_doctor();break;
        case SCR_CREDITS:draw_credits();break;
        case SCR_IMPORT:draw_import();break;
    }
    draw_footer();
}
static void set_msg(const char*m,int err){ snprintf(g_msg,sizeof g_msg,"%s",m); g_msg_err=err; }
static void goto_screen(int s){
    g_screen=s; g_focus=0; g_capturing=-1;
    if(s==SCR_IMPORT){
        if(!g_browse_dir[0]){
            const char *home=getenv("HOME"); if(!home)home="/tmp";
            snprintf(g_browse_dir,sizeof g_browse_dir,"%s/Downloads",home);
            struct stat st; if(stat(g_browse_dir,&st)!=0)snprintf(g_browse_dir,sizeof g_browse_dir,"%s",home);
        }
        browse_load();
    }
    build_screen();
}
static void activate(int id){
    char msg[1024];
    if(id>=ID_CTRL_BASE&&id<ID_CTRL_BASE+N_CONTROLS){ g_capturing=id-ID_CTRL_BASE; build_screen(); return; }
    if(id>=ID_FILE_BASE){
        int e=id-ID_FILE_BASE; if(e>=g_nentries)return;
        char full[PATH_MAX]; snprintf(full,sizeof full,"%s/%s",g_browse_dir,g_entries[e]);
        if(g_entry_isdir[e]){
            char rp[PATH_MAX];
            if(realpath(full,rp))snprintf(g_browse_dir,sizeof g_browse_dir,"%s",rp);
            else snprintf(g_browse_dir,sizeof g_browse_dir,"%s",full);
            browse_load(); g_focus=0; build_screen();
        }else{
            if(apk_import(full,msg,sizeof msg)==0){ set_msg(msg,0); goto_screen(SCR_MAIN); }
            else set_msg(msg,1);
        }
        return;
    }
    switch(id){
        case ID_PLAY:
            if(!g_cfg.apk_path[0]||!file_exists(g_cfg.apk_path)){
                set_msg("Importe o APK do jogo primeiro.",1); goto_screen(SCR_IMPORT); break; }
            if(!runtime_present()){
                char s[PATH_MAX]; find_runtime(s,sizeof s);
                snprintf(msg,sizeof msg,"Runtime não encontrado: %s",s); set_msg(msg,1); break; }
            SDL_HideWindow(g_win);
            { int r=play_game(msg,sizeof msg); set_msg(msg,r!=0); }
            SDL_ShowWindow(g_win); SDL_RaiseWindow(g_win);
            break;
        case ID_IMPORT: goto_screen(SCR_IMPORT); break;
        case ID_CONFIG: goto_screen(SCR_CONFIG); break;
        case ID_CONTROLS: goto_screen(SCR_CONTROLS); break;
        case ID_DOCTOR: goto_screen(SCR_DOCTOR); break;
        case ID_CREDITS: goto_screen(SCR_CREDITS); break;
        case ID_BACK: goto_screen(SCR_MAIN); break;
        case ID_FPS:
            g_cfg.fps_limit=(g_cfg.fps_limit==30)?60:(g_cfg.fps_limit==60)?0:30;
            config_save(); build_screen(); break;
        case ID_VOL_DOWN: g_cfg.volume-=10; if(g_cfg.volume<0)g_cfg.volume=0; config_save(); build_screen(); break;
        case ID_VOL_UP: g_cfg.volume+=10; if(g_cfg.volume>100)g_cfg.volume=100; config_save(); build_screen(); break;
        case ID_MENU_ENTRY:
            if(menu_entry_count()){ menu_entry_remove(msg,sizeof msg); set_msg(msg,0); }
            else { int r=menu_entry_add(msg,sizeof msg); set_msg(msg,r!=0); }
            build_screen(); break;
        case ID_OPEN_LOGS: {
            ensure_dirs();
            pid_t pid=fork();
            if(pid==0){ execlp("xdg-open","xdg-open",g_log_dir,(char*)NULL); _exit(127); }
            snprintf(msg,sizeof msg,"Pasta de logs: %s",g_log_dir); set_msg(msg,0);
            break; }
    }
}

static int find_asset(const char*name,char*out,size_t n){
    const char*env=getenv("NHNE_ASSETS_DIR");
    char cand[PATH_MAX];
    if(env&&*env){snprintf(cand,sizeof cand,"%s/%s",env,name);if(file_exists(cand)){snprintf(out,n,"%s",cand);return 1;}}
    snprintf(cand,sizeof cand,"%s/assets/%s",g_exe_dir,name);
    if(file_exists(cand)){snprintf(out,n,"%s",cand);return 1;}
    snprintf(cand,sizeof cand,"%s/../share/nhne-menu/assets/%s",g_exe_dir,name);
    if(file_exists(cand)){snprintf(out,n,"%s",cand);return 1;}
    snprintf(cand,sizeof cand,"%s/%s",g_exe_dir,name);
    if(file_exists(cand)){snprintf(out,n,"%s",cand);return 1;}
    return 0;
}
static unsigned char* read_file(const char*path,long*len){
    FILE*f=fopen(path,"rb"); if(!f)return NULL;
    fseek(f,0,SEEK_END); *len=ftell(f); fseek(f,0,SEEK_SET);
    unsigned char*b=malloc(*len+1);
    if(fread(b,1,*len,f)!=(size_t)*len){fclose(f);free(b);return NULL;}
    fclose(f); return b;
}
static int load_assets(void){
    char p[PATH_MAX]; long len;
    if(find_asset("DejaVuSans.ttf",p,sizeof p)||
       (snprintf(p,sizeof p,"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"),file_exists(p))){
        g_font_data=read_file(p,&len);
        if(g_font_data&&stbtt_InitFont(&g_font,g_font_data,stbtt_GetFontOffsetForIndex(g_font_data,0)))
            g_have_font=1;
    }
    if(find_asset("DejaVuSans-Bold.ttf",p,sizeof p)||
       (snprintf(p,sizeof p,"/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"),file_exists(p))){
        g_fontb_data=read_file(p,&len);
        if(g_fontb_data&&stbtt_InitFont(&g_fontb,g_fontb_data,stbtt_GetFontOffsetForIndex(g_fontb_data,0)))
            g_have_fontb=1;
    }
    if(find_asset("background.jpg",p,sizeof p)){
        int w,h,comp; unsigned char*px=stbi_load(p,&w,&h,&comp,4);
        if(px){
            SDL_Surface*sur=SDL_CreateRGBSurfaceWithFormatFrom(px,w,h,32,w*4,SDL_PIXELFORMAT_RGBA32);
            if(sur){ g_bg=SDL_CreateTextureFromSurface(g_ren,sur); SDL_FreeSurface(sur); }
            stbi_image_free(px);
        }
    }
    return g_have_font;
}
static int sdl_init(int hidden){
    if(!getenv("DISPLAY")&&!getenv("WAYLAND_DISPLAY"))
        setenv("SDL_VIDEODRIVER","dummy",0);
    /* HD 3000: nada de sondar Vulkan; SDL usa X11/Xwayland ou Wayland */
    setenv("SDL_RENDER_DRIVER","software",0);
    if(SDL_Init(SDL_INIT_VIDEO)!=0){
        fprintf(stderr,"Erro ao iniciar o SDL2: %s\n",SDL_GetError());
        return -1;
    }
    g_win=SDL_CreateWindow("Ninja Heroes New Era - Menu",
        SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,WIN_W,WIN_H,
        hidden?SDL_WINDOW_HIDDEN:SDL_WINDOW_SHOWN);
    if(!g_win){ fprintf(stderr,"Erro ao criar a janela: %s\n",SDL_GetError()); return -1; }
    g_ren=SDL_CreateRenderer(g_win,-1,SDL_RENDERER_SOFTWARE);
    if(!g_ren)g_ren=SDL_CreateRenderer(g_win,-1,0);
    if(!g_ren){ fprintf(stderr,"Erro ao criar o renderizador: %s\n",SDL_GetError()); return -1; }
    SDL_SetRenderDrawBlendMode(g_ren,SDL_BLENDMODE_BLEND);
    if(!load_assets())
        fprintf(stderr,"Aviso: fonte não encontrada (assets/DejaVuSans.ttf).\n");
    return 0;
}
static int screenshot_mode(const char*out){
    const char*scr=getenv("NHNE_SCREEN");
    if(sdl_init(1)!=0)return 1;
    int s=SCR_MAIN;
    if(scr){
        if(!strcmp(scr,"config"))s=SCR_CONFIG;
        else if(!strcmp(scr,"controles"))s=SCR_CONTROLS;
        else if((!strcmp(scr,"diagnostico")||!strcmp(scr,"diagnóstico")))s=SCR_DOCTOR;
        else if((!strcmp(scr,"creditos")||!strcmp(scr,"créditos")))s=SCR_CREDITS;
        else if(!strcmp(scr,"importar"))s=SCR_IMPORT;
    }
    goto_screen(s);
    render_frame();
    SDL_Surface*sur=SDL_CreateRGBSurfaceWithFormat(0,WIN_W,WIN_H,32,SDL_PIXELFORMAT_RGBA32);
    if(!sur){fprintf(stderr,"screenshot: sem memória\n");return 1;}
    if(SDL_RenderReadPixels(g_ren,NULL,SDL_PIXELFORMAT_RGBA32,sur->pixels,sur->pitch)!=0){
        fprintf(stderr,"screenshot: %s\n",SDL_GetError()); return 1; }
    int r=SDL_SaveBMP(sur,out);
    SDL_FreeSurface(sur);
    if(r!=0){fprintf(stderr,"screenshot: não salvei %s: %s\n",out,SDL_GetError());return 1;}
    printf("screenshot salvo: %s\n",out);
    return 0;
}
static int g_lock_fd=-1;
static int acquire_lock(void){
    ensure_dirs();
    char p[PATH_MAX]; snprintf(p,sizeof p,"%s/menu.lock",g_state_dir);
    g_lock_fd=open(p,O_RDWR|O_CREAT,0644);
    if(g_lock_fd<0)return 0; /* sem lock, segue */
    if(flock(g_lock_fd,LOCK_EX|LOCK_NB)!=0){
        char buf[64]={0}; lseek(g_lock_fd,0,SEEK_SET);
        ssize_t n=read(g_lock_fd,buf,sizeof buf-1); (void)n;
        fprintf(stderr,"O menu já está aberto (PID %s). Feche a outra janela primeiro.\n",
                buf[0]?buf:"desconhecido");
        return -1;
    }
    if(ftruncate(g_lock_fd,0)==0){
        char buf[32]; int n=snprintf(buf,sizeof buf,"%d",(int)getpid());
        if(write(g_lock_fd,buf,n)<0){}
    }
    return 0;
}
static int gui_main(void){
    if(acquire_lock()!=0)return 2;
    if(sdl_init(0)!=0)return 1;
    goto_screen(SCR_MAIN);
    int running=1;
    while(running){
        SDL_Event ev;
        while(SDL_PollEvent(&ev)){
            if(ev.type==SDL_QUIT)running=0;
            else if(ev.type==SDL_MOUSEMOTION){g_mouse_x=ev.motion.x;g_mouse_y=ev.motion.y;}
            else if(ev.type==SDL_MOUSEWHEEL&&g_screen==SCR_IMPORT){
                g_browse_scroll-=ev.wheel.y;
                int max=g_nentries-BROWSE_ROWS; if(max<0)max=0;
                if(g_browse_scroll>max)g_browse_scroll=max;
                if(g_browse_scroll<0)g_browse_scroll=0;
                build_screen();
            }
            else if(ev.type==SDL_MOUSEBUTTONDOWN&&ev.button.button==SDL_BUTTON_LEFT){
                g_mouse_x=ev.button.x; g_mouse_y=ev.button.y;
                for(int i=0;i<g_nbtns;i++)if(btn_hover(&g_btns[i])){g_focus=i;activate(g_btns[i].id);break;}
            }
            else if(ev.type==SDL_KEYDOWN){
                SDL_Keycode k=ev.key.keysym.sym;
                if(g_capturing>=0){
                    if(k!=SDLK_ESCAPE){
                        const char*name=SDL_GetKeyName(k);
                        if(name&&*name){
                            snprintf(g_cfg.controls[g_capturing],64,"%s",name);
                            config_save();
                            char m[256]; snprintf(m,sizeof m,"%s = %s (salvo)",
                                CONTROL_ACTIONS[g_capturing],name);
                            set_msg(m,0);
                        }
                    }
                    g_capturing=-1; build_screen(); continue;
                }
                if(k==SDLK_ESCAPE){
                    if(g_screen==SCR_MAIN)running=0; else goto_screen(SCR_MAIN);
                }else if(k==SDLK_DOWN){ if(g_focus<g_nbtns-1)g_focus++; }
                else if(k==SDLK_UP){ if(g_focus>0)g_focus--; }
                else if(k==SDLK_RETURN||k==SDLK_KP_ENTER){
                    if(g_focus<g_nbtns)activate(g_btns[g_focus].id);
                }
            }
        }
        render_frame();
        SDL_RenderPresent(g_ren);
        SDL_Delay(16);
    }
    return 0;
}
int main(int argc,char**argv){
    init_paths();
    config_load();
    const char*shot=getenv("NHNE_SCREENSHOT");
    if(argc<2&&shot&&*shot)return screenshot_mode(shot);
    if(argc>=2){
        if(!strcmp(argv[1],"--help")||!strcmp(argv[1],"-h")){print_help();return 0;}
        if(!strcmp(argv[1],"--version")){printf("nhne-menu %s\n",VERSION);return 0;}
        if(!strcmp(argv[1],"--credits")){print_credits();return 0;}
        if(!strcmp(argv[1],"--menu-entry")){
            const char *act=argc>=3?argv[2]:"status"; char msg[1024];
            if(!strcmp(act,"add")){ int r=menu_entry_add(msg,sizeof msg);
                printf("%s\n",msg); return r?1:0; }
            if(!strcmp(act,"remove")){ menu_entry_remove(msg,sizeof msg);
                printf("%s\n",msg); return 0; }
            if(!strcmp(act,"status")){
                int n=menu_entry_count();
                printf("menu_entry=%s\ncount=%d\n",n?"present":"none",n);
                return 0; }
            fprintf(stderr,"Uso: nhne-menu --menu-entry add|remove|status\n");
            return 2;
        }
        if(!strcmp(argv[1],"--doctor"))return cmd_doctor();
        if(!strcmp(argv[1],"--config")){
            printf("config: %s\n",g_config_path);
            printf("apk_path=%s\napk_sha256=%s\n",g_cfg.apk_path,g_cfg.apk_sha256);
            { int mw=0,mh=0,ew,eh; detect_monitor(&mw,&mh); effective_size(&ew,&eh);
              printf("width=%d\nheight=%d\nfullscreen=1\nmode=fullscreen\nfps_limit=%d\nvolume=%d\n",
                     ew,eh,g_cfg.fps_limit,g_cfg.volume);
              printf("monitor_width=%d\nmonitor_height=%d\n",mw,mh);
              printf("effective_width=%d\neffective_height=%d\n",ew,eh); }
            for(int i=0;i<N_CONTROLS;i++)printf("controle_%s=%s\n",CONTROL_KEYS_INI[i],g_cfg.controls[i]);
            return 0;
        }
        if(!strcmp(argv[1],"--import")){
            if(argc<3){fprintf(stderr,"Uso: nhne-menu --import <arquivo.apk>\n");return 2;}
            char msg[1024];
            if(apk_import(argv[2],msg,sizeof msg)==0){printf("%s\n",msg);return 0;}
            fprintf(stderr,"Importação recusada: %s\n",msg);return 1;
        }
        if(!strcmp(argv[1],"--play")){
            if(acquire_lock()!=0)return 2;
            char msg[1024]; int r=play_game(msg,sizeof msg);
            printf("%s\n",msg); return r<0?1:r;
        }
        fprintf(stderr,"Opção desconhecida: %s (use --help)\n",argv[1]);
        return 2;
    }
    return gui_main();
}
