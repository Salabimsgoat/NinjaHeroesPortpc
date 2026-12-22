#include "nhne_core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* ---------------- SHA-1 ---------------- */
static uint32_t rol32(uint32_t v,int n){ return (v<<n)|(v>>(32-n)); }
void nhne_sha1_init(nhne_sha1 *s){
    s->h[0]=0x67452301; s->h[1]=0xEFCDAB89; s->h[2]=0x98BADCFE;
    s->h[3]=0x10325476; s->h[4]=0xC3D2E1F0; s->len=0; s->buflen=0;
}
static void sha1_block(nhne_sha1 *s,const unsigned char *p){
    uint32_t w[80]; int i;
    for(i=0;i<16;i++) w[i]=(p[i*4]<<24)|(p[i*4+1]<<16)|(p[i*4+2]<<8)|p[i*4+3];
    for(i=16;i<80;i++) w[i]=rol32(w[i-3]^w[i-8]^w[i-14]^w[i-16],1);
    uint32_t a=s->h[0],b=s->h[1],c=s->h[2],d=s->h[3],e=s->h[4];
    for(i=0;i<80;i++){
        uint32_t f,k;
        if(i<20){ f=(b&c)|((~b)&d); k=0x5A827999; }
        else if(i<40){ f=b^c^d; k=0x6ED9EBA1; }
        else if(i<60){ f=(b&c)|(b&d)|(c&d); k=0x8F1BBCDC; }
        else { f=b^c^d; k=0xCA62C1D6; }
        uint32_t t=rol32(a,5)+f+e+k+w[i];
        e=d; d=c; c=rol32(b,30); b=a; a=t;
    }
    s->h[0]+=a; s->h[1]+=b; s->h[2]+=c; s->h[3]+=d; s->h[4]+=e;
}
void nhne_sha1_update(nhne_sha1 *s,const void *data,size_t len){
    const unsigned char *p=(const unsigned char*)data;
    s->len+=len;
    while(len){
        size_t take=64-s->buflen; if(take>len) take=len;
        memcpy(s->buf+s->buflen,p,take); s->buflen+=take; p+=take; len-=take;
        if(s->buflen==64){ sha1_block(s,s->buf); s->buflen=0; }
    }
}
void nhne_sha1_final(nhne_sha1 *s,unsigned char out[20]){
    uint64_t bits=s->len*8;
    unsigned char pad=0x80; nhne_sha1_update(s,&pad,1);
    unsigned char zero=0;
    while(s->buflen!=56) nhne_sha1_update(s,&zero,1);
    unsigned char lb[8]; int i;
    for(i=0;i<8;i++) lb[i]=(unsigned char)(bits>>(56-8*i));
    /* update() somaria em len, mas bits ja foi capturado */
    const unsigned char *p=lb; size_t len=8;
    while(len){ size_t take=64-s->buflen; if(take>len)take=len;
        memcpy(s->buf+s->buflen,p,take); s->buflen+=take; p+=take; len-=take;
        if(s->buflen==64){ sha1_block(s,s->buf); s->buflen=0; } }
    for(i=0;i<5;i++){ out[i*4]=s->h[i]>>24; out[i*4+1]=s->h[i]>>16;
                      out[i*4+2]=s->h[i]>>8; out[i*4+3]=s->h[i]; }
}
int nhne_sha1_file(const char *path,char hex_out[41]){
    FILE *f=fopen(path,"rb"); if(!f) return -1;
    nhne_sha1 s; nhne_sha1_init(&s);
    unsigned char buf[65536]; size_t n;
    while((n=fread(buf,1,sizeof buf,f))>0) nhne_sha1_update(&s,buf,n);
    fclose(f);
    unsigned char digest[20]; nhne_sha1_final(&s,digest);
    static const char *hex="0123456789abcdef";
    int i; for(i=0;i<20;i++){ hex_out[i*2]=hex[digest[i]>>4]; hex_out[i*2+1]=hex[digest[i]&15]; }
    hex_out[40]=0; return 0;
}

/* ---------------- APK (zip) ---------------- */
static uint16_t rd16(const unsigned char *p){ return p[0]|(p[1]<<8); }
static uint32_t rd32(const unsigned char *p){ return p[0]|(p[1]<<8)|(p[2]<<16)|((uint32_t)p[3]<<24); }

int nhne_validate_apk(const char *path,nhne_apk_info *info){
    memset(info,0,sizeof *info);
    FILE *f=fopen(path,"rb");
    if(!f){ snprintf(info->error,sizeof info->error,"nao consegui abrir o arquivo"); return -1; }
    fseek(f,0,SEEK_END); long long size=ftell(f); info->file_size=size;
    if(size<1024){ snprintf(info->error,sizeof info->error,"arquivo pequeno demais para ser o APK do jogo"); fclose(f); return -1; }
    /* EOCD: procura a assinatura nos ultimos 64 KiB */
    long long tail=size>65557?65557:size;
    unsigned char *buf=malloc((size_t)tail);
    if(!buf){ fclose(f); return -1; }
    fseek(f,size-tail,SEEK_SET);
    if(fread(buf,1,(size_t)tail,f)!=(size_t)tail){ free(buf); fclose(f);
        snprintf(info->error,sizeof info->error,"leitura falhou"); return -1; }
    long long eocd=-1, i;
    for(i=tail-22;i>=0;i--) if(rd32(buf+i)==0x06054b50){ eocd=i; break; }
    if(eocd<0){ free(buf); fclose(f);
        snprintf(info->error,sizeof info->error,"nao e um APK/ZIP valido (sem diretorio central)"); return -1; }
    uint32_t entries=rd16(buf+eocd+10);
    uint32_t cd_size=rd32(buf+eocd+12);
    uint32_t cd_off=rd32(buf+eocd+16);
    free(buf);
    if(cd_off+cd_size>(uint32_t)size || entries==0 || entries>200000){
        fclose(f); snprintf(info->error,sizeof info->error,"diretorio do APK corrompido"); return -1; }
    unsigned char *cd=malloc(cd_size);
    if(!cd){ fclose(f); return -1; }
    fseek(f,cd_off,SEEK_SET);
    if(fread(cd,1,cd_size,f)!=cd_size){ free(cd); fclose(f); return -1; }
    long long manifest_off=-1; uint32_t manifest_csize=0; uint16_t manifest_method=0;
    size_t pos=0; uint32_t e;
    for(e=0;e<entries && pos+46<=cd_size;e++){
        if(rd32(cd+pos)!=0x02014b50) break;
        uint16_t method=rd16(cd+pos+10);
        uint32_t csize=rd32(cd+pos+20);
        uint16_t nlen=rd16(cd+pos+28), xlen=rd16(cd+pos+30), clen=rd16(cd+pos+32);
        uint32_t lhoff=rd32(cd+pos+42);
        if(pos+46+nlen>cd_size) break;
        char name[512]; size_t nl=nlen<sizeof name-1?nlen:sizeof name-1;
        memcpy(name,cd+pos+46,nl); name[nl]=0;
        if(!strcmp(name,"AndroidManifest.xml")){ info->has_manifest=1;
            manifest_off=lhoff; manifest_csize=csize; manifest_method=method; }
        else if(!strcmp(name,"classes.dex")) info->has_dex=1;
        else if(!strcmp(name,"lib/arm64-v8a/libcocos2djs.so")) info->has_arm64_lib=1;
        else if(!strcmp(name,"lib/armeabi-v7a/libcocos2djs.so")) info->has_arm32_lib=1;
        pos+=46+nlen+xlen+clen;
    }
    free(cd);
    /* Manifest binario: procura o pacote em UTF-8 e UTF-16LE (sem descomprimir
     * se estiver stored; se deflate, nao da p/ ler aqui - nao e fatal). */
    if(info->has_manifest && manifest_method==0 && manifest_csize>0 && manifest_csize<4*1024*1024){
        unsigned char lh[30];
        fseek(f,manifest_off,SEEK_SET);
        if(fread(lh,1,30,f)==30 && rd32(lh)==0x04034b50){
            long long data_off=manifest_off+30+rd16(lh+26)+rd16(lh+28);
            unsigned char *m=malloc(manifest_csize);
            if(m){ fseek(f,data_off,SEEK_SET);
                if(fread(m,1,manifest_csize,f)==manifest_csize){
                    const char *pkg=NHNE_PACKAGE; size_t pl=strlen(pkg), j;
                    for(j=0;j+pl<=manifest_csize && !info->manifest_mentions_package;j++)
                        if(!memcmp(m+j,pkg,pl)) info->manifest_mentions_package=1;
                    for(j=0;j+pl*2<=manifest_csize && !info->manifest_mentions_package;j++){
                        size_t k; int match=1;
                        for(k=0;k<pl;k++) if(m[j+k*2]!=(unsigned char)pkg[k]||m[j+k*2+1]!=0){ match=0; break; }
                        if(match) info->manifest_mentions_package=1;
                    }
                }
                free(m);
            }
        }
    }
    fclose(f);
    if(!info->has_manifest||!info->has_dex){
        snprintf(info->error,sizeof info->error,"APK sem AndroidManifest.xml/classes.dex - nao e o jogo"); return -1; }
    if(!info->has_arm64_lib){
        snprintf(info->error,sizeof info->error,
            "APK sem lib/arm64-v8a/libcocos2djs.so - no Windows a traducao ARM e arm64; use o APK completo (arm64)"); return -1; }
    info->ok=1;
    return 0;
}

/* ---------------- repositorio do Google ---------------- */
int nhne_pick_repo_file(const char *xml,const char *prefix,const char *suffix,
                        char *file_out,size_t file_cap,char *sha1_out,size_t sha1_cap){
    if(sha1_out&&sha1_cap) sha1_out[0]=0;
    size_t plen=strlen(prefix), slen=strlen(suffix);
    long long best=-1; const char *best_at=NULL; size_t best_len=0;
    const char *p=xml;
    while((p=strstr(p,prefix))!=NULL){
        const char *num=p+plen;
        if(isdigit((unsigned char)*num)){
            char *end=NULL; long long v=strtoll(num,&end,10);
            if(end && !strncmp(end,suffix,slen)){
                /* o que vem depois do sufixo nao pode ser letra/digito */
                char after=end[slen];
                if(!isalnum((unsigned char)after) && v>best){
                    best=v; best_at=p; best_len=(size_t)(end+slen-p);
                }
            }
        }
        p+=plen;
    }
    if(!best_at||best_len+1>file_cap) return -1;
    memcpy(file_out,best_at,best_len); file_out[best_len]=0;
    /* checksum sha1 imediatamente antes do <url> deste arquivo */
    if(sha1_out&&sha1_cap>=41){
        const char *win=best_at>xml+2000?best_at-2000:xml;
        const char *c=NULL,*q=win;
        while(q<best_at && (q=strstr(q,"<checksum"))!=NULL && q<best_at){ c=q; q+=9; }
        if(c){
            const char *gt=strchr(c,'>');
            if(gt&&gt<best_at){
                gt++; int n=0;
                while(gt[n]&&isxdigit((unsigned char)gt[n])&&n<40) n++;
                if(n==40){ memcpy(sha1_out,gt,40); sha1_out[40]=0; }
            }
        }
    }
    return 0;
}

/* ---------------- AVD ---------------- */
int nhne_avd_config(char *out,size_t cap,int width,int height,int ram_mb,int cores,
                    const char *gpu_mode,const char *sdk_root_fwdslash){
    int n=snprintf(out,cap,
        "AvdId=NHNE\n"
        "avd.ini.displayname=Ninja Heroes New Era\n"
        "avd.ini.encoding=UTF-8\n"
        "path=%s/avd/NHNE.avd\n"
        "disk.dataPartition.size=8G\n"
        "fastboot.chosenSnapshotFile=\n"
        "fastboot.forceChosenSnapshotBoot=no\n"
        "fastboot.forceColdBoot=no\n"
        "fastboot.forceFastBoot=yes\n"
        "hw.accelerometer=no\n"
        "hw.arc=false\n"
        "hw.audioInput=no\n"
        "hw.battery=no\n"
        "hw.camera.back=none\n"
        "hw.camera.front=none\n"
        "hw.cpu.arch=x86_64\n"
        "hw.cpu.ncore=%d\n"
        "hw.dPad=no\n"
        "hw.device.hash2=MD5:nhne\n"
        "hw.device.manufacturer=Nexa\n"
        "hw.device.name=Ninja Heroes PC\n"
        "hw.gps=no\n"
        "hw.gpu.enabled=yes\n"
        "hw.gpu.mode=%s\n"
        "hw.initialOrientation=landscape\n"
        "hw.keyboard=yes\n"
        "hw.lcd.density=160\n"
        "hw.lcd.height=%d\n"
        "hw.lcd.width=%d\n"
        "hw.mainKeys=no\n"
        "hw.ramSize=%d\n"
        "hw.sdCard=no\n"
        "hw.sensors.orientation=no\n"
        "hw.sensors.proximity=no\n"
        "hw.trackBall=no\n"
        "image.sysdir.1=system-images\\android-%d\\google_apis\\x86_64\\\n"
        "runtime.network.latency=none\n"
        "runtime.network.speed=full\n"
        "showDeviceFrame=no\n"
        "skin.dynamic=yes\n"
        "skin.name=%dx%d\n"
        "skin.path=_no_skin\n"
        "tag.display=Google APIs\n"
        "tag.id=google_apis\n"
        "target=android-%d\n"
        "vm.heapSize=512\n",
        sdk_root_fwdslash,cores,gpu_mode,height,width,ram_mb,
        NHNE_API_LEVEL,width,height,NHNE_API_LEVEL);
    return (n>0&&(size_t)n<cap)?0:-1;
}

double nhne_fps_from_timestamps(const long long *ts_ns,int count){
    if(!ts_ns||count<2) return -1;
    long long last=0; int i;
    for(i=0;i<count;i++) if(ts_ns[i]>last) last=ts_ns[i];
    if(last<=0) return -1;
    int in_window=0;
    for(i=0;i<count;i++)
        if(ts_ns[i]>0 && ts_ns[i]<=last && last-ts_ns[i]<1000000000LL) in_window++;
    if(in_window<2) return 0;
    return (double)in_window; /* quadros no ultimo segundo */
}
