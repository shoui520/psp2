# SceMiniSettings (vs0:app/NPXS10104/eboot.bin): the settings application with only the
# debug, EmPR, IDU, PSN and system plugins
enable_language(CXX)

set(MODULE_IMPORT_NAMES
	vsh/app/common/src/dbutil/exports.yml
	sys/internal/usermode/src/libnet/exports.yml
	vsh/app/settings/core/exports.yml
	vsh/app/common/src/bXCe/exports.yml
	vsh/app/common/src/sqlite/exports.yml
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/cdlg/src/npeula_dialog/state_check.imports.yml
	vsh/app/common/src/ini_file_processor/exports.yml
	vsh/cdlg/src/common_gui_dialog/exports.yml
	vsh/cdlg/src/cdlg_mgr/exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
	vsh/app/shell/src/liblocation/src/location_permission_client/exports.yml
)

set(SETTINGS_ROOT ${PSP2_SRC}/vsh/app/settings)
include(${SETTINGS_ROOT}/settings_xml.cmake)

psp2_module(vs0_app_NPXS10104_eboot KIND user COMPILER snc SOURCES
	${SETTINGS_ROOT}/system_settings_main/main.cpp
	${SETTINGS_ROOT}/system_settings_main/system_settings_main.cpp
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_g.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_impl_g.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appdb.cpp
	${SETTINGS_ROOT}/debug_settings_plugin/debug_settings_plugin.cpp
	${SETTINGS_ROOT}/debug_settings_plugin/debug_mobile_page.cpp
	${SETTINGS_ROOT}/debug_settings_plugin/debug_network_page.cpp
	${SETTINGS_ROOT}/debug_settings_plugin/debug_misc_pages.cpp
	${SETTINGS_ROOT}/debug_settings_plugin/debug_np_page.cpp
	${SETTINGS_ROOT}/debug_settings_plugin/debug_system_page.cpp
	${SETTINGS_ROOT}/debug_settings_plugin/debug_visibility_tables.cpp
	${SETTINGS_ROOT}/debug_settings_plugin/debug_multi_account.cpp
	${SETTINGS_ROOT}/debug_settings_plugin/debug_info_views.cpp
	${SETTINGS_ROOT}/debug_settings_plugin/debug_coredump_page.cpp
	${SETTINGS_ROOT}/empr_settings_plugin/empr_settings_plugin.cpp
	${SETTINGS_ROOT}/idu_settings_plugin/idu_download_job.cpp
	${SETTINGS_ROOT}/idu_settings_plugin/idu_settings_plugin.cpp
	${SETTINGS_ROOT}/idu_settings_plugin/idu_mc_jobs.cpp
	${SETTINGS_ROOT}/idu_settings_plugin/idu_get_list_job.cpp
	${SETTINGS_ROOT}/idu_settings_plugin/idu_id_dat.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_settings_plugin.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_account_manager.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_commerce_http.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_page_manager.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_activation_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_auto_update_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_avatar_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_panel_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_account_info_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_change_password_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_privacy_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_profile_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_change_subaccount_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_eula_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_facebook_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_main_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_policy_view_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_policies_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_subaccount_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_twitter_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_twitter_cell_source.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_twitter_context.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_twitter_visualizers.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_plugin.cpp
	${PSP2_SRC}/vsh/app/common/src/np/np_friend_privacylevel/privacy_level.c
	${PSP2_SRC}/vsh/app/common/src/np/np_friend_privacylevel/message_setting.c
	${PSP2_SRC}/vsh/app/common/src/np/activity/np_activity.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_ui_util.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_form_page_base.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_ctrl.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_ui.cpp
	${PSP2_SRC}/vsh/app/common/src/np/np_friend_privacylevel/status_client.c
	${PSP2_SRC}/vsh/app/common/src/np/activity/abstract_context_manager.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/context_manager.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/common/activity_object.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/common/activity_lock_manager.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/common/activity_memory.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/common/activity_mutex.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/common/activity_simple_lock.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_jobs.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/abstract_component.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/auth/component_auth.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/context/component_context.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/http/component_http.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/command_executor/component_command_executor.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/utility/component_utility.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/xml_generator/component_xml_generator.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/xml_parser/component_xml_parser.cpp
	${PSP2_SRC}/vsh/app/common/src/np/np_common/xml.c
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/xml_parser/observer/abstract_xml_parser_subject.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/xml_parser/handler/xml_parser_account_information_handler.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/xml_parser/handler/xml_parser_account_status_list_handler.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/xml_parser/handler/xml_parser_add_status_list_handler.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/xml_parser/handler/xml_parser_check_status_handler.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/xml_parser/handler/xml_parser_result_handler.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/xml_parser/handler/xml_parser_static_resource_handler.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/xml_parser/handler/xml_parser_status_detail_handler.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/xml_parser/handler/xml_parser_status_id_handler.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/xml_parser/handler/xml_parser_status_id_comment_handler.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/xml_parser/handler/xml_parser_status_info_handler.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/xml_parser/handler/xml_parser_status_timeline_handler.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/common/activity_xml_writer.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/common/activity_hmac.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/command/command_add_comment.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/command/command_add_status_list.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/command/command_add_vote_good_job.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/command/command_check_status_update.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/command/command_get_account_information.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/command/command_get_friend_status_timeline.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/command/command_get_friend_status_timeline_by_title.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/command/command_get_static_resource.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/command/command_get_status_detail.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/command/command_get_status_info.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/command/command_get_status_info_with_callback.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/command/command_get_status_timeline_by_account.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/command/command_get_status_timeline_by_account_and_title.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/command/command_remove_comment.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/command/command_remove_status.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/command/command_set_account_information.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/common/activity_debug.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/command/command_remove_vote_good_job.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_app.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/list_edge_shader.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/cg/programs.S
	${PSP2_SRC}/vsh/app/common/src/signin_ext/list_edge.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/plane_shadow.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/xml_parser/handler/abstract_xml_parser_handler.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/command/abstract_command.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_ui.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_model.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_commerce.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_http.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_reg.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_job_queue.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_image_manager.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/list_edge_obj.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_eula.cpp
	${SETTINGS_ROOT}/system_settings_plugin/system_settings_plugin.cpp
	${PSP2_SRC}/vsh/app/shell/popup_list.cpp
	${PSP2_SRC}/vsh/app/shell/shell_text_util.cpp
	${PSP2_SRC}/vsh/app/initialsetup/initialsetup_plugin/system_error.cpp
	${PSP2_SRC}/vsh/app/shell/src/dbsetup/dbrecovery_lib.cpp
	${PSP2_SRC}/vsh/app/common/src/mtp_client/mtp_client_lib.cpp
	${PSP2_SRC}/vsh/app/common/src/mtp_client/mtp_client_api.cpp
	${PSP2_SRC}/vsh/app/common/src/mtp_client/mtp_client_rpc.cpp
	${PSP2_SRC}/vsh/app/common/src/mtp_client/mtp_client_context.cpp
	${PSP2_SRC}/sys/internal/kernel/src/appmgr/fat_format.c
	${SETTINGS_ROOT}/common/storage_util.c
	${PSP2_SRC}/sys/internal/usermode/src/fsutil/partition.c
	${PSP2_SRC}/vsh/app/telephony/common/src/telephony_internal.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/common/tel_settings_ipc_ext.cpp
	${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/basic_segment_source.cpp
	${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/basic_visualizer.cpp
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${SETTINGS_ROOT}/system_settings_main/settings_prng.c
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_sysupchk_plugin.cpp
	${SETTINGS_ROOT}/common/bgdl_client.cpp
	${PSP2_SRC}/sys/sdk/target/src/base64/base64.c
	${PSP2_SRC}/vsh/cdlg/src/friendlist_dialog/fl_trophy_client.cpp
	${PSP2_SRC}/vsh/app/shell/src/dbsetup/id_dat.cpp
	${SETTINGS_ROOT}/common/appinfo_ipc_client.cpp
	${SETTINGS_ROOT}/common/theme_util.cpp
	${PSP2_SRC}/vsh/app/settings/theme_settings_plugin/shell_theme_loader.cpp
	${SETTINGS_ROOT}/common/app_config_common.cpp
	${SETTINGS_ROOT}/common/view_icon_job.cpp
	${PSP2_SRC}/vsh/app/initialsetup/initialsetup_plugin/datetime_setting_view.cpp
	${PSP2_SRC}/vsh/app/initialsetup/initialsetup_plugin/datetime_setting_layouts.cpp
	${PSP2_SRC}/vsh/app/initialsetup/initialsetup_plugin/spin_bg_decorator.cpp
	${SETTINGS_ROOT}/datetime_settings_plugin/datetime_setting_model.cpp
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha256.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_io.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_runtime.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_net_client.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_http.cpp
	${PSP2_SRC}/sys/sdk/target/lib/libSceNpDrm_stub/npdrm_act_stub.c
	${PSP2_SRC}/sys/internal/usermode/src/psmkdc/psm_drm.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_debug_stub.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_io_stub.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_format_stub.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_nvs_stub.c
	${PSP2_SRC}/sys/sdk/target/src/sfmt19937/sfmt19937.S
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S
	${PSP2_SRC}/sys/sdk/target/src/sha1/sha1.S
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_start.S
)

target_compile_definitions(vs0_app_NPXS10104_eboot PRIVATE
	SETTINGS_MINI
	PAF_VECTOR_INLINE_WSTRING_DTOR
	PSP2_STRIP_UNUSED
	SYSTEM_SETTINGS_CORE
	LSDB_SETTINGS_EXTRA
	PAF_PRX_LOADER_HEAP_SIZE=0x700000
	PAF_V4_OP_ALWAYS_INLINE
	FILELIST_WITH_DELETE_CHILD_EVENT_CALLBACK
	SHELL_THEME_READER_ONLY
	MPO_PARSER_EXIF_EXTRA
	FILELIST_DB_CELL_SOURCE_FACTORY_CTOR
	PAGE_WIZARD_SETTINGS_EXTRA
	SYSTEM_UPDATE_IDU_EXTENSIONS
	SYSTEM_UPDATE_OVERRIDE_SAX_STUBS
	SYSTEM_UPDATE_JOB_OUTLINE_DTOR
)
target_include_directories(vs0_app_NPXS10104_eboot PRIVATE
	${SETTINGS_ROOT}/system_settings_main
	${SETTINGS_XML_GEN_DIR}
	${PSP2_SRC}/vsh/paf/include
	${PSP2_SRC}/vsh/paf
	${PSP2_SRC}/vsh/paf/src
	${PSP2_SRC}/vsh/lowlayer/src
	${PSP2_SRC}/vsh/lowlayer/src/shell_svc
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog
	${PSP2_SRC}/vsh/cdlg/src/companion_dialog/src
	${PSP2_SRC}/vsh/app/settings/core
	${PSP2_SRC}/vsh/app/settings/core/data_accessor
	${PSP2_SRC}/vsh/app/settings/core/ui_manager
	${PSP2_SRC}/vsh/app/settings/core/generic_page
	${PSP2_SRC}/vsh/app/settings/app_settings_plugin
	${PSP2_SRC}/vsh/app/common/include
	${PSP2_SRC}/vsh/app/common/src
	${PSP2_SRC}/vsh/app/common/src/bXCe
	${PSP2_SRC}/vsh/app/common/src/dbutil
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor
	${PSP2_SRC}/contrib/sqlite-3.7.14
	${PSP2_SRC}/vsh/app/shell
	${PSP2_SRC}/vsh/app/shell/src
	${PSP2_SRC}/vsh/app/shell/src/livespace_db
	${PSP2_SRC}/vsh/app/initialsetup
	${PSP2_SRC}/vsh/app/telephony/common/include
	${PSP2_SRC}/vsh/app/shell/src/telephony_plugin/src/common
	${PSP2_SRC}/vsh/app/shell/src/telephony_plugin/src/common/include
	${PSP2_SRC}/vsh/app/common/src/filelist/include
	${SETTINGS_ROOT}/telephony_settings_plugin/src/common
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui
	${PSP2_SRC}/sys/internal/usermode/src
	${PSP2_SRC}/sys/internal/usermode/src/fsutil
	${PSP2_SRC}/sys/internal/kernel/src/appmgr
	${PSP2_SRC}/vsh/app/common/src/format_util
	${PSP2_SRC}/vsh/app/common/src/system_update
	${PSP2_SRC}/vsh/app/common/src/mtp/mtpr2
	${PSP2_SRC}/vsh/app/common/src/mtp_client
	${PSP2_SRC}/vsh/app/shell/src/shell_svc/src
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin
	${PSP2_SRC}/vsh/app/systemupdater
	${PSP2_SRC}/vsh/app/game/game_plugin
	${PSP2_SRC}/vsh/app/safemode
	${PSP2_SRC}/sys/internal/include/updater_core
	${PSP2_SRC}/sys/internal/usermode/src/updater_core
	${PSP2_SRC}/sys/internal/usermode/src/libaes
	${PSP2_SRC}/sys/internal/include
	${PSP2_SRC}/vsh/app/common/src/signin_ext
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog
	${PSP2_SRC}/vsh/cdlg/src/friendlist_dialog
	${PSP2_SRC}/vsh/cdlg/src/friendlist2_dialog/src
	${PSP2_SRC}/vsh/app/shell/src/np/trophy
	${PSP2_SRC}/vsh/app/common/src/np/activity
	${PSP2_SRC}/vsh/app/common/src/np/np_friend_privacylevel
)

set_source_files_properties(
	${SETTINGS_ROOT}/common/app_config_common.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN20AppConfigContextBase11getInstanceEv"
)

set_source_files_properties(
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c
	PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit"
)

set_source_files_properties(
	${SETTINGS_ROOT}/system_settings_main/main.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z16settingsPrngInitv+_Z16settingsPrngTermv+_Z20settingsModuleUnloadv"
)

set_source_files_properties(
	${SETTINGS_ROOT}/system_settings_main/system_settings_main.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z19settingsNetworkTermv+_ZN48_GLOBAL__N__24_system_settings_main_cpp_5d6f711c29abortSigninNetCheckForUpdaterEv+_ZN48_GLOBAL__N__24_system_settings_main_cpp_5d6f711c26abortSigninNetCheckForWifiEv+_ZN3paf6vectorI9LsdbValueNS_9allocatorIS1_EEE9push_backERKS1_+_ZN3paf3mapINS_12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEENS_6Plugin8ArgumentENS_4lessIS6_EENS4_IS8_EEEixERKS6_"
	COMPILE_DEFINITIONS "SCE_PSP2_SDK_VERSION=0xFFFFFFFFu"
)

set_source_files_properties(
	${SETTINGS_ROOT}/system_settings_main/settings_prng.c
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=sha1Transform"
)

set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/np/np_friend_privacylevel/privacy_level.c
	${PSP2_SRC}/vsh/app/common/src/np/np_friend_privacylevel/message_setting.c
	${PSP2_SRC}/vsh/app/common/src/np/np_friend_privacylevel/status_client.c
	PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=0
)

set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/auth/component_auth.cpp
	PROPERTIES
	COMPILE_DEFINITIONS "SceNpManagerTicket_A30BF29A=SceNpManager_29C9B8A5;SceNpManagerTicket_2B813EC7=SceNpManager_80036A44;SceNpManagerTicket_37F7F258=SceNpManager_8D7981D4"
)

set_source_files_properties(
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_plugin.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_ctrl.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_ui.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_jobs.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/plane_shadow.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_model.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_job_queue.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/list_edge_obj.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_eula.cpp
	PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=0
	COMPILE_DEFINITIONS "PageBase=SigninExtPageBase;SigninExtFormatMessage=shellFormatText;SIGNIN_EXT_NO_FORMAT_MESSAGE"
)

set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_app.cpp
	PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=40
	COMPILE_DEFINITIONS "PageBase=SigninExtPageBase;SigninExtFormatMessage=shellFormatText;SIGNIN_EXT_NO_FORMAT_MESSAGE"
)

set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_http.cpp
	PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=15
	COMPILE_DEFINITIONS "PageBase=SigninExtPageBase;SigninExtFormatMessage=shellFormatText;SIGNIN_EXT_NO_FORMAT_MESSAGE"
)

set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_commerce.cpp
	PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=15
	COMPILE_DEFINITIONS "PageBase=SigninExtPageBase;SigninExtFormatMessage=shellFormatText;SIGNIN_EXT_NO_FORMAT_MESSAGE"
)

set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_image_manager.cpp
	PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=25
	COMPILE_DEFINITIONS "PageBase=SigninExtPageBase;SigninExtFormatMessage=shellFormatText;SIGNIN_EXT_NO_FORMAT_MESSAGE"
)

set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_reg.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN7JobTaskC2EPN3paf3job8JobQueueEP9Callback1IiEPKc+_ZN7JobTaskD2Ev"
	COMPILE_DEFINITIONS "PageBase=SigninExtPageBase;SigninExtFormatMessage=shellFormatText;SIGNIN_EXT_NO_FORMAT_MESSAGE"
)

set_source_files_properties(
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections;-O3;-fprefetch-loop-arrays;-fno-tree-loop-distribute-patterns"
)

set_source_files_properties(
	${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S
	PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
)

set_source_files_properties(
	${PSP2_SRC}/sys/internal/kernel/src/appmgr/fat_format.c
	${PSP2_SRC}/sys/internal/usermode/src/fsutil/partition.c
	PROPERTIES
	COMPILE_DEFINITIONS "memset=sceClibMemset;memcpy=sceClibMemcpy_safe"
	COMPILE_OPTIONS "-UFW_DEBUG;-DFW_DEBUG=1;-DFAT_FORMAT_USER_KEEP_INLINE;-include;${PSP2_SRC}/vsh/app/shell/src/auth_reset_plugin/auth_reset_fat_compat.h;-Xautoinlinesize=0;-Xrelaxalias=0"
)

set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/popup_list.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=0;-Xinline=_ZN18ShellPopupListItemD1Ev"
	COMPILE_DEFINITIONS "POPUP_LIST_CDLG_HASHES;POPUP_LIST_USE_PAF_SHOW_HELD;POPUP_LIST_INLINE_COL_DTOR;PAF_HANDLER_NOINLINE_CB;PAF_HANDLER_NOINLINE_INTERVAL;PAF_WIDGET_NOINLINE_HIDE;PAF_IDPARAM_NOINLINE_DEFAULT"
)

set_source_files_properties(
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_sysupchk_plugin.cpp
	PROPERTIES
	COMPILE_DEFINITIONS "NC_SYSUPCHK_SHELL_FORMAT_TEXT;NC_SYSUPCHK_NO_SHELL_SIZE_TEXT"
	COMPILE_OPTIONS "-Xnoinline=_Z21sysupchkLaunchUpdaterPK18ShellSysupchkParam+_ZN18SysupchkControllerC1EPN3paf6PluginE+_ZN18SysupchkControllerD1Ev+_ZN18SysupchkController10InitializeEv+_ZN18SysupchkController14OnDialogButtonEii+_ZN18SysupchkController20HandleCheckCompletedEi+_ZN18SysupchkController5AbortEv"
)

set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/lib/libSceNpDrm_stub/npdrm_act_stub.c
	PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-fno-function-sections"
)

set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha256.c
	PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-fno-function-sections"
)

set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)

set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sfmt19937/sfmt19937.S
	PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
)

set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/base64/base64.c
	PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder"
)

set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_io_stub.c
	PROPERTIES
	COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;VSH_IO_MOUNT_NO_PATH_SIZE"
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)

set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_nvs_stub.c
	PROPERTIES
	COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;UPDATER_CORE_2014"
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)

set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_debug_stub.c
	PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)

set_source_files_properties(
	${SETTINGS_ROOT}/debug_settings_plugin/debug_settings_plugin.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z18debugFormatExecutei+_Z18debugMenuFlagsInitv+_ZN20DebugSettingsManager8InstanceEv+_ZN20DebugSettingsManager7DestroyEv+_ZN20DebugSettingsManager4InitEPN3paf6PluginE+_ZN20DebugSettingsManager4TermEPN3paf6PluginE+_ZN20DebugSettingsManager10OnPageInitEPKciPN3paf2ui5SceneE+_ZN20DebugSettingsManager14OnPageActivateEPKciPN3paf2ui5SceneE+_ZN20DebugSettingsManager16OnPageDeactivateEPKciPN3paf2ui5SceneE+_ZN20DebugSettingsManager14OnCheckVisibleEPKcPb+_ZN20DebugSettingsManager10OnGetValueEPKcP7Element+_ZN20DebugSettingsManager12OnPostCreateEPKcPN3paf2ui6WidgetE+_ZN20DebugSettingsManager10OnSetValueEPKcS1_PN3paf2ui6WidgetE+_ZN20DebugSettingsManager13OnUpdateValueEPKcS1_PN3paf2ui6WidgetE+_ZN20DebugSettingsManager9OnPageEndEPKc+_ZN13DebugPageBaseC2Ev+_ZN13DebugPageBaseD2Ev+_ZN16DebugDefaultPageC1Ev+_Z22debugRemoveAvContentDbi+_Z18debugRemoveShellDbi"
)

set_source_files_properties(
	${SETTINGS_ROOT}/debug_settings_plugin/debug_multi_account.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN19MultiAccountManager8doDeleteEj+_ZNK19MultiAccountManager13findEmptySlotEv+_ZNK19MultiAccountManager8getEntryEj"
)

set_source_files_properties(
	${SETTINGS_ROOT}/debug_settings_plugin/debug_np_page.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z22addMultiAccountElementi+_Z30startNoticeUpgradableStatusJobv"
)

set_source_files_properties(
	${SETTINGS_ROOT}/debug_settings_plugin/debug_system_page.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z28showMcEmulationRestartDialogi+_Z31showButtonBehaviorRestartDialogi+_Z23showRegionRestartDialogi+_Z23showDs4UsbRestartDialogi"
)

set_source_files_properties(
	${SETTINGS_ROOT}/debug_settings_plugin/debug_misc_pages.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN3paf3mapINS_12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEENS_6Plugin8ArgumentENS_4lessIS6_EENS4_IS8_EEEixERKS6_+_ZN14PhotoCopyParamC1Ev+_Z20showIduConfirmDialogPKcS0_PN3paf2ui6WidgetE+_Z26showBootParamRestartDialogPKcS0_PN3paf2ui6WidgetE+_Z23showLibgxmRestartDialogi+_ZN20PhotoSettingsCopyJobC1ERK14PhotoCopyParam+_ZN20PhotoSettingsCopyJob8copyFileEPKcS1_"
)

set_source_files_properties(
	${SETTINGS_ROOT}/debug_settings_plugin/debug_coredump_page.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z28showUploaderUrlConfirmDialogPN3paf2ui6WidgetE+_ZNK15CoreDumpManager9canDeleteEv+_ZN15CoreDumpManager12clearEntriesEv+_ZN15CoreDumpManager9startLoadEPFviPvES0_+_ZN15CoreDumpManager9startCopyEPFviPvES0_+_ZN15CoreDumpManager11startDeleteEPFviPvES0_+_ZN15CoreDumpLoadJobC1EPFviRKN3paf6vectorINS0_12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEENS5_IS7_EEEEPvESC_+_ZN15CoreDumpCopyJobC1ERKN3paf6vectorINS0_12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEENS5_IS7_EEEEPFviPvESC_+_ZN17CoreDumpDeleteJobC1ERKN3paf6vectorINS0_12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEENS5_IS7_EEEEPFviPvESC_+_ZN15CoreDumpJobBase14openWaitDialogEv+_ZN15CoreDumpJobBase18openProgressDialogEj+_ZN15CoreDumpJobBase16addProgressBytesEj+_ZN15CoreDumpJobBase17calcTotalCopySizeEv+_ZN15CoreDumpLoadJob14isCoreDumpFileEPKc+_ZNK15CoreDumpManager7getNameEi+_ZNK15CoreDumpManager8getCountEv+_ZN15CoreDumpManager8instanceEv+_ZN15CoreDumpManager11setSelectedEib+_ZN15CoreDumpManager14setAllSelectedEb+_ZNK15CoreDumpManager10isSelectedEi+_ZNK15CoreDumpManager16getSelectedCountEv+_ZNK15CoreDumpManager7canCopyEv+_ZN15CoreDumpManager14onLoadFinishedEiRKN3paf6vectorINS0_12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEENS5_IS7_EEEE"
)

set_source_files_properties(
	${SETTINGS_ROOT}/debug_settings_plugin/debug_info_views.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z26initNatTraversalInfoLabelsPN3paf2ui6WidgetEPNS_6PluginE+_Z16actMtpDisconnectv+_Z19actMtpHttpGetToFilePKcS0_+_Z19actMtpGetObjectOhfiiPKciPi+_ZN25ActMtpObjectStatusHandler15parseCommonAttrEPKcjPKN4bXCe4AttrE+_ZN25ActMtpObjectStatusHandler14parseGameAttrsEPKN4bXCe13AttributeListE+_ZN25ActMtpObjectStatusHandler11notifyEntryEv+_ZN24ActMtpObjectStatusParser10InitializeEPFvPK17ActMtpObjectEntryPvES3_+_ZN24ActMtpObjectStatusParser9TerminateEv+_ZN24ActMtpObjectStatusParser5ParseEPKcib+_ZN24ActMtpObjectStatusParserD1Ev+_ZN25ActMtpObjectStatusHandlerD1Ev"
)

set_source_files_properties(
	${PSP2_SRC}/vsh/app/settings/theme_settings_plugin/shell_theme_loader.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z36themeCheckFormatVersionForLoadOptionRKN3paf12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEE+_Z29themeParseBackgroundParamListP13LsdbThemeInfoiR10NsxXmlNode+_Z24themeParseThemeTextParamR10NsxXmlNodeP13LsdbThemeText+_Z28themeParseInfomationPropertyP13LsdbThemeInfo6LocalebR10NsxXmlNode+_Z22themeParseRootChildrenP13LsdbThemeInfo6LocaleibR10NsxXmlNodeb+_Z21themeParseRootElementP13LsdbThemeInfoPibR10NsxXmlNode+_ZN3paf4listI10NsxXmlNodeNS_9allocatorIS1_EEE5eraseENS_14_list_iteratorIS1_S3_EE"
)

set_source_files_properties(
	${SETTINGS_ROOT}/common/theme_util.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN13ThemeUtilImpl15GetCurrentThemeEPN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE+_ZN13ThemeUtilImpl15GetDefaultThemeEPN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE+_ZN13ThemeUtilImpl6ChangeERKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE+_ZN13ThemeUtilImpl6DeleteERKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE+_Z21getLocalizedThemeTextRK13LsdbThemeText6Locale"
)

set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/dbsetup/dbrecovery_lib.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z23dbRecoverySetErrorFlagsj"
)

set_source_files_properties(
	${SETTINGS_ROOT}/idu_settings_plugin/idu_mc_jobs.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN39_GLOBAL__N__15_idu_mc_jobs_cpp_d913f8ca17calcXmcVolumeSizeEyy+_ZN39_GLOBAL__N__15_idu_mc_jobs_cpp_d913f8ca18formatXmcPartitionEh+_ZN39_GLOBAL__N__15_idu_mc_jobs_cpp_d913f8ca12formatXmcAllEPFvjPvES0_+_ZN39_GLOBAL__N__15_idu_mc_jobs_cpp_d913f8ca15umountForFormatEv"
)

set_source_files_properties(
	${SETTINGS_ROOT}/psn_settings_plugin/psn_commerce_http.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN15psn_http_detail15PsnCommerce2CtxD1Ev+_ZN15psn_http_detail15PsnCommerce2Ctx7enqueueEP19PsnCommerce2RequestP20PsnCommerce2Callback+_ZN15psn_http_detail15PsnCommerce2Ctx14executeRequestEP19PsnCommerce2Request+_ZN15psn_http_detail15PsnCommerce2Ctx21parseServerErrorFlagsEv+_ZN15psn_http_detail15PsnCommerce2Ctx13finishRequestEiP19PsnCommerce2RequestP20PsnCommerce2Callback+_ZN15psn_http_detail13PsnHttpXmlCtxD1Ev+_ZN15psn_http_detail13PsnHttpXmlCtx7enqueueEP17PsnHttpXmlRequestP18PsnHttpXmlCallback+_ZN15psn_http_detail13PsnHttpXmlCtx10ensureAuthEv+_ZN15psn_http_detail13PsnHttpXmlCtx13finishRequestEiP17PsnHttpXmlRequestP18PsnHttpXmlCallback+_ZN14PsnHttpJobItemD1Ev"
)

set_source_files_properties(
	${SETTINGS_ROOT}/psn_settings_plugin/psn_account_manager.cpp
	PROPERTIES
	COMPILE_DEFINITIONS "SCE_PSP2_SDK_VERSION=0xFFFFFFFFu"
	COMPILE_OPTIONS "-Xnoinline=_Z35psnAccountManagerRefreshSignInStatev+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_256344b723parseSupportedLanguagesEPNS_14PsnAccountDataEPKvj+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_256344b714clearProvincesEPNS_14PsnAccountDataE+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_256344b714parseProvincesEPNS_14PsnAccountDataEPKvj+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_256344b715parseNameResultEPNS_14PsnAccountDataEPKvj+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_256344b718parseAddressResultEPNS_14PsnAccountDataEPKvj+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_256344b717parsePostalResultEPNS_14PsnAccountDataEPKvj+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_256344b721applyAvatarCategoriesEPNS_14PsnAccountDataEP17PsnHttpXmlRequest+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_256344b715applyAvatarListEPNS_14PsnAccountDataEiP17PsnHttpXmlRequest+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_256344b720applyPanelCategoriesEPNS_14PsnAccountDataEP17PsnHttpXmlRequest+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_256344b714applyPanelListEPNS_14PsnAccountDataEiP17PsnHttpXmlRequest+_Z37psnAccountManagerIsAnyJobOrDialogBusyv+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_256344b715checkXmlCountryEPKN4bXCe3Dom8DocumentEj+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_256344b716checkXmlLanguageEPKN4bXCe3Dom8DocumentEj+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_256344b716fetchProfileInfoEP16PsnAsyncCallback+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_256344b722hasTwitterAccessTokensEv+_Z30psnAccountManagerGetInitResultv"
)

set_source_files_properties(
	${SETTINGS_ROOT}/psn_settings_plugin/psn_page_manager.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN18PsnPageHandlerBase15setupBackButtonEv+_ZN18PsnPageHandlerBase10applyTitleEv+_ZN44_GLOBAL__N__20_psn_page_manager_cpp_0c820e8d24handleAccountStateChangeEv+_Z23psnFillErrorDialogParamP27CommonGuiMessageDialogParam+_ZN18PsnPageHandlerBase10setupTitleEv+_ZN44_GLOBAL__N__20_psn_page_manager_cpp_0c820e8d18setupPsnBackgroundEv+_ZN18PsnPageHandlerBase17onTitleTextLayoutEv+_ZN18PsnPageHandlerBase11onSignedOutEv+_ZN44_GLOBAL__N__20_psn_page_manager_cpp_0c820e8d21onImageCacheDestroyedEv+_ZN3paf6vectorI23CommonGuiListDialogItemNS_9allocatorIS1_EEE9push_backERKS1_+_ZN3paf6vectorI23CommonGuiListDialogItemNS_9allocatorIS1_EEE6resizeEjS1_+_ZN14PsnPageContextD1Ev"
)

set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/np/np_common/xml.c
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/xml_parser/component_xml_parser.cpp
	PROPERTIES
	COMPILE_DEFINITIONS "NP_XML_PARSER_ONLY;NP_XML_VALUE_SIZE=1025;SceNpCommon_650D111B=npActivityXmlInit;SceNpCommon_88B18A5B=npActivityXmlParse"
)

set_source_files_properties(
	${SETTINGS_ROOT}/empr_settings_plugin/empr_settings_plugin.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z22emprCalcPartitionSizesPKfPP17EmprPartitionInfoi+_Z19emprRemoveImageFilev+_Z19emprImageFileExistsv+_Z21emprTruncateImageFilex+_Z18emprStartFormatJobP17EmprFormatContextx+_Z21emprGetFormatProgressPf+_Z18emprStartRenderJobP14EmprMscContext+_Z15emprStartUsbJobP14EmprMscContext+_Z20emprEnqueueCreateJobP17EmprCreateContext+_Z20emprEnqueueDeleteJobP17EmprDeleteContext+_ZN22EmprConnectionStateJob17HandleWaitConnectEv+_ZN22EmprConnectionStateJob16HandleConnectingEv+_ZN22EmprConnectionStateJob15HandleConnectedEv+_ZN22EmprConnectionStateJob19HandleBuildDatabaseEv+_ZN22EmprConnectionStateJob15RunStateMachineEv+_ZN22EmprCreatePartitionJob8DoCreateEv+_ZN22EmprDeletePartitionJob8DoDeleteEv"
)

set_source_files_properties(
	${SETTINGS_ROOT}/debug_settings_plugin/debug_mobile_page.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z21debugMobileUsbSettingPKcS0_+_ZN22DebugSecretKeyListenerC1EjPFvvE+_ZN22DebugSecretKeyListenerD1Ev+_ZNK22DebugSecretKeyListener11isTriggeredEv"
)

set_source_files_properties(
	${SETTINGS_ROOT}/system_settings_plugin/system_settings_plugin.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN3paf3mapINS_12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEENS_6Plugin8ArgumentENS_4lessIS6_EENS4_IS8_EEEixERKS6_+_ZN50_GLOBAL__N__26_system_settings_plugin_cpp_0e3a9a0c20FlightModeWwanHelperD1Ev+_ZN50_GLOBAL__N__26_system_settings_plugin_cpp_0e3a9a0c13FlightModeJobC1EPN3paf2ui6WidgetEPKci+_ZN50_GLOBAL__N__26_system_settings_plugin_cpp_0e3a9a0c13FlightModeJobD1Ev+_ZN50_GLOBAL__N__26_system_settings_plugin_cpp_0e3a9a0c20FlightModeWwanHelperC1Ev+_ZN50_GLOBAL__N__26_system_settings_plugin_cpp_0e3a9a0c20FlightModeWwanHelper4initEv+_ZN50_GLOBAL__N__26_system_settings_plugin_cpp_0e3a9a0c20FlightModeWwanHelper4termEv"
)

set_source_files_properties(
	${PSP2_SRC}/vsh/app/initialsetup/initialsetup_plugin/datetime_setting_view.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN19DateTimeSettingImpl6IsBusyEv+_ZN19DateTimeSettingImpl19GetSelectedDateTimeEP11SceDateTime"
)

set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_runtime.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z18npTrophyMspaceTermv+_Z18npTrophyMspaceInitPvj+_Z28npTrophyIsValidNpEnvironmentPKc+_ZN12TrophyMspace4FreeEPv+_ZN12TrophyMspace4InitEPvj+_ZN12TrophyMspace4TermEv+_ZN12TrophyMspace6MallocEj+_ZN12TrophyMspace7ReallocEPvj+_ZN18TrophyTicketClient4InitEv+_ZN18TrophyTicketClient7GetNpIdEP12TrophyHandleP7SceNpId+_ZN18TrophyTicketClient9GetTicketEP12TrophyHandlePvPj+_ZN18TrophyTicketClientC1Ev+_ZN18TrophyTicketClientD1Ev"
)

set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_io.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN12TrophyHandle4TermEv+_ZN17TrophyCancelToken10ClearChildEPS_+_ZN17TrophyCancelToken14GetCancelErrorEv+_ZN17TrophyCancelToken4InitEv+_ZN17TrophyCancelToken4TermEv+_ZN17TrophyCancelToken8SetChildEPS_+_ZN17TrophyCancelTokenC1Ev+_ZN23TrophyScopedCancelTokenC1Ev"
)

set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_http.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN18TrophyHttpConnPool11ReportErrorEii+_ZN23TrophyHttpConnPoolEntry4InitEiPKcS1_t"
)

set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_net_client.cpp
	PROPERTIES
	COMPILE_DEFINITIONS "NP_TROPHY_INLINE_HELPERS"
	COMPILE_OPTIONS "-Xnoinline=_ZNK16TrophyStatusInfo7IsValidEv+_ZNK19TrophyStatusFetcher12CopyStatusToEP16TrophyStatusInfo+_ZN24TrophyXmlDateAccumulator10AppendTextEPKcj+_ZN47_GLOBAL__N__23_nptrophy_net_client_cpp_2383891918parseHexResultCodeEPKc+_ZN47_GLOBAL__N__23_nptrophy_net_client_cpp_2383891923accumulateDecimalDigitsEPjPKcj+_ZN47_GLOBAL__N__23_nptrophy_net_client_cpp_2383891918formatUnsignedBaseEjPcjj+_ZN19TrophyXmlDocBuilderD1Ev+_ZN19TrophyXmlDocBuilder14FreeSerializedEPc+_ZNK19TrophyXmlDocBuilder9SerializeEPPcPj+_ZN15TrophyNetClient17OpenServerRequestEP12TrophyHandleP17TrophyHttpRequestPKcbPK18TrophyHttpTimeouts+_ZN16TrophyStatusInfo3SetEPKcy+_ZN16TrophyStatusInfo5ClearEv+_ZN16TrophyStatusInfoC1Ev+_ZN16TrophyStatusInfoD1Ev+_ZN19TrophyStatusFetcherC1Ev+_ZN19TrophyXmlDocBuilder4InitEPKcPK20TrophyXmlAttrBuilderPj+_ZN19TrophyXmlDocBuilder4TermEv+_ZN19TrophyXmlDocBuilder19AppendTicketElementEjPKvj+_ZN20TrophyXmlAttrBuilder4InitEv+_ZN20TrophyXmlAttrBuilder7AddAttrEPKcS1_+_ZN20TrophyXmlAttrBuilderD1Ev+_ZN21TrophyStatusXmlParser4InitEP23TrophyStatusParseTarget+_ZN21TrophyStatusXmlParser8ParseXmlEPKci+_ZN27TrophyXmlResponseParserBase9FeedChunkEPKcib+_ZN27TrophyXmlResponseParserBaseC1Ev+_ZN16TrophyXmlRpcBase11InitBaseDocEv+_ZN19TrophyStatusFetcher13ParseResponseEPcjj+_ZN19TrophyXmlDocBuilder18AppendTicketAndJidEjPK7SceNpIdPKvj"
)

set_source_files_properties(
	${SETTINGS_ROOT}/psn_settings_plugin/psn_profile_page.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN14PsnProfilePage16updateDirtyFlagsEv"
)

set_source_files_properties(
	${SETTINGS_ROOT}/psn_settings_plugin/psn_account_info_page.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN18PsnAccountInfoPage18updateAddressDirtyEv"
)

set_source_files_properties(
	${PSP2_SRC}/vsh/cdlg/src/friendlist_dialog/fl_trophy_client.cpp
	PROPERTIES
	COMPILE_DEFINITIONS "TROPHY_NET_WITH_PRIVACY"
	COMPILE_OPTIONS "-Xnoinline=_ZN6fl_dlg19TrophyNetCheckNpEnvEPb+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f23AccumulateDecimalUint32EPjPKc+_ZN6fl_dlg23TrophyHeapIsInitializedEv+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18NpTrophyNetManager13AcquireHandleEiPPNS0_18TrophyNetHandleObjE+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18NpTrophyNetManager14AcquireContextEiPPNS0_19TrophyNetContextObjE+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18NpTrophyNetManager4InitEv+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18NpTrophyNetManager4TermEv+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18NpTrophyNetManagerC1Ev+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18TrophyNetHandleObj4InitEv+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18TrophyNetHandleObjC1Ev+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f19TrophyNetContextObj4InitEv+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f19TrophyNetContextObj5StartEv+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f19TrophyNetContextObj4StopEv+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f19TrophyNetContextObjC1Ev+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f20ParsePlatformMaskStrEPKcPj+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f16ParseBoolTrueStrEPKcPi+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f25AppendPrivacyLevelElementEP19TrophyXmlDocBuilderjj+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f28TrophyPrivacyTitleListParserC1Ev+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f28TrophyPrivacyTitleListParserD1Ev+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f28TrophyPrivacyTitleListParser9AllocNodeEPPNS0_22TrophyPrivacyTitleNodeE+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f28TrophyPrivacyTitleListParser14OnStartElementEPKciPK17BxceAttributeListPb+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f28TrophyPrivacyTitleListParser12OnEndElementEPKciPb+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f28TrophyPrivacyTitleListParser12OnCharactersEPKci+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18GetPrivacyLevelRpcC1Ev+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18GetPrivacyLevelRpcD1Ev+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18GetPrivacyLevelRpc11SendRequestEP12TrophyHandleP15TrophyNetClientPK7SceNpId+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18GetPrivacyLevelRpc12RecvResponseEP12TrophyHandlePj+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18SetPrivacyLevelRpcC1Ev+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18SetPrivacyLevelRpcD1Ev+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18SetPrivacyLevelRpc11SendRequestEP12TrophyHandleP15TrophyNetClientPK7SceNpIdj+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18SetPrivacyLevelRpc12RecvResponseEP12TrophyHandle+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f17AllocNextHandleIdEv+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18AllocNextContextIdEv+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f20NpTrophyNetCheckInitEv+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f16TrophyNetSessionC1Ev+_ZNK6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f16TrophyNetSession9IsStartedEv"
)

set_source_files_properties(
	${SETTINGS_ROOT}/psn_settings_plugin/psn_activation_page.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN17PsnActivationPageC1Ev"
)

set_source_files_properties(
	${SETTINGS_ROOT}/psn_settings_plugin/psn_avatar_page.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN13PsnAvatarPageC1Ev"
)

set_source_files_properties(
	${SETTINGS_ROOT}/psn_settings_plugin/psn_change_password_page.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN52_GLOBAL__N__28_psn_change_password_page_cpp_ad58489a21PsnChangePasswordPageC1Ev"
)

set_source_files_properties(
	${SETTINGS_ROOT}/psn_settings_plugin/psn_privacy_page.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN44_GLOBAL__N__20_psn_privacy_page_cpp_93e1e64f14PsnPrivacyPageC1Ev"
)

set_source_files_properties(
	${SETTINGS_ROOT}/psn_settings_plugin/psn_main_page.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN11PsnMainPageC1Ev"
)

set_source_files_properties(
	${SETTINGS_ROOT}/psn_settings_plugin/psn_panel_page.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN12PsnPanelPageC1Ev"
)

set_source_files_properties(
	${SETTINGS_ROOT}/psn_settings_plugin/psn_policies_page.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN45_GLOBAL__N__21_psn_policies_page_cpp_669318f815PsnPoliciesPageC1Ev"
)

set_source_files_properties(
	${SETTINGS_ROOT}/psn_settings_plugin/psn_subaccount_page.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN47_GLOBAL__N__23_psn_subaccount_page_cpp_88eb788817PsnSubaccountPageC1Ev+_ZN47_GLOBAL__N__23_psn_subaccount_page_cpp_88eb788817PsnSubaccountPage20addSubaccountElementEi"
)

set_source_files_properties(
	${SETTINGS_ROOT}/psn_settings_plugin/psn_twitter_page.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN14PsnTwitterPageC1Ev+_ZN20PsnTwitterDeletePageC1Ev+_ZN20PsnTwitterDeletePage12onDeleteDoneEi"
)

set_source_files_properties(
	${SETTINGS_ROOT}/psn_settings_plugin/psn_twitter_context.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN22TwitterSettingsContext14createInstanceEv+_ZN22TwitterSettingsContext19isTwitterRestrictedEv+_ZNK22TwitterSettingsContext13getNeedReloadEv+_ZN22TwitterSettingsContext13setNeedReloadEb"
)

set_source_files_properties(
	${SETTINGS_ROOT}/psn_settings_plugin/psn_policy_view_page.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN17PsnPolicyViewPage14fetchPolicyDocEPKc"
)

set_source_files_properties(
	${SETTINGS_ROOT}/psn_settings_plugin/psn_ui_util.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN39_GLOBAL__N__15_psn_ui_util_cpp_ceaeabec16PsnImageCacheObjD1Ev"
)

set_source_files_properties(${PSP2_SRC}/vsh/app/common/src/signin_ext/list_edge.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=0;-Xnoinline=_ZN3paf6vectorINS_2ui6Widget12DrawObjEntryENS_9allocatorIS3_EEE9push_backERKS3_"
	COMPILE_DEFINITIONS "PageBase=SigninExtPageBase;SigninExtFormatMessage=shellFormatText;SIGNIN_EXT_NO_FORMAT_MESSAGE"
)

set_source_files_properties(${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_ui.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=0;-Xnoinline=_ZN3paf6vectorI12CountryEntryNS_9allocatorIS1_EEE9push_backERKS1_"
	COMPILE_DEFINITIONS "PageBase=SigninExtPageBase;SigninExtFormatMessage=shellFormatText;SIGNIN_EXT_NO_FORMAT_MESSAGE"
)

include("${PSP2_SRC}/vsh/paf/cg/cg.cmake")
psp2_paf_cg(vs0_app_NPXS10104_eboot "${PSP2_SRC}/vsh/app/common/src/signin_ext/cg")

target_link_options(vs0_app_NPXS10104_eboot PRIVATE
	-Wl,--gc-sections
	-Wl,--no-warn-mismatch
	-Wl,--defsym=module_start=_start
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,-u,_stop
	-Wl,-u,getargc
	-Wl,-u,getargv
	-Wl,-u,KdcRemoveActData
	-Wl,-u,KdcGetRifInfo
	-Wl,-u,KdcGetRifName
	-Wl,-u,KdcGetRifNameForInstall
	-Wl,-u,KdcGetRifKey
	-Wl,-u,sceBase64Encoder
	-Wl,-u,sceSfmt19937GenRand64
	-Wl,-u,sceSfmt19937FillArray32
	-Wl,-u,sceSfmt19937FillArray64
	-Wl,-u,_sceSfmt19937FillArrayCore
	-Wl,-u,sceSfmt19937InitByArray
	-Wl,-u,sceSfmt19937GenRand32
	-Wl,-u,sceSfmt19937InitGenRand
	-Wl,-u,sceAesScheduleKey
	-Wl,-u,sceAesEncrypt
	-Wl,-u,sceAesDecrypt
	-Wl,-u,vshAppMgrCloudDataSetMcId
	-Wl,-u,vshAppMgrCloudDataGetMcId
	-Wl,-u,vshRtcSetCurrentTick
	-Wl,-u,vshAppMgrSystemParamDateTimeSetConf
)
