enable_language(CXX)
# SceNpMessageDlgImplPlugin (vs0:sys/external/np_message_dialog_impl.suprx):
# NP Message Dialog implementation plugin, built by Sony with SNC in C++:
# proxy UI pages + shared msg_api backend + popup_list + msg_dialog_util +
# NP community helper + HMAC-SHA1 + ActivityDrawObj.

set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	sys/internal/usermode/src/common_gui_dialog/exports.yml
	vsh/app/common/src/sqlite/exports.yml
	vsh/lowlayer/src/ipmi_nongame/exports.yml
	vsh/cdlg/src/cdlg_main/exports.yml
)

psp2_module(vs0_sys_external_np_message_dialog_impl KIND user COMPILER snc SOURCES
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
	psm_items.cpp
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
	../msg_api/msg_api_util.cpp
	${PSP2_SRC}/vsh/app/common/src/activity_panel/activity_panel.cpp
	${PSP2_SRC}/vsh/app/common/src/activity_panel/cg/programs.S
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64shr.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr1.c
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

target_link_options(vs0_sys_external_np_message_dialog_impl PRIVATE -Wl,--gc-sections)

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
psp2_paf_cg(vs0_sys_external_np_message_dialog_impl "${PSP2_SRC}/vsh/app/common/src/activity_panel/cg")
