psp2_module(os0_kd_bootimage_umass KIND kernel COMPILER gcc48 SOURCES umass.c)
target_compile_options(os0_kd_bootimage_umass PRIVATE -O3 -fsigned-char)
