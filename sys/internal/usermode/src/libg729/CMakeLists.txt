psp2_module(vs0_sys_external_libg729 KIND user COMPILER gcc48 SOURCES
	g729_api.c
	g729_bits.c
	g729_lpc.c
	g729_coder.c
	g729_decoder.c
	g729_dsp.c
	g729_pitch.c
	g729_tables.c
	g729_math.c
)

set_source_files_properties(g729_api.c PROPERTIES COMPILE_OPTIONS "-fno-tree-reassoc")
set_source_files_properties(g729_bits.c g729_coder.c g729_decoder.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-fno-tree-reassoc;-fno-math-errno")
set_source_files_properties(g729_lpc.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;--param=max-completely-peeled-insns=400;-ffinite-math-only;-fno-signed-zeros;-fno-trapping-math;-fno-math-errno")
set_source_files_properties(g729_dsp.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-ffast-math")
set_source_files_properties(g729_pitch.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-ffast-math;-fno-tree-sink")
set_source_files_properties(g729_math.c PROPERTIES COMPILE_OPTIONS "-fno-math-errno;-fno-tree-reassoc")
