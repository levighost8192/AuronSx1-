# Build desktop de teste:  make && ./emu_test SCPH1001.BIN jogo.chd 3000 saida "" 500
CC ?= gcc
SRC = cpu.c bus.c cd.c sio.c gte.c gpu.c spu.c xa.c mdec.c chd.c lzma_raw.c psx.c fastboot.c savestate.c emu_test.c
emu_test: $(SRC) emu.h psx.h gpu_hr.inc
	$(CC) -O2 -w -D_FILE_OFFSET_BITS=64 -I. $(SRC) -o emu_test -lz -lpthread
clean: ; rm -f emu_test
