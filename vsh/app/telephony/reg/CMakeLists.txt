enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/paf/web_map_view/exports.yml
)
set(TEL_SHELL_COMMON ${PSP2_SRC}/vsh/app/shell/src/telephony_plugin/src/common)
set(TEL_COMMON ${PSP2_SRC}/vsh/app/telephony/common)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	src/tel_reg_plugin/tel_reg_plugin.cpp
	src/tel_reg_plugin/gui/tel_reg_gui_mediator.cpp
	src/tel_reg_plugin/gui/tel_reg_gui_mediator_sm.cpp
	src/tel_reg_plugin/gui/tel_reg_gui_page_base.cpp
	src/tel_reg_plugin/gui/tel_reg_gui_page_transition.cpp
	src/tel_reg_plugin/gui/tel_reg_gui_util.cpp
	src/tel_reg_plugin/gui/tel_reg_gui_factory.cpp
	src/tel_reg_plugin/gui/tel_reg_gui_action.cpp
	src/tel_reg_plugin/gui/tel_reg_gui_action_3g.cpp
	src/tel_reg_plugin/gui/tel_reg_gui_action_jp.cpp
	src/tel_reg_plugin/gui/tel_reg_gui_action_us.cpp
	src/tel_reg_plugin/gui/tel_reg_gui_action_default.cpp
	src/tel_reg_plugin/gui/tel_reg_gui_action_init_3g.cpp
	src/tel_reg_plugin/gui/tel_reg_gui_action_init_base.cpp
	src/tel_reg_plugin/gui/tel_reg_gui_action_init_jp.cpp
	src/tel_reg_plugin/gui/tel_reg_gui_action_init_default.cpp
	src/tel_reg_plugin/gui/tel_reg_pin_input_gui.cpp
	src/tel_reg_plugin/gui/tel_reg_dialog_callback_object.cpp
	src/tel_reg_plugin/common/tel_reg_job_queue.cpp
	src/tel_reg_plugin/gui/tel_reg_3g_start_gui.cpp
	src/tel_reg_plugin/gui/tel_reg_no_sim_error_gui.cpp
	src/tel_reg_plugin/gui/tel_reg_start_up_gui.cpp
	src/tel_reg_plugin/gui/tel_reg_start_up_gui_init_att.cpp
	src/tel_reg_plugin/gui/tel_reg_start_up_gui_init_dcm.cpp
	src/tel_reg_plugin/gui/tel_reg_start_up_gui_for_open_sim.cpp
	src/tel_reg_plugin/gui/tel_reg_start_up_gui_us.cpp
	src/tel_reg_plugin/gui/tel_reg_message_gui.cpp
	src/tel_reg_plugin/gui/tel_reg_message_gui_initial_setup.cpp
	src/tel_reg_plugin/gui/tel_reg_web_gui.cpp
	src/tel_reg_plugin/gui/tel_reg_web_gui_3g.cpp
	src/tel_reg_plugin/gui/tel_reg_web_gui_for_init.cpp
	src/tel_reg_plugin/gui/tel_reg_web_gui_for_init_3g.cpp
	src/tel_reg_plugin/gui/tel_reg_web_gui_us.cpp
	${TEL_SHELL_COMMON}/src/tel_mcc_mnc.cpp
	${TEL_SHELL_COMMON}/src/tel_operator_apn_info.cpp
	${TEL_SHELL_COMMON}/src/tel_apn_info_list_util.cpp
	${TEL_SHELL_COMMON}/src/tel_operator_profile.cpp
	${TEL_SHELL_COMMON}/src/tel_operator_profile_util.cpp
	${TEL_SHELL_COMMON}/src/tel_network_info.cpp
	${TEL_SHELL_COMMON}/src/tel_phone_number_util.cpp
	${TEL_SHELL_COMMON}/src/tel_string_util.cpp
	${TEL_SHELL_COMMON}/src/tel_message_thread.cpp
	${TEL_SHELL_COMMON}/src/tel_thread.cpp
	${TEL_SHELL_COMMON}/src/tel_timer_manager.cpp
	${TEL_SHELL_COMMON}/src/tel_trace.cpp
	${TEL_COMMON}/src/tel_event_cond.cpp
	${TEL_COMMON}/src/tel_net_ctrl_adapter.cpp
	${TEL_COMMON}/src/tel_pin_puk_auth.cpp
	${TEL_COMMON}/src/tel_power_tick_timer.cpp
	${TEL_COMMON}/src/tel_sync_object.cpp
	${TEL_COMMON}/src/tel_shell_service_client_wrapper_factory.cpp
	${TEL_COMMON}/src/tel_shell_service_client_wrapper.cpp
	${TEL_COMMON}/src/tel_common_logic_action.cpp
	${TEL_COMMON}/src/tel_common_logic_job_item.cpp
	${TEL_COMMON}/src/tel_common_logic_mediator.cpp
	${TEL_COMMON}/src/tel_common_logic_mediator_sm.cpp
	${TEL_COMMON}/src/tel_main_thread_dispatcher.cpp
	${TEL_COMMON}/src/telephony_internal.cpp
	${TEL_SHELL_COMMON}/src/sms/tel_sms_message_helper.cpp
	# common_gui_dialog + msg_dialog_util, linked in statically
	${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog/layouts.cpp
	${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog/error_dialog.cpp
	${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog/common_gui_dialog.cpp
	${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog/dialog.cpp
	${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog/input_dialog.cpp
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog/msg_dialog_util.cpp
)
target_include_directories(${PSP2_TARGET} BEFORE PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
)
target_include_directories(${PSP2_TARGET} PRIVATE
	"${PSP2_SRC}/vsh/app/shell"
	"${TEL_SHELL_COMMON}"
	"${TEL_COMMON}/include"
	"${CMAKE_CURRENT_SOURCE_DIR}/src/tel_reg_plugin"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/sys/internal/usermode/src"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/vsh/cdlg/src/msg_dialog"
)
target_compile_definitions(${PSP2_TARGET} PRIVATE PSP2_STRIP_UNUSED TEL_RESULT_OUT_OF_LINE)
target_link_options(${PSP2_TARGET} PRIVATE -Wl,--gc-sections)

# common_gui_dialog + msg_dialog_util (built by Sony with SNC default autoinlinesize=40)
set_source_files_properties(
	${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog/layouts.cpp
	${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog/common_gui_dialog.cpp
	${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog/dialog.cpp
	${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog/input_dialog.cpp
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog/msg_dialog_util.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=40)

# SNC's inlining budget: TelPhoneNumber::ValidateDigits (0x81028FB4) stays out of line in IsValid,
# the destructors still go into the deleting ones
set_source_files_properties(${TEL_SHELL_COMMON}/src/tel_phone_number_util.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)

# error_dialog with a smaller inlining budget: the ErrorDialogParam copy goes into
# SceCommonGuiDialog_20B141F1 (0x8102AEF4) as in Sony's, and nothing unused stays out of line
set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog/error_dialog.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)

# the transition takes the arl definitions only through the panel's header, so it has no copy
# of arl's tile size (Sony's __sti 0x810042CA builds only the effect paths)
set_source_files_properties(src/tel_reg_plugin/gui/tel_reg_gui_page_transition.cpp
	PROPERTIES COMPILE_DEFINITIONS PAF_ARL_NO_TILE_SIZE)
