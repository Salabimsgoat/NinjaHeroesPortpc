#!/bin/sh
# Compila o menu nativo (C + SDL2). Requer: gcc, headers SDL2 e zlib.
set -eu
cd "$(dirname "$0")"
exec make "$@"
