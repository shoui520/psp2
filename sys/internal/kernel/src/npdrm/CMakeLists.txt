# generated skeleton (T2): stub bodies, original module/export/import tables
psp2_module(os0_kd_bootimage_npdrm KIND kernel COMPILER gcc48 SOURCES
	package_core.c
	package.c
	npdrm.c
	../../../driver/src/msif/msif_ecdsa.c
)
# Sony built the package core library (0x81000000..0x8100585f) separately with
# -O3 -funroll-loops -fprefetch-loop-arrays (NEON vectorization + unrolling),
# while the kernel wrapper file (package.c, 0x81005860..0x810074af) stays at -O2.
set_source_files_properties(package_core.c PROPERTIES
	COMPILE_OPTIONS "-O3;-funroll-loops;-fprefetch-loop-arrays;-fno-tree-loop-distribute-patterns")
# npdrm's copy of the shared ECC file verifies the activation data with the 160-bit
# parameters (5 words, 20-byte digest), not msif's 224-bit ones.
set_source_files_properties(../../../driver/src/msif/msif_ecdsa.c PROPERTIES
	COMPILE_DEFINITIONS "MSIF_ECDSA_VERIFY_WORDS=5;MSIF_ECDSA_VERIFY_BYTES=20")
