enable_language(CXX)
# SceVideoImportDialogPlugin (vs0:sys/external/libcdlg_videoimport.suprx), built by Sony
# with SNC 3.57 in C++: video import common dialog plugin.
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml vsh/app/common/src/dbutil/exports.yml)
psp2_module(vs0_sys_external_libcdlg_videoimport KIND user COMPILER snc SOURCES
	src/videoimport_dialog_plugin.cpp
	src/video_db.cpp
	src/video_list_view.cpp
	../savedata_dialog/filelist_view.cpp
	../companion_dialog/src/furl_stack.cpp
	../friendlist2_dialog/src/popup_list_view.cpp
	../msg_dialog/msg_dialog_util.cpp
	../../../../sys/sdk/target/src/libsnc/aeabi_div0.c
	../../../../sys/sdk/target/src/libsnc/i32ops.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
)
target_include_directories(vs0_sys_external_libcdlg_videoimport PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/vsh/app/common/src"
)
target_compile_definitions(vs0_sys_external_libcdlg_videoimport PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_sys_external_libcdlg_videoimport PRIVATE -Wl,--gc-sections)
