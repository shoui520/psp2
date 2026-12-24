enable_language(CXX)
# SceNpMessageDlgImplPlugin (vs0:sys/external/np_message_dialog_impl.suprx):
# NP Message Dialog implementation plugin, built by Sony with SNC in C++:
# proxy UI pages + shared msg_api backend + popup_list + msg_dialog_util +
# NP community helper + HMAC-SHA1 + ActivityDrawObj.

set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/cdlg/src/common_gui_dialog/exports.yml
	vsh/app/common/src/sqlite/exports.yml
	vsh/lowlayer/src/ipmi_nongame/exports.yml
	vsh/cdlg/src/cdlg_main/exports.yml
)

psp2_module(vs0_sys_external_np_message_dialog_impl KIND user COMPILER snc SOURCES
	psm_plugin_exports.cpp
	psm_mailer_proxy.cpp
	psm_util.cpp
	psm_event.cpp
	psm_network.cpp
	psm_page_address_list.cpp
	psm_page_online_id.cpp
	psm_page_error.cpp
	psm_page_detail.cpp
	psm_page_list.cpp
	psm_page_send.cpp
	psm_page_get.cpp
	psm_page_mgr.cpp
	psm_dialog_mgr.cpp
	psm_dialog_ctrl_base.cpp
	psm_error_dialog_ctrl.cpp
	psm_msg_dialog_ctrl.cpp
	psm_items.cpp
	psm_conflict_guard.cpp
	psm_user_item.cpp
	psm_message_item.cpp
	psm_page_base.cpp
	psm_task.cpp
	psm_module_crt.c
	${PSP2_SRC}/vsh/app/shell/popup_list.cpp
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog/msg_dialog_util.cpp
	${PSP2_SRC}/vsh/app/common/src/np/np_community/np_community.c
	${PSP2_SRC}/vsh/app/common/src/np/np_community/np_community_profile.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	../msg_api/msg_api_session.cpp
	../msg_api/msg_api_sync.cpp
	../msg_api/msg_api_db.cpp
	../msg_api/msg_api_core.cpp
	../msg_api/msg_api_ipmi.cpp
	../msg_api/msg_api_workers.cpp
	../msg_api/msg_api_worker_base.cpp
	../msg_api/msg_api_util.cpp
	${PSP2_SRC}/vsh/app/common/src/activity_panel/activity_panel.cpp
	${PSP2_SRC}/vsh/app/common/src/activity_panel/cg/programs.S
	${PSP2_SRC}/toolchains/libsnc/i64shr.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
)

target_include_directories(vs0_sys_external_np_message_dialog_impl PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${CMAKE_CURRENT_SOURCE_DIR}/../msg_api"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/app/shell"
	"${PSP2_SRC}/vsh/app/common/src/activity_panel"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/cdlg/src/msg_dialog"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/sys/internal/include"
)

target_compile_definitions(vs0_sys_external_np_message_dialog_impl PRIVATE
	PSP2_STRIP_UNUSED
	PSM_PROXY_BUILD
)

target_link_options(vs0_sys_external_np_message_dialog_impl PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=_ZN28ShellPopupListSelectCallbackD1Ev
	-Wl,--undefined=_ZN28ShellPopupListSelectCallbackD0Ev
)

# Per-TU out-of-line helper scoping matching Sony's inline-budget spillover TUs
set_source_files_properties(psm_event.cpp PROPERTIES
	COMPILE_DEFINITIONS PSM_EVENT_NOINLINE)
set_source_files_properties(psm_page_error.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_WSTRING_NOINLINE_OPS;PSM_PAGE_ERROR_NOINLINE")
set_source_files_properties(psm_page_address_list.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_WIDGET_NOINLINE_SHOW;PSM_PAGE_ADDR_NOINLINE")
set_source_files_properties(psm_page_online_id.cpp PROPERTIES
	COMPILE_DEFINITIONS PSM_PAGE_ONLINE_ID_NOINLINE)
set_source_files_properties(psm_page_detail.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_WIDGET_NOINLINE_GETCOLOR;PAF_WIDGET_NOINLINE_HIDE;PAF_STRING_NOINLINE_DTOR;PAF_WSTRING_NOINLINE_DEFAULT;PAF_TIMER_NOINLINE_CTOR;PSM_PAGE_DETAIL_NOINLINE")
set_source_files_properties(psm_page_list.cpp PROPERTIES
	COMPILE_DEFINITIONS PSM_PAGE_LIST_NOINLINE)
set_source_files_properties(psm_page_send.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_WIDGET_NOINLINE_SETNAME;PAF_ADJUSTPARAM_NOINLINE_COPY;PAF_TEXTBOX_NOINLINE_IMEPARAM;PAF_WSTRING_NOINLINE_SWAP;PAF_V4_NOINLINE_SETX;PSM_PAGE_SEND_NOINLINE"
	COMPILE_OPTIONS -Xinlinemaxsize=2200)
set_source_files_properties(psm_page_get.cpp PROPERTIES
	COMPILE_DEFINITIONS PSM_PAGE_GET_NOINLINE)
set_source_files_properties(psm_task.cpp PROPERTIES
	COMPILE_DEFINITIONS PSM_TASK_NOINLINE)

# The SDK's libSceHmac and libSceSha1, which Sony built with GCC and without stack guards
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector")
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections")
set_source_files_properties(${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)

set_source_files_properties(${PSP2_SRC}/vsh/app/shell/popup_list.cpp PROPERTIES
	COMPILE_DEFINITIONS "POPUP_LIST_CDLG_HASHES;POPUP_LIST_INLINE_COL_DTOR;POPUP_LIST_NO_FOCUS_SHAPE_PUSH_BACK;PAF_HANDLER_NOINLINE_CB;PAF_IDPARAM_NOINLINE_DEFAULT"
	COMPILE_OPTIONS "-Xautoinlinesize=0")
set_source_files_properties(${PSP2_SRC}/vsh/app/common/src/activity_panel/activity_panel.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_SURFACE_NOINLINE_TEXTURIZE;PAF_V4_NOINLINE_SETX")

include("${PSP2_SRC}/vsh/paf/cg/cg.cmake")
psp2_paf_cg(vs0_sys_external_np_message_dialog_impl "${PSP2_SRC}/vsh/app/common/src/activity_panel/cg")
