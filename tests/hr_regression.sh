#!/bin/sh
# Regressao do espelho em alta resolucao: a saida deve ser IDENTICA para 0..4 threads.
# uso: sh tests/hr_regression.sh   (precisa de clang ou gcc; roda em x86 ou arm64)
set -e
CC=${CC:-cc}; D=$(mktemp -d); T=$(cd "$(dirname "$0")" && pwd); E=$T/../emu
$CC -O2 -w -I"$E" "$T/gpubench.c" "$E/gpu.c" -o "$D/gb" -pthread
$CC -O2 -w -I"$E" "$T/hrfeat.c"   "$E/gpu.c" -o "$D/hf" -pthread
fail=0
for combo in "1 1 0 1 1 1 0 0" "1 0 1 1 0 2 3 1" "0 1 0 1 1 1 2 2" "1 1 0 0 1 0 1 3"; do
  PS1_HR_THREADS=0 HR=4 "$D/hf" $combo "$D/a.bin" 1500 >/dev/null 2>&1
  PS1_HR_THREADS=4 HR=4 "$D/hf" $combo "$D/b.bin" 1500 >/dev/null 2>&1
  if cmp -s "$D/a.bin" "$D/b.bin"; then echo "ok   [$combo]"; else echo "FALHA [$combo]"; fail=1; fi
done
for cls in 0 1 2; do
  PS1_HR_THREADS=0 HR=6 HRDUMP="$D/s.bin" "$D/gb" $cls 3000 /dev/null >/dev/null 2>&1
  PS1_HR_THREADS=4 HR=6 HRDUMP="$D/p.bin" "$D/gb" $cls 3000 /dev/null >/dev/null 2>&1
  if cmp -s "$D/s.bin" "$D/p.bin"; then echo "ok   classe $cls (0 vs 4 threads)"; else echo "FALHA classe $cls"; fail=1; fi
done
rm -rf "$D"; exit $fail
