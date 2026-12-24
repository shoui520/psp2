enable_language(CXX)
# SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx),
# built by Sony with SNC 3.57 in C++: Session Invitation dialog implementation plugin.
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/cdlg/src/common_gui_dialog/exports.yml
	vsh/cdlg/src/cdlg_main/exports.yml
)

psp2_module(vs0_sys_external_libcdlg_invitation_impl KIND user COMPILER snc SOURCES
	invitation_dialog_impl.cpp
	si_app.cpp
	si_event.cpp
	si_network.cpp
	si_page_base.cpp
	si_page_address_list.cpp
	si_page_online_id.cpp
	si_page_error.cpp
	si_page_list.cpp
	si_page_get.cpp
	si_page_detail.cpp
	si_page_send.cpp
	si_page_mgr.cpp
	si_page_member_list.cpp
	si_popup_page_base.cpp
	si_item_entry.cpp
	si_service_client.cpp
	si_task_fetch_index_icon.cpp
	si_task_fetch_detail.cpp
	si_task_fetch_session_image.cpp
	si_task_fetch_session_info.cpp
	si_task.cpp
	si_task_send_invitation.cpp
	si_task_fetch_list.cpp
	si_task_init_service.cpp
	si_task_update_flag.cpp
	si_error_dialog_ctrl.cpp
	si_msg_dialog_ctrl.cpp
	si_dialog_mgr.cpp
	si_user_item.cpp
	si_data_mgr.cpp
	si_util.cpp
	si_dialog_event.cpp
	si_req_mgr.cpp
	si_task_base.cpp
	si_dialog_ctrl_base.cpp
	${PSP2_SRC}/vsh/app/shell/src/activity_drawobj/activity_drawobj.cpp
	${PSP2_SRC}/vsh/app/shell/src/activity_drawobj/activity_shader.cpp
	${PSP2_SRC}/vsh/app/shell/src/activity_drawobj/cg/programs.S
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog/msg_dialog_util.cpp
	${PSP2_SRC}/vsh/app/common/src/np/np_community/np_community.c
	${PSP2_SRC}/vsh/app/common/src/np/np_community/np_community_profile.c
	${PSP2_SRC}/vsh/app/shell/popup_list.cpp
	si_module_crt.c
	si_core.cpp
	si_core_base.cpp
	si_request.cpp
	si_core_data.cpp
	si_core_util.cpp
	${PSP2_SRC}/vsh/cdlg/src/psn_mail_dialog/src/msg_api/msg_api_sync.cpp
	${PSP2_SRC}/vsh/cdlg/src/psn_mail_dialog/src/msg_api/msg_api_util.cpp
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
)

target_include_directories(vs0_sys_external_libcdlg_invitation_impl PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/app/shell"
	"${PSP2_SRC}/vsh/app/shell/src/activity_drawobj"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/app/common/src/np/np_community"
	"${PSP2_SRC}/vsh/cdlg/src/msg_dialog"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/sys/internal/include"
)

target_compile_definitions(vs0_sys_external_libcdlg_invitation_impl PRIVATE
	PSP2_STRIP_UNUSED
	SI_CORE_PLUGIN
	POPUP_LIST_NO_CALLBACK_BASE
)
set_source_files_properties(
	si_event.cpp si_network.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_LIST_NOINLINE_CLEAR;PAF_LIST_NOINLINE_POP_FRONT"
)
set_source_files_properties(
	si_task.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_LIST_NOINLINE_CLEAR"
)
target_link_options(vs0_sys_external_libcdlg_invitation_impl PRIVATE -Wl,--gc-sections)

set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/activity_drawobj/activity_drawobj.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_GRAPHICS_DRAWOBJ_EFFECT_PATH_H"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/activity_drawobj/activity_shader.cpp
	PROPERTIES COMPILE_DEFINITIONS "ACTIVITY_SHADER_CDLG;ACTIVITY_SHADER_DIRECT_SPEC;ACTIVITY_SHADER_OUTLINE_CDLG_PTRS"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/popup_list.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0"
	COMPILE_DEFINITIONS "POPUP_LIST_CDLG_HASHES;POPUP_LIST_INLINE_COL_DTOR;PAF_HANDLER_NOINLINE_CB;PAF_IDPARAM_NOINLINE_DEFAULT"
)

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

include("${PSP2_SRC}/vsh/paf/cg/cg.cmake")
psp2_paf_cg(vs0_sys_external_libcdlg_invitation_impl "${PSP2_SRC}/vsh/app/shell/src/activity_drawobj/cg")

set_property(SOURCE si_core.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN7si_core13SceSiCoreImpl11OnPushEventEiiPKcPKNS_12PushUserInfoES5_S2_S2_j)
set_property(SOURCE si_core_util.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN7si_core17ParsePlatformNameEPKcj)
