enable_language(CXX)
# SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx), built by Sony
# with SNC 3.57 in C++: legacy friend list common dialog plugin.
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/app/common/src/dbutil/exports.yml
	sys/internal/usermode/src/common_gui_dialog/exports.yml
	vsh/cdlg/src/cdlg_main/exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
)

psp2_module(vs0_sys_external_libcdlg_friendlist KIND user COMPILER snc SOURCES
	friendlist_dialog_plugin.cpp
	fl_image_cache.cpp
	fl_profile_mgr.cpp
	fl_list_pages.cpp
	fl_visualizers.cpp
	fl_presence_trophy.cpp
	fl_trophy_client.cpp
	fl_storage.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/np_imps_utility_api.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/operation.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/ipc_client.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/callbacks.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/result_getters.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility_ipc/np_imps_utility_ipc_message_client.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_runtime.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_io.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_http.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_net_client.cpp
	${PSP2_SRC}/vsh/app/common/src/np/np_community/np_community.c
	${PSP2_SRC}/vsh/app/common/src/np/np_community/np_community_profile.c
	${PSP2_SRC}/vsh/app/shell/shell_regmgr_error.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appdb.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_impl_g.cpp
	../companion_dialog/src/furl_stack.cpp
	${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp
	${PSP2_SRC}/vsh/app/shell/shell_text_util.cpp
	../savedata_dialog/basic_segment_source.cpp
	../savedata_dialog/basic_visualizer.cpp
	${PSP2_SRC}/vsh/app/common/src/filelist/db_iterator.cpp
	${PSP2_SRC}/vsh/app/common/src/filelist/db_cell_source.cpp
	${PSP2_SRC}/vsh/app/common/src/filelist/db_visualizer.cpp
	${PSP2_SRC}/vsh/app/shell/src/filelist/null_cell_source.cpp
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/sdk/target/src/md5/md5.S
	${PSP2_SRC}/sys/sdk/target/src/md5/libmd5.c
	${PSP2_SRC}/sys/sdk/target/src/aes/aes.S
	${PSP2_SRC}/sys/sdk/target/src/aes/libaes.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr1.c
)

target_include_directories(vs0_sys_external_libcdlg_friendlist PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/app/common/src/np"
	"${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin"
	"${PSP2_SRC}/vsh/app/shell"
	"${PSP2_SRC}/vsh/app/shell/src"
	"${PSP2_SRC}/vsh/app/shell/src/livespace_db"
	"${PSP2_SRC}/vsh/app/shell/src/np/trophy"
	"${PSP2_SRC}/vsh/app/shell/src/filelist"
	"${PSP2_SRC}/vsh/cdlg/src/savedata_dialog"
	"${PSP2_SRC}/vsh/cdlg/src/companion_dialog/src"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/sys/internal/usermode/src"
	"${PSP2_SRC}/vsh/lowlayer/src"
)

target_compile_definitions(vs0_sys_external_libcdlg_friendlist PRIVATE
	PSP2_STRIP_UNUSED
	NP_TROPHY_INLINE_HELPERS
	FILELIST_RESULT_ITERATOR_BASE_DRAG
	POPUP_LIST_VIEW_USE_PAF_SHOW_HELD
	POPUP_LIST_VIEW_INLINE_DTOR
	POPUP_LIST_VIEW_INLINE_VECTOR_DTORS
	POPUP_LIST_VIEW_INLINE_CONFIG_DTORS
	POPUP_LIST_VIEW_THEME_POINTER
	PAF_VECTOR_INLINE_WSTRING_DTOR
)
target_link_options(vs0_sys_external_libcdlg_friendlist PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=SceIpmi_9EE9496B=_ZN11IpmiWrapper6Client9getClientEv
)

set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/md5/libmd5.c
	${PSP2_SRC}/sys/sdk/target/src/aes/libaes.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector")
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections")
set_source_files_properties(
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/sdk/target/src/md5/md5.S
	${PSP2_SRC}/sys/sdk/target/src/aes/aes.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/shell_text_util.cpp
	PROPERTIES COMPILE_OPTIONS "-include;${PSP2_SRC}/vsh/paf/include/rtc/rtc.h")
set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_runtime.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_io.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_http.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_net_client.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0")
if(FW STREQUAL "3.650.011-TOOL")
	set_property(SOURCE ${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_runtime.cpp
		APPEND PROPERTY COMPILE_DEFINITIONS "NP_TROPHY_NO_DEBUG_MODE")
endif()
set_source_files_properties(
	fl_presence_trophy.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/np_imps_utility_api.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/ipc_client.cpp
	PROPERTIES COMPILE_DEFINITIONS "NP_IMPS_UTILITY_OBSERVER_API")
set_source_files_properties(
	../companion_dialog/src/furl_stack.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=28")
set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_IDPARAM_INLINE_COPY_DTOR"
	COMPILE_OPTIONS "-Xautoinlinesize=0;-Xinlinemaxsize=1600")
