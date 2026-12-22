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
	../../../../toolchains/libsnc/aeabi_div0.c
	../../../../toolchains/libsnc/i32ops.c
	../../../../toolchains/libsnc/unwind_pr0.c
	../../../../toolchains/libsnc/unwind_pr1.c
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
	POPUP_LIST_VIEW_INLINE_VECTOR_DTORS
	POPUP_LIST_VIEW_THEME_POINTER
	POPUP_LIST_VIEW_USE_PAF_SHOW_HELD
)
set_source_files_properties(../companion_dialog/src/furl_stack.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=28"
)
set_source_files_properties(../../../app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=0;-Xinlinemaxsize=1600"
)
set_source_files_properties(ps1_menu.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_WIDGET_NOINLINE_HIDE_FLOAT;PAF_WSTRING_NOINLINE_OPS;PAF_FOCUS_NOINLINE_SHAPE;PAF_SURFACE_NOINLINE_TEXTURIZE;PAF_WIDGET_NOINLINE_SETNAME_ID;PAF_HANDLER_NOINLINE_CB_FIRST;PAF_IDPARAM_NOINLINE_COPY;POPUP_LIST_VIEW_NOINLINE_ITEM_VECTOR;POPUP_LIST_VIEW_NOINLINE_DTOR;PAF_WIDGET_NOINLINE_SETADJUST_X;PAF_WIDGET_NOINLINE_DISABLESOUND;PAF_INLINE_INTRUSIVE_COPY;PAF_INLINE_V4_SETY"
	COMPILE_OPTIONS "-Xnoinline=_ZN3paf2ui10ButtonBase15EnableLongPressEtb"
)
set_source_files_properties(psp_menu.cpp PROPERTIES
	COMPILE_DEFINITIONS "POPUP_LIST_VIEW_NOINLINE_CTOR"
)
set_source_files_properties(compat_dialogs.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_STRING_NOINLINE_FIND"
)
target_link_options(vs0_sys_external_libcdlg_compat PRIVATE -Wl,--gc-sections)
