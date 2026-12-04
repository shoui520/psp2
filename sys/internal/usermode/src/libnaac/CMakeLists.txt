set(NAAC_DSP_SOURCES
	aacEnc/core/bitmux/enc/aac/bit_aac.c
	aacEnc/core/bitmux/enc/aac/bit_syntax.c
	aacEnc/core/bitmux/enc/aac/huff_tables.c
	aacEnc/wrappers/enc/aac/cm_utils.c
	aacEnc/wrappers/enc/aac/prconfig.c
	aacEnc/wrappers/enc/aac/mp2aac/aacencifc.c
	aacEnc/core/bitmux/enc/aac/mp2aac/bit_enc.c
	aacEnc/core/psych/enc/aac/mp2aac/psymain.c
	aacEnc/core/quant/enc/aac/mp2aac/loopmain.c
	aacEnc/core/quant/enc/aac/quant_engine.c
	aacEnc/core/quant/enc/aac/pns_is.c
	aacEnc/core/quant/enc/aac/quant_lut.c
	aacEnc/core/bitmux/enc/aac/bit_fram.c
	aacEnc/core/psych/enc/aac/cod_chan.c
	aacEnc/core/psych/enc/aac/ms_chan.c
	aacEnc/core/psych/enc/aac/psy_chan.c
	aacEnc/core/psych/enc/aac/psy_polar.c
	aacEnc/core/psych/enc/aac/psy_short.c
	aacEnc/core/psych/enc/aac/mdct_bank.c
	aacEnc/core/psych/enc/aac/sw_cont.c
	aacEnc/core/psych/enc/aac/thr_chan.c
	aacEnc/core/psych/enc/aac/tns.c
	aacEnc/core/psych/enc/aac/window.c
	aacEnc/core/psych/enc/common/cb_param.c
	aacEnc/core/psych/enc/common/fifo_buf.c
	aacEnc/core/psych/enc/common/psyparam.c
	aacEnc/core/psych/enc/common/psy_tables.c
	aacEnc/core/psych/enc/aac/calcwindow.c
)

psp2_module(vs0_sys_external_libnaac KIND user COMPILER gcc48 SOURCES
	sce_aacenc.c
	${NAAC_DSP_SOURCES}
)

set_source_files_properties(${NAAC_DSP_SOURCES} PROPERTIES
	COMPILE_OPTIONS "-O3;-funroll-loops;-fno-tree-loop-distribute-patterns;-fno-builtin"
)
