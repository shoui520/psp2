# swagner (vs0:app/NPXS10080/eboot.bin), built by Sony with SNC -O0 in C and C++ (with
# SDK crypto libraries built with GCC 4.8). No debug record names its files; the build-path
# strings name Sony's dtcpip repository (DTCPIP-MW, DTCPIP-SW, SWKeyManager) and the files
# are placed there. The SDK's start code (the 3.65 variant) links first.
enable_language(CXX)
psp2_module(vs0_app_NPXS10080_eboot KIND user COMPILER snc SOURCES
	crt0.c
	main.cpp
	DTCPIP-MW/Src/Mw/SwMwKeyBin.c
	DTCPIP-MW/Src/Activate/dtcpip_activate.c
	DTCPIP-MW/Src/Comm/vita/SwMwCommServer.cpp
	DTCPIP-MW/Src/Mw/dtcpip_download.c
	DTCPIP-MW/Src/Mw/SwMwManager.cpp
	DTCPIP-MW/Src/Mw/SwMwMain.cpp
	DTCPIP-MW/Src/Mw/SwMwManagerDispatch.cpp
	DTCPIP-MW/Src/Mw/SwMwSinkDispatch.cpp
	DTCPIP-MW/Src/Mw/SwMwSink.cpp
	DTCPIP-MW/Src/Mw/SwMwSinkStream.cpp
	DTCPIP-MW/Src/Mw/SwMwMoveSink.cpp
	DTCPIP-MW/Src/Mw/SwMwMoveSinkStream.cpp
	DTCPIP-MW/Src/Mw/SwMwSACDevice.cpp
	DTCPIP-MW/Src/Mw/SwMwMoveSinkDispatch.cpp
	DTCPIP-MW/Src/Mw/SwMwSync.cpp
	DTCPIP-MW/Src/Mw/SwMwTrace.c
	DTCPIP-MW/Src/Mw/SwMwRecordStore.c
	SWKeyManager/KeyManager/libkm/libswkeystore.c
	SWKeyManager/KeyManager/libactmgr/libdtcpip_actmgr.c
	DTCPIP-SW/core/src/common/sw_status.cpp
	DTCPIP-SW/core/src/common/sw_nocall_copies.cpp
	DTCPIP-SW/core/src/common/sw_cert_srm.cpp
	DTCPIP-SW/core/src/ake/sw_ake_packet.cpp
	DTCPIP-SW/core/src/ake/sw_ake_transport.cpp
	DTCPIP-SW/core/src/ake/sw_ake_session.cpp
	DTCPIP-SW/core/src/ake/sw_sink_ake.cpp
	DTCPIP-SW/core/src/engine/sw_content_support.cpp
	DTCPIP-SW/core/src/engine/sw_content.cpp
	DTCPIP-SW/core/src/engine/sw_content_manager.cpp
	DTCPIP-SW/core/src/engine/sw_transfer.cpp
	DTCPIP-SW/core/src/sdi/sw_sdi_cxd3705.cpp
	DTCPIP-SW/core/src/sdi/sw_sdi_drv.cpp
	DTCPIP-SW/core/src/sdi/sw_sdi_buffer.cpp
	DTCPIP-SW/core/src/osal/sw_osal_cpp.cpp
	DTCPIP-SW/core/src/osal/sw_string.cpp
	DTCPIP-SW/core/src/osal/sw_condition.cpp
	DTCPIP-SW/core/src/osal/sw_mutex.cpp
	DTCPIP-SW/core/src/osal/sw_net_vita.c
	DTCPIP-SW/core/src/osal/sw_vshbridge.c
	DTCPIP-SW/core/src/dep/sw_dep_rx.c
	DTCPIP-SW/core/src/wgn/sw_wgn_ioctl.c
	DTCPIP-SW/core/src/wgn/sw_wgn_comp.c
	DTCPIP-SW/core/src/wgn/sw_wgn_mem.c
	DTCPIP-SW/core/src/wgn/sw_wgn_info.c
	DTCPIP-SW/core/src/wgn/sw_wgn_sync.c
	DTCPIP-SW/core/src/wgn/sw_wgn_core.c
	DTCPIP-SW/core/src/wgn/sw_wgn_param.c
	DTCPIP-SW/core/src/wgn/sw_wgn_snk_ake.c
	DTCPIP-SW/core/src/wgn/sw_wgn_snk_cdev.c
	DTCPIP-SW/core/src/wgn/sw_wgn_src_ake.c
	DTCPIP-SW/core/src/wgn/sw_wgn_src_cdev.c
	DTCPIP-SW/core/src/wgn/sw_wgn_stream.c
	DTCPIP-SW/core/src/wgn/sw_wgn_dma.c
	DTCPIP-SW/core/src/wgn/sw_wgn_timer.c
	DTCPIP-SW/core/src/wgn/sw_wgn_dmac.c
	DTCPIP-SW/core/src/wgn/sw_wgn_crypto.c
	DTCPIP-SW/core/src/wgn/sw_wgn_strm_stat.c
	DTCPIP-SW/core/src/wgn/sw_wgn_km.c
	DTCPIP-SW/core/src/wgn/sw_wgn_sg.c
	DTCPIP-SW/core/src/dep/sw_dep_vita.c
	DTCPIP-SW/core/src/dep/sw_dep_core.c
	DTCPIP-SW/core/src/dep/sw_dep_procs.c
	DTCPIP-SW/core/src/dep/sw_dep_wrap.c
	DTCPIP-SW/core/src/opt/sw_opt_parser.c
	DTCPIP-SW/core/src/ecc/sw_prng.c
	DTCPIP-SW/core/src/ecc/sw_ecc.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha256.c
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/sdk/target/src/sha1/sha1.S
	${PSP2_SRC}/sys/sdk/target/src/sha256/libsha256.c
	${PSP2_SRC}/sys/sdk/target/src/sha256/sha256.S
	${PSP2_SRC}/sys/sdk/target/src/sha512/libsha512.c
	${PSP2_SRC}/sys/sdk/target/src/sha512/sha512.S
	${PSP2_SRC}/sys/sdk/target/src/aes/libaes.c
	${PSP2_SRC}/sys/sdk/target/src/aes/aes.S
	${PSP2_SRC}/sys/sdk/target/src/md5/libmd5.c
	${PSP2_SRC}/sys/sdk/target/src/md5/md5.S
	${PSP2_SRC}/sys/sdk/target/src/libsnc/pure_virt.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/error.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64shr.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr1.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr2.c
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha256.c
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/sdk/target/src/sha256/libsha256.c
	${PSP2_SRC}/sys/sdk/target/src/sha512/libsha512.c
	${PSP2_SRC}/sys/sdk/target/src/aes/libaes.c
	${PSP2_SRC}/sys/sdk/target/src/md5/libmd5.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-O2;-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)
# libSceAes as Sony built it: GCC -O3 with loop prefetching and no memcpy loop distribution.
set_property(SOURCE ${PSP2_SRC}/sys/sdk/target/src/aes/libaes.c APPEND PROPERTY COMPILE_OPTIONS
	-O3 -fprefetch-loop-arrays -fno-tree-loop-distribute-patterns)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sha1/sha1.S
	${PSP2_SRC}/sys/sdk/target/src/sha256/sha256.S
	${PSP2_SRC}/sys/sdk/target/src/sha512/sha512.S
	${PSP2_SRC}/sys/sdk/target/src/aes/aes.S
	${PSP2_SRC}/sys/sdk/target/src/md5/md5.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
)

# The app's own code is SNC's -O0 (every local in its stack slot, every call result stored
# and reloaded, SNC's accumulator register walking the expressions). The SDK's start code, whose
# object ships precompiled, is SNC's -O2 instead.
target_compile_options(vs0_app_NPXS10080_eboot PRIVATE -O0)
set_source_files_properties(crt0.c PROPERTIES COMPILE_OPTIONS "-O2")
set_source_files_properties(
	DTCPIP-SW/core/src/ecc/sw_prng.c
	DTCPIP-SW/core/src/ecc/sw_ecc.c
	PROPERTIES COMPILE_OPTIONS "-O2;-Xautoinlinesize=0"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/libsnc/pure_virt.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr1.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr2.c
	PROPERTIES COMPILE_OPTIONS "-O2"
)
# This build's copies of the 64-bit helpers carry a stack guard around their 64-bit locals.
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64shr.c
	PROPERTIES COMPILE_OPTIONS "-O2;-Xssp=all"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	PROPERTIES COMPILE_DEFINITIONS LIBSNC_OMIT_SIGNED_DIVISION
	COMPILE_OPTIONS "-O2;-Xssp=all"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/libsnc/error.c
	PROPERTIES LANGUAGE CXX COMPILE_OPTIONS "-O2;-Tp;-Xblxcall=1"
)

