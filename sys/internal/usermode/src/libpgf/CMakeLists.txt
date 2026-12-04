# SceLibPgf (vs0:sys/external/libpgf.suprx), built by Sony with GCC: the SDK's SHA-1 library
# is linked in with it (the font cache key).
psp2_module(${PSP2_TARGET} KIND user COMPILER gcc48 SOURCES
	../../../../sdk/target/src/sha1/libsha1.c
	../../../kernel/src/sysmem/sha1_transform.S
	../../../../../toolchains/libgcc/udiv.S
	../../../../../toolchains/libgcc/idiv.S
	../../../../../toolchains/libgcc/dvmd_tls.S
	libpgf.c
)
target_include_directories(${PSP2_TARGET} PRIVATE
	../../../../../toolchains/libgcc
	../../../../../toolchains/libgcc/target
	../../../../../contrib/gcc-4.8-2014.05/gcc
	../../../../../contrib/gcc-4.8-2014.05/gcc/ginclude
	../../../../../contrib/gcc-4.8-2014.05/libgcc
	../../../../../contrib/gcc-4.8-2014.05/include)
include(../../../../../toolchains/libgcc/lib1funcs.cmake)
gcc48_use_lib1funcs(${PSP2_TARGET})
# The SDK's libSceSha1, built with GCC and without stack guards
set_source_files_properties(../../../../sdk/target/src/sha1/libsha1.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections")
set_source_files_properties(../../../kernel/src/sysmem/sha1_transform.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)
# libpgf passes floats in VFP registers (the hard-float calling convention) and builds with -O3
set_source_files_properties(libpgf.c
	PROPERTIES COMPILE_OPTIONS "-O3;-mfloat-abi=hard")
# GNU ld warns when linking soft-float libsha1 with hard-float libpgf unless suppressed
target_link_options(${PSP2_TARGET} PRIVATE -Wl,--no-warn-mismatch)
