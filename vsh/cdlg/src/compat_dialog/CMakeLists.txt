enable_language(CXX)
# SceCompatDialogPlugin (vs0:sys/external/libcdlg_compat.suprx), built by Sony
# with SNC 3.57 in C++: PSP/PS1 compatibility settings common dialog plugin.
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml)
psp2_module(vs0_sys_external_libcdlg_compat KIND user COMPILER snc SOURCES
	compat_dialog_plugin.cpp
	compat_menu_root.cpp
	ps1_menu.cpp
	psp_menu.cpp
	compat_pocketstation.cpp
	compat_dialogs.cpp
	compat_offscreen.cpp
	ps1mc_data_manager.cpp
	ps1mc_menu.cpp
	ps1mc_slot_anim.cpp
	compat_page_stack.cpp
	ps1_icon_texture.cpp
	../msg_dialog/msg_dialog_util.cpp
	../../../app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp
	../companion_dialog/src/furl_stack.cpp
	../../../../sys/sdk/target/src/libsnc/aeabi_div0.c
	../../../../sys/sdk/target/src/libsnc/i32ops.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
)
target_include_directories(vs0_sys_external_libcdlg_compat PRIVATE
	"${PSP2_SRC}/vsh/cdlg/src/compat_dialog"
	"${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
)
target_compile_definitions(vs0_sys_external_libcdlg_compat PRIVATE
	PSP2_STRIP_UNUSED
	POPUP_LIST_VIEW_INLINE_DTOR
	POPUP_LIST_VIEW_USE_PAF_SHOW_HELD
)
target_link_options(vs0_sys_external_libcdlg_compat PRIVATE -Wl,--gc-sections)
