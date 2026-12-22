enable_language(CXX)
# SceNpMessageContactsPlugin (vs0:sys/external/np_message_contacts.suprx), built by Sony
# with SNC 3.57 in C++: the contacts_list_plugin (fl_dlg) that the friend list dialog
# also links, exported for the invitation and NP message dialogs. The fl_dlg sources
# are the friend list dialog's; this folder holds only the module's own entry code.
set(FL_DLG ${PSP2_SRC}/vsh/cdlg/src/friendlist_dialog)

set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/app/common/src/sqlite/exports.yml
	vsh/app/common/src/dbutil/exports.yml
	vsh/cdlg/src/common_gui_dialog/exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
)

psp2_module(vs0_sys_external_np_message_contacts KIND user COMPILER snc SOURCES
	np_message_contacts.cpp
	${FL_DLG}/fl_profile_mgr.cpp
	${FL_DLG}/fl_fof_profile_mgr.cpp
	${FL_DLG}/fl_list_pages.cpp
	${FL_DLG}/fl_visualizers.cpp
	${FL_DLG}/fl_friend_select_vis.cpp
	${FL_DLG}/fl_history_me_vis_factory.cpp
	${FL_DLG}/fl_history_me_vis.cpp
	${FL_DLG}/fl_history_friend_vis_factory.cpp
	${FL_DLG}/fl_history_friend_vis.cpp
	${FL_DLG}/fl_subscribed_vis_factory.cpp
	${FL_DLG}/fl_subscribed_vis.cpp
	${FL_DLG}/fl_list_pages_base.cpp
	${FL_DLG}/fl_blocked_vis_factory.cpp
	${FL_DLG}/fl_blocked_vis.cpp
	${FL_DLG}/fl_presence_mgr.cpp
	${FL_DLG}/fl_presence_trophy.cpp
	${FL_DLG}/fl_trophy_mgr.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/np_imps_utility_api.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/operation.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility_ipc/np_imps_utility_ipc_message_client.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/ipc_client.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/callbacks.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/result_getters.cpp
	${FL_DLG}/fl_storage.cpp
	${PSP2_SRC}/vsh/cdlg/src/companion_dialog/src/furl_stack.cpp
	${FL_DLG}/fl_trophy_client.cpp
	${FL_DLG}/fl_trophy_inlines.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_runtime.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_io.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_http.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_net_client.cpp
	${PSP2_SRC}/vsh/app/common/src/np/np_community/np_community.c
	${PSP2_SRC}/vsh/app/common/src/np/np_community/np_community_profile.c
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_g.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_impl_g.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appdb.cpp
	${FL_DLG}/fl_db_rowcache.cpp
	${PSP2_SRC}/vsh/app/shell/shell_regmgr_error.cpp
	${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp
	${PSP2_SRC}/vsh/app/shell/shell_text_util.cpp
	${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/basic_segment_source.cpp
	${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/basic_visualizer.cpp
	${PSP2_SRC}/vsh/app/common/src/filelist/src/db_iterator.cpp
	${PSP2_SRC}/vsh/app/common/src/filelist/src/db_result_iterator32.cpp
	${PSP2_SRC}/vsh/app/common/src/filelist/src/db_cell_source.cpp
	${PSP2_SRC}/vsh/app/common/src/filelist/src/db_visualizer.cpp
	${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/null_cell_source.cpp
	${FL_DLG}/fl_image_cache.cpp
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S
	${PSP2_SRC}/sys/sdk/target/src/md5/libmd5.c
	${PSP2_SRC}/sys/sdk/target/src/md5/md5.S
)

target_include_directories(vs0_sys_external_np_message_contacts PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${FL_DLG}"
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

target_compile_definitions(vs0_sys_external_np_message_contacts PRIVATE
	PSP2_STRIP_UNUSED
	NP_TROPHY_INLINE_HELPERS
	NP_IMPS_UTILITY_OBSERVER_API
	FILELIST_RESULT_ITERATOR_BASE_DRAG
	FILELIST_DB_CELL_SOURCE_FACTORY_CTOR
	POPUP_LIST_VIEW_USE_PAF_SHOW_HELD
	POPUP_LIST_VIEW_INLINE_DTOR
	POPUP_LIST_VIEW_INLINE_VECTOR_DTORS
	POPUP_LIST_VIEW_THEME_POINTER
	PAF_VECTOR_INLINE_WSTRING_DTOR
)
target_link_options(vs0_sys_external_np_message_contacts PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=SceIpmi_9EE9496B=_ZN11IpmiWrapper6Client9getClientEv
	-Wl,--undefined=_Z28loadSysmoduleInternalWithArgjjPvjPi
	-Wl,--undefined=_Z30unloadSysmoduleInternalWithArgjjPvjPi
	-Wl,--undefined=sceAesScheduleKey
	-Wl,--undefined=sceAesEncrypt
	-Wl,--undefined=sceAesDecrypt
	-Wl,--undefined=_ZN17TrophyHttpRequest11ReadCheckedEP12TrophyHandlePvjPj
	-Wl,--undefined=_ZN17TrophyCancelToken4TermEv
	-Wl,--undefined=_Z24npTrophyProgressNoopTermP14TrophyProgress
	-Wl,--undefined=_Z19npTrophyHeapAllocCbjPv
	-Wl,--undefined=_Z18npTrophyHeapFreeCbPvS_
	-Wl,--undefined=_Z16npTrophyHeapFreePv
	-Wl,--undefined=_Z22npTrophyHeapGetContextv
	-Wl,--undefined=_ZN14TrophyProgressC1Ev
	-Wl,--undefined=_ZNK16TrophyStatusInfo7IsValidEv
	-Wl,--undefined=_ZN20TrophyXmlAttrBuilderC1Ev
	-Wl,--undefined=_ZN19TrophyXmlDocBuilderC1Ev
	-Wl,--undefined=_ZNK17TrophyHttpRequest6IsOpenEv
	-Wl,--undefined=_ZN3paf6vectorIN6fl_dlg17ContactsListParamENS_9allocatorIS2_EEE9push_backERKS2_
	-Wl,--undefined=_ZN3paf13intrusive_ptrINS_5graph7SurfaceEEaSERKS3_
	-Wl,--undefined=_ZN3paf13intrusive_ptrINS_5graph7SurfaceEED1Ev
	-Wl,--undefined=_ZN3paf6vectorIN6dbutil10ColumnNameENS_9allocatorIS2_EEE9push_backERKS2_
	-Wl,--undefined=_ZN3paf6vectorIN6fl_dlg13RowCacheEntryENS_9allocatorIS2_EEE5clearEv
	-Wl,--undefined=_ZN3paf6vectorIN6fl_dlg13RowCacheEntryENS_9allocatorIS2_EEE9push_backERKS2_
)

set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/md5/libmd5.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector")
# libSceAes as Sony built it: GCC -O3 with loop prefetching and no memcpy loop distribution.
set_property(SOURCE ${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c APPEND PROPERTY COMPILE_OPTIONS
	-O3 -fprefetch-loop-arrays -fno-tree-loop-distribute-patterns)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections")
set_source_files_properties(
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/sdk/target/src/md5/md5.S
	${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/shell_text_util.cpp
	PROPERTIES COMPILE_OPTIONS "-include;${PSP2_SRC}/vsh/paf/include/rtc/rtc.h")
set_source_files_properties(
	${FL_DLG}/fl_list_pages.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=8")
set_source_files_properties(
	${FL_DLG}/fl_profile_mgr.cpp
	${FL_DLG}/fl_fof_profile_mgr.cpp
	${FL_DLG}/fl_presence_mgr.cpp
	${FL_DLG}/fl_presence_trophy.cpp
	${FL_DLG}/fl_trophy_mgr.cpp
	${FL_DLG}/fl_trophy_client.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_runtime.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_io.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_http.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_net_client.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0")
set_source_files_properties(
	${FL_DLG}/fl_trophy_inlines.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0;-Xinlinemaxsize=0")
set_source_files_properties(
	${FL_DLG}/fl_visualizers.cpp
	${FL_DLG}/fl_friend_select_vis.cpp
	${FL_DLG}/fl_history_me_vis_factory.cpp
	${FL_DLG}/fl_history_me_vis.cpp
	${FL_DLG}/fl_history_friend_vis_factory.cpp
	${FL_DLG}/fl_history_friend_vis.cpp
	${FL_DLG}/fl_subscribed_vis_factory.cpp
	${FL_DLG}/fl_subscribed_vis.cpp
	${FL_DLG}/fl_list_pages_base.cpp
	${FL_DLG}/fl_blocked_vis_factory.cpp
	${FL_DLG}/fl_blocked_vis.cpp
	${FL_DLG}/fl_db_rowcache.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=32")
if(FW STREQUAL "3.650.011-TOOL")
	set_property(SOURCE ${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_runtime.cpp
		APPEND PROPERTY COMPILE_DEFINITIONS "NP_TROPHY_NO_DEBUG_MODE")
endif()
set_source_files_properties(
	${PSP2_SRC}/vsh/cdlg/src/companion_dialog/src/furl_stack.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=28")
set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_IDPARAM_INLINE_COPY_DTOR"
	COMPILE_OPTIONS "-Xautoinlinesize=0;-Xinlinemaxsize=1600")
