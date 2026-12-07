psp2_module(vs0_sys_external_libnaac KIND user COMPILER gcc48 SOURCES
	naac_math.c
	../../../../../toolchains/libgcc/udiv.S
	../../../../../toolchains/libgcc/idiv.S
	../../../../../toolchains/libgcc/dvmd_tls.S
	libm.c
	naac_round.S
	sqrt.c
	aacenc.c
	sce_aacenc.c
	resample.c
	bitbuf.c
	aacEnc/core/bitmux/enc/aac/bit_aac.c
	platform.c
	aacEnc/wrappers/enc/aac/cm_utils.c
	aacEnc/wrappers/enc/aac/prconfig.c
	aacEnc/wrappers/enc/aac/mp2aac/aacencifc.c
	aacEnc/core/bitmux/enc/aac/mp2aac/bit_enc.c
	aacEnc/core/psych/enc/common/vecutil.c
	aacEnc/core/psych/enc/aac/ms_decide.c
	aacEnc/core/psych/enc/aac/mp2aac/psymain.c
	aacEnc/core/bitmux/enc/aac/bitres.c
	aacEnc/core/quant/enc/aac/mp2aac/loopmain.c
	aacEnc/core/bitmux/enc/aac/bit_fram.c
	aacEnc/core/psych/enc/common/modbuf.c
	aacEnc/core/psych/enc/aac/cod_chan.c
	aacEnc/core/psych/enc/aac/ms_chan.c
	aacEnc/core/psych/enc/aac/psy_chan.c
	aacEnc/core/psych/enc/aac/psyconf.c
	aacEnc/core/psych/enc/aac/short_group.c
	aacEnc/core/psych/enc/aac/sw_cont.c
	aacEnc/core/psych/enc/aac/thr_chan.c
	aacEnc/core/psych/enc/aac/tns.c
	aacEnc/core/psych/enc/aac/window.c
	aacEnc/core/quant/enc/aac/quant.c
	aacEnc/core/psych/enc/aac/spread.c
	aacEnc/core/psych/enc/common/cb_param.c
	aacEnc/core/psych/enc/common/fifo_buf.c
	aacEnc/core/psych/enc/common/spectrum.c
	aacEnc/core/psych/enc/common/psyparam.c
	aacEnc/core/psych/enc/aac/calcwindow.c
	aacEnc/core/psych/enc/common/psytables.c
	aacEnc/core/quant/enc/aac/huffcount.c
	aacEnc/core/psych/enc/common/cfftn.c
)

target_include_directories(${PSP2_TARGET} PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
	../../../../../toolchains/libgcc
	../../../../../toolchains/libgcc/target
	../../../../../contrib/gcc-4.8-2014.05/gcc
	../../../../../contrib/gcc-4.8-2014.05/gcc/ginclude
	../../../../../contrib/gcc-4.8-2014.05/libgcc
	../../../../../contrib/gcc-4.8-2014.05/include)
# libgcc's division routines sit between the fast math and the platform layer
include(../../../../../toolchains/libgcc/lib1funcs.cmake)
gcc48_use_lib1funcs(${PSP2_TARGET})

# hard-float objects against the soft-float SDK stubs
target_link_options(${PSP2_TARGET} PRIVATE -Wl,--no-warn-mismatch)

set_source_files_properties(aacenc.c PROPERTIES COMPILE_OPTIONS "-mfloat-abi=hard")
set_source_files_properties(naac_math.c PROPERTIES COMPILE_OPTIONS "-mfloat-abi=hard;-fno-math-errno;-fno-tree-reassoc")
set_source_files_properties(sce_aacenc.c PROPERTIES COMPILE_OPTIONS "-mfloat-abi=hard;-funroll-loops;-ftree-vectorize;-fvect-cost-model;-mvectorize-with-neon-double;-fprefetch-loop-arrays;--param=simultaneous-prefetches=2;--param=max-unroll-times=4")
set_source_files_properties(
	libm.c
	sqrt.c
	resample.c
	bitbuf.c
	aacEnc/core/bitmux/enc/aac/bit_aac.c
	platform.c
	aacEnc/wrappers/enc/aac/cm_utils.c
	aacEnc/wrappers/enc/aac/prconfig.c
	aacEnc/wrappers/enc/aac/mp2aac/aacencifc.c
	aacEnc/core/bitmux/enc/aac/mp2aac/bit_enc.c
	aacEnc/core/psych/enc/common/vecutil.c
	aacEnc/core/psych/enc/aac/ms_decide.c
	aacEnc/core/psych/enc/aac/mp2aac/psymain.c
	aacEnc/core/bitmux/enc/aac/bitres.c
	aacEnc/core/quant/enc/aac/mp2aac/loopmain.c
	aacEnc/core/bitmux/enc/aac/bit_fram.c
	aacEnc/core/psych/enc/common/modbuf.c
	aacEnc/core/psych/enc/aac/cod_chan.c
	aacEnc/core/psych/enc/aac/ms_chan.c
	aacEnc/core/psych/enc/aac/psy_chan.c
	aacEnc/core/psych/enc/aac/psyconf.c
	aacEnc/core/psych/enc/aac/short_group.c
	aacEnc/core/psych/enc/aac/sw_cont.c
	aacEnc/core/psych/enc/aac/thr_chan.c
	aacEnc/core/psych/enc/aac/tns.c
	aacEnc/core/psych/enc/aac/window.c
	aacEnc/core/quant/enc/aac/quant.c
	aacEnc/core/psych/enc/aac/spread.c
	aacEnc/core/psych/enc/common/cb_param.c
	aacEnc/core/psych/enc/common/fifo_buf.c
	aacEnc/core/psych/enc/common/spectrum.c
	aacEnc/core/psych/enc/common/psyparam.c
	aacEnc/core/psych/enc/aac/calcwindow.c
	aacEnc/core/psych/enc/common/psytables.c
	aacEnc/core/quant/enc/aac/huffcount.c
	aacEnc/core/psych/enc/common/cfftn.c
	PROPERTIES COMPILE_OPTIONS "-mfloat-abi=hard;-funroll-loops;-ftree-vectorize;-fvect-cost-model;-mvectorize-with-neon-double;-fprefetch-loop-arrays;--param=simultaneous-prefetches=2;--param=max-unroll-times=4;--param=max-completely-peeled-insns=1000;-fno-aggressive-loop-optimizations")
