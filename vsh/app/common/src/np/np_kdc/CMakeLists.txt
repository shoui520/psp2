enable_language(CXX)
# np_kdc (vs0:sys/external/np_kdc.suprx), built by Sony with SNC 3.57 in C++, then SNC's weak
# forwarders and libSceNpDrm_stub's activation and RIF calls
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	np_kdc.cpp
	${PSP2_SRC}/sys/sdk/target/src/libsnc/weak_calls.c
	${PSP2_SRC}/sys/sdk/target/src/libSceNpDrm_stub/npdrm_act_stub.c
)
target_include_directories(${PSP2_TARGET} PRIVATE "${PSP2_SRC}/vsh/paf/include" "${PSP2_SRC}/vsh/paf")
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/libsnc/weak_calls.c
	PROPERTIES COMPILE_DEFINITIONS SNC_WEAK_CALLS_ON)
# libSceNpDrm_stub: an SDK library, built with GCC and without stack guards
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/libSceNpDrm_stub/npdrm_act_stub.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder")
