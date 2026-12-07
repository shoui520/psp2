# one Sony build, shipped as os0:kd/usbstorvstor and inside bootimage (os0:kd/bootimage/usbstorvstor):
# the target is named from the rel
psp2_module(${PSP2_TARGET} KIND kernel COMPILER gcc48 SOURCES
	usbstorvstor.c
)
# Sony built this driver at -O3: the 11-byte prefix compare is fully peeled, the capability
# pairs are stored with vst2 and the zero fills are distributed loops (guarded memset); runs of
# constant byte stores stay scalar (devicePage), so no basic-block SLP
target_compile_options(${PSP2_TARGET} PRIVATE -fsigned-char -O3 -fno-tree-slp-vectorize)
