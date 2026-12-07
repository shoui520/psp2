# one Sony build, shipped as os0:kd/usbstor and inside bootimage (os0:kd/bootimage/usbstor):
# the target is named from the rel
psp2_module(${PSP2_TARGET} KIND kernel COMPILER gcc48 SOURCES
	usbstor.c
)
# Sony built this driver at -O3 with signed char (same as usbstorvstor): the identity strings are
# tested with ldrsb; 7 exact + 12 proven of 26 against 5 + 9 at -O2. Strict aliasing is off:
# startStorage reads the function pointer again after clearing the busy byte
target_compile_options(${PSP2_TARGET} PRIVATE -O3 -fsigned-char -fno-strict-aliasing)
