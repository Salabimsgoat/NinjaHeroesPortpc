# Shim EGL565 + overlays F1/F2 (um .so so, LD_PRELOAD pelo run-game.sh)
# Uso: make            -> libnhne-egl565.so aqui
#      make install    -> copia p/ ../appdir/usr/lib/nhne/ (arvore do AppImage)
CC ?= cc
CFLAGS ?= -O2 -fPIC -Wall -Wextra -Wno-unused-parameter
libnhne-egl565.so: nhne-egl565.c nhne-overlay.c nhne-font.h
	$(CC) $(CFLAGS) -shared -o $@ nhne-egl565.c -ldl -lpthread
install: libnhne-egl565.so
	cp libnhne-egl565.so ../appdir/usr/lib/nhne/libnhne-egl565.so
clean:
	rm -f libnhne-egl565.so
