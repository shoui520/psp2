psp2_module(os0_kd_bootimage_usbmtp KIND kernel COMPILER gcc48 SOURCES
	usbmtp.c
)
target_compile_options(os0_kd_bootimage_usbmtp PRIVATE -O3)
