# SceSettings (vs0:app/NPXS10015/eboot.bin)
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

# Wave 12: updater_core 3.65 extra methods (same 3.65 revision as safemode/idu_update)
set(settings_updater_patch_dir "${CMAKE_CURRENT_BINARY_DIR}/updater_core_365")
file(MAKE_DIRECTORY "${settings_updater_patch_dir}")
foreach(f update_utility.h update_utility.cpp updater_core.cpp pup_controller.h pup_controller.cpp spkg_group_diff.h spkg_group_diff.cpp)
	configure_file("${PSP2_SRC}/sys/internal/usermode/src/updater_core/${f}" "${settings_updater_patch_dir}/${f}" COPYONLY)
endforeach()
execute_process(COMMAND patch -s -p1 -d "${settings_updater_patch_dir}" -i "${PSP2_SRC}/vsh/app/safemode/updater_core_safemode.patch"
	RESULT_VARIABLE settings_upd_rc ERROR_VARIABLE settings_upd_err)
if(NOT settings_upd_rc EQUAL 0)
	message(FATAL_ERROR "settings updater_core patch failed: ${settings_upd_err}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
	"${PSP2_SRC}/vsh/app/safemode/updater_core_safemode.patch")

set(settings_telephony_SOURCES
	${SETTINGS_ROOT}/telephony_settings_plugin/telephony_settings_plugin.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/common/tel_set_job_queue.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/common/tel_set_operator_profile.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/common/tel_set_main_thread_dispatcher.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/common/tel_set_net_ctrl_adapter.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/common/tel_set_shell_service_client_wrapper.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/common/tel_settings_network_info.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_handler_base.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_dialog_callback_object.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_operator_settings_top_gui.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_sim_gui.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_pin_input_gui.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_operator_search_result_gui.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_top_gui.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_apn_list_gui.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_apn_settings_gui.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_operator_message_detail.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_footer_bar.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_option_menu_manager.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_option_menu.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_operator_message_gui.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_gui_job_item.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_action.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_mediator_sm.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_mediator.cpp
	${PSP2_SRC}/vsh/app/shell/src/telephony_plugin/src/common/src/tel_trace.cpp
	${PSP2_SRC}/vsh/app/shell/src/telephony_plugin/src/common/src/tel_ini_file_accessor.cpp
	${PSP2_SRC}/vsh/app/shell/src/telephony_plugin/src/common/src/tel_network_info.cpp
	${PSP2_SRC}/vsh/app/shell/src/telephony_plugin/src/common/src/tel_operator_apn_info.cpp
	${PSP2_SRC}/vsh/app/shell/src/telephony_plugin/src/common/src/tel_apn_info_list_util.cpp
	${PSP2_SRC}/vsh/app/shell/src/telephony_plugin/src/common/src/tel_mcc_mnc.cpp
	${PSP2_SRC}/vsh/app/shell/src/telephony_plugin/src/common/src/tel_phone_number_util.cpp
	${PSP2_SRC}/vsh/app/shell/src/telephony_plugin/src/common/src/tel_string_util.cpp
	${PSP2_SRC}/vsh/app/shell/src/telephony_plugin/src/common/src/tel_timer_manager.cpp
	${PSP2_SRC}/vsh/app/shell/src/telephony_plugin/src/common/src/tel_message_thread.cpp
	${PSP2_SRC}/vsh/app/shell/src/telephony_plugin/src/common/src/tel_thread.cpp
	${PSP2_SRC}/vsh/app/shell/src/telephony_plugin/src/common/src/sms/tel_sms_message_helper.cpp
	${PSP2_SRC}/vsh/app/shell/src/telephony_plugin/src/common/src/sms/tel_sms_protocol_data_unit.cpp
	${PSP2_SRC}/vsh/app/telephony/common/src/telephony_internal.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/common/tel_settings_ipc_ext.cpp
)

set(settings_updater "${PSP2_SRC}/sys/internal/usermode/src/updater_core")
set(settings_updater_SOURCES
	${settings_updater_patch_dir}/updater_core.cpp
	${settings_updater}/parallel_copy_file.cpp
	${settings_updater}/parallel_operation_base.cpp
	${settings_updater}/partition_manager.cpp
	${settings_updater}/producer_consumer_channel.cpp
	${settings_updater_patch_dir}/pup_controller.cpp
	${settings_updater}/segment_analysis.cpp
	${settings_updater}/spkg_group_manager.cpp
	${settings_updater_patch_dir}/update_utility.cpp
	${settings_updater}/updater_array.cpp
	${settings_updater}/spkg_group.cpp
	${settings_updater_patch_dir}/spkg_group_diff.cpp
	${settings_updater}/spkg_group_full.cpp
	${settings_updater}/tar_archive.cpp
	${settings_updater}/memory_fat_fs.cpp
)

set(settings_mtpr2 "${PSP2_SRC}/vsh/app/common/src/mtp/mtpr2")
set(settings_mtpr2_SOURCES
	${settings_mtpr2}/mtpr2.cc
	${settings_mtpr2}/CCondvar.cc
	${settings_mtpr2}/Daemon.cc
	${settings_mtpr2}/FileBuf.cc
	${settings_mtpr2}/FileHandleTable.cc
	${settings_mtpr2}/MtpResponderHostFs.cc
	${settings_mtpr2}/MtpResponderProto2.cc
	${settings_mtpr2}/RingBuf.cc
)

# Embedded settings XML files (51 CEX / 52 TOOL) -> generated C byte arrays via tools/bin2c.py
set(SETTINGS_XML_PAIRS
	"bluetooth_settings_plugin/xml/bluetooth_settings.xml:xml_bluetooth_settings"
	"bluetooth_settings_plugin/xml/bluetooth_settings_menu.xml:xml_bluetooth_settings_menu"
	"console_info_plugin/xml/console_info.xml:xml_console_info"
	"datetime_settings_plugin/xml/datetime_settings.xml:xml_datetime_settings"
	"debug_settings_plugin/xml/debug_settings.xml:xml_debug_settings"
	"debug_settings_plugin/xml/debug_settings_multi_accounts.xml:xml_debug_settings_multi_accounts"
	"debug_settings_plugin/xml/debug_settings_ad_clock.xml:xml_debug_settings_ad_clock"
	"debug_settings_plugin/xml/debug_settings_network_clock.xml:xml_debug_settings_network_clock"
	"debug_settings_plugin/xml/debug_settings_slot_broken.xml:xml_debug_settings_slot_broken"
	"empr_settings_plugin/xml/empr_settings.xml:xml_empr_settings"
	"idu_settings_plugin/xml/idu_settings.xml:xml_idu_settings"
	"language_settings_plugin/xml/language_settings.xml:xml_language_settings"
	"language_settings_plugin/xml/language_settings_input_general.xml:xml_language_settings_input_general"
	"language_settings_plugin/xml/language_settings_input_jp.xml:xml_language_settings_input_jp"
	"language_settings_plugin/xml/language_settings_input_zh_t.xml:xml_language_settings_input_zh_t"
	"language_settings_plugin/xml/language_settings_term_edit.xml:xml_language_settings_term_edit"
	"location_settings_plugin/xml/location_settings.xml:xml_location_settings"
	"network_settings_plugin/xml/network_settings.xml:xml_network_settings"
	"notification_settings_plugin/xml/notification_settings.xml:xml_notification_settings"
	"notification_settings_plugin/xml/notification_settings_status.xml:xml_notification_settings_status"
	"powersave_settings_plugin/xml/powersave_settings.xml:xml_powersave_settings"
	"psn_settings_plugin/xml/psn_settings.xml:xml_psn_settings"
	"psn_settings_plugin/xml/psn_settings_account_management.xml:xml_psn_settings_account_management"
	"psn_settings_plugin/xml/psn_settings_avatar.xml:xml_psn_settings_avatar"
	"psn_settings_plugin/xml/psn_settings_change_password.xml:xml_psn_settings_change_password"
	"psn_settings_plugin/xml/psn_settings_change_subaccount.xml:xml_psn_settings_change_subaccount"
	"psn_settings_plugin/xml/psn_settings_deactivate_all.xml:xml_psn_settings_deactivate_all"
	"psn_settings_plugin/xml/psn_settings_policies.xml:xml_psn_settings_policies"
	"psn_settings_plugin/xml/psn_settings_privacy_setting.xml:xml_psn_settings_privacy_setting"
	"psn_settings_plugin/xml/psn_settings_subaccount_management.xml:xml_psn_settings_subaccount_management"
	"reset_plugin/xml/reset.xml:xml_reset"
	"security_settings_plugin/xml/security_settings.xml:xml_security_settings"
	"sound_settings_plugin/xml/sound_settings.xml:xml_sound_settings"
	"system_settings_plugin/xml/system_settings.xml:xml_system_settings"
	"system_update_plugin/xml/system_update.xml:xml_system_update"
	"system_update_plugin/xml/system_update_com.xml:xml_system_update_com"
	"telephony_settings_plugin/xml/telephony_cs.xml:xml_telephony_cs"
	"telephony_settings_plugin/xml/telephony_misc_gui.xml:xml_telephony_misc_gui"
	"telephony_settings_plugin/xml/telephony_settings.xml:xml_telephony_settings"
	"wifi_settings_plugin/xml/wifi_save_manually.xml:xml_wifi_save_manually"
	"wifi_settings_plugin/xml/wifi_saved_ap_edit.xml:xml_wifi_saved_ap_edit"
	"wifi_settings_plugin/xml/wifi_saved_ap_menu.xml:xml_wifi_saved_ap_menu"
	"wifi_settings_plugin/xml/wifi_saved_conn_state.xml:xml_wifi_saved_conn_state"
	"wifi_settings_plugin/xml/wifi_saved_conn_test.xml:xml_wifi_saved_conn_test"
	"wifi_settings_plugin/xml/wifi_settings.xml:xml_wifi_settings"
	"wifi_settings_plugin/xml/wifi_start_save.xml:xml_wifi_start_save"
	"wifi_settings_plugin/xml/wifi_settings_dolce.xml:xml_wifi_settings_dolce"
	"wifi_settings_plugin/xml/wifi_saved_ap_menu_dolce.xml:xml_wifi_saved_ap_menu_dolce"
	"wifi_settings_plugin/xml/wifi_easy_settings.xml:xml_wifi_easy_settings"
	"peripherals_settings_plugin/xml/peripherals_settings.xml:xml_peripherals_settings"
	"theme_settings_plugin/xml/theme_settings.xml:xml_theme_settings"
	"accessibility_plugin/xml/accessibility.xml:xml_accessibility"
)

set(SETTINGS_XML_GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/xml_gen")
set(SETTINGS_XML_INC "${SETTINGS_XML_GEN_DIR}/settings_xml_data.inc")
file(MAKE_DIRECTORY "${SETTINGS_XML_GEN_DIR}")
set(SETTINGS_XML_DEPS "")
set(SETTINGS_XML_INCLUDE_LINES "/* Auto-generated embedded XML includes */\n")
foreach(entry IN LISTS SETTINGS_XML_PAIRS)
	string(REPLACE ":" ";" parts "${entry}")
	list(GET parts 0 rel_xml)
	list(GET parts 1 sym_name)
	set(src_xml "${SETTINGS_ROOT}/${rel_xml}")
	set(out_inc "${SETTINGS_XML_GEN_DIR}/${sym_name}.inc")
	if(NOT EXISTS "${out_inc}" OR "${src_xml}" IS_NEWER_THAN "${out_inc}")
		execute_process(
			COMMAND python3 -I "${PSP2_SRC}/tools/bin2c.py" "${src_xml}" -o "${out_inc}"
				--symbol "${sym_name}" --const
			RESULT_VARIABLE bin2c_rc
		)
		if(NOT bin2c_rc EQUAL 0)
			message(FATAL_ERROR "bin2c.py failed on ${src_xml}")
		endif()
	endif()
	add_custom_command(
		OUTPUT "${out_inc}"
		COMMAND python3 -I "${PSP2_SRC}/tools/bin2c.py" "${src_xml}" -o "${out_inc}"
			--symbol "${sym_name}" --const
		DEPENDS "${src_xml}" "${PSP2_SRC}/tools/bin2c.py"
		COMMENT "Embedding ${rel_xml}"
	)
	list(APPEND SETTINGS_XML_DEPS "${out_inc}")
	string(APPEND SETTINGS_XML_INCLUDE_LINES "\#include \"${sym_name}.inc\"\n")
endforeach()
file(WRITE "${SETTINGS_XML_INC}" "${SETTINGS_XML_INCLUDE_LINES}")
set_source_files_properties(system_settings_main.cpp PROPERTIES OBJECT_DEPENDS "${SETTINGS_XML_DEPS}")

psp2_module(vs0_app_NPXS10015_eboot KIND user COMPILER snc SOURCES
	main.cpp
	system_settings_main.cpp
	settings_prng.c
	${SETTINGS_ROOT}/accessibility_plugin/accessibility_plugin.cpp
	${SETTINGS_ROOT}/accessibility_plugin/accessibility_main_handler.cpp
	${SETTINGS_ROOT}/accessibility_plugin/zoom_handler.cpp
	${SETTINGS_ROOT}/accessibility_plugin/closed_caption_handler.cpp
	${SETTINGS_ROOT}/accessibility_plugin/button_assign_handler.cpp
	${SETTINGS_ROOT}/bluetooth_settings_plugin/bluetooth_settings.cpp
	${SETTINGS_ROOT}/bluetooth_settings_plugin/bluetooth_dialog.cpp
	${SETTINGS_ROOT}/bluetooth_settings_plugin/bluetooth_device_list.cpp
	${SETTINGS_ROOT}/console_info_plugin/console_info_plugin.cpp
	${SETTINGS_ROOT}/console_info_plugin/error_history.cpp
	${SETTINGS_ROOT}/console_info_plugin/system_info.cpp
	${SETTINGS_ROOT}/console_info_plugin/auto_start_settings.cpp
	${SETTINGS_ROOT}/console_info_plugin/parental_app_util.cpp
	${SETTINGS_ROOT}/console_info_plugin/legal_information.cpp
	${SETTINGS_ROOT}/console_info_plugin/legal_information_viewer.cpp
	${SETTINGS_ROOT}/console_info_plugin/media_transfer_settings.cpp
	${SETTINGS_ROOT}/console_info_plugin/psm_runtime_settings.cpp
	${SETTINGS_ROOT}/console_info_plugin/psm_delete_runtime_job.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/game_update.cpp
	${SETTINGS_ROOT}/common/bgdl_patch_util.cpp
	${SETTINGS_ROOT}/common/patch_chk_ipc_client.cpp
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha256.c
	${SETTINGS_ROOT}/common/white_list_info.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/white_list_util.cpp
	${SETTINGS_ROOT}/datetime_settings_plugin/datetime_settings_plugin.cpp
	${SETTINGS_ROOT}/datetime_settings_plugin/datetime_setting_model.cpp
	${SETTINGS_ROOT}/common/view_icon_job.cpp
	${SETTINGS_ROOT}/common/app_config_common.cpp
	${SETTINGS_ROOT}/common/appinfo_ipc_client.cpp
	${SETTINGS_ROOT}/common/storage_util.c
	${SETTINGS_ROOT}/common/bgdl_client.cpp
	${SETTINGS_ROOT}/common/size_text_util.cpp
	${SETTINGS_ROOT}/common/livearea_util.cpp
	${SETTINGS_ROOT}/common/theme_util.cpp
	${SETTINGS_ROOT}/theme_settings_plugin/theme_settings_plugin.cpp
	${SETTINGS_ROOT}/theme_settings_plugin/theme_main_page.cpp
	${SETTINGS_ROOT}/theme_settings_plugin/custom_theme_detail_page.cpp
	${SETTINGS_ROOT}/theme_settings_plugin/custom_theme_info_page.cpp
	${SETTINGS_ROOT}/theme_settings_plugin/start_screen_pages.cpp
	${SETTINGS_ROOT}/theme_settings_plugin/custom_themes_page.cpp
	${SETTINGS_ROOT}/theme_settings_plugin/theme_item_base.cpp
	${SETTINGS_ROOT}/theme_settings_plugin/theme_model.cpp
	${SETTINGS_ROOT}/theme_settings_plugin/theme_store_item.cpp
	${PSP2_SRC}/vsh/app/shell/src/console_info/console_info_store.cpp
	${PSP2_SRC}/vsh/app/shell/src/console_info/console_info_file.cpp
	${PSP2_SRC}/vsh/app/settings/theme_settings_plugin/shell_theme_reader.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/theme_param.cpp
	${PSP2_SRC}/vsh/app/settings/theme_settings_plugin/shell_theme_loader.cpp
	${PSP2_SRC}/vsh/app/shell/src/nsx/nsx_xml_sax.cpp
	${PSP2_SRC}/vsh/app/photocam/utility/photo_export/server/mpo_parser.c
	${SETTINGS_ROOT}/debug_settings_plugin/debug_settings_plugin.cpp
	${SETTINGS_ROOT}/debug_settings_plugin/debug_visibility_tables.cpp
	${SETTINGS_ROOT}/debug_settings_plugin/debug_network_page.cpp
	${SETTINGS_ROOT}/debug_settings_plugin/debug_mobile_page.cpp
	${SETTINGS_ROOT}/debug_settings_plugin/debug_multi_account.cpp
	${SETTINGS_ROOT}/debug_settings_plugin/debug_np_page.cpp
	${SETTINGS_ROOT}/debug_settings_plugin/debug_system_page.cpp
	${SETTINGS_ROOT}/debug_settings_plugin/debug_coredump_page.cpp
	${SETTINGS_ROOT}/debug_settings_plugin/debug_misc_pages.cpp
	${SETTINGS_ROOT}/debug_settings_plugin/debug_info_views.cpp
	${SETTINGS_ROOT}/empr_settings_plugin/empr_settings_plugin.cpp
	${SETTINGS_ROOT}/idu_settings_plugin/idu_download_job.cpp
	${SETTINGS_ROOT}/idu_settings_plugin/idu_settings_plugin.cpp
	${SETTINGS_ROOT}/idu_settings_plugin/idu_mc_jobs.cpp
	${SETTINGS_ROOT}/idu_settings_plugin/idu_get_list_job.cpp
	${SETTINGS_ROOT}/idu_settings_plugin/idu_id_dat.cpp
	${SETTINGS_ROOT}/language_settings_plugin/language_settings_handler.cpp
	${SETTINGS_ROOT}/language_settings_plugin/term_edit.cpp
	${SETTINGS_ROOT}/language_settings_plugin/term_list.cpp
	${SETTINGS_ROOT}/language_settings_plugin/term_dictionary.cpp
	${SETTINGS_ROOT}/location_settings_plugin/location_settings_plugin.cpp
	${SETTINGS_ROOT}/location_settings_plugin/location_settings_page.cpp
	${SETTINGS_ROOT}/location_settings_plugin/location_cell_source.cpp
	${SETTINGS_ROOT}/location_settings_plugin/location_context.cpp
	${SETTINGS_ROOT}/location_settings_plugin/location_visualizers.cpp
	${SETTINGS_ROOT}/network_settings_plugin/network_settings_plugin.cpp
	${SETTINGS_ROOT}/notification_settings_plugin/notification_settings_plugin.cpp
	${SETTINGS_ROOT}/notification_settings_plugin/notification_pages.cpp
	${SETTINGS_ROOT}/notification_settings_plugin/notification_visualizers.cpp
	${SETTINGS_ROOT}/peripherals_settings_plugin/peripherals_settings_plugin.cpp
	${SETTINGS_ROOT}/powersave_settings_plugin/powersave_settings_plugin.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_settings_plugin.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_account_manager.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_commerce_http.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_page_manager.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_ui_util.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_form_page_base.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_facebook_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_policies_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_subaccount_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_privacy_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_change_password_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_activation_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_auto_update_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_change_subaccount_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_panel_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_avatar_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_eula_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_main_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_policy_view_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_twitter_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_twitter_cell_source.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_twitter_context.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_twitter_visualizers.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_profile_page.cpp
	${SETTINGS_ROOT}/psn_settings_plugin/psn_account_info_page.cpp
	${PSP2_SRC}/vsh/app/common/src/np/np_friend_privacylevel/privacy_level.c
	${PSP2_SRC}/vsh/app/common/src/np/np_friend_privacylevel/message_setting.c
	${PSP2_SRC}/vsh/app/common/src/np/np_friend_privacylevel/status_client.c
	${PSP2_SRC}/vsh/app/common/src/np/activity/np_activity.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/abstract_context_manager.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/context_manager.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/common/activity_object.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/common/activity_lock_manager.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/common/activity_memory.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/common/activity_mutex.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/common/activity_simple_lock.cpp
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
	${PSP2_SRC}/vsh/app/common/src/np/activity/command/command_remove_vote_good_job.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/command/command_set_account_information.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/common/activity_debug.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/xml_parser/handler/abstract_xml_parser_handler.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/command/abstract_command.cpp
	${PSP2_SRC}/vsh/cdlg/src/friendlist_dialog/fl_trophy_client.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_runtime.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_io.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_http.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_net_client.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_plugin.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_ctrl.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_ui.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_jobs.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_app.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/list_edge_shader.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/cg/programs.S
	${PSP2_SRC}/vsh/app/common/src/signin_ext/list_edge.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/plane_shadow.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_ui.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_model.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_commerce.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_http.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_reg.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_job_queue.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_image_manager.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/list_edge_obj.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_eula.cpp
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	${SETTINGS_ROOT}/reset_plugin/reset_plugin.cpp
	${SETTINGS_ROOT}/security_settings_plugin/security_settings_plugin.cpp
	${SETTINGS_ROOT}/sound_settings_plugin/sound_settings_plugin.cpp
	${SETTINGS_ROOT}/system_settings_plugin/system_settings_plugin.cpp
	${SETTINGS_ROOT}/wifi_settings_plugin/wifi_settings_plugin.cpp
	${SETTINGS_ROOT}/wifi_settings_plugin/wifi_job_queue.cpp
	${SETTINGS_ROOT}/wifi_settings_plugin/wifi_util.cpp
	${SETTINGS_ROOT}/wifi_settings_plugin/wifi_ap_list.cpp
	${SETTINGS_ROOT}/wifi_settings_plugin/wifi_easy_setup.cpp
	${SETTINGS_ROOT}/wifi_settings_plugin/wifi_netctl.cpp
	${SETTINGS_ROOT}/wifi_settings_plugin/wifi_page_manager.cpp
	${SETTINGS_ROOT}/wifi_settings_plugin/wifi_easy_pages.cpp
	${SETTINGS_ROOT}/wifi_settings_plugin/wifi_ap_edit_page.cpp
	${SETTINGS_ROOT}/wifi_settings_plugin/wifi_main_page.cpp
	${SETTINGS_ROOT}/wifi_settings_plugin/wifi_save_manual_page.cpp
	${SETTINGS_ROOT}/wifi_settings_plugin/wifi_start_save_page.cpp
	${SETTINGS_ROOT}/wifi_settings_plugin/wifi_saved_ap_menu_page.cpp
	${SETTINGS_ROOT}/wifi_settings_plugin/wifi_netctl_if.cpp
	${SETTINGS_ROOT}/wifi_settings_plugin/wifi_auto_config.cpp
	${SETTINGS_ROOT}/wifi_settings_plugin/wifi_conn_state_page.cpp
	${SETTINGS_ROOT}/wifi_settings_plugin/wifi_conn_test_page.cpp
	${SETTINGS_ROOT}/wifi_settings_plugin/wifi_rakuraku.cpp
	${SETTINGS_ROOT}/wifi_settings_plugin/wifi_wps.cpp
	${SETTINGS_ROOT}/wifi_settings_plugin/wifi_aoss.cpp
	${SETTINGS_ROOT}/wifi_settings_plugin/aoss_netctl.c
	${SETTINGS_ROOT}/wifi_settings_plugin/aoss_core.c
	${SETTINGS_ROOT}/wifi_settings_plugin/rakuraku_netctl.c
	${SETTINGS_ROOT}/wifi_settings_plugin/rakuraku_aes.c
	${SETTINGS_ROOT}/wifi_settings_plugin/rakuraku_core.cpp
	${SETTINGS_ROOT}/wifi_settings_plugin/wps_netctl.c
	${SETTINGS_ROOT}/wifi_settings_plugin/wps_wlan.c
	${SETTINGS_ROOT}/wifi_settings_plugin/wps_core.c
	${SETTINGS_ROOT}/wifi_settings_plugin/wps_tlv.c
	${SETTINGS_ROOT}/wifi_settings_plugin/wps_msg.c
	${SETTINGS_ROOT}/wifi_settings_plugin/wps_dh.c
	${PSP2_SRC}/sys/sdk/target/src/sfmt19937/sfmt19937.c
	${PSP2_SRC}/sys/internal/driver/src/marlin_hci/rsa_montgomery.c
	${PSP2_SRC}/sys/internal/driver/src/marlin_hci/rsa_integer_arithmetic.c
	${PSP2_SRC}/sys/internal/driver/src/marlin_hci/rsa_integer_remainder.c
	${PSP2_SRC}/sys/internal/driver/src/marlin_hci/rsa_integer_tail.c
	${PSP2_SRC}/sys/internal/driver/src/marlin_hci/rsa_integer_multiply.c
	${PSP2_SRC}/sys/internal/driver/src/marlin_hci/rsa_integer_square.c
	${PSP2_SRC}/sys/internal/driver/src/marlin_hci/rsa_random.c
	${SETTINGS_ROOT}/system_update_plugin/src/system_update_plugin.cpp
	${SETTINGS_ROOT}/system_update_plugin/src/system_update_plugin_controller.cpp
	${SETTINGS_ROOT}/system_update_plugin/src/system_update_plugin_corectrl.cpp
	${SETTINGS_ROOT}/system_update_plugin/src/system_update_plugin_modectrl.cpp
	${SETTINGS_ROOT}/system_update_plugin/src/system_update_plugin_downloadjob.cpp
	${SETTINGS_ROOT}/system_update_plugin/src/system_update_plugin_search_updatelist.cpp
	${SETTINGS_ROOT}/system_update_plugin/src/system_update_plugin_viewctrl.cpp
	${SETTINGS_ROOT}/system_update_plugin/src/system_update_wizard_senario.cpp
	${SETTINGS_ROOT}/system_update_plugin/src/system_update_extra_jobs.cpp
	${SETTINGS_ROOT}/system_update_plugin/src/page/system_update_check_segment_view.cpp
	${SETTINGS_ROOT}/system_update_plugin/src/page/system_update_debug_detected_view.cpp
	${SETTINGS_ROOT}/system_update_plugin/src/page/system_update_debug_detecting_view.cpp
	${SETTINGS_ROOT}/system_update_plugin/src/page/system_update_detected_view.cpp
	${SETTINGS_ROOT}/system_update_plugin/src/page/system_update_detecting_pup_view.cpp
	${SETTINGS_ROOT}/system_update_plugin/src/page/system_update_eula_view.cpp
	${SETTINGS_ROOT}/system_update_plugin/src/page/system_update_newfeatrue_view.cpp
	${SETTINGS_ROOT}/system_update_plugin/src/page/system_update_start_update_view.cpp
	${SETTINGS_ROOT}/system_update_plugin/src/page/system_update_updating_view.cpp
	${PSP2_SRC}/vsh/app/common/src/page_wizard/page_base.cpp
	${PSP2_SRC}/vsh/app/common/src/page_wizard/page_toolbar.cpp
	${PSP2_SRC}/vsh/app/common/src/page_wizard/page_wizard.cpp
	${PSP2_SRC}/vsh/app/shell/src/idu_update_plugin/system_update_local_check.cpp
	${PSP2_SRC}/vsh/app/shell/src/idu_update_plugin/system_update_download_pup.cpp
	${PSP2_SRC}/vsh/app/shell/src/idu_update_plugin/system_update_extract.cpp
	${PSP2_SRC}/vsh/app/shell/src/idu_update_plugin/system_update_pup_check.cpp
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_download_updatelist.cpp
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_file.cpp
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_job.cpp
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_registry.cpp
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_version.cpp
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_updatelistprocessor.cpp
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_updatelistparser.cpp
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_mtphttpfile.cpp
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_error.cpp
	${PSP2_SRC}/vsh/app/safemode/system_update_wordprocessor.cpp
	${PSP2_SRC}/vsh/app/systemupdater/index_dat.cpp
	${PSP2_SRC}/vsh/app/common/src/mtp_client/mtp_client_lib.cpp
	${PSP2_SRC}/vsh/app/common/src/mtp_client/mtp_client_context.cpp
	${settings_mtpr2_SOURCES}
	${settings_updater_SOURCES}
	${PSP2_SRC}/vsh/app/shell/src/shell_svc/src/shell_svc_telephony_client.cpp
	${PSP2_SRC}/sys/internal/usermode/src/fsutil/fs_util.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceSblSsUpdateMgr_stub/update_mgr_stub.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_sbl_stub.c
	${PSP2_SRC}/sys/sdk/target/src/sha256/libsha256.c
	${PSP2_SRC}/sys/sdk/target/src/sha256/sha256.S
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S
	${settings_telephony_SOURCES}
	${PSP2_SRC}/vsh/app/common/src/filelist/src/db_visualizer.cpp
	${PSP2_SRC}/vsh/app/common/src/filelist/src/db_cell_source.cpp
	${PSP2_SRC}/vsh/app/common/src/filelist/src/db_iterator.cpp
	${PSP2_SRC}/vsh/app/common/src/filelist/src/db_result_iterator32.cpp
	${PSP2_SRC}/vsh/app/common/src/filelist/src/basic_selection_manager.cpp
	${PSP2_SRC}/vsh/app/initialsetup/initialsetup_plugin/system_error.cpp
	${PSP2_SRC}/vsh/app/common/src/format_util/format_partition.c
	${PSP2_SRC}/sys/internal/kernel/src/appmgr/fat_format.c
	${PSP2_SRC}/sys/internal/usermode/src/fsutil/partition.c
	${PSP2_SRC}/sys/internal/usermode/src/psmkdc/psm_drm.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceNpDrm_stub/npdrm_act_stub.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_format_stub.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_io_stub.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_nvs_stub.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_debug_stub.c
	${PSP2_SRC}/vsh/app/shell/src/dbsetup/dbrecovery_lib.cpp
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/sdk/target/src/sha1/sha1.S
	${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/basic_segment_source.cpp
	${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/basic_visualizer.cpp
	${PSP2_SRC}/vsh/app/shell/popup_list.cpp
	${PSP2_SRC}/vsh/app/shell/src/dbsetup/id_dat.cpp
	${PSP2_SRC}/vsh/app/initialsetup/firstboot_plugin/display_area_setting.cpp
	${PSP2_SRC}/vsh/app/initialsetup/initialsetup_plugin/datetime_setting_view.cpp
	${PSP2_SRC}/vsh/app/initialsetup/initialsetup_plugin/datetime_setting_layouts.cpp
	${PSP2_SRC}/vsh/app/initialsetup/initialsetup_plugin/spin_bg_decorator.cpp
	${PSP2_SRC}/vsh/app/shell/src/rtc_util/rtc_util.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_sysupchk_plugin.cpp
	${SETTINGS_ROOT}/core/generic_page/element.cpp
	${SETTINGS_ROOT}/core/generic_page/element_schema.cpp
	${SETTINGS_ROOT}/core/generic_page/list_item_element.cpp
	${PSP2_SRC}/vsh/app/common/src/locale_format/locale_format.cpp
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
	${PSP2_SRC}/sys/sdk/target/src/base64/base64.c
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_start.S
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_g.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_impl_g.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appdb.cpp
	${PSP2_SRC}/vsh/app/settings/common/appdb_lsdb_keys.cpp
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
)

target_compile_definitions(vs0_app_NPXS10015_eboot PRIVATE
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

set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit"
)
set_source_files_properties(main.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z16settingsPrngInitv+_Z16settingsPrngTermv+_Z20settingsModuleUnloadv"
)
set_source_files_properties(system_settings_main.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z19settingsNetworkTermv+_ZN48_GLOBAL__N__24_system_settings_main_cpp_5d6f711c29abortSigninNetCheckForUpdaterEv+_ZN48_GLOBAL__N__24_system_settings_main_cpp_5d6f711c26abortSigninNetCheckForWifiEv+_ZN3paf6vectorI9LsdbValueNS_9allocatorIS1_EEE9push_backERKS1_"
)
set_source_files_properties(${SETTINGS_ROOT}/accessibility_plugin/accessibility_main_handler.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN11CloseAppJobC1EPFviE+_ZN27AccessibilityOverlayWatcherC1Ev+_ZN27AccessibilityOverlayWatcherD1Ev+_ZN27AccessibilityOverlayWatcher5startEPN3paf2ui6WidgetE+_ZN27AccessibilityOverlayWatcher4stopEv+_ZN27AccessibilityOverlayWatcher16registerCallbackERKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEPFvbE+_ZN3paf5_TreeINS_12_Tmap_traitsINS_12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEEPFvbENS_4lessIS7_EEEEED1Ev"
)
set_source_files_properties(${SETTINGS_ROOT}/accessibility_plugin/zoom_handler.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN24AccessibilityPageHandlerC2EPN3paf6PluginE+_ZN24AccessibilityPageHandlerD2Ev"
)
set_source_files_properties(settings_prng.c PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=sha1Transform"
)
set_source_files_properties(${SETTINGS_ROOT}/bluetooth_settings_plugin/bluetooth_settings.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN17BluetoothSettings10onPageInitEPKciPN3paf2ui5SceneE+_ZN17BluetoothSettings11onPageCloseEPKciPN3paf2ui5SceneE+_ZN17BluetoothSettings14onCheckVisibleEPKcPb+_ZN17BluetoothSettings17setInquiryEnabledEb+_ZN17BluetoothSettings17showErrorAndResetEii"
)
set_source_files_properties(${settings_telephony_SOURCES} PROPERTIES
	COMPILE_DEFINITIONS "TEL_RESULT_OUT_OF_LINE"
)
set_source_files_properties(${SETTINGS_ROOT}/bluetooth_settings_plugin/bluetooth_device_list.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN12BtDeviceList9findByMacEy"
)

target_include_directories(vs0_app_NPXS10015_eboot PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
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

# Wave 14: PSN / NP Activity / FriendPrivacyLevel / TrophyNet / SigninExt donor properties
set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/np/np_friend_privacylevel/privacy_level.c
	${PSP2_SRC}/vsh/app/common/src/np/np_friend_privacylevel/message_setting.c
	${PSP2_SRC}/vsh/app/common/src/np/np_friend_privacylevel/status_client.c
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0
)
set_source_files_properties(${PSP2_SRC}/vsh/app/common/src/np/activity/component/auth/component_auth.cpp PROPERTIES
	COMPILE_DEFINITIONS "SceNpManagerTicket_A30BF29A=SceNpManager_29C9B8A5;SceNpManagerTicket_2B813EC7=SceNpManager_80036A44;SceNpManagerTicket_37F7F258=SceNpManager_8D7981D4"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_plugin.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_ctrl.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_ui.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_jobs.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_app.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/list_edge.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/plane_shadow.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_ui.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_model.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_http.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_job_queue.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/list_edge_obj.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_eula.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0
	COMPILE_DEFINITIONS "PageBase=SigninExtPageBase"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_commerce.cpp PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=15
	COMPILE_DEFINITIONS "PageBase=SigninExtPageBase"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_image_manager.cpp PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=25
	COMPILE_DEFINITIONS "PageBase=SigninExtPageBase"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_reg.cpp PROPERTIES
	COMPILE_DEFINITIONS "PageBase=SigninExtPageBase"
)

# Wave 12: updater_core, wordprocessor, mtpr2, update_mgr_stub, sha256, libaes properties
set_source_files_properties(${settings_updater_SOURCES} PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=24
	INCLUDE_DIRECTORIES "${settings_updater_patch_dir};${settings_updater}"
	COMPILE_DEFINITIONS "PSP2_STRIP_UNUSED;UPDATER_CORE_2014;UPDATER_CORE_VSH;UPDATER_CORE_EXPAND_ERROR_TABLES;sceClibMemcpy=sceClibMemcpy_safe;sceKernelExitThread=SceThreadmgrCoredumpTime_sceKernelExitThread;SceLibKernel_A7819967=sceKernelLockLwMutex;SceLibKernel_499EA781=sceKernelUnlockLwMutex"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/safemode/system_update_wordprocessor.cpp PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=40
	COMPILE_DEFINITIONS WORDPROCESSOR_USE_CSTR_ENCODED_STRING
)
set_source_files_properties(${settings_mtpr2_SOURCES} PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=40
)
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/lib/libSceSblSsUpdateMgr_stub/update_mgr_stub.c PROPERTIES
	COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;UPDATE_MGR_STUB_ALL_CALLS;sceClibMemcpy=sceClibMemcpy_safe"
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-fno-function-sections"
)
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_sbl_stub.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sha256/libsha256.c
	${PSP2_SRC}/sys/sdk/target/src/sha256/sha256.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
)
set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections;-O3;-fprefetch-loop-arrays;-fno-tree-loop-distribute-patterns"
)
set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
)

# Wave 8a: fat_format.c + partition.c user-mode formatter properties
set_source_files_properties(
	${PSP2_SRC}/sys/internal/kernel/src/appmgr/fat_format.c
	${PSP2_SRC}/sys/internal/usermode/src/fsutil/partition.c
	PROPERTIES
	COMPILE_DEFINITIONS "memset=sceClibMemset;memcpy=sceClibMemcpy_safe"
	COMPILE_OPTIONS "-UFW_DEBUG;-DFW_DEBUG=1;-DFAT_FORMAT_USER_KEEP_INLINE;-include;${PSP2_SRC}/vsh/app/shell/src/auth_reset_plugin/auth_reset_fat_compat.h;-Xautoinlinesize=0;-Xrelaxalias=0"
)

set_source_files_properties(${PSP2_SRC}/vsh/app/shell/popup_list.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=0;-Xinline=_ZN18ShellPopupListItemD1Ev"
	COMPILE_DEFINITIONS "POPUP_LIST_CDLG_HASHES;POPUP_LIST_USE_PAF_SHOW_HELD;POPUP_LIST_INLINE_COL_DTOR;PAF_HANDLER_NOINLINE_CB;PAF_HANDLER_NOINLINE_INTERVAL;PAF_WIDGET_NOINLINE_HIDE;PAF_IDPARAM_NOINLINE_DEFAULT"
)
set_source_files_properties(${SETTINGS_ROOT}/language_settings_plugin/language_settings_handler.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z31languageSettingsCloseWaitDialogv+_ZN53_GLOBAL__N__29_language_settings_handler_cpp_c1946e1217xmlValToPafLocaleEi+_ZN53_GLOBAL__N__29_language_settings_handler_cpp_c1946e1214applyPafLocaleEi+_ZN53_GLOBAL__N__29_language_settings_handler_cpp_c1946e1213getRegionCodeEv+_ZN53_GLOBAL__N__29_language_settings_handler_cpp_c1946e1217setSystemLanguageEi+_ZN53_GLOBAL__N__29_language_settings_handler_cpp_c1946e1223isSystemLanguageChangedEi+_ZN53_GLOBAL__N__29_language_settings_handler_cpp_c1946e1219setElementBoolValueEP7Elementb+_ZN53_GLOBAL__N__29_language_settings_handler_cpp_c1946e1212parseBoolStrEPKc+_ZN53_GLOBAL__N__29_language_settings_handler_cpp_c1946e1219suffixToInputLangIdEPKc+_ZN53_GLOBAL__N__29_language_settings_handler_cpp_c1946e1219inputLangIdToSuffixEi+_ZN53_GLOBAL__N__29_language_settings_handler_cpp_c1946e1221inputLangIdToTitleKeyEi+_ZN53_GLOBAL__N__29_language_settings_handler_cpp_c1946e1224inputLangIdToDefaultMaskEi+_ZN53_GLOBAL__N__29_language_settings_handler_cpp_c1946e1219enableInputLangMaskEii+_ZN53_GLOBAL__N__29_language_settings_handler_cpp_c1946e1218isInputLangMaskSetEiiPb+_ZN53_GLOBAL__N__29_language_settings_handler_cpp_c1946e1219toggleInputLangMaskEii+_ZN53_GLOBAL__N__29_language_settings_handler_cpp_c1946e1222countEnabledInputLangsEv+_ZN53_GLOBAL__N__29_language_settings_handler_cpp_c1946e1211setAutoCapsEb+_ZN53_GLOBAL__N__29_language_settings_handler_cpp_c1946e1211getAutoCapsEPb+_ZN53_GLOBAL__N__29_language_settings_handler_cpp_c1946e1217setPredictiveTextEb+_ZN53_GLOBAL__N__29_language_settings_handler_cpp_c1946e1217getPredictiveTextEPb+_ZN53_GLOBAL__N__29_language_settings_handler_cpp_c1946e1221setCurrentInputLangIdEi+_ZN53_GLOBAL__N__29_language_settings_handler_cpp_c1946e1215stopToolInitJobEv"
)
set_source_files_properties(${SETTINGS_ROOT}/language_settings_plugin/term_edit.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN16TermEditJapaneseD1Ev"
)
set_source_files_properties(${SETTINGS_ROOT}/language_settings_plugin/term_list.cpp PROPERTIES
	COMPILE_DEFINITIONS "PHOTOIMPORT_NOINLINE_CHECKBOX_PARAM"
	COMPILE_OPTIONS "-Xnoinline=_ZN37_GLOBAL__N__13_term_list_cpp_4267d79e18TermListCellSourceD1Ev+_ZN37_GLOBAL__N__13_term_list_cpp_4267d79e18TermListVisualizer14updateCheckBoxEv+_ZN12TermListPage13onItemCheckedEib+_ZN12TermListPage18refreshVisualizersEv+_ZN14TermOptionMenuD1Ev+_ZN14TermOptionMenuC1Ev+_ZN14TermOptionMenu4showEb+_ZN14TermOptionMenu4hideEv+_ZN14TermOptionMenu7addItemEi+_ZN14TermOptionMenu10clearItemsEv+_ZN37_GLOBAL__N__13_term_list_cpp_4267d79e18TermListCellSourceC1ERKN3paf6common9SharedPtrIN8filelist21NullVisualizerFactoryEEE+_ZN37_GLOBAL__N__13_term_list_cpp_4267d79e18TermListCellSource13requestReloadEv+_ZN12TermListPage12openEditPageEi+_ZN12TermListPage18onOptionMenuSelectEi"
)
set_source_files_properties(${SETTINGS_ROOT}/wifi_settings_plugin/wifi_netctl.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN10WifiNetCtl16StopEthLinkTimerEi"
)
set_source_files_properties(${SETTINGS_ROOT}/datetime_settings_plugin/datetime_settings_plugin.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN16DateTimeMainPageC1Ev+_ZN18DateTimeManualPageC1Ev+_ZN16DateTimeAutoPageC1Ev+_ZN16DateTimePageBaseC2Ev+_ZN25DateTimeNetSyncControllerC1Ev+_ZN21DateTimeNetSyncClientC1EP23DateTimeNetSyncListener+_ZN21DateTimeNetSyncClient6cancelEv+_ZNK3paf12basic_stringIwNS_11char_traitsIwEENS_9allocatorIwEEE4findEPKwjj"
)
set_source_files_properties(${SETTINGS_ROOT}/language_settings_plugin/term_dictionary.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN15TermDictManager9findEntryERK9TermEntry+_ZN3paf6vectorI9TermEntryNS_9allocatorIS1_EEE9push_backERKS1_+_ZN3paf6vectorI9TermEntryNS_9allocatorIS1_EEE5clearEv"
)

# Wave 4: console_info_plugin — match Sony's out-of-line TriggerUtilSettingsApi methods
set_source_files_properties(
	${PSP2_SRC}/vsh/app/settings/console_info_plugin/auto_start_settings.cpp
	PROPERTIES COMPILE_FLAGS "-Xnoinline=_ZN22TriggerUtilSettingsApiC1Ev+_ZN22TriggerUtilSettingsApi10clearItemsEv+_ZN22TriggerUtilSettingsApi7getItemEj+_ZN3paf6vectorI14TriggerAppItemNS_9allocatorIS1_EEE5clearEv+_ZN3paf6vectorI16ParentalAppEntryNS_9allocatorIS1_EEED1Ev"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/settings/common/white_list_info.cpp
	PROPERTIES COMPILE_FLAGS "-Xnoinline=_Z20parseWhiteListHeaderPKcjP27GameWhiteListTeleportHeader+_ZN3paf12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEaSEPKc"
)

# Wave 5: rtc_util & nc_sysupchk_plugin donor glue for datetime_settings_plugin
set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/rtc_util/rtc_util.cpp
	PROPERTIES COMPILE_DEFINITIONS "RTC_UTIL_WITH_SETTERS"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/shell_svc/src/shell_svc_telephony_client.cpp
	PROPERTIES COMPILE_DEFINITIONS "TEL_CLIENT_NOINLINE_GET_DOWNLOAD_LIMIT"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_sysupchk_plugin.cpp
	PROPERTIES
	COMPILE_DEFINITIONS "SigninExtFormatMessage=vshFormatMessage"
	COMPILE_OPTIONS "-Xnoinline=_Z21sysupchkLaunchUpdaterPK18ShellSysupchkParam+_ZN18SysupchkControllerC1EPN3paf6PluginE+_ZN18SysupchkControllerD1Ev+_ZN18SysupchkController10InitializeEv+_ZN18SysupchkController14OnDialogButtonEii+_ZN18SysupchkController20HandleCheckCompletedEi+_ZN18SysupchkController5AbortEv"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/telephony_plugin/src/common/src/tel_phone_number_util.cpp
	PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN9telephony14TelPhoneNumber14ValidateDigitsEPKc"
)

set_source_files_properties(
	${SETTINGS_ROOT}/wifi_settings_plugin/aoss_netctl.c
	PROPERTIES COMPILE_FLAGS "-Xnoinline=aossNetCtlAbort+aossNetCtlInit+aossNetCtlGetLastError+aossNetCtlConnectTemp+aossOsDisconnect"
)
set_source_files_properties(
	${SETTINGS_ROOT}/wifi_settings_plugin/aoss_core.c
	PROPERTIES COMPILE_OPTIONS "-tc75"
)
# Wave 9a: libhmac / libsha1 / vshbridge_io_stub built with GCC 4.8 as in Sony's static SDK archives
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/lib/libSceNpDrm_stub/npdrm_act_stub.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-fno-function-sections"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha256.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-fno-function-sections"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_io_stub.c
	PROPERTIES COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;VSH_IO_MOUNT_NO_PATH_SIZE"
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_nvs_stub.c
	PROPERTIES COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;UPDATER_CORE_2014"
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_debug_stub.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)
if(FW_TYPE STREQUAL "TOOL")
	target_sources(vs0_app_NPXS10015_eboot PRIVATE
		${PSP2_SRC}/vsh/app/common/src/mtp_client/mtp_client_rpc.cpp
		${PSP2_SRC}/vsh/app/common/src/mtp_client/mtp_client_api.cpp
		${PSP2_SRC}/vsh/app/common/src/mtp_client/mtp_client_util.cpp
	)
	target_include_directories(vs0_app_NPXS10015_eboot PRIVATE
		${PSP2_SRC}/vsh/app/common/src/mtp_client
		${PSP2_SRC}/vsh/app/common/src/bXCe
	)
endif()
set_source_files_properties(${SETTINGS_ROOT}/debug_settings_plugin/debug_settings_plugin.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z18debugMenuFlagsInitv+_ZN20DebugSettingsManager8InstanceEv+_ZN20DebugSettingsManager7DestroyEv+_ZN20DebugSettingsManager4InitEPN3paf6PluginE+_ZN20DebugSettingsManager4TermEPN3paf6PluginE+_ZN20DebugSettingsManager10OnPageInitEPKciPN3paf2ui5SceneE+_ZN20DebugSettingsManager14OnPageActivateEPKciPN3paf2ui5SceneE+_ZN20DebugSettingsManager16OnPageDeactivateEPKciPN3paf2ui5SceneE+_ZN20DebugSettingsManager14OnCheckVisibleEPKcPb+_ZN20DebugSettingsManager10OnGetValueEPKcP7Element+_ZN20DebugSettingsManager12OnPostCreateEPKcPN3paf2ui6WidgetE+_ZN20DebugSettingsManager10OnSetValueEPKcS1_PN3paf2ui6WidgetE+_ZN20DebugSettingsManager13OnUpdateValueEPKcS1_PN3paf2ui6WidgetE+_ZN20DebugSettingsManager9OnPageEndEPKc+_ZN13DebugPageBaseC2Ev+_ZN13DebugPageBaseD2Ev+_ZN16DebugDefaultPageC1Ev+_Z22debugRemoveAvContentDbi+_Z18debugRemoveShellDbi"
)
set_source_files_properties(${SETTINGS_ROOT}/debug_settings_plugin/debug_multi_account.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN19MultiAccountManager8doDeleteEj+_ZNK19MultiAccountManager13findEmptySlotEv+_ZNK19MultiAccountManager8getEntryEj"
)
set_source_files_properties(${SETTINGS_ROOT}/console_info_plugin/legal_information.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN18ExtraLicenseReader14checkAvailableEv+_ZN3paf12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEE6assignERKS5_jj"
)
set_source_files_properties(${SETTINGS_ROOT}/console_info_plugin/psm_runtime_settings.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN48_GLOBAL__N__24_psm_runtime_settings_cpp_4d27bb0414RegistBgdlAnimC1ERKN3paf4math2v4E"
	COMPILE_DEFINITIONS "PAF_STRING_NOINLINE_NE_CSTR"
)
set_source_files_properties(${SETTINGS_ROOT}/reset_plugin/reset_plugin.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN3paf6vectorINS_7IDParamENS_9allocatorIS1_EEE9push_backERKS1_+_ZN17ResetSequenceBaseC2EPN3paf2ui5SceneERKNS0_7IDParamES6_S6_S6_S6_+_ZN3paf3mapINS_12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEENS_6Plugin8ArgumentENS_4lessIS6_EENS4_IS8_EEEixERKS6_"
)
set_source_files_properties(${SETTINGS_ROOT}/debug_settings_plugin/debug_np_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z22addMultiAccountElementi+_Z30startNoticeUpgradableStatusJobv"
)
set_source_files_properties(${SETTINGS_ROOT}/debug_settings_plugin/debug_system_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z28showMcEmulationRestartDialogi+_Z31showButtonBehaviorRestartDialogi+_Z23showRegionRestartDialogi+_Z23showDs4UsbRestartDialogi"
)
set_source_files_properties(${SETTINGS_ROOT}/console_info_plugin/system_info.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z27formatSystemSoftwareVersionv"
)
set_source_files_properties(${SETTINGS_ROOT}/debug_settings_plugin/debug_misc_pages.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z20showIduConfirmDialogPKcS0_PN3paf2ui6WidgetE+_Z26showBootParamRestartDialogPKcS0_PN3paf2ui6WidgetE+_Z23showLibgxmRestartDialogi+_ZN20PhotoSettingsCopyJobC1ERK14PhotoCopyParam+_ZN20PhotoSettingsCopyJob8copyFileEPKcS1_+_ZN14PhotoCopyParamC1Ev"
)
set_source_files_properties(${SETTINGS_ROOT}/debug_settings_plugin/debug_coredump_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z28showUploaderUrlConfirmDialogPN3paf2ui6WidgetE+_ZNK15CoreDumpManager9canDeleteEv+_ZN15CoreDumpManager8instanceEv+_ZN15CoreDumpManager12clearEntriesEv+_ZN15CoreDumpManager9startLoadEPFviPvES0_+_ZN15CoreDumpManager9startCopyEPFviPvES0_+_ZN15CoreDumpManager11startDeleteEPFviPvES0_+_ZN15CoreDumpLoadJobC1EPFviRKN3paf6vectorINS0_12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEENS5_IS7_EEEEPvESC_+_ZN15CoreDumpCopyJobC1ERKN3paf6vectorINS0_12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEENS5_IS7_EEEEPFviPvESC_+_ZN17CoreDumpDeleteJobC1ERKN3paf6vectorINS0_12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEENS5_IS7_EEEEPFviPvESC_+_ZN15CoreDumpJobBase14openWaitDialogEv+_ZN15CoreDumpJobBase18openProgressDialogEj+_ZN15CoreDumpJobBase16addProgressBytesEj+_ZN15CoreDumpJobBase17calcTotalCopySizeEv+_ZN15CoreDumpJobBase19unregisterPowerTickEv+_ZN15CoreDumpLoadJob14isCoreDumpFileEPKc+_ZNK15CoreDumpManager7getNameEi+_ZN15CoreDumpManager11setSelectedEib+_ZN15CoreDumpManager14setAllSelectedEb+_ZNK15CoreDumpManager10isSelectedEi+_ZNK15CoreDumpManager16getSelectedCountEv+_ZNK15CoreDumpManager7canCopyEv+_ZN15CoreDumpManager14onLoadFinishedEiRKN3paf6vectorINS0_12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEENS5_IS7_EEEE"
)
set_source_files_properties(${SETTINGS_ROOT}/debug_settings_plugin/debug_info_views.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z26initNatTraversalInfoLabelsPN3paf2ui6WidgetEPNS_6PluginE+_Z16actMtpDisconnectv+_Z19actMtpHttpGetToFilePKcS0_+_Z19actMtpGetObjectOhfiiPKciPi+_ZN25ActMtpObjectStatusHandler15parseCommonAttrEPKcjPKN4bXCe4AttrE+_ZN25ActMtpObjectStatusHandler14parseGameAttrsEPKN4bXCe13AttributeListE+_ZN25ActMtpObjectStatusHandler11notifyEntryEv+_ZN24ActMtpObjectStatusParser10InitializeEPFvPK17ActMtpObjectEntryPvES3_+_ZN24ActMtpObjectStatusParser9TerminateEv+_ZN24ActMtpObjectStatusParser5ParseEPKcib+_ZN24ActMtpObjectStatusParserD1Ev"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/settings/theme_settings_plugin/shell_theme_reader.cpp
	${PSP2_SRC}/vsh/app/settings/theme_settings_plugin/shell_theme_loader.cpp
	PROPERTIES COMPILE_OPTIONS "-Xnoinline=_Z36themeCheckFormatVersionForLoadOptionRKN3paf12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEE+_Z29themeParseBackgroundParamListP13LsdbThemeInfoiR10NsxXmlNode+_Z24themeParseThemeTextParamR10NsxXmlNodeP13LsdbThemeText+_Z28themeParseInfomationPropertyP13LsdbThemeInfo6LocalebR10NsxXmlNode+_Z22themeParseRootChildrenP13LsdbThemeInfo6LocaleibR10NsxXmlNodeb+_Z21themeParseRootElementP13LsdbThemeInfoPibR10NsxXmlNode+_ZN3paf4listI10NsxXmlNodeNS_9allocatorIS1_EEE5eraseENS_14_list_iteratorIS1_S3_EE"
)
set_source_files_properties(${SETTINGS_ROOT}/common/theme_util.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN13ThemeUtilImpl15GetCurrentThemeEPN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE+_ZN13ThemeUtilImpl15GetDefaultThemeEPN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE+_ZN13ThemeUtilImpl6ChangeERKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE+_ZN13ThemeUtilImpl6DeleteERKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE+_Z21getLocalizedThemeTextRK13LsdbThemeText6Locale"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/src/nsx/nsx_xml_sax.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN16NsxXmlSaxBuilderC1EP10NsxXmlNode+_ZN3paf3mapINS_12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEES6_NS_4lessIS6_EENS4_IS6_EEEixERKS6_"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/src/telephony_plugin/src/common/src/tel_timer_manager.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN9telephony15TelTimerManagerC1Ev"
)
set_source_files_properties(${SETTINGS_ROOT}/telephony_settings_plugin/src/common/tel_settings_network_info.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN9telephony14TelRoamingInfoC1Ev+_ZN9telephony14TelRoamingInfo8SetStateEi"
)
set_source_files_properties(${SETTINGS_ROOT}/theme_settings_plugin/theme_settings_plugin.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN19ThemeSettingsPlugin7ReleaseEv+_ZN18ThemePageInterfaceD2Ev+_ZN15ThemePluginBaseC2Et+_ZN15ThemePluginBaseD2Ev+_ZN15ThemePluginBase4InitEPN3paf6PluginEi+_ZN15ThemePluginBase5StartEPN3paf6PluginE+_ZN15ThemePluginBase4StopEPN3paf6PluginE+_ZN20ThemeJobQueueManager10InitializeEv+_ZN3paf6vectorINS_6common9SharedPtrI18ThemePageInterfaceEENS_9allocatorIS4_EEE9push_backERKS4_"
)
set_source_files_properties(${SETTINGS_ROOT}/theme_settings_plugin/theme_store_item.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN16ThemeNsxAccessor13GetCategoryIdEv"
)
set_source_files_properties(${SETTINGS_ROOT}/theme_settings_plugin/custom_themes_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN19ThemeListCellSource13RequestReloadEv+_ZN19ThemeListVisualizer14HideCheckmarksEv+_ZN19ThemeListVisualizer15ClearLastButtonEv+_ZN19ThemeListVisualizer15OnButtonFocusedEPN3paf2ui6WidgetE+_ZN19ThemeListVisualizer15OnButtonPressedEPN3paf2ui6WidgetE+_ZN16CustomThemesPage14ReloadFileListEv+_ZN16CustomThemesPage18UpdateListPositionEj"
)
set_source_files_properties(${SETTINGS_ROOT}/theme_settings_plugin/theme_item_base.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN43_GLOBAL__N__19_theme_item_base_cpp_d192417517PhotoWallpaperJob19PrepareWallpaperDirEv+_ZN43_GLOBAL__N__19_theme_item_base_cpp_d192417517PhotoWallpaperJob20CommitWallpaperFilesEii+_ZN43_GLOBAL__N__19_theme_item_base_cpp_d192417517PhotoWallpaperJob14SavePreviewPngEN3paf6common9SharedPtrINS1_5image5ImageEEE"
)
set_source_files_properties(${SETTINGS_ROOT}/theme_settings_plugin/theme_model.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN16ThemeDefaultItemC1EPN3paf6PluginERK9LsdbTheme+_ZN21ThemePreinstalledItemC1EPN3paf6PluginERK9LsdbTheme+_ZN15ThemeCustomItemC1EPN3paf6PluginERK9LsdbTheme+_ZN13ThemeTempItemC1EPN3paf6PluginERK9LsdbTheme+_ZN10ThemeModel7ReleaseEv+_ZN10ThemeModel10MountThemeERKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEPS6_+_ZN10ThemeModel12UnmountThemeERKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE+_ZN3paf6vectorINS_6common9SharedPtrI18ThemeItemInterfaceEENS_9allocatorIS4_EEE9push_backERKS4_+_ZN3paf6vectorINS_6common9SharedPtrI21ThemeInfoProviderBaseEENS_9allocatorIS4_EEE9push_backERKS4_"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/dbsetup/dbrecovery_lib.cpp
	PROPERTIES COMPILE_OPTIONS "-Xnoinline=_Z23dbRecoverySetErrorFlagsj"
)
set_source_files_properties(${SETTINGS_ROOT}/idu_settings_plugin/idu_mc_jobs.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN39_GLOBAL__N__15_idu_mc_jobs_cpp_d913f8ca17calcXmcVolumeSizeEyy+_ZN39_GLOBAL__N__15_idu_mc_jobs_cpp_d913f8ca18formatXmcPartitionEh+_ZN39_GLOBAL__N__15_idu_mc_jobs_cpp_d913f8ca12formatXmcAllEPFvjPvES0_+_ZN39_GLOBAL__N__15_idu_mc_jobs_cpp_d913f8ca15umountForFormatEv"
)
set_source_files_properties(${SETTINGS_ROOT}/psn_settings_plugin/psn_commerce_http.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN15psn_http_detail15PsnCommerce2CtxD1Ev+_ZN15psn_http_detail15PsnCommerce2Ctx7enqueueEP19PsnCommerce2RequestP20PsnCommerce2Callback+_ZN15psn_http_detail15PsnCommerce2Ctx14executeRequestEP19PsnCommerce2Request+_ZN15psn_http_detail15PsnCommerce2Ctx21parseServerErrorFlagsEv+_ZN15psn_http_detail15PsnCommerce2Ctx13finishRequestEiP19PsnCommerce2RequestP20PsnCommerce2Callback+_ZN15psn_http_detail13PsnHttpXmlCtxD1Ev+_ZN15psn_http_detail13PsnHttpXmlCtx7enqueueEP17PsnHttpXmlRequestP18PsnHttpXmlCallback+_ZN15psn_http_detail13PsnHttpXmlCtx10ensureAuthEv+_ZN15psn_http_detail13PsnHttpXmlCtx13finishRequestEiP17PsnHttpXmlRequestP18PsnHttpXmlCallback+_ZN45_GLOBAL__N__21_psn_commerce_http_cpp_a500b88414PsnHttpJobItemD1Ev"
)
set_source_files_properties(${SETTINGS_ROOT}/psn_settings_plugin/psn_account_manager.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z35psnAccountManagerRefreshSignInStatev+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_0c820e8d23parseSupportedLanguagesEPNS_14PsnAccountDataEPKvj+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_0c820e8d14clearProvincesEPNS_14PsnAccountDataE+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_0c820e8d14parseProvincesEPNS_14PsnAccountDataEPKvj+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_0c820e8d15parseNameResultEPNS_14PsnAccountDataEPKvj+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_0c820e8d18parseAddressResultEPNS_14PsnAccountDataEPKvj+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_0c820e8d17parsePostalResultEPNS_14PsnAccountDataEPKvj+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_0c820e8d21applyAvatarCategoriesEPNS_14PsnAccountDataEP17PsnHttpXmlRequest+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_0c820e8d15applyAvatarListEPNS_14PsnAccountDataEiP17PsnHttpXmlRequest+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_0c820e8d20applyPanelCategoriesEPNS_14PsnAccountDataEP17PsnHttpXmlRequest+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_0c820e8d14applyPanelListEPNS_14PsnAccountDataEiP17PsnHttpXmlRequest+_Z37psnAccountManagerIsAnyJobOrDialogBusyv+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_0c820e8d15checkXmlCountryEPKN4bXCe3Dom8DocumentEj+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_0c820e8d16checkXmlLanguageEPKN4bXCe3Dom8DocumentEj+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_0c820e8d16fetchProfileInfoEP16PsnAsyncCallback+_ZN47_GLOBAL__N__23_psn_account_manager_cpp_0c820e8d22hasTwitterAccessTokensEv"
)
set_source_files_properties(${SETTINGS_ROOT}/psn_settings_plugin/psn_page_manager.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN44_GLOBAL__N__20_psn_page_manager_cpp_b8e189b115setupBackButtonEP18PsnPageHandlerBase+_ZN44_GLOBAL__N__20_psn_page_manager_cpp_b8e189b114applyPageTitleEP18PsnPageHandlerBase+_ZN44_GLOBAL__N__20_psn_page_manager_cpp_b8e189b124handleAccountStateChangeEv+_ZN44_GLOBAL__N__20_psn_page_manager_cpp_b8e189b123psnFillErrorDialogParamEP27CommonGuiMessageDialogParam+_ZN44_GLOBAL__N__20_psn_page_manager_cpp_b8e189b114setupTitleTextEP18PsnPageHandlerBase+_ZN44_GLOBAL__N__20_psn_page_manager_cpp_b8e189b118setupPsnBackgroundEv+_ZN44_GLOBAL__N__20_psn_page_manager_cpp_b8e189b117onTitleTextLayoutEP18PsnPageHandlerBase+_ZN44_GLOBAL__N__20_psn_page_manager_cpp_b8e189b120onSigninDialogClosedEP18PsnPageHandlerBase+_ZN44_GLOBAL__N__20_psn_page_manager_cpp_b8e189b121onImageCacheDestroyedEv+_ZN3paf6vectorI23CommonGuiListDialogItemNS_9allocatorIS1_EEE9push_backERKS1_+_ZN3paf6vectorI23CommonGuiListDialogItemNS_9allocatorIS1_EEE6resizeEjS1_"
)
set_source_files_properties(${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_mediator.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN9telephony8settings11TelMediator23HandlePinCodeEnterEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator25HandleUnlockSimEnterEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator26HandleUnblockSimEnterEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator27HandleUnblockSimFailedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator26HandleUnlockSimFailedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator29HandleGeneralStatusErrorEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator30HandleChangePinCodeFailedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator33HandleSetPinProtectionFailedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator27HandleUnblockPinFailedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator35HandleOperatorSettingsSelectedEventEv+_ZN9telephony8settings11TelMediator21HandlePageOpenedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator21HandlePageClosedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator24HandlePageActivatedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator26HandlePageDeactivatedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator27HandlePinStatusCheckedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator37HandleCheckSimLockStatusFinishedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator29HandleJobUnlockSimFailedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator30HandleJobUnblockSimFailedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator36HandleJobSetPinProtectionFailedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator33HandleJobChangePinCodeFailedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator26HandleVerifyPinFailedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator30HandleJobUnblockPinFailedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator24HandleGeneralStatusEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator32HandleGetNetRegInfoFinishedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator31HandleGetPinRemainFinishedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator37HandleGetSimUnlockRemainFinishedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator38HandleGetSimUnblockRemainFinishedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator38HandleGetSimLockBlockTypeFinishedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator37HandleGetSavedNetRegInfoFinishedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator28HandleInetDidDisconnectEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator48HandleCheckPermitSimCardLockRequestFinishedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator47HandleUpdateCheckComVersionRequestFinishedEventERKNS_12TelEventInfoE+_ZN9telephony8settings11TelMediator21HandleBackToPageEventERKNS_12TelEventInfoE+_ZN9telephony13TelSmsMessageD1Ev"
)
set_source_files_properties(${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_option_menu.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN9telephony8settings13TelOptionMenuC1EPN3paf2ui5SceneERKNS2_6vectorINS0_17TelOptionMenuItemENS2_9allocatorIS7_EEEEPNS0_21TelOptionMenuCallbackE+_ZN9telephony8settings13TelOptionMenuD1Ev"
)
set_source_files_properties(${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_action.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN9telephony8settings9TelAction14CloseTopDialogEv+_ZN9telephony8settings13TelGuiManagerC1Ev+_ZN9telephony8settings13TelGuiManagerD1Ev+_ZN9telephony8settings13TelGuiManager4OpenERKN3paf12basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEEPKv+_ZN9telephony8settings13TelGuiManager6UpdateERKN3paf12basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEEPKv+_ZN9telephony8settings13TelGuiManager5CloseERKN3paf12basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEE+_ZN9telephony8settings13TelGuiJobItem5ParamC1ERKS2_+_ZN9telephony13TelSmsMessageD1Ev"
)
set_source_files_properties(${SETTINGS_ROOT}/accessibility_plugin/button_assign_handler.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN19ButtonAssignHandler14resetAllRemapsEv+_ZN3paf3mapINS_12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEEPN19ButtonAssignHandler15TargetLabelInfoENS_4lessIS6_EENS4_IS9_EEEixERKS6_"
)
set_source_files_properties(${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_operator_message_gui.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN9telephony8settings21TelOperatorMessageGui20GetVisualizerFactoryEv+_ZN9telephony8settings52_GLOBAL__N__28_tel_operator_message_gui_cpp_caad662f23TelSmsMessageVisualizerC1EPN3paf2ui6WidgetEPNS3_6PluginENS3_13intrusive_ptrIN8filelist16DBRecordAccessorEEEPNS0_30TelOperatorMessageListCallbackE+_ZN9telephony8settings52_GLOBAL__N__28_tel_operator_message_gui_cpp_caad662f23TelSmsMessageVisualizer19OnItemButtonPressedEv+_ZN9telephony8settings52_GLOBAL__N__28_tel_operator_message_gui_cpp_caad662f23TelSmsVisualizerFactory11SetEditModeEi+_ZN3paf6vectorIN9telephony8settings19TelFooterButtonItemENS_9allocatorIS3_EEE9push_backERKS3_+_ZN3paf6vectorIN9telephony8settings17TelOptionMenuItemENS_9allocatorIS3_EEE9push_backERKS3_+_ZN9telephony8settings21TelOperatorMessageGui12ExitEditModeEv+_ZN9telephony8settings21TelOperatorMessageGui13EnterEditModeEv+_ZN9telephonyltERKNS_15TelSmsMessageIdES2_+_ZN9telephony13TelSmsMessageD1Ev+_ZN9telephony8settings52_GLOBAL__N__28_tel_operator_message_gui_cpp_caad662f23TelSmsVisualizerFactoryD1Ev+_ZN9telephony8settings52_GLOBAL__N__28_tel_operator_message_gui_cpp_caad662f23TelSmsMessageVisualizerD1Ev"
)
set_source_files_properties(${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_apn_list_gui.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN9telephony8settings13TelApnListGui19IsManualApnSelectedEv+_ZN9telephony3gui6common17TelObservableImplINS_8settings19TelGuiBaseInterfaceEEC2EPKc"
)
set_source_files_properties(${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_apn_settings_gui.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN9telephony3gui6common17TelObservableImplINS_8settings19TelGuiBaseInterfaceEEC2EPKc"
)
set_source_files_properties(${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_footer_bar.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN3paf6vectorIN9telephony8settings19TelFooterButtonItemENS_9allocatorIS3_EEEaSERKS6_"
)
set_source_files_properties(${SETTINGS_ROOT}/telephony_settings_plugin/src/common/tel_set_shell_service_client_wrapper.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN9telephony8settings31TelSetShellServiceClientWrapperC1Ev"
)
set_source_files_properties(${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_handler_base.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN3paf5_TreeINS_12_Tmap_traitsINS_12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEEPN9telephony8settings14TelHandlerBaseENS_4lessIS7_EEEEED1Ev"
)
set_source_files_properties(${SETTINGS_ROOT}/accessibility_plugin/closed_caption_handler.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN3paf4listIN20ClosedCaptionHandler10OptionItemENS_9allocatorIS2_EEED1Ev"
)
set_property(SOURCE ${PSP2_SRC}/vsh/app/common/src/signin_ext/list_edge.cpp APPEND PROPERTY
	COMPILE_OPTIONS "-Xnoinline=_ZN3paf6vectorINS_2ui6Widget12DrawObjEntryENS_9allocatorIS3_EEE9push_backERKS3_"
)
set_source_files_properties(${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_operator_search_result_gui.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN9telephony8settings26TelOperatorSearchResultGui21AddScanResultElementsEv+_ZN9telephony3gui6common17TelObservableImplINS_8settings19TelGuiBaseInterfaceEEC2EPKc"
)
set_source_files_properties(
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_pin_input_gui.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_sim_gui.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_top_gui.cpp
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_operator_settings_top_gui.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN9telephony3gui6common17TelObservableImplINS_8settings19TelGuiBaseInterfaceEEC2EPKc"
)
set_source_files_properties(${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_operator_message_detail.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN9telephony8settings24TelOperatorMessageDetail12HasUrlPrefixERKN3paf12basic_stringIwNS2_11char_traitsIwEENS2_9allocatorIwEEEE+_ZN9telephony3gui6common17TelObservableImplINS_8settings19TelGuiBaseInterfaceEEC2EPKc+_ZN9telephony13TelSmsMessageD1Ev"
)
set_source_files_properties(
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_gui_job_item.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN9telephony13TelSmsMessageD1Ev+_ZN9telephony3gui6common17TelObservableImplINS_8settings29TelSetNetCtrlAdapterInterfaceEE11AddObserverEPNS_11TelObserverE+_ZN9telephony3gui6common17TelObservableImplINS_8settings29TelSetNetCtrlAdapterInterfaceEE14RemoveObserverEPNS_11TelObserverE"
)
set_source_files_properties(
	${SETTINGS_ROOT}/telephony_settings_plugin/src/gui/tel_mediator_sm.cpp
	PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN9telephony13TelSmsMessageD1Ev+_ZN9telephony8settings36TelSettingsGuiStateMachineSm_Default18GeneralStatusErrorERNS0_16TelActionContextEi"
)
set_source_files_properties(${SETTINGS_ROOT}/system_update_plugin/src/system_update_plugin_controller.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z18cancelCheckPupSizev+_ZN22SystemUpdateController20OnDownloadPhaseCheckEv"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/common/src/page_wizard/page_wizard.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN10PageWizard13CloseAllPagesEv"
)
set_source_files_properties(${SETTINGS_ROOT}/system_update_plugin/src/system_update_plugin_viewctrl.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN20SystemUpdateViewCtrl15OpenErrorDialogE27CommonGuiMessageDialogParamii+_ZN3paf6vectorI26CommonGuiMessageDialogItemNS_9allocatorIS1_EEEC1ERKS4_"
)
set_source_files_properties(${SETTINGS_ROOT}/system_update_plugin/src/system_update_plugin_search_updatelist.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN3paf6vectorINS_12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEENS4_IS6_EEEaSERKS8_+_Z31systemUpdateReadLocalPupVersionPKcPN3paf12basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEE"
)
set_source_files_properties(${SETTINGS_ROOT}/system_update_plugin/src/system_update_extra_jobs.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z25systemUpdateFormatVersionj+_Z32systemUpdateRegisterRecoveryInfoP19UpdateListProcessorP24SystemUpdateRecoveryInfo;-Xinline=_ZN27SystemUpdateListDownloadJobD2Ev"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/common/src/system_update/system_update_download_updatelist.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN27SystemUpdateListDownloadJobC1EP20SystemUpdateListenerPN3paf12basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEES9_P16SystemUpdateListi"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/np/np_common/xml.c
	${PSP2_SRC}/vsh/app/common/src/np/activity/component/xml_parser/component_xml_parser.cpp
	PROPERTIES COMPILE_DEFINITIONS "NP_XML_PARSER_ONLY;NP_XML_VALUE_SIZE=1025;SceNpCommon_650D111B=npActivityXmlInit;SceNpCommon_88B18A5B=npActivityXmlParse"
)
set_source_files_properties(${SETTINGS_ROOT}/empr_settings_plugin/empr_settings_plugin.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z22emprCalcPartitionSizesPKfPP17EmprPartitionInfoi+_Z19emprRemoveImageFilev+_Z19emprImageFileExistsv+_Z21emprTruncateImageFilex+_Z18emprStartFormatJobP17EmprFormatContextx+_Z21emprGetFormatProgressPf+_Z18emprStartRenderJobP14EmprMscContext+_Z15emprStartUsbJobP14EmprMscContext+_Z20emprEnqueueCreateJobP17EmprCreateContext+_Z20emprEnqueueDeleteJobP17EmprDeleteContext+_ZN22EmprConnectionStateJob17HandleWaitConnectEv+_ZN22EmprConnectionStateJob16HandleConnectingEv+_ZN22EmprConnectionStateJob15HandleConnectedEv+_ZN22EmprConnectionStateJob19HandleBuildDatabaseEv+_ZN22EmprConnectionStateJob15RunStateMachineEv+_ZN22EmprCreatePartitionJob8DoCreateEv+_ZN22EmprDeletePartitionJob8DoDeleteEv"
)

set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/game_update.cpp
	${SETTINGS_ROOT}/common/bgdl_patch_util.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0"
)
set_source_files_properties(
	${PSP2_SRC}/sys/internal/driver/src/marlin_hci/rsa_random.c
	${SETTINGS_ROOT}/wifi_settings_plugin/wps_dh.c
	PROPERTIES COMPILE_OPTIONS "-D_Static_assert(a,b)="
)
set_source_files_properties(${SETTINGS_ROOT}/wifi_settings_plugin/wifi_wps.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN17WifiWpsController12GetTitleTextEv+_ZN17WifiWpsController13KillTimerByIdEi+_ZN17WifiWpsController14SortSavedSlotsEv+_ZN17WifiWpsController15ResolveSerialNoEv+_ZN17WifiWpsController18ValidateAllResultsEv"
)
set_source_files_properties(${SETTINGS_ROOT}/debug_settings_plugin/debug_mobile_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z21debugMobileUsbSettingPKcS0_+_ZN22DebugSecretKeyListenerC1EjPFvvE+_ZNK22DebugSecretKeyListener11isTriggeredEv"
)
set_source_files_properties(${SETTINGS_ROOT}/wifi_settings_plugin/wifi_rakuraku.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN22WifiRakurakuController13KillTimerByIdEi"
)
set_source_files_properties(${SETTINGS_ROOT}/wifi_settings_plugin/wifi_aoss.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN18WifiAossController13KillTimerByIdEi+_ZN18WifiAossController20FindExistingSerialNoEv+_ZN18WifiAossController20OnAossStatusCallbackEi"
)
set_source_files_properties(${SETTINGS_ROOT}/wifi_settings_plugin/wifi_easy_setup.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN43_GLOBAL__N__19_wifi_easy_setup_cpp_cf4779f313WifiEasySetup9KillTimerEv+_ZN43_GLOBAL__N__19_wifi_easy_setup_cpp_cf4779f313WifiEasySetup15StartCableWatchEb+_ZN43_GLOBAL__N__19_wifi_easy_setup_cpp_cf4779f313WifiEasySetup16CheckGatewayInfoEv+_ZN43_GLOBAL__N__19_wifi_easy_setup_cpp_cf4779f313WifiEasySetup14CheckPppoeInfoEv+_ZN43_GLOBAL__N__19_wifi_easy_setup_cpp_cf4779f313WifiEasySetup15OpenCableDialogEv+_ZN43_GLOBAL__N__19_wifi_easy_setup_cpp_cf4779f313WifiEasySetup18OpenCheckingDialogEv+_ZN43_GLOBAL__N__19_wifi_easy_setup_cpp_cf4779f313WifiEasySetup16OnCableLinkEventEi+_ZN43_GLOBAL__N__19_wifi_easy_setup_cpp_cf4779f313WifiEasySetup15SetProxyAndTestERKN3paf12basic_stringIwNS1_11char_traitsIwEENS1_9allocatorIwEEEEi+_ZN43_GLOBAL__N__19_wifi_easy_setup_cpp_cf4779f313WifiEasySetup18SetPppoeAndConnectERKN3paf12basic_stringIwNS1_11char_traitsIwEENS1_9allocatorIwEEEES9_"
)
set_source_files_properties(${SETTINGS_ROOT}/system_settings_plugin/system_settings_plugin.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN50_GLOBAL__N__26_system_settings_plugin_cpp_0e3a9a0c13FlightModeJobC1EPN3paf2ui6WidgetEPKci+_ZN50_GLOBAL__N__26_system_settings_plugin_cpp_0e3a9a0c13FlightModeJobD1Ev+_ZN50_GLOBAL__N__26_system_settings_plugin_cpp_0e3a9a0c20FlightModeWwanHelperC1Ev+_ZN50_GLOBAL__N__26_system_settings_plugin_cpp_0e3a9a0c20FlightModeWwanHelper4initEv+_ZN50_GLOBAL__N__26_system_settings_plugin_cpp_0e3a9a0c20FlightModeWwanHelper4termEv"
)
set_source_files_properties(${SETTINGS_ROOT}/notification_settings_plugin/notification_visualizers.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z13isFuncTitleIdRKN3paf12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEE"
)
set_source_files_properties(${SETTINGS_ROOT}/wifi_settings_plugin/wifi_ap_list.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z13wifiSetAlignYPN3paf2ui6WidgetEjPNS_5TimerE+_Z13wifiSetAlignXPN3paf2ui6WidgetEjPNS_5TimerE+_Z17findApByElementIdPN3paf6vectorI10WifiApInfoNS_9allocatorIS1_EEEEPKc+_ZN3paf2ui6Widget9FindChildEPKci+_ZN3paf2ui6Widget7SetNameEPKc+_ZN3paf12basic_stringIwNS_11char_traitsIwEENS_9allocatorIwEEEC1EPKwRKS4_+_ZN3paf7find_ifINS_6vectorI10WifiApInfoNS_9allocatorIS2_EEE8iteratorE18WifiMatchElementIdEET_S8_S8_T0_+_ZN3paf7find_ifINS_6vectorI10WifiApInfoNS_9allocatorIS2_EEE8iteratorE13WifiMatchSsidEET_S8_S8_T0_+_ZN3paf7find_ifINS_6vectorI10WifiApInfoNS_9allocatorIS2_EEE8iteratorE17WifiMatchConfNameEET_S8_S8_T0_+_ZN3paf7find_ifINS_6vectorI10WifiApInfoNS_9allocatorIS2_EEE8iteratorE17WifiMatchSerialNoEET_S8_S8_T0_+_ZN3paf7find_ifINS_6vectorI10WifiApInfoNS_9allocatorIS2_EEE8iteratorE15WifiMatchDeviceEET_S8_S8_T0_+_ZN3paf6vectorI10WifiApInfoNS_9allocatorIS1_EEE9push_backERKS1_"
)
set_source_files_properties(${SETTINGS_ROOT}/wifi_settings_plugin/wifi_easy_pages.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN43_GLOBAL__N__19_wifi_easy_pages_cpp_1ff4097527WifiEasyCompletePageHandlerC1Ev+_ZN43_GLOBAL__N__19_wifi_easy_pages_cpp_1ff4097524WifiEasyPppoePageHandlerC1Ev+_ZN43_GLOBAL__N__19_wifi_easy_pages_cpp_1ff4097524WifiEasyProxyPageHandlerC1Ev+_ZN43_GLOBAL__N__19_wifi_easy_pages_cpp_1ff4097527WifiEasyCompletePageHandler19OpenCableWaitDialogEv+_ZN43_GLOBAL__N__19_wifi_easy_pages_cpp_1ff4097524WifiEasyPppoePageHandler16LoadFromRegistryEv+_ZN43_GLOBAL__N__19_wifi_easy_pages_cpp_1ff4097524WifiEasyPppoePageHandler11ReadUserBoxEv+_ZN43_GLOBAL__N__19_wifi_easy_pages_cpp_1ff4097524WifiEasyPppoePageHandler11ReadPassBoxEv+_ZN43_GLOBAL__N__19_wifi_easy_pages_cpp_1ff4097524WifiEasyPppoePageHandler13OnUserChangedEiPN3paf2ui7HandlerEPNS2_5EventE+_ZN43_GLOBAL__N__19_wifi_easy_pages_cpp_1ff4097524WifiEasyPppoePageHandler13OnPassChangedEiPN3paf2ui7HandlerEPNS2_5EventE+_ZN43_GLOBAL__N__19_wifi_easy_pages_cpp_1ff4097524WifiEasyProxyPageHandler16LoadFromRegistryEv+_ZN43_GLOBAL__N__19_wifi_easy_pages_cpp_1ff4097524WifiEasyProxyPageHandler13ReadServerBoxEv+_ZN43_GLOBAL__N__19_wifi_easy_pages_cpp_1ff4097524WifiEasyProxyPageHandler11ReadPortBoxEv+_ZN43_GLOBAL__N__19_wifi_easy_pages_cpp_1ff4097524WifiEasyProxyPageHandler15OnServerChangedEiPN3paf2ui7HandlerEPNS2_5EventE+_ZN43_GLOBAL__N__19_wifi_easy_pages_cpp_1ff4097524WifiEasyProxyPageHandler13OnPortChangedEiPN3paf2ui7HandlerEPNS2_5EventE"
)
set_property(SOURCE ${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_ui.cpp APPEND PROPERTY
	COMPILE_OPTIONS "-Xnoinline=_ZN3paf6vectorI12CountryEntryNS_9allocatorIS1_EEE9push_backERKS1_"
)
set_source_files_properties(${SETTINGS_ROOT}/wifi_settings_plugin/wifi_conn_test_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN47_GLOBAL__N__23_wifi_conn_test_page_cpp_ab44352025WifiApConnTestPageHandler13StopStepTimerEv+_ZN47_GLOBAL__N__23_wifi_conn_test_page_cpp_ab44352025WifiApConnTestPageHandler14RemoveItemBusyEPN3paf2ui6WidgetE+_ZN47_GLOBAL__N__23_wifi_conn_test_page_cpp_ab44352025WifiApConnTestPageHandler18SetStatusMessageIdEj+_ZN47_GLOBAL__N__23_wifi_conn_test_page_cpp_ab44352026WifiSettingsNpGetTicketJobC1EPFviPvES1_+_ZN47_GLOBAL__N__23_wifi_conn_test_page_cpp_ab44352026WifiSettingsNpGetTicketJob14AbortAndCancelEv"
)
set_source_files_properties(${SETTINGS_ROOT}/wifi_settings_plugin/wifi_main_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN42_GLOBAL__N__18_wifi_main_page_cpp_a36095d419WifiMainPageHandler20DisableAllApElementsEv+_ZN42_GLOBAL__N__18_wifi_main_page_cpp_a36095d419WifiMainPageHandler18OnErrorDialogCloseEv+_ZN42_GLOBAL__N__18_wifi_main_page_cpp_a36095d419WifiMainPageHandlerC1Ev+_ZN42_GLOBAL__N__18_wifi_main_page_cpp_a36095d419WifiMainPageHandler15KillStatusTimerEv+_ZN42_GLOBAL__N__18_wifi_main_page_cpp_a36095d419WifiMainPageHandler13KillScanTimerEv+_ZN42_GLOBAL__N__18_wifi_main_page_cpp_a36095d419WifiMainPageHandler14StartScanTimerEv+_ZN42_GLOBAL__N__18_wifi_main_page_cpp_a36095d419WifiMainPageHandler16StartStatusTimerEv+_ZN42_GLOBAL__N__18_wifi_main_page_cpp_a36095d419WifiMainPageHandler21StartConnTimeoutTimerEv+_ZN42_GLOBAL__N__18_wifi_main_page_cpp_a36095d419WifiMainPageHandler20KillConnTimeoutTimerEv+_ZN42_GLOBAL__N__18_wifi_main_page_cpp_a36095d419WifiMainPageHandler16StartConnectFlowEv+_ZN42_GLOBAL__N__18_wifi_main_page_cpp_a36095d419WifiMainPageHandler21EnableSavedApElementsEv+_ZN42_GLOBAL__N__18_wifi_main_page_cpp_a36095d419WifiMainPageHandler16OnWaitDialogOpenEv+_ZN42_GLOBAL__N__18_wifi_main_page_cpp_a36095d419WifiMainPageHandler19EnableAllApElementsEv"
)
set_source_files_properties(${SETTINGS_ROOT}/wifi_settings_plugin/wifi_save_manual_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN49_GLOBAL__N__25_wifi_save_manual_page_cpp_7007c8ab25WifiSaveManualPageHandler14ValidateInputsEv+_ZN49_GLOBAL__N__25_wifi_save_manual_page_cpp_7007c8ab25WifiSaveManualPageHandler22RegisterNetCtlHandlersEv+_ZN49_GLOBAL__N__25_wifi_save_manual_page_cpp_7007c8ab25WifiSaveManualPageHandler16StopConnectTimerEv+_ZN49_GLOBAL__N__25_wifi_save_manual_page_cpp_7007c8ab25WifiSaveManualPageHandler20SyncWepKeyFromWidgetEv+_ZN49_GLOBAL__N__25_wifi_save_manual_page_cpp_7007c8ab25WifiSaveManualPageHandler20OnProgressDialogOpenEv+_ZN49_GLOBAL__N__25_wifi_save_manual_page_cpp_7007c8ab25WifiSaveManualPageHandler14CheckDuplicateEv+_ZN49_GLOBAL__N__25_wifi_save_manual_page_cpp_7007c8ab25WifiSaveManualPageHandler18SyncSsidFromWidgetEv+_ZN49_GLOBAL__N__25_wifi_save_manual_page_cpp_7007c8ab25WifiSaveManualPageHandler12OnAdhocEventEii+_ZN49_GLOBAL__N__25_wifi_save_manual_page_cpp_7007c8ab25WifiSaveManualPageHandler20SyncWpaKeyFromWidgetEv"
)
set_source_files_properties(${SETTINGS_ROOT}/wifi_settings_plugin/wifi_saved_ap_menu_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN51_GLOBAL__N__27_wifi_saved_ap_menu_page_cpp_6b043f0626WifiSavedApMenuPageHandler16StopEthWaitTimerEv+_ZN51_GLOBAL__N__27_wifi_saved_ap_menu_page_cpp_6b043f0626WifiSavedApMenuPageHandlerC1Ev"
)
set_source_files_properties(${SETTINGS_ROOT}/wifi_settings_plugin/wifi_start_save_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN48_GLOBAL__N__24_wifi_start_save_page_cpp_b373f7b624WifiStartSavePageHandler17StartConnectTimerEv+_ZN48_GLOBAL__N__24_wifi_start_save_page_cpp_b373f7b624WifiStartSavePageHandlerC1Ev"
)
set_source_files_properties(${SETTINGS_ROOT}/wifi_settings_plugin/wifi_conn_state_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN48_GLOBAL__N__24_wifi_conn_state_page_cpp_32ad542c26WifiApConnStatePageHandler15UpdateIpAddressEv+_ZN48_GLOBAL__N__24_wifi_conn_state_page_cpp_32ad542c26WifiApConnStatePageHandler10UpdateSsidEv"
)
set_source_files_properties(${SETTINGS_ROOT}/wifi_settings_plugin/wifi_ap_edit_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler22IsCurrentlyConnectedApEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler12SaveConfNameEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler11ValidateAllEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler10ReadMtuBoxEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler16ReadProxyPortBoxEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler18ReadProxyServerBoxEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler11ReadDns2BoxEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler11ReadDns1BoxEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler14ReadAuthKeyBoxEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler15ReadAuthNameBoxEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler14ReadGatewayBoxEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler14ReadNetmaskBoxEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler13ReadIpAddrBoxEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler15ReadDhcpHostBoxEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler15ReadConfNameBoxEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler16ReadAllTextBoxesEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler16LoadSecondaryDnsEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler14LoadPrimaryDnsEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler15LoadProxyServerEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler12LoadDhcpHostEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler11LoadAuthKeyEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler12LoadAuthNameEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler11LoadGatewayEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler11LoadNetmaskEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler10LoadIpAddrEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler8LoadSsidEv+_ZN45_GLOBAL__N__21_wifi_ap_edit_page_cpp_31c1afc021WifiApEditPageHandler12LoadConfNameEv+_ZN3paf6vectorINS_12basic_stringIwNS_11char_traitsIwEENS_9allocatorIwEEEENS4_IS6_EEE9push_backERKS6_"
)
set_source_files_properties(${SETTINGS_ROOT}/system_update_plugin/src/system_update_plugin_corectrl.cpp PROPERTIES
	COMPILE_DEFINITIONS SYSTEM_UPDATE_EXTRACT_FEED_SEGMENT
)
set_source_files_properties(${SETTINGS_ROOT}/wifi_settings_plugin/wps_netctl.c PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=wpsNetCtlDisconnect"
)
set_source_files_properties(${SETTINGS_ROOT}/wifi_settings_plugin/wps_wlan.c PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=wpsVitaWlanSetup"
)
set_source_files_properties(${SETTINGS_ROOT}/wifi_settings_plugin/wps_core.c PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=wpsCopySessionCredentials+wpsMapErrorStatus+wpsSetTimeouts"
)
set_source_files_properties(${SETTINGS_ROOT}/wifi_settings_plugin/wps_tlv.c PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=wpsTlvNodeAlloc+wpsTlvNodeSetInt+wpsVitaLoopSetup"
)
set_source_files_properties(${SETTINGS_ROOT}/wifi_settings_plugin/wps_msg.c PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=wpsSerializeRawFields+wpsSerializeWscAttrs+wpsBuildEapWscHeader+wpsComputeAuthHash+wpsVerifyAuthHash+wpsVerifyKeyWrapAuth+wpsComputeMsgAuthenticator+wpsAppendAuthenticatorAndHeader+wpsEncryptNonceSettings+wpsDeriveSessionKeys+wpsVerifyMessageAuth"
)
set_source_files_properties(${SETTINGS_ROOT}/wifi_settings_plugin/wps_dh.c PROPERTIES
	COMPILE_OPTIONS "-D_Static_assert(a,b)=;-Xnoinline=wpsBnGenRandomBelow"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/initialsetup/initialsetup_plugin/datetime_setting_view.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN19DateTimeSettingImpl6IsBusyEv+_ZN19DateTimeSettingImpl19GetSelectedDateTimeEP11SceDateTime"
)
set_source_files_properties(${SETTINGS_ROOT}/datetime_settings_plugin/datetime_setting_model.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN21DateTimeSettingsModel23GetDateTimeFormatStringEb"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_runtime.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z18npTrophyMspaceTermv+_Z18npTrophyMspaceInitPvj+_Z28npTrophyIsValidNpEnvironmentPKc+_ZN12TrophyMspace4FreeEPv+_ZN12TrophyMspace4InitEPvj+_ZN12TrophyMspace4TermEv+_ZN12TrophyMspace6MallocEj+_ZN12TrophyMspace7ReallocEPvj+_ZN18TrophyTicketClient4InitEv+_ZN18TrophyTicketClient7GetNpIdEP12TrophyHandleP7SceNpId+_ZN18TrophyTicketClient9GetTicketEP12TrophyHandlePvPj+_ZN18TrophyTicketClientC1Ev+_ZN18TrophyTicketClientD1Ev"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_io.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN12TrophyHandle4TermEv+_ZN17TrophyCancelToken10ClearChildEPS_+_ZN17TrophyCancelToken14GetCancelErrorEv+_ZN17TrophyCancelToken4InitEv+_ZN17TrophyCancelToken4TermEv+_ZN17TrophyCancelToken8SetChildEPS_+_ZN17TrophyCancelTokenC1Ev+_ZN23TrophyScopedCancelTokenC1Ev"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_http.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN18TrophyHttpConnPool11ReportErrorEii+_ZN23TrophyHttpConnPoolEntry4InitEiPKcS1_t"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/src/np/trophy/nptrophy_net_client.cpp PROPERTIES
	COMPILE_DEFINITIONS "NP_TROPHY_INLINE_HELPERS"
	COMPILE_OPTIONS "-Xnoinline=_ZNK16TrophyStatusInfo7IsValidEv+_ZNK19TrophyStatusFetcher12CopyStatusToEP16TrophyStatusInfo+_ZN24TrophyXmlDateAccumulator10AppendTextEPKcj+_ZN47_GLOBAL__N__23_nptrophy_net_client_cpp_2383891918parseHexResultCodeEPKc+_ZN47_GLOBAL__N__23_nptrophy_net_client_cpp_2383891923accumulateDecimalDigitsEPjPKcj+_ZN47_GLOBAL__N__23_nptrophy_net_client_cpp_2383891918formatUnsignedBaseEjPcjj+_ZN19TrophyXmlDocBuilderD1Ev+_ZN19TrophyXmlDocBuilder14FreeSerializedEPc+_ZNK19TrophyXmlDocBuilder9SerializeEPPcPj+_ZN15TrophyNetClient17OpenServerRequestEP12TrophyHandleP17TrophyHttpRequestPKcbPK18TrophyHttpTimeouts+_ZN16TrophyStatusInfo3SetEPKcy+_ZN16TrophyStatusInfo5ClearEv+_ZN16TrophyStatusInfoC1Ev+_ZN16TrophyStatusInfoD1Ev+_ZN19TrophyStatusFetcherC1Ev+_ZN19TrophyXmlDocBuilder4InitEPKcPK20TrophyXmlAttrBuilderPj+_ZN19TrophyXmlDocBuilder4TermEv+_ZN19TrophyXmlDocBuilder19AppendTicketElementEjPKvj+_ZN20TrophyXmlAttrBuilder4InitEv+_ZN20TrophyXmlAttrBuilder7AddAttrEPKcS1_+_ZN20TrophyXmlAttrBuilderD1Ev+_ZN21TrophyStatusXmlParser4InitEP23TrophyStatusParseTarget+_ZN21TrophyStatusXmlParser8ParseXmlEPKci+_ZN27TrophyXmlResponseParserBase9FeedChunkEPKcib+_ZN27TrophyXmlResponseParserBaseC1Ev+_ZN16TrophyXmlRpcBase11InitBaseDocEv+_ZN19TrophyStatusFetcher13ParseResponseEPcjj+_ZN19TrophyXmlDocBuilder18AppendTicketAndJidEjPK7SceNpIdPKvj"
)
set_source_files_properties(${SETTINGS_ROOT}/psn_settings_plugin/psn_profile_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN14PsnProfilePage16updateDirtyFlagsEv"
)
set_source_files_properties(${SETTINGS_ROOT}/psn_settings_plugin/psn_account_info_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN18PsnAccountInfoPage18updateAddressDirtyEv+_ZN18PsnAccountInfoPage24onPostcodeSearchCompleteEi"
)
set_source_files_properties(${SETTINGS_ROOT}/wifi_settings_plugin/rakuraku_core.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=rakurakuUnpackFrame"
)
set_source_files_properties(${SETTINGS_ROOT}/wifi_settings_plugin/rakuraku_netctl.c PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=rakurakuNetCtlInitEvents"
)
set_source_files_properties(${PSP2_SRC}/vsh/cdlg/src/friendlist_dialog/fl_trophy_client.cpp PROPERTIES
	COMPILE_DEFINITIONS "TROPHY_NET_WITH_PRIVACY"
	COMPILE_OPTIONS "-Xnoinline=_ZN6fl_dlg19TrophyNetCheckNpEnvEPb+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f23AccumulateDecimalUint32EPjPKc+_ZN6fl_dlg23TrophyHeapIsInitializedEv+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18NpTrophyNetManager13AcquireHandleEiPPNS0_18TrophyNetHandleObjE+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18NpTrophyNetManager14AcquireContextEiPPNS0_19TrophyNetContextObjE+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18NpTrophyNetManager4InitEv+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18NpTrophyNetManager4TermEv+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18NpTrophyNetManagerC1Ev+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18TrophyNetHandleObj4InitEv+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18TrophyNetHandleObjC1Ev+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f19TrophyNetContextObj4InitEv+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f19TrophyNetContextObj5StartEv+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f19TrophyNetContextObj4StopEv+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f19TrophyNetContextObjC1Ev+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f20ParsePlatformMaskStrEPKcPj+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f16ParseBoolTrueStrEPKcPi+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f25AppendPrivacyLevelElementEP19TrophyXmlDocBuilderjj+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f28TrophyPrivacyTitleListParserC1Ev+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f28TrophyPrivacyTitleListParserD1Ev+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f28TrophyPrivacyTitleListParser9AllocNodeEPPNS0_22TrophyPrivacyTitleNodeE+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f28TrophyPrivacyTitleListParser14OnStartElementEPKciPK17BxceAttributeListPb+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f28TrophyPrivacyTitleListParser12OnEndElementEPKciPb+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f28TrophyPrivacyTitleListParser12OnCharactersEPKci+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18GetPrivacyLevelRpcC1Ev+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18GetPrivacyLevelRpcD1Ev+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18GetPrivacyLevelRpc11SendRequestEP12TrophyHandleP15TrophyNetClientPK7SceNpId+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18GetPrivacyLevelRpc12RecvResponseEP12TrophyHandlePj+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18SetPrivacyLevelRpcC1Ev+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18SetPrivacyLevelRpcD1Ev+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18SetPrivacyLevelRpc11SendRequestEP12TrophyHandleP15TrophyNetClientPK7SceNpIdj+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18SetPrivacyLevelRpc12RecvResponseEP12TrophyHandle+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f17AllocNextHandleIdEv+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f18AllocNextContextIdEv+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f20NpTrophyNetCheckInitEv+_ZN6fl_dlg44_GLOBAL__N__20_fl_trophy_client_cpp_1440ee2f16TrophyNetSessionC1Ev"
)
set_source_files_properties(${PSP2_SRC}/sys/internal/driver/src/marlin_hci/rsa_integer_remainder.c PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=MarlinShiftRightIntegerWords"
)

set_source_files_properties(${SETTINGS_ROOT}/psn_settings_plugin/psn_activation_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN17PsnActivationPageC1Ev"
)
set_source_files_properties(${SETTINGS_ROOT}/psn_settings_plugin/psn_avatar_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN13PsnAvatarPageC1Ev"
)
set_source_files_properties(${SETTINGS_ROOT}/psn_settings_plugin/psn_change_password_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN52_GLOBAL__N__28_psn_change_password_page_cpp_ad58489a21PsnChangePasswordPageC1Ev"
)
set_source_files_properties(${SETTINGS_ROOT}/psn_settings_plugin/psn_privacy_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN44_GLOBAL__N__20_psn_privacy_page_cpp_93e1e64f14PsnPrivacyPageC1Ev"
)
set_source_files_properties(${SETTINGS_ROOT}/psn_settings_plugin/psn_main_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN11PsnMainPageC1Ev"
)
set_source_files_properties(${SETTINGS_ROOT}/psn_settings_plugin/psn_panel_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN12PsnPanelPageC1Ev"
)
set_source_files_properties(${SETTINGS_ROOT}/psn_settings_plugin/psn_policies_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN45_GLOBAL__N__21_psn_policies_page_cpp_669318f815PsnPoliciesPageC1Ev"
)
set_source_files_properties(${SETTINGS_ROOT}/psn_settings_plugin/psn_subaccount_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN47_GLOBAL__N__23_psn_subaccount_page_cpp_88eb788817PsnSubaccountPageC1Ev+_ZN47_GLOBAL__N__23_psn_subaccount_page_cpp_88eb788817PsnSubaccountPage20addSubaccountElementEi"
)
set_source_files_properties(${SETTINGS_ROOT}/psn_settings_plugin/psn_twitter_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN14PsnTwitterPageC1Ev+_ZN20PsnTwitterDeletePageC1Ev+_ZN20PsnTwitterDeletePage12onDeleteDoneEv"
)
set_source_files_properties(${SETTINGS_ROOT}/psn_settings_plugin/psn_twitter_context.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN22TwitterSettingsContext14createInstanceEv+_ZN22TwitterSettingsContext19isTwitterRestrictedEv+_ZNK22TwitterSettingsContext13getNeedReloadEv+_ZN22TwitterSettingsContext13setNeedReloadEb"
)
set_source_files_properties(${SETTINGS_ROOT}/psn_settings_plugin/psn_policy_view_page.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN17PsnPolicyViewPage14fetchPolicyDocEPKc"
)
set_source_files_properties(${SETTINGS_ROOT}/psn_settings_plugin/psn_ui_util.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN39_GLOBAL__N__15_psn_ui_util_cpp_064a82a016PsnImageCacheObjD1Ev"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/photocam/utility/photo_export/server/mpo_parser.c PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=mpoFindSegmentInternal+mpoSelectSegmentInternal+mpoSelectIfdInternal+mpoSelectImageInternal"
)

target_link_options(vs0_app_NPXS10015_eboot PRIVATE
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
	-Wl,-u,aossCoreGetVersion
	-Wl,-u,rakurakuCoreGetVersion
	-Wl,-u,sceSfmt19937GenRand64
	-Wl,-u,sceSfmt19937FillArray32
	-Wl,-u,sceSfmt19937FillArray64
	-Wl,-u,_sceSfmt19937FillArrayCore
	-Wl,-u,sceSfmt19937InitByArray
	-Wl,-u,vshRtcSetCurrentNetworkTick
	-Wl,-u,_ZN6fl_dlg19TrophyNetCheckNpEnvEPb
	-Wl,-u,_Z28npTrophyIsValidNpEnvironmentPKc
	-Wl,-u,_ZN9telephony8settings26TelOperatorSearchResultGui21AddScanResultElementsEv
	-Wl,-u,_ZN3paf3mapINS_12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEEPN19ButtonAssignHandler10RemapEntryENS_4lessIS6_EENS4_IS9_EEEixERKS6_
	-Wl,-u,sceBase64Encoder
	-Wl,-u,_ZN9telephony17TelCarrierLockKeyC1Ev
	-Wl,-u,_ZNK9telephony13TelSmsMessage14GetDeliverTimeEv
)

include("${PSP2_SRC}/vsh/paf/cg/cg.cmake")
psp2_paf_cg(vs0_app_NPXS10015_eboot "${PSP2_SRC}/vsh/app/common/src/signin_ext/cg")
