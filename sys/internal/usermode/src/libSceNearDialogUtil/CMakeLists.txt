enable_language(CXX)
set(MODULE_IMPORT_NAMES vsh/lowlayer/src/shell_svc/exports.yml)
psp2_module(vs0_sys_external_libSceNearDialogUtil KIND user COMPILER snc SOURCES
	near_dialog_util.cpp
	near_dialog.cpp
	../libSceNearUtil/near_util.cpp
	../libSceNearUtil/near_util_client.cpp
	../libSceNearUtil/near_util_ipc_client.cpp
	../../../../sdk/target/src/libsnc/unwind_pr0.c
)
target_compile_definitions(vs0_sys_external_libSceNearDialogUtil PRIVATE
	PSP2_STRIP_UNUSED
	NEAR_DIALOG_UTIL
)
target_link_options(vs0_sys_external_libSceNearDialogUtil PRIVATE -Wl,--gc-sections)
set_source_files_properties(../libSceNearUtil/near_util_client.cpp PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=16
)
