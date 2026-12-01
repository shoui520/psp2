# SceSasUser (vs0:sys/external/libsas.suprx), built by Sony with GCC 4.8.
set(sas_SOURCES
	as/as.c
	as/as_buss.c
	as/as_core.c
	as/as_rack.c
	as/as_util.c
	as/as_math.c
	as/as_task.c
	as/as_master.c
	as/as_mixer.c
	as/as_reverb.c
	as/as_synth.c
	as/as_synth_voice.c
	sas.c
	sas_internal.c
)

psp2_module(vs0_sys_external_libsas KIND user COMPILER gcc48 SOURCES
	../../../../../toolchains/libgcc/udiv.S
	../../../../../toolchains/libgcc/idiv.S
	../../../../../toolchains/libgcc/dvmd_tls.S
	../../../../../toolchains/libgcc/addsubsf3.S
	../../../../../toolchains/libgcc/ldivmod.S
	${sas_SOURCES}
	libsas.c
	../../../../../toolchains/libgcc/ldivmod64.c
	../../../../../toolchains/libgcc/div64.c
)

target_include_directories(vs0_sys_external_libsas PRIVATE
	../../../../../toolchains/libgcc
	../../../../../toolchains/libgcc/target
	../../../../../contrib/gcc-4.8-2014.05/gcc
	../../../../../contrib/gcc-4.8-2014.05/gcc/ginclude
	../../../../../contrib/gcc-4.8-2014.05/libgcc
	../../../../../contrib/gcc-4.8-2014.05/include
)
include(../../../../../toolchains/libgcc/lib1funcs.cmake)
gcc48_use_lib1funcs(vs0_sys_external_libsas)
set_source_files_properties(${sas_SOURCES} PROPERTIES
	COMPILE_OPTIONS "-O3;-fdelete-null-pointer-checks;-mfloat-abi=hard;-fsigned-char;-ffunction-sections;-fdata-sections"
)
set_source_files_properties(libsas.c PROPERTIES
	COMPILE_OPTIONS "-O2;-fno-builtin;-mfloat-abi=hard;-ffunction-sections;-fdata-sections"
)
set_source_files_properties(
	../../../../../toolchains/libgcc/ldivmod64.c
	../../../../../toolchains/libgcc/div64.c
	PROPERTIES COMPILE_OPTIONS "-O2;-fno-stack-protector;-fbuilding-libgcc;-mfloat-abi=hard;-ffunction-sections;-fdata-sections"
	COMPILE_DEFINITIONS "IN_LIBGCC2"
)
target_compile_definitions(vs0_sys_external_libsas PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_sys_external_libsas PRIVATE -Wl,--gc-sections)
