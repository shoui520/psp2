# one Sony build, shipped as os0:kd/usbpspcm and inside bootimage (os0:kd/bootimage/usbpspcm):
# the target is named from the rel
psp2_module(${PSP2_TARGET} KIND kernel COMPILER gcc48 SOURCES
	usbpspcm.c
	usbpspcm_connect.c
)
# Sony built this driver at -O3: its fixed-count channel loops are fully unrolled and the
# paired notify flags are set with one NEON vorr
set_source_files_properties(usbpspcm.c usbpspcm_connect.c PROPERTIES COMPILE_OPTIONS "-O3")
