enable_language(CXX)

set(MODULE_IMPORT_NAMES
	vsh/app/common/src/party_member_list_plugin/exports.yml
	vsh/app/common/src/bXCe/exports.yml
	vsh/app/common/src/dbutil/exports.yml
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/app/common/src/sqlite/exports.yml
	vsh/app/common/src/libFflMp4/exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
)

set(CDLG ${PSP2_SRC}/vsh/cdlg/src)
set(FL_DLG ${CDLG}/friendlist_dialog)
set(FRIEND ${CDLG}/friend_select)
set(MSG_API ${CDLG}/psn_mail_dialog/src/msg_api)
set(PICTURE ${PSP2_SRC}/vsh/app/shell/src/picture_file_creator)
set(TROPHY ${PSP2_SRC}/vsh/app/shell/src/np/trophy)

psp2_module(vs0_app_NPXS10014_eboot KIND user COMPILER snc SOURCES
	psn_mail_main/psn_mail_main.cpp
	psn_mail_main/psn_mail_plugin.cpp
	common/src/mail_dialog.cpp
	common/src/mail_dialogs_ext.cpp
	common/src/util.cpp
	controller/src/mail_event.cpp
	controller/src/mail_plugin.cpp
	controller/src/mail_tasks_a.cpp
	controller/src/mail_tasks_b.cpp
	controller/src/mail_tasks_c.cpp
	controller/src/task_mgr.cpp
	data/src/game_data_detail.cpp
	data/src/message_info.cpp
	data/src/session_invite_detail.cpp
	manager/src/account.cpp
	manager/src/address_map.cpp
	manager/src/avatar_cache_helper.cpp
	manager/src/game_data_request_mgr.cpp
	manager/src/group_info.cpp
	manager/src/image_surface_pool.cpp
	manager/src/mail_request.cpp
	manager/src/mail_request_mgr.cpp
	manager/src/mailto_parser.cpp
	manager/src/network_mgr.cpp
	manager/src/network_request.cpp
	manager/src/session_request_mgr.cpp
	manager/src/ui_db.cpp
	manager/src/voice_message_mgr.cpp
	manager/src/voice_msg_controller.cpp
	manager/src/voice_msg_thread.cpp
	manager/src/voice_msg_mp4_file.cpp
	manager/src/voice_msg_task.cpp
	manager/src/voice_msg_codec.cpp
	view/src/mail_view.cpp
	view/src/view_transition.cpp
	view/src/view_stack.cpp
	view/src/widget_util.cpp
	view/src/group_title_edit_view.cpp
	view/src/header_footer_view.cpp
	view/src/group_list_view.cpp
	view/src/root_view.cpp
	view/src/sign_in_view.cpp
	view/src/recipient_view.cpp
	view/src/online_id_input_view.cpp
	view/src/member_list_view.cpp
	view/src/messaging_setting_view.cpp
	view/src/message_list_view.cpp
	view/src/voice_message_view.cpp
	view/src/message_view.cpp
	${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp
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
	${FL_DLG}/fl_image_cache.cpp
	${CDLG}/common_gui_dialog/layouts.cpp
	${CDLG}/common_gui_dialog/error_dialog.cpp
	${CDLG}/common_gui_dialog/common_gui_dialog.cpp
	${CDLG}/common_gui_dialog/dialog.cpp
	${CDLG}/savedata_dialog/basic_visualizer.cpp
	${PSP2_SRC}/vsh/app/common/src/filelist/src/db_iterator.cpp
	${PSP2_SRC}/vsh/app/common/src/filelist/src/db_result_iterator32.cpp
	${PSP2_SRC}/vsh/app/common/src/filelist/src/db_cell_source.cpp
	${PSP2_SRC}/vsh/app/common/src/filelist/src/db_visualizer.cpp
	${CDLG}/savedata_dialog/null_cell_source.cpp
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${MSG_API}/msg_api_session.cpp
	${MSG_API}/msg_api_sync.cpp
	${MSG_API}/msg_api_db.cpp
	${MSG_API}/msg_api_core.cpp
	${MSG_API}/msg_api_ipmi.cpp
	${MSG_API}/msg_api_workers.cpp
	${MSG_API}/msg_api_worker_base.cpp
	${MSG_API}/msg_api_util.cpp
	${MSG_API}/np_community_ext.c
	${PSP2_SRC}/vsh/app/common/src/np/np_community/np_community.c
	${PSP2_SRC}/vsh/app/common/src/np/np_community/np_community_profile.c
	${PSP2_SRC}/vsh/app/common/src/grief_report/grief_report_launch.cpp
	${PICTURE}/picture_stream.cpp
	${PICTURE}/picture_exif_writer.cpp
	${PICTURE}/picture_encoder.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/np_imps_utility_api.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/operation.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility_ipc/np_imps_utility_ipc_message_client.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/ipc_client.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/callbacks.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/result_getters.cpp
	${FL_DLG}/fl_trophy_client.cpp
	${FL_DLG}/fl_trophy_inlines.cpp
	${TROPHY}/nptrophy_runtime.cpp
	${TROPHY}/nptrophy_io.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_g.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_impl_g.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appdb.cpp
	${PSP2_SRC}/vsh/app/shell/src/activity_drawobj/activity_drawobj.cpp
	${FRIEND}/friend_select_module.cpp
	${FRIEND}/friend_select_app.cpp
	${FRIEND}/friend_select_webapi.cpp
	${FRIEND}/friend_select_ui.cpp
	${FRIEND}/friend_select_item.cpp
	${CDLG}/invitation_impl_dialog/si_core.cpp
	${CDLG}/invitation_impl_dialog/si_core_base.cpp
	${CDLG}/invitation_impl_dialog/si_request.cpp
	${CDLG}/invitation_impl_dialog/si_core_data.cpp
	${CDLG}/invitation_impl_dialog/si_core_util.cpp
	${CDLG}/game_custom_data_impl_dialog/gcd_core.cpp
	${CDLG}/game_custom_data_impl_dialog/gcd_core_base.cpp
	${CDLG}/game_custom_data_impl_dialog/gcd_request.cpp
	${CDLG}/game_custom_data_impl_dialog/gcd_core_data.cpp
	${CDLG}/game_custom_data_impl_dialog/gcd_core_util.cpp
	${FRIEND}/friend_lib_list.cpp
	${FRIEND}/friend_lib_core.cpp
	${FRIEND}/friend_lib_http.cpp
	${CDLG}/companion_dialog/src/furl_stack.cpp
	${FL_DLG}/fl_storage.cpp
	${TROPHY}/nptrophy_net_client.cpp
	${TROPHY}/nptrophy_http.cpp
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/vsh/app/shell/shell_text_util.cpp
	${CDLG}/savedata_dialog/basic_segment_source.cpp
	${FL_DLG}/fl_db_rowcache.cpp
	${PSP2_SRC}/vsh/app/shell/shell_regmgr_error.cpp
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	${PSP2_SRC}/sys/sdk/target/src/md5/libmd5.c
	${PSP2_SRC}/vsh/app/shell/src/activity_drawobj/activity_shader.cpp
	${PSP2_SRC}/vsh/app/shell/src/activity_drawobj/cg/programs.S
	${FRIEND}/friend_lib_update_button.cpp
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/sdk/target/src/md5/md5.S
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_start.S
)

target_compile_definitions(vs0_app_NPXS10014_eboot PRIVATE PSP2_STRIP_UNUSED FL_FRIENDS_SYSTEM_OPEN)
target_link_options(vs0_app_NPXS10014_eboot PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=SceIpmi_9EE9496B=_ZN11IpmiWrapper6Client9getClientEv
	-Wl,--no-warn-mismatch
	-Wl,--defsym=module_start=_start
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,-u,_stop
	-Wl,-u,getargc
	-Wl,-u,getargv
	# linked by Sony with no reference left to them
	-Wl,--undefined=sceAesScheduleKey
	-Wl,--undefined=sceAesEncrypt
	-Wl,--undefined=sceAesDecrypt
	-Wl,--undefined=_Z18npTrophyHeapFreeCbPvS_
	-Wl,--undefined=_Z19npTrophyHeapAllocCbjPv
)
target_include_directories(vs0_app_NPXS10014_eboot PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
	${PSP2_SRC}
	${PSP2_SRC}/vsh/paf/include
	${PSP2_SRC}/vsh/paf
	${PSP2_SRC}/vsh/paf/src
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub
	${CDLG}/msg_dialog
	${CDLG}/common_gui_dialog
	${CDLG}/msg_dialog
	${CDLG}/invitation_impl_dialog
	${CDLG}/game_custom_data_impl_dialog
	${FL_DLG}
	${FRIEND}
	${MSG_API}
	${PICTURE}
	${PSP2_SRC}/contrib/sqlite-3.7.6.3
	${PSP2_SRC}/vsh/app/common/src
	${PSP2_SRC}/vsh/app/common/src/bXCe
	${PSP2_SRC}/vsh/app/common/src/dbutil
	${PSP2_SRC}/vsh/app/common/src/np
	${PSP2_SRC}/vsh/app/common/src/np/np_community
	${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin
	${PSP2_SRC}/vsh/app/shell
	${PSP2_SRC}/vsh/app/shell/src
	${PSP2_SRC}/vsh/app/shell/src/livespace_db
	${PSP2_SRC}/vsh/app/shell/src/filelist
	${PSP2_SRC}/vsh/app/shell/src/activity_drawobj
	${TROPHY}
	${CDLG}/savedata_dialog
	${CDLG}/companion_dialog/src
	${PSP2_SRC}/vsh/lowlayer/src
	${PSP2_SRC}/sys/internal/include
	${PSP2_SRC}/sys/internal/usermode/src
)

set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x700000;PAF_PRX_LOADER_RESERVED0=100000;PAF_PRX_LOADER_STUB_SYSMODULE")
set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit")

# contacts_list_plugin (fl_dlg), as the friend list dialog and np_message_contacts build it
set(fl_dlg_defs "POPUP_LIST_VIEW_USE_PAF_SHOW_HELD;POPUP_LIST_VIEW_INLINE_DTOR;POPUP_LIST_VIEW_INLINE_VECTOR_DTORS;POPUP_LIST_VIEW_THEME_POINTER;NP_TROPHY_INLINE_HELPERS;NP_IMPS_UTILITY_OBSERVER_API;FILELIST_RESULT_ITERATOR_BASE_DRAG;FILELIST_DB_CELL_SOURCE_FACTORY_CTOR;PAF_VECTOR_INLINE_WSTRING_DTOR")
set_source_files_properties(
	${FL_DLG}/fl_storage.cpp
	${FL_DLG}/fl_image_cache.cpp
	${CDLG}/savedata_dialog/basic_visualizer.cpp
	${CDLG}/savedata_dialog/basic_segment_source.cpp
	${CDLG}/savedata_dialog/null_cell_source.cpp
	${PSP2_SRC}/vsh/app/common/src/filelist/src/db_iterator.cpp
	${PSP2_SRC}/vsh/app/common/src/filelist/src/db_result_iterator32.cpp
	${PSP2_SRC}/vsh/app/common/src/filelist/src/db_cell_source.cpp
	${PSP2_SRC}/vsh/app/common/src/filelist/src/db_visualizer.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/np_imps_utility_api.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/operation.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/ipc_client.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/callbacks.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/result_getters.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility_ipc/np_imps_utility_ipc_message_client.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_g.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_impl_g.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appdb.cpp
	${PSP2_SRC}/vsh/app/shell/shell_regmgr_error.cpp
	PROPERTIES COMPILE_DEFINITIONS "${fl_dlg_defs}")
set_source_files_properties(${FL_DLG}/fl_list_pages.cpp PROPERTIES
	COMPILE_DEFINITIONS "${fl_dlg_defs}" COMPILE_OPTIONS "-Xautoinlinesize=8")
set_source_files_properties(
	${FL_DLG}/fl_profile_mgr.cpp
	${FL_DLG}/fl_fof_profile_mgr.cpp
	${FL_DLG}/fl_presence_mgr.cpp
	${FL_DLG}/fl_presence_trophy.cpp
	${FL_DLG}/fl_trophy_mgr.cpp
	${FL_DLG}/fl_trophy_client.cpp
	${TROPHY}/nptrophy_io.cpp
	${TROPHY}/nptrophy_http.cpp
	${TROPHY}/nptrophy_net_client.cpp
	PROPERTIES COMPILE_DEFINITIONS "${fl_dlg_defs}" COMPILE_OPTIONS "-Xautoinlinesize=0")
set(trophy_runtime_defs ${fl_dlg_defs})
if(FW STREQUAL "3.650.011-TOOL")
	list(APPEND trophy_runtime_defs NP_TROPHY_NO_DEBUG_MODE)
endif()
set_source_files_properties(${TROPHY}/nptrophy_runtime.cpp PROPERTIES
	COMPILE_DEFINITIONS "${trophy_runtime_defs}" COMPILE_OPTIONS "-Xautoinlinesize=0")
set_source_files_properties(${FL_DLG}/fl_trophy_inlines.cpp PROPERTIES
	COMPILE_DEFINITIONS "${fl_dlg_defs}" COMPILE_OPTIONS "-Xautoinlinesize=0;-Xinlinemaxsize=0")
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
	PROPERTIES COMPILE_DEFINITIONS "${fl_dlg_defs}" COMPILE_OPTIONS "-Xautoinlinesize=32")
set_source_files_properties(${CDLG}/companion_dialog/src/furl_stack.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=28")
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/shell_text_util.cpp PROPERTIES
	COMPILE_OPTIONS "-include;${PSP2_SRC}/vsh/paf/include/rtc/rtc.h")

# the popup list and the views that open it
set(popup_list_defs "POPUP_LIST_VIEW_INLINE_DTOR;POPUP_LIST_VIEW_THEME_POINTER;POPUP_LIST_VIEW_THEME_RULES")
set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp PROPERTIES
	COMPILE_DEFINITIONS "${popup_list_defs};POPUP_LIST_VIEW_USE_PAF_SHOW_HELD;POPUP_LIST_VIEW_INLINE_VECTOR_DTORS;PAF_VECTOR_INLINE_WSTRING_DTOR;PAF_IDPARAM_INLINE_COPY_DTOR"
	COMPILE_OPTIONS "-Xautoinlinesize=0;-Xinlinemaxsize=1600")
set_source_files_properties(
	view/src/widget_util.cpp
	view/src/group_title_edit_view.cpp
	view/src/header_footer_view.cpp
	view/src/group_list_view.cpp
	view/src/root_view.cpp
	view/src/sign_in_view.cpp
	view/src/recipient_view.cpp
	view/src/online_id_input_view.cpp
	view/src/member_list_view.cpp
	view/src/messaging_setting_view.cpp
	view/src/message_list_view.cpp
	view/src/voice_message_view.cpp
	view/src/message_view.cpp
	view/src/view_stack.cpp
	view/src/mail_view.cpp
	view/src/view_transition.cpp
	common/src/mail_dialogs_ext.cpp
	data/src/message_info.cpp
	manager/src/address_map.cpp
	psn_mail_main/psn_mail_plugin.cpp
	PROPERTIES COMPILE_DEFINITIONS "${popup_list_defs}")

# the application's own sources
set(mail_sources
	psn_mail_main/psn_mail_main.cpp
	psn_mail_main/psn_mail_plugin.cpp
	common/src/mail_dialog.cpp
	common/src/mail_dialogs_ext.cpp
	common/src/util.cpp
	controller/src/mail_event.cpp
	controller/src/mail_plugin.cpp
	controller/src/mail_tasks_a.cpp
	controller/src/mail_tasks_b.cpp
	controller/src/mail_tasks_c.cpp
	controller/src/task_mgr.cpp
	data/src/game_data_detail.cpp
	data/src/message_info.cpp
	data/src/session_invite_detail.cpp
	manager/src/account.cpp
	manager/src/address_map.cpp
	manager/src/avatar_cache_helper.cpp
	manager/src/game_data_request_mgr.cpp
	manager/src/group_info.cpp
	manager/src/image_surface_pool.cpp
	manager/src/mail_request.cpp
	manager/src/mail_request_mgr.cpp
	manager/src/mailto_parser.cpp
	manager/src/network_mgr.cpp
	manager/src/network_request.cpp
	manager/src/session_request_mgr.cpp
	manager/src/ui_db.cpp
	manager/src/voice_message_mgr.cpp
	manager/src/voice_msg_controller.cpp
	manager/src/voice_msg_thread.cpp
	manager/src/voice_msg_mp4_file.cpp
	manager/src/voice_msg_task.cpp
	manager/src/voice_msg_codec.cpp
	view/src/mail_view.cpp
	view/src/view_transition.cpp
	view/src/view_stack.cpp
	view/src/widget_util.cpp
	view/src/group_title_edit_view.cpp
	view/src/header_footer_view.cpp
	view/src/group_list_view.cpp
	view/src/root_view.cpp
	view/src/sign_in_view.cpp
	view/src/recipient_view.cpp
	view/src/online_id_input_view.cpp
	view/src/member_list_view.cpp
	view/src/messaging_setting_view.cpp
	view/src/message_list_view.cpp
	view/src/voice_message_view.cpp
	view/src/message_view.cpp)
set_property(SOURCE ${mail_sources} APPEND PROPERTY COMPILE_DEFINITIONS
	PAF_INTRUSIVE_PTR_SWAP_ASSIGN PAF_VECTOR_NOINLINE_ASSIGN_STRING PAF_V4_OP_ALWAYS_INLINE
	PAF_VECTOR_ALLOCATOR_DEFAULT_CTOR)
# a system application's dialog parameters carry this version
set_property(SOURCE common/src/mail_dialogs_ext.cpp APPEND PROPERTY COMPILE_DEFINITIONS
	SCE_PSP2_SDK_VERSION=0xFFFFFFFFu)
set_property(SOURCE controller/src/mail_tasks_c.cpp APPEND PROPERTY COMPILE_DEFINITIONS PAF_MAP_NOINLINE_INDEX)
set_property(SOURCE common/src/util.cpp APPEND PROPERTY COMPILE_DEFINITIONS PAF_STRING_NOINLINE_FIND)
set_property(SOURCE manager/src/voice_msg_codec.cpp APPEND PROPERTY COMPILE_DEFINITIONS PAF_LIST_INLINE_POP_FRONT)
set_property(SOURCE manager/src/avatar_cache_helper.cpp APPEND PROPERTY COMPILE_DEFINITIONS PAF_MAP_INLINE_INDEX)
set_property(SOURCE
	common/src/mail_dialog.cpp
	view/src/messaging_setting_view.cpp
	view/src/widget_util.cpp
	APPEND PROPERTY COMPILE_DEFINITIONS PAF_VECTOR_INLINE_WSTRING_DTOR)
set_property(SOURCE view/src/widget_util.cpp APPEND PROPERTY COMPILE_DEFINITIONS POPUP_LIST_VIEW_INLINE_VECTOR_DTORS)
set_property(SOURCE
	common/src/mail_dialogs_ext.cpp
	manager/src/avatar_cache_helper.cpp
	manager/src/image_surface_pool.cpp
	manager/src/ui_db.cpp
	manager/src/voice_msg_codec.cpp
	manager/src/voice_msg_mp4_file.cpp
	psn_mail_main/psn_mail_plugin.cpp
	APPEND PROPERTY COMPILE_OPTIONS -Xautoinlinesize=0)
set_property(SOURCE common/src/mail_dialog.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN4mail14MailDialogBase5CloseEv+_ZN4mail14MailDialogBase4OpenEPNS_8MailViewE+_ZN4mail13DialogManager11CloseDialogEi+_ZN4mail13DialogManager18CloseOverlayDialogEi)
set_property(SOURCE controller/src/mail_tasks_c.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN4mail16FriendSelectTaskC1EiRKN3paf6vectorINS1_13intrusive_ptrINS_7AddressEEENS1_9allocatorIS5_EEEE+_ZN4mail15SendMessageTaskC1EN3paf12basic_stringIwNS1_11char_traitsIwEENS1_9allocatorIwEEEENS1_13intrusive_ptrINS_9GroupInfoEEENS2_IcNS3_IcEENS5_IcEEEE)


set_property(SOURCE view/src/message_list_view.cpp APPEND PROPERTY COMPILE_OPTIONS -Xinlinemaxsize=1890
	-Xnoinline=_ZN3paf6vectorI17PopupListItemDataNS_9allocatorIS1_EEEC1ERKS3_+_ZN3paf6vectorIjNS_9allocatorIjEEEC1ERKS2_+_ZN3paf6vectorIN4mail15MessageListView4ItemENS_9allocatorIS3_EEE9push_backERKS3_+_ZN3paf2ui6Widget4ShowEhPNS_5TimerEPFvS3_PNS0_12AnimListenerEPvS6_S6_Ef)
set_property(SOURCE view/src/message_view.cpp APPEND PROPERTY COMPILE_OPTIONS -Xinlinemaxsize=1850)
set_property(SOURCE ${PSP2_SRC}/vsh/app/common/src/grief_report/grief_report_launch.cpp APPEND PROPERTY COMPILE_OPTIONS -Xnoinline=_Z12MountWorkDirv)

# message database and IPC client shared with the message dialogs
set_source_files_properties(
	${MSG_API}/msg_api_session.cpp
	${MSG_API}/msg_api_sync.cpp
	${MSG_API}/msg_api_db.cpp
	${MSG_API}/msg_api_core.cpp
	${MSG_API}/msg_api_ipmi.cpp
	${MSG_API}/msg_api_workers.cpp
	${MSG_API}/msg_api_worker_base.cpp
	${MSG_API}/msg_api_util.cpp
	PROPERTIES COMPILE_DEFINITIONS PSM_PROXY_BUILD)

# picture creator, as the camera import dialog builds it
set_source_files_properties(${PICTURE}/picture_stream.cpp PROPERTIES
	COMPILE_DEFINITIONS CAMERAIMPORT_PICTURE_CREATOR COMPILE_OPTIONS "-Xautoinlinesize=20")
set_source_files_properties(${PICTURE}/picture_exif_writer.cpp ${PICTURE}/picture_encoder.cpp PROPERTIES
	COMPILE_DEFINITIONS CAMERAIMPORT_PICTURE_CREATOR COMPILE_OPTIONS "-Xautoinlinesize=0")

# session invitation core
set_property(SOURCE ${CDLG}/invitation_impl_dialog/si_core.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN7si_core13SceSiCoreImpl11OnPushEventEiiPKcPKNS_12PushUserInfoES5_S2_S2_j)
set_property(SOURCE ${CDLG}/invitation_impl_dialog/si_core_util.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN7si_core17ParsePlatformNameEPKcj)

set_property(SOURCE ${CDLG}/game_custom_data_impl_dialog/gcd_core_util.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN8gcd_core17ParsePlatformNameEPKcj)

# friend_select_plugin and SceFriendLib
set_source_files_properties(
	${FRIEND}/friend_select_module.cpp
	${FRIEND}/friend_select_app.cpp
	${FRIEND}/friend_select_webapi.cpp
	${FRIEND}/friend_select_ui.cpp
	${FRIEND}/friend_select_item.cpp
	${FRIEND}/friend_lib_list.cpp
	${FRIEND}/friend_lib_core.cpp
	${FRIEND}/friend_lib_http.cpp
	${FRIEND}/friend_lib_update_button.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0"
	COMPILE_DEFINITIONS "FRIEND_SELECT_EMBEDDED;FRIEND_SELECT_NETWORK_TICK;FRIEND_SELECT_USE_MSG_DIALOG_UTIL;MsgDialogFormat=shellFormatText;PAF_VECTOR_INLINE_WSTRING_DTOR;POPUP_LIST_VIEW_INLINE_VECTOR_DTORS")

# The common dialog and application share the same positional text formatter.
set_source_files_properties(${CDLG}/common_gui_dialog/error_dialog.cpp PROPERTIES
	COMPILE_DEFINITIONS "MsgDialogFormat=shellFormatText;PAF_EVENTCB_INLINE_CTOR;PAF_VECTOR_INLINE_WSTRING_DTOR")
set_source_files_properties(
	${CDLG}/common_gui_dialog/common_gui_dialog.cpp
	${CDLG}/common_gui_dialog/dialog.cpp
	PROPERTIES COMPILE_DEFINITIONS PAF_EVENTCB_INLINE_CTOR)

set_source_files_properties(${PSP2_SRC}/vsh/app/shell/src/activity_drawobj/activity_drawobj.cpp
	PROPERTIES COMPILE_DEFINITIONS PAF_GRAPHICS_DRAWOBJ_EFFECT_PATH_H)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/src/activity_drawobj/activity_shader.cpp
	PROPERTIES COMPILE_DEFINITIONS "ACTIVITY_SHADER_CDLG;ACTIVITY_SHADER_DIRECT_SPEC;ACTIVITY_SHADER_OUTLINE_CDLG_PTRS")
include("${PSP2_SRC}/vsh/paf/cg/cg.cmake")
psp2_paf_cg(vs0_app_NPXS10014_eboot "${PSP2_SRC}/vsh/app/shell/src/activity_drawobj/cg")

# SDK libraries Sony built with GCC and without stack guards
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/md5/libmd5.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector")
# libSceAes as Sony built it: GCC -O3 with loop prefetching and no memcpy loop distribution.
set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-O3;-fprefetch-loop-arrays;-fno-tree-loop-distribute-patterns")
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections")
set_source_files_properties(
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/sdk/target/src/md5/md5.S
	${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)

# functions Sony's build kept out of line (their callers branch to them)
set_property(SOURCE view/src/message_view.cpp APPEND PROPERTY COMPILE_OPTIONS -Xinlinemaxsize=1850)
set_property(SOURCE view/src/group_list_view.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN4mail13GroupListView10ToggleItemEPN3paf2ui8ListItemE)
set_property(SOURCE controller/src/mail_event.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN4mail9MailEvent6CancelEv)
set_property(SOURCE view/src/member_list_view.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN4mail14MemberListView9GetMemberEj)
set_property(SOURCE view/src/online_id_input_view.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN4mail17OnlineIdInputView14CheckRecipientERKN3paf12basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEE)
set_property(SOURCE view/src/recipient_view.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN4mail13RecipientView12RemoveMemberEi+_ZN4mail13RecipientView14CheckRecipientERKN3paf12basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEE)
set_property(SOURCE view/src/sign_in_view.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN4mail10SignInView5LeaveEi)
set_property(SOURCE manager/src/voice_msg_task.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN4mail15VoiceRecordTask10OpenInPortEv+_ZN4mail15VoiceRecordTask13GetFirstFrameEv+_ZN4mail13VoicePlayTask13ClosePlaybackEv+_ZN4mail15VoiceRecordTask14CloseRecordingEv+_ZN4mail13VoicePlayTask11OpenOutPortEi+_ZN4mail13VoicePlayTask14ReleaseOutPortEi+_ZN4mail15VoiceRecordTask13ReleaseInPortEi)
set_property(SOURCE manager/src/voice_msg_controller.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN4mail18VoiceMsgController11GetPositionEv)
set_property(SOURCE ${FL_DLG}/fl_db_rowcache.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN3paf6vectorIN6fl_dlg13RowCacheEntryENS_9allocatorIS2_EEE5clearEv+_ZN3paf6vectorIN6fl_dlg13RowCacheEntryENS_9allocatorIS2_EEE9push_backERKS2_+_ZN3paf6vectorIN6dbutil10ColumnNameENS_9allocatorIS2_EEE9push_backERKS2_)
set_property(SOURCE ${FL_DLG}/fl_list_pages.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN6fl_dlg17ContactsPageStack10GetTopPageEv+_ZN3paf6vectorIN6fl_dlg17ContactsListParamENS_9allocatorIS2_EEE9push_backERKS2_+_ZN6fl_dlg17ContactsPageStack13PopFurlWidgetEv)
set_property(SOURCE ${FL_DLG}/fl_visualizers.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN3paf13intrusive_ptrINS_5graph7SurfaceEEaSERKS3_)
set_property(SOURCE ${TROPHY}/nptrophy_io.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN17TrophyCancelToken4TermEv+_ZN14TrophyProgressC1Ev+_ZN14TrophyProgressD1Ev)
set_property(SOURCE ${TROPHY}/nptrophy_net_client.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZNK16TrophyStatusInfo7IsValidEv+_ZN20TrophyXmlAttrBuilderC1Ev+_ZN19TrophyXmlDocBuilderC1Ev+_ZNK17TrophyHttpRequest6IsOpenEv)
