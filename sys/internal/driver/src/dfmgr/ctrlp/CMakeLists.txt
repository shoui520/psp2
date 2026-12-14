# Sony built this module at -O3 without inlining non-inline functions and without
# strict aliasing: applyTouch and ringAdvanceWrite unroll their small fixed loops.
set(MODULE_COMPILE_OPTIONS -O3 -fno-inline-functions -fno-strict-aliasing)
psp2_module(os0_kd_deci4p_ctrlp KIND kernel COMPILER gcc48 SOURCES deci4p_ctrlp.c)
