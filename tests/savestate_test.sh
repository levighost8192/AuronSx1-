#!/bin/sh
# v32: teste do save state. uso: sh tests/savestate_test.sh BIOS.BIN [disco.iso|-] [quadros_total] [passo] [duracao]
# Compila o nucleo + tests/savestate_test.c e roda: determinismo (varios pontos), outro processo, e erros.
set -e; T=$(cd "$(dirname "$0")" && pwd); E="$T/../emu"; B=$1; D=${2:--}; TOT=${3:-1500}; STEP=${4:-97}; M=${5:-90}; W=$(mktemp -d)
gcc -O2 -w -D_FILE_OFFSET_BITS=64 -I"$E" "$E"/cpu.c "$E"/bus.c "$E"/cd.c "$E"/sio.c "$E"/gte.c "$E"/gpu.c "$E"/spu.c "$E"/xa.c "$E"/mdec.c "$E"/chd.c "$E"/lzma_raw.c "$E"/psx.c "$E"/fastboot.c "$E"/savestate.c "$T/savestate_test.c" -o "$W/sst" -lz -lpthread
export MEMCARD="$W/card.mcr" STATEFILE="$W/s.state"; fail=0
"$W/sst" "$B" "$D" $TOT $STEP $M || fail=1
"$W/sst" "$B" "$D" rec 700 120 "$W/r.state" "$W/r.hash" && cp "$W/card.mcr" "$W/card_rec.mcr" && MEMCARD="$W/card2.mcr" "$W/sst" "$B" "$D" rep 700 120 "$W/r.state" "$W/r.hash" || fail=1
"$W/sst" "$B" "$D" err || fail=1
rm -rf "$W"; exit $fail
