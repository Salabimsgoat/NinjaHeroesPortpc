/*
 * nhne-egl565.c — compat shim for Cocos2d-x 2.x games under ATL on Mesa.
 *
 * The game (Ninja Heroes New Era, com.nextgen.nh) asks GLSurfaceView for an
 * exact RGB565 config: setEGLConfigChooser(5, 6, 5, 0, 16, 8) — verified in
 * its classes.dex. Mesa's Wayland and X11 EGL platforms expose only
 * 8888/8880 window configs (verified on Mesa/llvmpipe in the VM; crocus on
 * the HD 3000 is the same Mesa EGL config generation), so the exact-match
 * ComponentSizeChooser finds nothing and the game dies before the first
 * frame with "IllegalArgumentException: No config chosen" -> System.exit(10).
 *
 * This LD_PRELOAD shim rewrites an exact 5/6/5 eglChooseConfig request to
 * 8/8/8 (alpha/depth/stencil/surface/renderable untouched, so 8880 with
 * depth>=16 and stencil>=8 is preferred, exactly what the game needs), and
 * then reports RED/GREEN/BLUE/BUFFER_SIZE of the returned configs as
 * 5/6/5/16 through eglGetConfigAttrib, which is what GLSurfaceView's
 * chooser compares. The real surface/context use the real 8880 config:
 * rendering is identical, only with more colour depth. Alpha stays truthful.
 *
 * Only configs returned by a rewritten query are reported differently;
 * every other caller (GTK, WebKit, ...) sees untouched EGL. Disable with
 * NHNE_EGL565_SHIM=0. This is our own code (GPL-3.0-or-later, same as the
 * runtime it ships with); it does not modify ATL or the game.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* EGL types/constants (avoid linking libEGL from the preload). */
typedef void *EGLDisplay;
typedef void *EGLConfig;
typedef int EGLint;
typedef unsigned int EGLBoolean;
#define EGL_TRUE 1
#define EGL_FALSE 0
#define EGL_BUFFER_SIZE 0x3020
#define EGL_ALPHA_SIZE 0x3021
#define EGL_BLUE_SIZE 0x3022
#define EGL_GREEN_SIZE 0x3023
#define EGL_RED_SIZE 0x3024
#define EGL_NONE 0x3038

typedef EGLBoolean (*choose_fn)(EGLDisplay, const EGLint *, EGLConfig *,
                                EGLint, EGLint *);
typedef EGLBoolean (*attrib_fn)(EGLDisplay, EGLConfig, EGLint, EGLint *);

#define MAX_RECORDED 256
static struct {
    EGLDisplay display;
    EGLConfig config;
} recorded[MAX_RECORDED];
static int recorded_count;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static bool announced;

static bool enabled(void) {
    const char *v = getenv("NHNE_EGL565_SHIM");
    return !(v && v[0] == '0' && v[1] == '\0');
}

static void record(EGLDisplay d, EGLConfig c) {
    pthread_mutex_lock(&lock);
    for (int i = 0; i < recorded_count; i++)
        if (recorded[i].display == d && recorded[i].config == c) {
            pthread_mutex_unlock(&lock);
            return;
        }
    if (recorded_count < MAX_RECORDED) {
        recorded[recorded_count].display = d;
        recorded[recorded_count].config = c;
        recorded_count++;
    }
    pthread_mutex_unlock(&lock);
}

static bool is_recorded(EGLDisplay d, EGLConfig c) {
    bool found = false;
    pthread_mutex_lock(&lock);
    for (int i = 0; i < recorded_count; i++)
        if (recorded[i].display == d && recorded[i].config == c) {
            found = true;
            break;
        }
    pthread_mutex_unlock(&lock);
    return found;
}

EGLBoolean eglChooseConfig(EGLDisplay display, const EGLint *attribs,
                           EGLConfig *configs, EGLint config_size,
                           EGLint *num_config) {
    static choose_fn real_fn;
    if (!real_fn)
        real_fn = (choose_fn)dlsym(RTLD_NEXT, "eglChooseConfig");
    if (!real_fn)
        return EGL_FALSE;
    if (!enabled() || !attribs)
        return real_fn(display, attribs, configs, config_size, num_config);

    /* Count pairs and look for an exact 5/6/5 request. */
    int pairs = 0, red = -1, green = -1, blue = -1;
    for (const EGLint *p = attribs; *p != EGL_NONE; p += 2) {
        pairs++;
        if (p[0] == EGL_RED_SIZE) red = p[1];
        if (p[0] == EGL_GREEN_SIZE) green = p[1];
        if (p[0] == EGL_BLUE_SIZE) blue = p[1];
        if (pairs > 64) break; /* not a sane attrib list; pass through */
    }
    if (red != 5 || green != 6 || blue != 5)
        return real_fn(display, attribs, configs, config_size, num_config);

    EGLint rewritten[2 * 64 + 1];
    memcpy(rewritten, attribs, sizeof(EGLint) * (2 * pairs + 1));
    for (int i = 0; i < pairs; i++)
        if (rewritten[2 * i] == EGL_RED_SIZE ||
            rewritten[2 * i] == EGL_GREEN_SIZE ||
            rewritten[2 * i] == EGL_BLUE_SIZE)
            rewritten[2 * i + 1] = 8;

    EGLBoolean ok = real_fn(display, rewritten, configs, config_size,
                            num_config);
    if (ok && configs && num_config && *num_config > 0) {
        EGLint n = *num_config < config_size ? *num_config : config_size;
        for (EGLint i = 0; i < n; i++)
            record(display, configs[i]);
        if (!announced) {
            announced = true;
            fprintf(stderr,
                    "[nhne] EGL: pedido RGB565 reescrito p/ RGB888 "
                    "(Mesa nao expoe 565); %d config(s)\n",
                    (int)*num_config);
        }
    }
    return ok;
}

EGLBoolean eglGetConfigAttrib(EGLDisplay display, EGLConfig config,
                              EGLint attribute, EGLint *value) {
    static attrib_fn real_fn;
    if (!real_fn)
        real_fn = (attrib_fn)dlsym(RTLD_NEXT, "eglGetConfigAttrib");
    if (!real_fn)
        return EGL_FALSE;
    EGLBoolean ok = real_fn(display, config, attribute, value);
    if (ok && value && enabled() && is_recorded(display, config)) {
        switch (attribute) {
        case EGL_RED_SIZE: *value = 5; break;
        case EGL_GREEN_SIZE: *value = 6; break;
        case EGL_BLUE_SIZE: *value = 5; break;
        case EGL_BUFFER_SIZE: *value = 16; break;
        default: break; /* alpha/depth/stencil/etc. stay truthful */
        }
    }
    return ok;
}

/* Overlays F1/F2 (monitor + configuracoes) — mesmo .so, ver arquivo. */
#include "nhne-overlay.c"
