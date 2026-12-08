#!/bin/sh
# v20: o boot rapido deve honrar EVENT do SYSTEM.CNF como o boot normal (hexadecimal). Gera um disco sintetico bootavel
# (a BIOS reserva 5 eventos para si: o EXE abre EVENT-5, no maximo 40) com um EXE que abre 40 eventos e guarda quantos abriu em 0x80101000.
# uso: sh tests/fastboot_conf_test.sh SCPH1001.BIN   (precisa de emu/emu_test compilado: make -C emu)
set -e; T=$(cd "$(dirname "$0")" && pwd); B=$1; D=$(mktemp -d); fail=0
for ev in 10 20 32; do python3 "$T/mkdisc_conf.py" $ev "$D/e.iso" >/dev/null
  FASTBOOT=1 RAMDUMP="$D/r.bin" "$T/../emu/emu_test" "$B" "$D/e.iso" 800 >/dev/null 2>&1
  n=$(python3 -c "import struct;print(struct.unpack_from('<I',open('$D/r.bin','rb').read(),0x101000)[0])")
  want=$(python3 -c "print(min(40,0x$ev-5))")
  if [ "$n" = "$want" ]; then echo "ok   EVENT=$ev (hex): $n eventos"; else echo "FALHA EVENT=$ev: abriu $n, esperado $want"; fail=1; fi; done
exit $fail
