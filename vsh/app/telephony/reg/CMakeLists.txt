enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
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
	src/tel_reg_plugin/common/tel_reg_job_queue.cpp
	${TEL_SHELL_COMMON}/src/tel_mcc_mnc.cpp
	${TEL_SHELL_COMMON}/src/tel_operator_apn_info.cpp
	${TEL_SHELL_COMMON}/src/tel_apn_info_list_util.cpp
	${TEL_SHELL_COMMON}/src/tel_operator_profile.cpp
	${TEL_SHELL_COMMON}/src/tel_operator_profile_util.cpp
	${TEL_SHELL_COMMON}/src/tel_network_info.cpp
	${TEL_SHELL_COMMON}/src/tel_string_util.cpp
	${TEL_SHELL_COMMON}/src/tel_message_thread.cpp
	${TEL_SHELL_COMMON}/src/tel_thread.cpp
	${TEL_SHELL_COMMON}/src/tel_timer_manager.cpp
	${TEL_SHELL_COMMON}/src/tel_trace.cpp
	${TEL_COMMON}/src/tel_event_cond.cpp
	${TEL_COMMON}/src/tel_net_ctrl_adapter.cpp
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
)
target_compile_definitions(${PSP2_TARGET} PRIVATE PSP2_STRIP_UNUSED TEL_RESULT_OUT_OF_LINE)
target_link_options(${PSP2_TARGET} PRIVATE -Wl,--gc-sections)
