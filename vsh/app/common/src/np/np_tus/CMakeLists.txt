# SceNpTus (vs0:sys/external/np_tus.suprx), built by Sony with SNC 3.57 in C++.
enable_language(CXX)
psp2_module(vs0_sys_external_np_tus KIND user COMPILER snc SOURCES
	np_tus.cpp
	np_tus_ipc_client.cpp
	np_tus_memory.cpp
	np_tus_list.cpp
	np_tus_ipc_stub.cpp
	../../../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
)
