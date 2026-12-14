enable_language(CXX)
# SceNpSignaling (vs0:sys/external/np_signaling.suprx), built by Sony with SNC 3.57
# and statically linked against libSceHmac (SHA-1), libSceSha1, and libsnc.
psp2_module(vs0_sys_external_np_signaling KIND user COMPILER snc SOURCES
	np_signaling_api.c
	np_signaling_core.c
	np_signaling_echo.c
	np_signaling_proto.c
	np_signaling_imps.c
	net_stun.c
	np_signaling_raw_msg.cpp
	../../../../../../sys/sdk/target/src/hmac/sha1.c
	../../../../../../sys/sdk/target/src/hmac/libhmac.c
	../../../../../../sys/sdk/target/src/sha1/libsha1.c
	../../../../../../sys/internal/kernel/src/sysmem/sha1_transform.S
	../../../../../../sys/sdk/target/src/libsnc/i64ops.c
	../../../../../../sys/sdk/target/src/libsnc/i32ops.c
	../../../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
	../../../../../../sys/sdk/target/src/libsnc/aeabi_div0.c
)
target_include_directories(vs0_sys_external_np_signaling PRIVATE
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/sys/sdk/target/src/hmac"
)
target_compile_definitions(vs0_sys_external_np_signaling PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_sys_external_np_signaling PRIVATE -Wl,--gc-sections
	# psp2ld kept these, which nothing in the module calls
	-Wl,--undefined=sceHmacSha1BlockInit -Wl,--undefined=sceHmacSha1BlockUpdate
	-Wl,--undefined=sceHmacSha1BlockResult)
set_source_files_properties(
	np_signaling_api.c
	np_signaling_core.c
	np_signaling_echo.c
	np_signaling_proto.c
	np_signaling_imps.c
	net_stun.c
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0"
)
# The SDK's libSceHmac and libSceSha1, built by Sony with GCC and without stack guards
set_source_files_properties(
	../../../../../../sys/sdk/target/src/hmac/sha1.c
	../../../../../../sys/sdk/target/src/hmac/libhmac.c
	../../../../../../sys/sdk/target/src/sha1/libsha1.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections"
)
set_source_files_properties(
	../../../../../../sys/internal/kernel/src/sysmem/sha1_transform.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
)
# Sony built libsnc's 64-bit helpers with stack guards on every function
set_source_files_properties(../../../../../../sys/sdk/target/src/libsnc/i64ops.c PROPERTIES COMPILE_OPTIONS -Xssp=all)
