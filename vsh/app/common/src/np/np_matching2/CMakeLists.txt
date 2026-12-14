# SceNpMatching2 (vs0:sys/external/np_matching2.suprx), built by Sony with SNC 3.57 in C++. No debug
# record names its files; its strings name the parts (context manager, NP adapter, signaling, STUN), and
# the files are split where those parts sit in the binary (ours), listed in Sony's link order. Most of
# the core is not written yet: the functions others call are placeholders.
enable_language(CXX)
# Sony's SNC inlined only what it was told to: no function of the module is inlined by size
set(MODULE_COMPILE_OPTIONS $<$<COMPILE_LANGUAGE:CXX>:-Xautoinlinesize=0>)
set(npm2_sdk ../../../../../../sys/sdk/target/src)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	np_matching2.cpp
	param_check.cpp
	requests.cpp
	join_message.cpp
	message.cpp
	reply_handler.cpp
	query.cpp
	request_data.cpp
	peer_addr.cpp
	cxx.cpp
	codec.cpp
	codec_lobby.cpp
	codec_room.cpp
	codec_lobby_session.cpp
	codec_host_list.cpp
	codec_room_session.cpp
	signaling.cpp
	signaling_echo.cpp
	ctx.cpp
	ctx_mgr.cpp
	memory.cpp
	lobby.cpp
	room.cpp
	server.cpp
	session.cpp
	server_list.cpp
	np_adapter.cpp
	signaling_handler.cpp
	host_list.cpp
	transaction.cpp
	request.cpp
	ctx_visitor.cpp
	handler.cpp
	event.cpp
	packet.cpp
	signaling_proto.cpp
	work_buffer.cpp
	socket.cpp
	mutex.cpp
	ssl.cpp
	timer.cpp
	tree_node.cpp
	session_update.cpp
	handler_factory.cpp
	allocator.cpp
	${npm2_sdk}/sha1/libsha1.c
	../np_signaling/net_stun.c
	${npm2_sdk}/hmac/sha1.c
	${npm2_sdk}/hmac/libhmac.c
	${npm2_sdk}/../../../../toolchains/libsnc/i64ops.c
	${npm2_sdk}/../../../../toolchains/libsnc/i32ops.c
	${npm2_sdk}/../../../../toolchains/libsnc/unwind_pr0.c
	${npm2_sdk}/../../../../toolchains/libsnc/unwind_pr1.c
	${npm2_sdk}/../../../../toolchains/libsnc/aeabi_div0.c
	${npm2_sdk}/../../../internal/usermode/src/libaes/libaes.c
	../../../../../../sys/internal/kernel/src/sysmem/sha1_transform.S
	${npm2_sdk}/../../../internal/usermode/src/libaes/aes.S
)
# but the sockets' file inlined by size: the TCP socket's constructor and destructor sit in the SSL
# socket's, its destructor in its deleting destructor
set_source_files_properties(socket.cpp PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=32")
# SceNpSignaling's STUN client, in C, which the C++ option above does not reach
set_source_files_properties(../np_signaling/net_stun.c PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0")
# the SDK's SHA1, HMAC and AES libraries (built with GCC 4.8 and GNU AS)
set_source_files_properties(
	${npm2_sdk}/sha1/libsha1.c
	${npm2_sdk}/hmac/sha1.c
	${npm2_sdk}/hmac/libhmac.c
	${npm2_sdk}/../../../internal/usermode/src/libaes/libaes.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder")
# libSceAes as Sony built it: GCC -O3 with loop prefetching and no memcpy loop distribution.
set_property(SOURCE ${npm2_sdk}/../../../internal/usermode/src/libaes/libaes.c APPEND PROPERTY COMPILE_OPTIONS
	-O3 -fprefetch-loop-arrays -fno-tree-loop-distribute-patterns)
set_source_files_properties(
	../../../../../../sys/internal/kernel/src/sysmem/sha1_transform.S
	${npm2_sdk}/../../../internal/usermode/src/libaes/aes.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)
# Sony linked with psp2ld --strip-unused: a section per SNC function, and --gc-sections (the SDK's
# __divdi3, __umoddi3 and __modsi3 are not in the module)
target_compile_definitions(${PSP2_TARGET} PRIVATE PSP2_STRIP_UNUSED)
# kept by Sony's linker although nothing calls them
target_link_options(${PSP2_TARGET} PRIVATE -Wl,--gc-sections
	-Wl,--undefined=__aeabi_unwind_cpp_pr1 -Wl,--undefined=__aeabi_idiv0
	-Wl,--undefined=__aeabi_ldiv0 -Wl,--undefined=__u64_shift_right_1bit)
