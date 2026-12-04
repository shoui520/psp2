psp2_module(os0_kd_bootimage_ds3 KIND kernel COMPILER gcc48 SOURCES
	ds3_usb.c
	ds3_main.c
	ds3_manager.c
	ds3_bdremocon.c
)
target_compile_options(os0_kd_bootimage_ds3 PRIVATE -O3)
