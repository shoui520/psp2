enable_language(CXX)
# SceSaveDataDialogPlugin (vs0:sys/external/libcdlg_savedata.suprx), built by Sony with SNC 3.57 in C++.
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml)
psp2_module(vs0_sys_external_libcdlg_savedata KIND user COMPILER snc SOURCES
	savedata_dialog_plugin.cpp
	savedata_param_check.cpp
	savedata_job.cpp
	savedata_dialog.cpp
	savedata_util.cpp
	savedata_detail_view.cpp
	savedata_list_view.cpp
	savedata_item_visualizer.cpp
	savedata_psp_job.cpp
	../msg_dialog/msg_dialog_util.cpp
	furl_stack.cpp
	basic_segment_source.cpp
	basic_visualizer.cpp
	null_cell_source.cpp
	../../../../sys/sdk/target/src/libsnc/aeabi_div0.c
	../../../../sys/sdk/target/src/libsnc/i32ops.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
)
target_include_directories(vs0_sys_external_libcdlg_savedata PRIVATE
	"${PSP2_SRC}/vsh/cdlg/src/savedata_dialog"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
)
target_compile_definitions(vs0_sys_external_libcdlg_savedata PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_sys_external_libcdlg_savedata PRIVATE -Wl,--gc-sections)
set_source_files_properties(furl_stack.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=28"
)
