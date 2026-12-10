# SceBEAVCorePlayer (vs0:vsh/common/libBEAVCorePlayer.suprx), built by Sony with SNC 3.57 in C++:
# the BECore media player behind the video and music players (HLS live streams, MP4/TS/MP3/AAC
# sources, demuxers, decoders and the AV sync). Global new/delete, memcpy/memset and the
# pure-virtual handler come from ScePafStdc.
enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
)
psp2_module(vs0_vsh_common_libBEAVCorePlayer KIND user COMPILER snc SOURCES
	libBEAVCorePlayer.c
	be_log.cpp
	be_os.cpp
	be_mem.cpp
	be_kind.cpp
	ls_util.cpp
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
	${PSP2_SRC}/sys/sdk/target/src/aes/libaes.c
	${PSP2_SRC}/sys/sdk/target/src/aes/aes.S
)
# the SDK's AES library (built with GCC 4.8 and GNU AS): the HLS segment decryption
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/aes/libaes.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder")
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/aes/aes.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)
# this libsnc's 64-bit helpers carry stack guards
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	PROPERTIES COMPILE_OPTIONS -Xssp=all)

# the stream library's plugins, SimpleVITAHttp and the player's HTTP stream
target_sources(vs0_vsh_common_libBEAVCorePlayer PRIVATE
	ls_aes_plugin.cpp
	ls_os_plugin.cpp
	ls_http_plugin.cpp
	simple_vita_http.cpp
	ls_globals.cpp
	ls_pts.cpp
	ls_keycache.cpp
	ls_init.cpp
	ls_mem.cpp
	ls_os.cpp
	ls_wait.cpp
	ls_io.cpp
	ls_m3u8.cpp
	ls_session.cpp
	ls_transfer.cpp
	ls_stubs.cpp
	be_http_stream.cpp
	be_stream.cpp
)
# Sony's thread exit goes through SceThreadmgrCoredumpTime's export of sceKernelExitThread
set_source_files_properties(ls_os_plugin.cpp PROPERTIES
	COMPILE_DEFINITIONS "sceKernelExitThread=SceThreadmgrCoredumpTime_sceKernelExitThread")
