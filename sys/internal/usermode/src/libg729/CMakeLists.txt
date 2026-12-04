psp2_module(vs0_sys_external_libg729 KIND user COMPILER gcc48 SOURCES
	g729_api.c
	g729_bits.c
	g729_lpc.c
	g729_acelp.c
	g729_pitch_gain.c
	g729_cng_vad.c
	g729_bwd_post.c
	g729_taming_phdisp.c
	g729_annex_e_search.c
	g729_coder.c
	g729_decoder.c
	g729_tables.c
	g729_math.c
)
target_compile_options(vs0_sys_external_libg729 PRIVATE -O3 -funroll-loops -fno-tree-loop-distribute-patterns -fno-builtin)
