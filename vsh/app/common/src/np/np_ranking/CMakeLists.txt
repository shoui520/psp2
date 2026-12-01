# SceNpScore (vs0:sys/external/np_ranking.suprx), built by Sony with SNC 3.57 in C++.
enable_language(CXX)
psp2_module(vs0_sys_external_np_ranking KIND user COMPILER snc SOURCES
	np_ranking.cpp
	np_ranking_ipc_client.cpp
	np_ranking_memory.cpp
	np_ranking_list.cpp
	np_ranking_ipc_stub.cpp
	../../../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
)
