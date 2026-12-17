enable_language(CXX)
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml)
set(email_sdk ${PSP2_SRC}/sys/sdk/target/src)
set(email_crypto
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S
	${email_sdk}/hmac/libhmac.c
	${email_sdk}/md5/libmd5.c
	${email_sdk}/md5/md5.S
)
psp2_module(vs0_app_NPXS10072_email_engine KIND user COMPILER snc SOURCES
	email_engine.c
	IbisMailEngine/src/IbisMailEngine/PRXMain.cpp
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${email_crypto}
	${email_sdk}/sfmt19937/sfmt19937.c
)
set_source_files_properties(${email_crypto} PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)
set_source_files_properties(
	${email_sdk}/hmac/libhmac.c
	${email_sdk}/md5/libmd5.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	PROPERTIES COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder")
set_property(SOURCE ${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	APPEND PROPERTY COMPILE_OPTIONS -O3 -fprefetch-loop-arrays -fno-tree-loop-distribute-patterns)
