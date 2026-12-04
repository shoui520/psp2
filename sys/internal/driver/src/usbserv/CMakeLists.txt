psp2_module(os0_kd_bootimage_usbserv KIND kernel COMPILER gcc48 SOURCES
	usbserv.c
)
target_compile_options(os0_kd_bootimage_usbserv PRIVATE -O3)
