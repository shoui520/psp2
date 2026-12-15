enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
)
set(TEL_SHELL_COMMON ${PSP2_SRC}/vsh/app/shell/src/telephony_plugin/src/common)
set(TEL_COMMON ${PSP2_SRC}/vsh/app/telephony/common)
set(INI_PROC ${PSP2_SRC}/vsh/app/common/src/ini_file_processor)

psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	tel_initial_check_plugin.cpp
	src/common/tel_init_job_queue.cpp
	src/common/tel_init_indicator_util.cpp
	src/gui/tel_init_gui_mediator.cpp
	src/gui/tel_init_gui_mediator_sm.cpp
	src/common/tel_init_ps_button_util.cpp
	src/gui/tel_init_gui_action.cpp
	src/gui/tel_init_gui_action_base.cpp
	src/gui/tel_init_pin_input_gui.cpp
	src/gui/tel_init_apn_select_gui.cpp
	src/gui/tel_init_dialog_callback_object.cpp
	src/gui/tel_init_gui_page_base.cpp
	${TEL_SHELL_COMMON}/src/tel_apn_info_list_util.cpp
	${TEL_SHELL_COMMON}/src/tel_ini_file_accessor.cpp
	${TEL_SHELL_COMMON}/src/tel_mcc_mnc.cpp
	${TEL_SHELL_COMMON}/src/tel_network_info.cpp
	${TEL_SHELL_COMMON}/src/tel_operator_apn_info.cpp
	${TEL_SHELL_COMMON}/src/tel_operator_profile.cpp
	${TEL_SHELL_COMMON}/src/tel_operator_profile_util.cpp
	${TEL_SHELL_COMMON}/src/tel_phone_number_util.cpp
	src/common/tel_registory_accessor.cpp
	${TEL_SHELL_COMMON}/src/tel_string_util.cpp
	${TEL_SHELL_COMMON}/src/tel_message_thread.cpp
	${TEL_SHELL_COMMON}/src/tel_thread.cpp
	${TEL_SHELL_COMMON}/src/tel_timer_manager.cpp
	src/common/tel_sms_message_helper.cpp
	${PSP2_SRC}/vsh/app/shell/shell_regmgr_error.cpp
	${INI_PROC}/exports.cpp
	${INI_PROC}/processor.cpp
	${INI_PROC}/file.cpp
	${INI_PROC}/memory.cpp
	${INI_PROC}/scanner.cpp
	${INI_PROC}/buffered_file.cpp
	${INI_PROC}/string.cpp
	${INI_PROC}/temp_file.cpp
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
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/layouts.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/error_dialog.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/common_gui_dialog.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/dialog.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/input_dialog.cpp
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog/msg_dialog_util.cpp
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${PSP2_SRC}/toolchains/libsnc/weak_calls.c
)

target_include_directories(${PSP2_TARGET} BEFORE PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
)
target_include_directories(${PSP2_TARGET} PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${PSP2_SRC}/vsh/app/shell"
	"${TEL_SHELL_COMMON}"
	"${TEL_COMMON}/include"
	"${INI_PROC}"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/sys/internal/usermode/src"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/vsh/cdlg/src/msg_dialog"
)
target_compile_definitions(${PSP2_TARGET} PRIVATE PSP2_STRIP_UNUSED TEL_RESULT_OUT_OF_LINE)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym,ScePafStdc__Znwj=_Znwj
	-Wl,--defsym,ScePafStdc__ZdlPv=_ZdlPv
	-Wl,--undefined=screenShotForwardOff
	-Wl,--undefined=screenShotForwardOn
)

set_source_files_properties(${INI_PROC}/exports.cpp
	PROPERTIES COMPILE_DEFINITIONS INI_FILE_PROCESSOR_STATIC
	COMPILE_OPTIONS -Xautoinlinesize=0)
set_source_files_properties(${INI_PROC}/file.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=20)
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/weak_calls.c
	PROPERTIES COMPILE_DEFINITIONS SNC_WEAK_CALLS_ON)
set_source_files_properties(${TEL_SHELL_COMMON}/src/tel_phone_number_util.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/error_dialog.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i64ops.c
	PROPERTIES COMPILE_OPTIONS -Xssp=all)
