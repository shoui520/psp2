# vs0:sys/external/np_trophy - SceNpTrophy, built with SNC in C++.
enable_language(CXX)
psp2_module(vs0_sys_external_np_trophy KIND user COMPILER snc SOURCES
	np_trophy_api.cpp
	np_trophy_manager.cpp
	np_trophy_runtime.cpp
	np_trophy_ipc.cpp
	np_trophy_rpc.cpp
	../../../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
)
set_source_files_properties(
	np_trophy_api.cpp
	np_trophy_runtime.cpp
	np_trophy_ipc.cpp
	np_trophy_rpc.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0
)
