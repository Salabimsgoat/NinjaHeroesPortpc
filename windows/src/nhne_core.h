/* Ninja Heroes New Era - nucleo portatil do launcher Windows (0.4.0)
 * Codigo nosso, licenca MIT. Sem nenhum arquivo proprietario embutido:
 * o APK e do usuario; o runtime Android e baixado pelo usuario, direto
 * do Google, apos consentimento (ver research/WINDOWS.md). */
#ifndef NHNE_CORE_H
#define NHNE_CORE_H
#include <stddef.h>
#include <stdint.h>

#define NHNE_PACKAGE "com.nextgen.nh"
#define NHNE_API_LEVEL 34

typedef struct {
    int ok;                 /* APK valido p/ este jogo */
    int has_manifest;
    int has_dex;
    int has_arm64_lib;      /* lib/arm64-v8a/libcocos2djs.so */
    int has_arm32_lib;      /* lib/armeabi-v7a/libcocos2djs.so */
    int manifest_mentions_package; /* string no AndroidManifest binario */
    long long file_size;
    char error[256];
} nhne_apk_info;

/* Valida um APK (zip) sem extrair: diretorio central + manifest. */
int nhne_validate_apk(const char *path, nhne_apk_info *info);

/* SHA-1 (implementacao propria, p/ conferir downloads do Google). */
typedef struct { uint32_t h[5]; uint64_t len; unsigned char buf[64]; size_t buflen; } nhne_sha1;
void nhne_sha1_init(nhne_sha1 *s);
void nhne_sha1_update(nhne_sha1 *s, const void *data, size_t len);
void nhne_sha1_final(nhne_sha1 *s, unsigned char out[20]);
int nhne_sha1_file(const char *path, char hex_out[41]);

/* Escolhe, no XML do repositorio oficial do Google, o arquivo mais novo
 * que casa com prefixo+sufixo numerico, ex.:
 *   nhne_pick_repo_file(xml,"emulator-windows_x64-",".zip",...)
 *   nhne_pick_repo_file(xml,"x86_64-34_r",".zip",...)
 * Tambem devolve o <checksum> sha1 que precede o <url>, se houver. */
int nhne_pick_repo_file(const char *xml, const char *prefix, const char *suffix,
                        char *file_out, size_t file_cap,
                        char *sha1_out, size_t sha1_cap);

/* Gera o config.ini do AVD (tela cheia = resolucao nativa do monitor). */
int nhne_avd_config(char *out, size_t cap, int width, int height,
                    int ram_mb, int cores, const char *gpu_mode,
                    const char *sdk_root_fwdslash);

/* FPS a partir dos timestamps (ns) do `dumpsys SurfaceFlinger --latency`:
 * conta quadros na ultima janela de 1 s. Devolve -1 sem dados. */
double nhne_fps_from_timestamps(const long long *ts_ns, int count);

#endif
