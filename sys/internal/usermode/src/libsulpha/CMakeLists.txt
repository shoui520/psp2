psp2_module(vs0_sys_external_libsulpha KIND user COMPILER gcc48 SOURCES
	sulpha_agent.c
	libsulpha.c
	sulpha_codec.c
	sulpha_pool.c
	sulpha_server.c
	sulpha_platform.c
	sulpha_atomic.S
)

# libsulpha passes floats in VFP registers (the hard-float calling convention), like libngs
set_source_files_properties(
	sulpha_agent.c
	libsulpha.c
	sulpha_codec.c
	sulpha_pool.c
	sulpha_server.c
	sulpha_platform.c
	PROPERTIES COMPILE_OPTIONS "-mfloat-abi=hard"
)

target_link_options(${PSP2_TARGET} PRIVATE -Wl,--no-warn-mismatch)
