enable_language(CXX)
set(MODULE_IMPORT_NAMES vsh/lowlayer/src/shell_svc/exports.yml)
psp2_module(vs0_sys_external_libSceNearUtil KIND user COMPILER snc SOURCES
	near_util_client.cpp
	near_util.cpp
	near_util_ipc_client.cpp
	../../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
)
target_compile_definitions(vs0_sys_external_libSceNearUtil PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_sys_external_libSceNearUtil PRIVATE -Wl,--gc-sections)
set_source_files_properties(near_util_client.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=16)
