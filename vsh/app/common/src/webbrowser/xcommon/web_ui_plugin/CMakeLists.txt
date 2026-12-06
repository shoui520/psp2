enable_language(CXX)
# SceWebUIPlugin (vs0:sys/external/web_ui_plugin.suprx), built by Sony with SNC 3.57 in C++:
# web browser UI plugin for downloads, uploads, auth dialogs, and select popups.
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/paf/web_map_view/exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
	vsh/lowlayer/src/ipmi_nongame/exports.yml
	sys/internal/usermode/src/common_gui_dialog/exports.yml
)
psp2_module(vs0_sys_external_web_ui_plugin KIND user COMPILER snc SOURCES
	web_ui_plugin.cpp
	download_manager.cpp
	bgdl_manager.cpp
	select_manager.cpp
	ext_ui_manager.cpp
	job/dl_job.cpp
	web_ui_locale.cpp
	web_ui_dialog.cpp
	web_ui_utils.cpp
	popup_list_view.cpp
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr1.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
)
target_include_directories(vs0_sys_external_web_ui_plugin PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/sys/internal/include"
)
target_compile_definitions(vs0_sys_external_web_ui_plugin PRIVATE PSP2_STRIP_UNUSED
	POPUP_LIST_VIEW_EMPTY_ITEM_HOOKS)
target_compile_options(vs0_sys_external_web_ui_plugin PRIVATE
	$<$<COMPILE_LANGUAGE:CXX>:-Xautoinlinesize=0>
)
target_link_options(vs0_sys_external_web_ui_plugin PRIVATE -Wl,--gc-sections)
