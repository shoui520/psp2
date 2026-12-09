enable_language(CXX)
# ScePocsDialogPlugin (vs0:sys/external/libcdlg_pocketstation.suprx), built by Sony with SNC 3.57 in C++.
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml)
psp2_module(vs0_sys_external_libcdlg_pocketstation KIND user COMPILER snc SOURCES
	pocketstation_dialog_plugin.cpp
	pocketstation_menu.cpp
	pocketstation_offscreen.cpp
	furl_page_stack.cpp
	../../../app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp
	../companion_dialog/src/furl_stack.cpp
	../../../../sys/sdk/target/src/libsnc/aeabi_div0.c
	../../../../sys/sdk/target/src/libsnc/i32ops.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
)
target_include_directories(vs0_sys_external_libcdlg_pocketstation PRIVATE
	"${PSP2_SRC}/vsh/cdlg/src/pocketstation_dialog"
	"${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
)
target_compile_definitions(vs0_sys_external_libcdlg_pocketstation PRIVATE
	PSP2_STRIP_UNUSED
	POPUP_LIST_VIEW_INLINE_DTOR
	POPUP_LIST_VIEW_INLINE_VECTOR_DTORS
	POPUP_LIST_VIEW_THEME_POINTER
	POPUP_LIST_VIEW_USE_PAF_SHOW_HELD
)
set_source_files_properties(pocketstation_menu.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_STRING_NOINLINE_FIND;PAF_WIDGET_NOINLINE_FINDCHILD_STR;PAF_STRING_NOINLINE_DEFAULT;PAF_WIDGET_NOINLINE_SETNAME;PAF_WIDGET_NOINLINE_SETHITBOX;PAF_WIDGET_NOINLINE_SETADJUST_X;PAF_WSTRING_NOINLINE_DTOR"
)
set_source_files_properties(../companion_dialog/src/furl_stack.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=28"
)
set_source_files_properties(../../../app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=0;-Xinlinemaxsize=1600"
)
target_link_options(vs0_sys_external_libcdlg_pocketstation PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=_ZN3paf6vectorI23CommonGuiListDialogItemNS_9allocatorIS1_EEED1Ev
)
