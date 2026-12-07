psp2_module(vs0_sys_external_libsulpha KIND user COMPILER gcc48 SOURCES
	sulpha_agent.c
	sulpha_allocator.c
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

# libsulpha passes floats in VFP registers (the hard-float calling convention), like libngs.
# The vectorizer runs with its cost model: it leaves the code scalar, but its analysis 8-aligns
# the stack slots of locals it looks at, which Sony's frames show.
# Sony's inliner treats a call edge that runs at most 1% as often as the function entry as cold
# (sulphaProtoSetState stays out of line at exactly those sites): hot-bb-frequency-fraction=100.
set_source_files_properties(
	sulpha_agent.c
	sulpha_allocator.c
	libsulpha.c
	sulpha_codec.c
	sulpha_protocol.c
	sulpha_server.c
	sulpha_string.c
	sulpha_listener.c
	sulpha_platform.c
	sulpha_file_capture.c
	sulpha_clib.c
	sulpha_system.c
	PROPERTIES COMPILE_OPTIONS "-mfloat-abi=hard;-fprefetch-loop-arrays;-ftree-vectorize;-fvect-cost-model;--param=hot-bb-frequency-fraction=100"
)

# the heap's block links and counters reload across each other's stores: built without strict aliasing
set_source_files_properties(sulpha_pool.c
	PROPERTIES COMPILE_OPTIONS "-mfloat-abi=hard;-fprefetch-loop-arrays;-ftree-vectorize;-fvect-cost-model;--param=hot-bb-frequency-fraction=100;-fno-strict-aliasing")

target_link_options(${PSP2_TARGET} PRIVATE -Wl,--no-warn-mismatch)
