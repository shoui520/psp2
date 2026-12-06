psp2_module(vs0_sys_external_libsulpha KIND user COMPILER gcc48 SOURCES
	sulpha_agent.c
	libsulpha.c
	sulpha_codec.c
	sulpha_pool.c
	sulpha_protocol.c
	sulpha_server.c
	sulpha_string.c
	sulpha_listener.c
	sulpha_platform.c
	sulpha_file_capture.c
	sulpha_clib.c
	sulpha_system.c
	sulpha_atomic.S
)

# libsulpha passes floats in VFP registers (the hard-float calling convention), like libngs
set_source_files_properties(
	sulpha_agent.c
	libsulpha.c
	sulpha_codec.c
	sulpha_pool.c
	sulpha_protocol.c
	sulpha_server.c
	sulpha_string.c
	sulpha_listener.c
	sulpha_platform.c
	sulpha_file_capture.c
	sulpha_clib.c
	sulpha_system.c
	PROPERTIES COMPILE_OPTIONS "-mfloat-abi=hard;-fprefetch-loop-arrays"
)

target_link_options(${PSP2_TARGET} PRIVATE -Wl,--no-warn-mismatch)
