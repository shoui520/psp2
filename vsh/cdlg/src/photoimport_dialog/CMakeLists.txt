enable_language(CXX)
# ScePhotoImportDialogPlugin (vs0:sys/external/libcdlg_photoimport.suprx), built by Sony
# with SNC 3.57 in C++: photo import common dialog plugin.
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml vsh/app/common/src/dbutil/exports.yml)
psp2_module(vs0_sys_external_libcdlg_photoimport KIND user COMPILER snc SOURCES
	src/photoimport_dialog_plugin.cpp
	src/photo_app_quirk.cpp
	src/photo_title_bar.cpp
	src/photo_list_base.cpp
	src/photo_grid_view.cpp
	src/photo_sub_views.cpp
	src/photo_list_view.cpp
	src/photo_cell_source.cpp
	src/photo_visualizer.cpp
	src/photo_icon_list_visualizer.cpp
	../near_dialog/near_dialog_util.cpp
	../photoreview_dialog/src/gui_dialog.cpp
	../photoreview_dialog/src/event_dispatcher.cpp
	../photoreview_dialog/src/dialog_page.cpp
	../photoreview_dialog/src/plugin_app.cpp
	../savedata_dialog/basic_segment_source.cpp
	../savedata_dialog/basic_visualizer.cpp
	../../../app/common/src/filelist/db_manager.cpp
	../../../app/common/src/filelist/db_iterator.cpp
	../../../app/common/src/filelist/db_cell_source.cpp
	../../../app/common/src/filelist/db_result_iterator32.cpp
	../../../app/common/src/filelist/db_visualizer.cpp
	../../../app/common/src/filelist/basic_selection_manager.cpp
	../companion_dialog/src/furl_stack.cpp
	../../../app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp
	../../../../sys/sdk/target/src/libSceSysmodule_stub/sysmodule_internal_arg.c
	../../../../sys/sdk/target/src/libsnc/aeabi_div0.c
	../../../../sys/sdk/target/src/libsnc/i32ops.c
	../../../../sys/sdk/target/src/libsnc/i64ops.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
)
target_include_directories(vs0_sys_external_libcdlg_photoimport PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin"
	"${PSP2_SRC}/vsh/cdlg/src/savedata_dialog"
	"${PSP2_SRC}/vsh/cdlg/src/photoreview_dialog/src"
	"${PSP2_SRC}/vsh/cdlg/src/companion_dialog/src"
)
target_compile_definitions(vs0_sys_external_libcdlg_photoimport PRIVATE
	PSP2_STRIP_UNUSED
	CDLG_NO_DIALOG_PAGE_BUTTON
	POPUP_LIST_VIEW_INLINE_VECTOR_DTORS
	POPUP_LIST_VIEW_INLINE_CONFIG_DTORS
	PAF_VECTOR_INLINE_WSTRING_DTOR
	POPUP_LIST_VIEW_THEME_POINTER
	PHOTOIMPORT_NOINLINE_CHECKBOX_PARAM
	FILELIST_NOINLINE_MOVE_ROWID
	FILELIST_INLINE_MULTISTAGE32_CTOR
	FILELIST_INLINE_BASIC_ITER_DTOR
)
set_source_files_properties(../companion_dialog/src/furl_stack.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=28"
)
set_source_files_properties(../../../app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp PROPERTIES
	COMPILE_DEFINITIONS PAF_IDPARAM_INLINE_COPY_DTOR
	COMPILE_OPTIONS "-Xautoinlinesize=0;-Xinlinemaxsize=1600"
)
set_source_files_properties(../../../../sys/sdk/target/src/libSceSysmodule_stub/sysmodule_internal_arg.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector"
)
set_source_files_properties(../../../../sys/sdk/target/src/libsnc/i64ops.c PROPERTIES
	COMPILE_OPTIONS "-Xssp=all"
)
target_link_options(vs0_sys_external_libcdlg_photoimport PRIVATE -Wl,--gc-sections)
