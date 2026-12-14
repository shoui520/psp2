enable_language(CXX)
# SceLibRudp (vs0:sys/external/librudp.suprx), built by Sony with SNC 3.57 in C++,
# statically linking libSceSha256 (GCC 4.8) and libsnc runtime helpers.
psp2_module(vs0_sys_external_librudp KIND user COMPILER snc SOURCES
	lib/rudp_api.cpp
	lib/rudp_context.cpp
	lib/rudp_scheduler.cpp
	lib/rudpHeader.cpp
	lib/rudp_core.cpp
	lib/rudpNetworker.cpp
	lib/rudp_poll.cpp
	lib/rudp_rbtree.cpp
	lib/rudp_protocol.cpp
	lib/rudp_util.cpp
	lib/rudp_buffer.cpp
	lib/rudp_thread.cpp
	lib/rudpAggregator.cpp
	lib/rudp_mempool.cpp
	lib/rudp_osal.cpp
	../../../../../toolchains/libsnc/pure_virt.c
	../../../../../toolchains/libsnc/error.c
	../../../../../toolchains/libsnc/i64ops.c
	../../../../../toolchains/libsnc/i32ops.c
	../../../../../toolchains/libsnc/aeabi_div0.c
	../../../../../toolchains/libsnc/unwind_pr0.c
	../../../../../toolchains/libsnc/unwind_pr1.c
	../../../../sdk/target/src/sha256/libsha256.c
	../../../../sdk/target/src/sha256/sha256.S
)
target_include_directories(vs0_sys_external_librudp PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/lib")
target_compile_definitions(vs0_sys_external_librudp PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_sys_external_librudp PRIVATE -Wl,--gc-sections)
set_source_files_properties(
	lib/rudp_rbtree.cpp
	PROPERTIES COMPILE_OPTIONS "-O1"
)
set_source_files_properties(
	lib/rudp_osal.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0"
)
set_source_files_properties(
	../../../../../toolchains/libsnc/error.c
	PROPERTIES LANGUAGE CXX COMPILE_OPTIONS "-Tp;-Xblxcall=1"
)
set_source_files_properties(
	../../../../sdk/target/src/sha256/libsha256.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector"
)
set_source_files_properties(
	../../../../sdk/target/src/sha256/sha256.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
)
