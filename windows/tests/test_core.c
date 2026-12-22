#include "../src/nhne_core.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>
int main(int argc,char **argv){
    /* SHA-1 vetores conhecidos */
    nhne_sha1 s; unsigned char d[20]; char hex[41];
    nhne_sha1_init(&s); nhne_sha1_update(&s,"abc",3); nhne_sha1_final(&s,d);
    for(int i=0;i<20;i++) sprintf(hex+i*2,"%02x",d[i]);
    assert(!strcmp(hex,"a9993e364706816aba3e25717850c26c9cd0d89d"));
    nhne_sha1_init(&s);
    for(int i=0;i<1000000;i++) nhne_sha1_update(&s,"a",1);
    nhne_sha1_final(&s,d);
    for(int i=0;i<20;i++) sprintf(hex+i*2,"%02x",d[i]);
    assert(!strcmp(hex,"34aa973cd4c4daa4f61eeb2bdbad27316534016f"));
    printf("sha1 ok\n");

    /* parser do repositorio (formato real do repository2-3.xml) */
    const char *xml=
      "<remotePackage path=\"emulator\"><archives>"
      "<archive><complete><size>111</size><checksum type=\"sha1\">aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa</checksum>"
      "<url>emulator-windows_x64-16970787.zip</url></complete><host-os>windows</host-os></archive>"
      "<archive><complete><size>222</size><checksum type=\"sha1\">bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb</checksum>"
      "<url>emulator-windows_x64-17187113.zip</url></complete><host-os>windows</host-os></archive>"
      "<archive><complete><size>333</size><checksum type=\"sha1\">cccccccccccccccccccccccccccccccccccccccc</checksum>"
      "<url>emulator-linux_x64-99999999.zip</url></complete></archive></archives></remotePackage>";
    char file[256], sha[64];
    assert(nhne_pick_repo_file(xml,"emulator-windows_x64-",".zip",file,sizeof file,sha,sizeof sha)==0);
    assert(!strcmp(file,"emulator-windows_x64-17187113.zip"));
    assert(!strcmp(sha,"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"));
    const char *sys=
      "<url>x86_64-34_r13.zip</url><checksum type=\"sha1\">dddddddddddddddddddddddddddddddddddddddd</checksum>"
      "<url>x86_64-34_r14.zip</url><url>x86_64-35_r01.zip</url>";
    assert(nhne_pick_repo_file(sys,"x86_64-34_r",".zip",file,sizeof file,sha,sizeof sha)==0);
    assert(!strcmp(file,"x86_64-34_r14.zip"));
    printf("repo parser ok\n");

    /* config AVD tela cheia nativa */
    char cfg[4096];
    assert(nhne_avd_config(cfg,sizeof cfg,1366,768,4096,4,"host","C:/Users/x/AppData/Local/NinjaHeroesNewEra")==0);
    assert(strstr(cfg,"hw.lcd.width=1366")); assert(strstr(cfg,"hw.lcd.height=768"));
    assert(strstr(cfg,"google_apis")); assert(strstr(cfg,"hw.gpu.mode=host"));
    printf("avd config ok\n");

    /* FPS */
    long long ts[61]; for(int i=0;i<61;i++) ts[i]=1000000000LL+i*16666666LL;
    double fps=nhne_fps_from_timestamps(ts,61);
    assert(fps>=59&&fps<=61);
    assert(nhne_fps_from_timestamps(ts,1)==-1);
    printf("fps ok (%.0f)\n",fps);

    /* APK real, se passado */
    if(argc>1){
        nhne_apk_info info;
        int rc=nhne_validate_apk(argv[1],&info);
        printf("apk %s: rc=%d ok=%d manifest=%d dex=%d arm64=%d arm32=%d pkg=%d size=%lld err=%s\n",
               argv[1],rc,info.ok,info.has_manifest,info.has_dex,info.has_arm64_lib,
               info.has_arm32_lib,info.manifest_mentions_package,info.file_size,info.error);
        assert(info.ok);
    }
    /* arquivo invalido */
    nhne_apk_info bad;
    assert(nhne_validate_apk(__FILE__,&bad)!=0);
    printf("ALL OK\n");
    return 0;
}
