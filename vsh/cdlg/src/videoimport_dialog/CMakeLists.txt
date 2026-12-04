enable_language(CXX)
# SceVideoImportDialogPlugin (vs0:sys/external/libcdlg_videoimport.suprx), built by Sony
# with SNC 3.57 in C++: video import common dialog plugin.
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml vsh/app/common/src/dbutil/exports.yml)
psp2_module(vs0_sys_external_libcdlg_videoimport KIND user COMPILER snc SOURCES
	src/videoimport_dialog_plugin.cpp
	src/video_db.cpp
	src/video_list_view.cpp
	src/video_index_cache.cpp
	src/video_views.cpp
	src/video_content_view.cpp
	src/video_album_views.cpp
	src/video_furl_session.cpp
	src/video_list_visualizer.cpp
	src/video_index_bar.cpp
	src/video_thumbnail_pipeline.cpp
	src/video_sort_controller.cpp
	src/video_registry_prefs.cpp
	../photoimport_dialog/src/db_filelist_query.cpp
	../savedata_dialog/filelist_view.cpp
	../companion_dialog/src/furl_stack.cpp
	${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp
	../msg_dialog/msg_dialog_util.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_danish.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_dutch.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_english.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_finnish.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_french.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_german.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_halfwidth.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_italian.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_japanese.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_katakana.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_korean.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_latin.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_norwegian.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_polish.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_portuguese.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_russian.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_simplified_chinese.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_spanish.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_swedish.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_traditional_chinese.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_turkish.cpp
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
	../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
)
target_include_directories(vs0_sys_external_libcdlg_videoimport PRIVATE
	"${PSP2_SRC}/vsh/cdlg/src/videoimport_dialog/src"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin"
	"${PSP2_SRC}/sys/sdk/target/include"
)
set_source_files_properties(
	../../../../sys/internal/usermode/src/ces/libces/src/JIS/jis2004_row16_84.c
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=400
)
target_compile_definitions(vs0_sys_external_libcdlg_videoimport PRIVATE
	PSP2_STRIP_UNUSED
	POPUP_LIST_VIEW_INLINE_DTOR
)
target_link_options(vs0_sys_external_libcdlg_videoimport PRIVATE -Wl,--gc-sections)
