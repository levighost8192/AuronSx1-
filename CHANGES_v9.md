# ps1emu v9 — áudio da BIOS (reverb do SPU)

## Problema
O som de boot da BIOS (vinheta + acorde do logo PlayStation) saía "seco" e cortado.

## Causa
A BIOS configura o reverb do SPU (preset "Hall": registradores 0x1F801DC0-0x1F801DFE, mBASE=0xE128, volume de saída vLOUT/vROUT=0x5EBC,
EON ligado nas vozes, SPUCNT bit 7). O SPU do emulador não implementava reverb: ele só somava as vozes.

## Correções (spu.c)
- Reverb completo no padrão do PS1: 4 filtros IIR de reflexão (mesmo lado e lado oposto), 4 comb, 2 all-pass, na área de trabalho
  que vai de mBASE ao fim da RAM do SPU, com wrap e endereço corrente que avança 1 palavra por passo.
- Roda a 22,05 kHz. Entrada e saída são reamostradas com o FIR de 39 taps (entrada: >>15; saída com zeros inseridos: >>14).
- Entrada do reverb: vozes com EON (0x1D98/0x1D9A) e CD/XA quando SPUCNT bit 2 está ligado. Saída somada antes do volume master.
- Escrever mBASE (0x1DA2) reinicia o endereço corrente. Reverb desligado (SPUCNT bit 7 = 0) não escreve na RAM e não consome CPU.
- Buffer de áudio: o produtor não mexe mais em `rr` (corrida entre threads); se o atraso passar de ~140 ms o consumidor salta
  para ~46 ms em vez de deixar o som atrasado para sempre.

## Resultado (BIOS SCPH1001, sem disco, Linux)
Antes: som parava em ~7,5 s. Agora: cauda de reverb até ~8 s, decai a zero sem ruído, sem instabilidade (pico no acorde do logo = limite 16 bits).
CTR continua passando da tela "Presents" até o menu. O app Android NÃO foi recompilado aqui (só C foi alterado).

## Ainda não implementado no SPU
Interpolação gaussiana (usa linear), ruído, modulação de pitch (FM), varredura de volume (bit 15 vira volume máximo), reverb com IRQ.
