#!/bin/sh
# v35: teste da velocidade de emulacao (esticador de audio + SPU). Nao precisa de BIOS.  Uso: sh tests/speed_test.sh
D=$(cd "$(dirname "$0")/.." && pwd); E="$D/emu"; W=$(mktemp -d)
gcc -O2 -w -I"$E" "$E"/cpu.c "$E"/bus.c "$E"/cd.c "$E"/sio.c "$E"/gte.c "$E"/gpu.c "$E"/spu.c "$E"/xa.c "$E"/mdec.c "$E"/chd.c "$E"/lzma_raw.c "$E"/psx.c "$E"/fastboot.c "$E"/savestate.c "$D/tests/speed_test.c" -o "$W/spd" -lz -lpthread -lm || exit 2
"$W/spd"; r=$?; rm -rf "$W"; exit $r
