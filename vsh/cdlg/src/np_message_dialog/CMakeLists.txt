enable_language(CXX)
# SceNpMessageDialogPlugin (vs0:sys/external/libcdlg_np_message.suprx), built by Sony with
# SNC 3.57 in C++: NP message dialog plugin, NP community helper, embedded SceFriendSelect /
# SceFriendLib, and statically linked SceCommonGuiDialog.
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml)
psp2_module(vs0_sys_external_libcdlg_np_message KIND user COMPILER snc SOURCES
	np_message_dialog_plugin.cpp
	../../../app/common/src/np/np_community/np_community.c
	../friend_select/friend_select_module.cpp
	../friend_select/friend_select_app.cpp
	../friend_select/friend_select_webapi.cpp
	../friend_select/friend_select_ui.cpp
	../friend_select/friend_select_item.cpp
	../common_gui_dialog/error_dialog.cpp
	../common_gui_dialog/common_gui_dialog.cpp
	../common_gui_dialog/dialog.cpp
	../common_gui_dialog/layouts.cpp
	../msg_dialog/msg_dialog_util.cpp
	../friend_select/friend_lib_list.cpp
	../friend_select/friend_lib_core.cpp
	../friend_select/friend_lib_update_button.cpp
	../friend_select/friend_lib_http.cpp
	../friend_select/popup_list_view.cpp
	../../../../sys/sdk/target/src/libSceSysmodule_stub/sysmodule_internal_arg.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
)
target_include_directories(vs0_sys_external_libcdlg_np_message PRIVATE
	"${PSP2_SRC}/vsh/cdlg/src/np_message_dialog"
	"${PSP2_SRC}/vsh/cdlg/src/msg_dialog"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
)
# Sony linked with psp2ld --strip-unused: a section per SNC function, and --gc-sections
target_compile_definitions(vs0_sys_external_libcdlg_np_message PRIVATE
	PSP2_STRIP_UNUSED
	FRIEND_SELECT_EMBEDDED
	FRIEND_SELECT_USE_MSG_DIALOG_UTIL
)
set_source_files_properties(
	np_message_dialog_plugin.cpp
	../friend_select/friend_select_module.cpp
	../friend_select/friend_select_app.cpp
	../friend_select/friend_select_webapi.cpp
	../friend_select/friend_select_ui.cpp
	../friend_select/friend_select_item.cpp
	../friend_select/friend_lib_list.cpp
	../friend_select/friend_lib_core.cpp
	../friend_select/friend_lib_update_button.cpp
	../friend_select/friend_lib_http.cpp
	../friend_select/popup_list_view.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0"
)
set_source_files_properties(
	../../../../sys/sdk/target/src/libSceSysmodule_stub/sysmodule_internal_arg.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector"
)
target_link_options(vs0_sys_external_libcdlg_np_message PRIVATE -Wl,--gc-sections)
