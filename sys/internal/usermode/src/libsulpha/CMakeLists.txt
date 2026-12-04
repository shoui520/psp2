psp2_module(vs0_sys_external_libsulpha KIND user COMPILER gcc48 SOURCES
	sulpha_agent.c
	libsulpha.c
	sulpha_codec.c
	sulpha_pool.c
	sulpha_server.c
	sulpha_platform.c
	sulpha_atomic.S
)
target_compile_options(vs0_sys_external_libsulpha PRIVATE -O3)
