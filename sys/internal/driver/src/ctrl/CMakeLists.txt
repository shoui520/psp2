psp2_module(os0_kd_bootimage_ctrl KIND kernel COMPILER gcc48 SOURCES
	ctrl.c
)
target_compile_options(os0_kd_bootimage_ctrl PRIVATE -O3 -fno-inline-functions)
target_link_options(os0_kd_bootimage_ctrl PRIVATE
	"-Wl,--no-fix-cortex-a8")
