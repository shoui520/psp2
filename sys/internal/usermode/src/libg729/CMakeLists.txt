# One file per address range of Sony's link order (Sony's file names are unknown;
# the ITU-T G.729 Annex C+ reference files the ranges follow give the names).
psp2_module(vs0_sys_external_libg729 KIND user COMPILER gcc48 SOURCES
	g729_api.c
	g729_coder.c
	g729_decoder.c
	g729_bits.c
	g729_dec_sid.c
	g729_dec_cng.c
	g729_qsidgain.c
	g729_filter.c
	g729_lpcfunc.c
	g729_p_parity.c
	g729_calcexc.c
	g729_lspgetq.c
	g729_pred_lt3.c
	g729_dtx.c
	g729_cod_ld8c.c
	g729_pitch.c
	g729_qua_gain.c
	g729_cor_func.c
	g729_qsidlsf.c
	g729_dec_ld8c.c
	g729_post_pro.c
	g729_lag_control.c
	g729_de_acelp.c
	g729_dec_gain.c
	g729_pst.c
	g729_dec_lag3.c
	g729_lspdec.c
	g729_lpc.c
	g729_phdisp.c
	g729_bwfwfunc.c
	g729_lpccp.c
	g729_taming.c
	g729_gainpred.c
	g729_acelp.c
	g729_pwf.c
	g729_qua_lsp.c
	g729_bwfw.c
	g729_mus_dtct.c
	g729_vad.c
	g729_tables.c
	g729_math.c
)

set_source_files_properties(g729_api.c
	PROPERTIES COMPILE_OPTIONS "-fno-tree-reassoc")
set_source_files_properties(g729_coder.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-fno-tree-reassoc;-fno-math-errno")
set_source_files_properties(g729_decoder.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-fno-tree-reassoc;-fno-math-errno")
set_source_files_properties(g729_bits.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-fno-tree-reassoc;-fno-math-errno")
set_source_files_properties(g729_dec_sid.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-fno-tree-reassoc;-fno-math-errno")
set_source_files_properties(g729_dec_cng.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-fno-tree-reassoc;-fno-math-errno")
set_source_files_properties(g729_qsidgain.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-fno-tree-reassoc;-fno-math-errno")
set_source_files_properties(g729_p_parity.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-fno-tree-reassoc;-fno-math-errno")
set_source_files_properties(g729_calcexc.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-fno-tree-reassoc;-fno-math-errno")
set_source_files_properties(g729_dtx.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-fno-tree-reassoc;-fno-math-errno")
# the coder and decoder state resets unroll their clearing loops whole
set_source_files_properties(g729_cod_ld8c.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=4;-fpeel-loops;--param=max-completely-peel-times=32;-fno-tree-reassoc;-fno-math-errno")
set_source_files_properties(g729_qsidlsf.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-fno-tree-reassoc;-fno-math-errno")
set_source_files_properties(g729_dec_ld8c.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=4;-fpeel-loops;--param=max-completely-peel-times=32;-fno-ivopts;-fno-tree-reassoc;-fno-math-errno")
set_source_files_properties(g729_post_pro.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-fno-tree-reassoc;-fno-math-errno")
set_source_files_properties(g729_dec_gain.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-ffast-math")
set_source_files_properties(g729_pst.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-fno-tree-reassoc;-fno-math-errno")
set_source_files_properties(g729_filter.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;--param=max-completely-peeled-insns=400;-ffinite-math-only;-fno-signed-zeros;-fno-trapping-math;-fno-math-errno")
set_source_files_properties(g729_lpcfunc.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;--param=max-completely-peeled-insns=400;-ffinite-math-only;-fno-signed-zeros;-fno-trapping-math;-fno-math-errno")
set_source_files_properties(g729_lspgetq.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;--param=max-completely-peeled-insns=400;-ffinite-math-only;-fno-signed-zeros;-fno-trapping-math;-fno-math-errno")
set_source_files_properties(g729_pred_lt3.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;--param=max-completely-peeled-insns=400;-ffinite-math-only;-fno-signed-zeros;-fno-trapping-math;-fno-math-errno")
set_source_files_properties(g729_lspdec.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;--param=max-completely-peeled-insns=400;-ffinite-math-only;-fno-signed-zeros;-fno-trapping-math;-fno-math-errno")
set_source_files_properties(g729_lpc.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;--param=max-completely-peeled-insns=400;-ffinite-math-only;-fno-signed-zeros;-fno-trapping-math;-fno-math-errno")
set_source_files_properties(g729_lag_control.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-ffast-math;-fno-if-conversion2")
set_source_files_properties(g729_de_acelp.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-ffast-math")
set_source_files_properties(g729_phdisp.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-ffast-math")
set_source_files_properties(g729_bwfwfunc.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-ffast-math")
# EnerDb's log2 test is an unordered vcmpe/blt (trapping, NaN-aware compare) and its
# zero-length window joins the shared tail (no jump threading or cross jumping).
set_source_files_properties(g729_lpccp.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-ffast-math;-fno-finite-math-only;-ftrapping-math;-fno-tree-dominator-opts;-fno-crossjumping")
# the taming zone loop keeps its signed bound test and branches round the empty zone
set_source_files_properties(g729_taming.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-ffast-math;-fwrapv;-fno-if-conversion2")
set_source_files_properties(g729_gainpred.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;--param=max-completely-peeled-insns=400;-ffinite-math-only;-fno-signed-zeros;-fno-trapping-math;-fno-math-errno")
set_source_files_properties(g729_acelp.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-ffast-math")
set_source_files_properties(g729_pwf.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-ffast-math")
set_source_files_properties(g729_bwfw.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-ffast-math")
set_source_files_properties(g729_mus_dtct.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-ffast-math")
set_source_files_properties(g729_vad.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-ffast-math")
set_source_files_properties(g729_pitch.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-ffast-math;-fno-tree-sink")
set_source_files_properties(g729_qua_gain.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-ffast-math;-fno-tree-sink")
set_source_files_properties(g729_cor_func.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-ffast-math;-fno-tree-sink")
set_source_files_properties(g729_dec_lag3.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-ffast-math;-fno-tree-sink")
set_source_files_properties(g729_qua_lsp.c
	PROPERTIES COMPILE_OPTIONS "-O2;-funroll-loops;--param=max-unroll-times=2;-ffast-math;-fno-tree-sink")
set_source_files_properties(g729_math.c
	PROPERTIES COMPILE_OPTIONS "-fno-math-errno;-fno-tree-reassoc")
