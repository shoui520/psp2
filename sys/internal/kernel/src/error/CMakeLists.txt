# os0:kd/bootimage/error - system error history and error code strings
psp2_module(os0_kd_bootimage_error KIND kernel COMPILER gcc48 SOURCES
	error.c
)
target_compile_options(os0_kd_bootimage_error PRIVATE -O3)
