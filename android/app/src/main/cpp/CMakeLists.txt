cmake_minimum_required(VERSION 3.18)
project(ps1emu C CXX)
set(CORE ${CMAKE_CURRENT_SOURCE_DIR}/../../../../../emu)
add_library(ps1emu SHARED native-lib.cpp
  ${CORE}/cpu.c ${CORE}/bus.c ${CORE}/cd.c ${CORE}/sio.c ${CORE}/gte.c ${CORE}/gpu.c ${CORE}/spu.c ${CORE}/xa.c ${CORE}/mdec.c ${CORE}/chd.c ${CORE}/lzma_raw.c ${CORE}/psx.c ${CORE}/fastboot.c ${CORE}/savestate.c)
target_include_directories(ps1emu PRIVATE ${CORE})
target_compile_options(ps1emu PRIVATE -O2 -w -fno-strict-aliasing -D_FILE_OFFSET_BITS=64)
target_link_libraries(ps1emu log z)
