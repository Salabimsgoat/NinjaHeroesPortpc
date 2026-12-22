CC ?= gcc
# baseline x86-64 (sem AVX2): roda no i5-2450M/HD3000 e em qualquer x86_64
CFLAGS ?= -O2 -march=x86-64 -mtune=generic -Wall -Wextra -Wno-unused-function
CPPFLAGS += -D_REENTRANT
LDLIBS = -lSDL2 -lz -lm -ldl -lpthread
# rpath p/ libs embutidas ao lado do binario (menu/libs/)
LDFLAGS += -Wl,-rpath,'$$ORIGIN/libs'

nhne-menu: src/main.c src/stb_truetype.h src/stb_image.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ src/main.c $(LDFLAGS) $(LDLIBS)

.PHONY: clean
clean:
	rm -f nhne-menu
