enable_language(CXX)
# SceVideoImportDialogPlugin (vs0:sys/external/libcdlg_videoimport.suprx), built by Sony
# with SNC 3.57 in C++: video import common dialog plugin.
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml vsh/app/common/src/dbutil/exports.yml)
psp2_module(vs0_sys_external_libcdlg_videoimport KIND user COMPILER snc SOURCES
	src/videoimport_dialog_plugin.cpp
	../../../app/common/src/filelist/db_manager.cpp
	../photoreview_dialog/src/gui_dialog.cpp
	../photoreview_dialog/src/event_dispatcher.cpp
	../photoreview_dialog/src/dialog_page.cpp
	../photoreview_dialog/src/plugin_app.cpp
	src/video_content_view.cpp
	src/video_item_view.cpp
	src/video_list_base.cpp
	src/video_list_view.cpp
	src/video_title_bar.cpp
	src/video_top_view.cpp
	src/video_icon_list_visualizer.cpp
	../near_dialog/near_dialog_util.cpp
	../savedata_dialog/basic_segment_source.cpp
	../savedata_dialog/basic_visualizer.cpp
	../../../app/common/src/filelist/db_iterator.cpp
	../../../app/common/src/filelist/db_cell_source.cpp
	../../../app/common/src/filelist/db_result_iterator32.cpp
	../../../app/common/src/filelist/db_visualizer.cpp
	../../../app/common/src/filelist/basic_selection_manager.cpp
	src/video_cell_source.cpp
	src/video_visualizer.cpp
	../../../app/common/src/dbutil/collator.cpp
	../../../app/common/src/dbutil/collator_danish.cpp
	../../../app/common/src/dbutil/collator_dutch.cpp
	../../../app/common/src/dbutil/collator_english.cpp
	../../../app/common/src/dbutil/collator_finnish.cpp
	../../../app/common/src/dbutil/collator_french.cpp
	../../../app/common/src/dbutil/collator_german.cpp
	../../../app/common/src/dbutil/collator_halfwidth.cpp
	../../../app/common/src/dbutil/collator_italian.cpp
	../../../app/common/src/dbutil/collator_japanese.cpp
	../../../app/common/src/dbutil/collator_katakana.cpp
	../../../app/common/src/dbutil/collator_korean.cpp
	../../../app/common/src/dbutil/collator_latin.cpp
	../../../app/common/src/dbutil/collator_norwegian.cpp
	../../../app/common/src/dbutil/collator_polish.cpp
	../../../app/common/src/dbutil/collator_portuguese.cpp
	../../../app/common/src/dbutil/collator_russian.cpp
	../../../app/common/src/dbutil/collator_simplified_chinese.cpp
	../../../app/common/src/dbutil/collator_spanish.cpp
	../../../app/common/src/dbutil/collator_swedish.cpp
	../../../app/common/src/dbutil/collator_traditional_chinese.cpp
	../../../app/common/src/dbutil/collator_turkish.cpp
	../companion_dialog/src/furl_stack.cpp
	../../../app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp
	../../../../sys/sdk/target/src/libSceSysmodule_stub/sysmodule_internal_arg.c
	../../../../sys/sdk/target/src/libSceVshBridge_stub/vshbridge_rtc_stub.c
	../../../../sys/internal/usermode/src/ces/libces/src/JIS/JisProfile_SJis1997_CP932.c
	../../../../sys/internal/usermode/src/ces/libces/src/JIS/SJis_FromUCS.c
	../../../../sys/internal/usermode/src/ces/libces/src/JIS/SJis_ToUCS.c
	../../../../sys/internal/usermode/src/ces/libces/src/MBCS/Mbcs_FromUTF32.c
	../../../../sys/internal/usermode/src/ces/libces/src/SBCS/Sbc_UCS.c
	../../../../sys/internal/usermode/src/ces/libces/src/SBCS/ISO_646/ASCII.c
	../../../../sys/internal/usermode/src/ces/libces/src/JIS/jis1990_Ext_FromUcs.c
	../../../../sys/internal/usermode/src/ces/libces/src/JIS/jis1990_Ext_row85_94.c
	../../../../sys/internal/usermode/src/ces/libces/src/JIS/jis2004_row01_08.c
	../../../../sys/internal/usermode/src/ces/libces/src/JIS/jis2004_row13.c
	../../../../sys/internal/usermode/src/ces/libces/src/JIS/jis2004_row16_84.c
	../../../../sys/internal/usermode/src/ces/libces/src/JIS/jis2004_UcsCJKExB.c
	../../../../sys/internal/usermode/src/ces/libces/src/JIS/Jis_FromUCS.c
	../../../../sys/internal/usermode/src/ces/libces/src/JIS/JIS_X_0201_Katakana.c
	../../../../sys/internal/usermode/src/ces/libces/src/JIS/JisMenKuTen.c
	../../../../sys/internal/usermode/src/ces/libces/src/JIS/ShiftJIS.c
	../../../../sys/internal/usermode/src/ces/libces/src/MBCS/Mbcs_FromUCS4.c
	../../../../sys/internal/usermode/src/ces/libces/src/SBCS/ces_sbcs_profile.c
	../../../../sys/internal/usermode/src/ces/libces/src/JIS/jis2004_FromUcs.c
	../../../../sys/sdk/target/src/libsnc/aeabi_div0.c
	../../../../sys/sdk/target/src/libsnc/i32ops.c
	../../../../sys/sdk/target/src/libsnc/i64ops.c
	../../../../sys/sdk/target/src/libsnc/i64mod.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
)
set_source_files_properties(
	../../../../sys/internal/usermode/src/ces/libces/src/JIS/jis2004_row16_84.c
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=400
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
set_source_files_properties(../../../../sys/sdk/target/src/libSceVshBridge_stub/vshbridge_rtc_stub.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector"
)
set_source_files_properties(../../../../sys/sdk/target/src/libsnc/i64ops.c PROPERTIES
	COMPILE_OPTIONS "-Xssp=all"
)
target_include_directories(vs0_sys_external_libcdlg_videoimport PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin"
	"${PSP2_SRC}/vsh/cdlg/src/savedata_dialog"
	"${PSP2_SRC}/vsh/cdlg/src/photoreview_dialog/src"
	"${PSP2_SRC}/vsh/cdlg/src/photoimport_dialog/src"
	"${PSP2_SRC}/vsh/cdlg/src/companion_dialog/src"
)
target_compile_definitions(vs0_sys_external_libcdlg_videoimport PRIVATE
	PSP2_STRIP_UNUSED
	CDLG_NO_DIALOG_PAGE_BUTTON
	POPUP_LIST_VIEW_INLINE_DTOR
	POPUP_LIST_VIEW_INLINE_VECTOR_DTORS
	POPUP_LIST_VIEW_INLINE_ITEM_DTOR
	POPUP_LIST_VIEW_THEME_POINTER
	PHOTOIMPORT_NOINLINE_CHECKBOX_PARAM
	VIDEOIMPORT_NOINLINE_CHECKBOX_PARAM_WIDGET
	PAF_VECTOR_NOINLINE_ASSIGN_STRING
	FILELIST_INLINE_BASIC_ITER_DTOR
)
target_link_options(vs0_sys_external_libcdlg_videoimport PRIVATE -Wl,--gc-sections)
