enable_language(CXX)
# SceStoreCheckoutPlugin (vs0:sys/external/store_checkout_plugin.suprx), built by Sony
# with SNC 3.57 in C++: PlayStation Store checkout / download / voucher / wallet plugin.
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
	sys/internal/usermode/src/libnet/exports.yml
)

psp2_module(vs0_sys_external_store_checkout_plugin KIND user COMPILER snc SOURCES
	store_checkout_plugin.cpp
	checkout_data.cpp
	checkout_manager.cpp
	checkout_string.cpp
	checkout_util.cpp
	checkout_url.cpp
	checkout_psm.cpp
	checkout_telephony.cpp
	checkout_xml.cpp
	checkout_http.cpp
	checkout_psm_xml.cpp
	checkout_commerce.cpp
	checkout_drm.cpp
	checkout_event_job.cpp
	checkout_image_loader.cpp
	checkout_job_manager.cpp
	checkout_psm_metadata.cpp
	checkout_store_xml.cpp
	checkout_ftt_license.cpp
	checkout_paf_http.cpp
	checkout_analytics.cpp
	checkout_drm_form.cpp
	checkout_bgdl.cpp
	checkout_page_base.cpp
	checkout_page_controller.cpp
	checkout_confirm_dialog_base.cpp
	checkout_page_cart.cpp
	checkout_page_wallet.cpp
	checkout_page_download.cpp
	checkout_page_subpages.cpp
	checkout_page_confirm_dialogs.cpp
	checkout_page_payment_info.cpp
	checkout_page_header.cpp
	checkout_fb_inner.cpp
	checkout_livearea_param.cpp
	checkout_page_misc.cpp
	# Embedded Facebook dialog (libcdlg_np_sns_fb)
	${PSP2_SRC}/vsh/cdlg/src/np_sns_fb_dialog/fb_dialog_mutex.cpp
	${PSP2_SRC}/vsh/cdlg/src/np_sns_fb_dialog/fb_dialog_job_base.cpp
	${PSP2_SRC}/vsh/cdlg/src/np_sns_fb_dialog/fb_dialog_job.cpp
	${PSP2_SRC}/vsh/cdlg/src/np_sns_fb_dialog/fb_dialog_view_mgr.cpp
	${PSP2_SRC}/vsh/cdlg/src/np_sns_fb_dialog/fb_dialog_base.cpp
	${PSP2_SRC}/vsh/cdlg/src/np_sns_fb_dialog/fb_dialog_controller_base.cpp
	${PSP2_SRC}/vsh/cdlg/src/np_sns_fb_dialog/fb_dialog_controller.cpp
	${PSP2_SRC}/vsh/cdlg/src/np_sns_fb_dialog/fb_dialog_input_base.cpp
	${PSP2_SRC}/vsh/cdlg/src/np_sns_fb_dialog/fb_dialog_views.cpp
	# Embedded NetCheck sign-in & system update check (libcdlg_netcheck)
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_plugin.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_ctrl.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_ui.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_jobs.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_sysupchk_plugin.cpp
	# Embedded Sign-in Extension (signin_ext)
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
	# Embedded NP Activity Net
	${PSP2_SRC}/vsh/app/common/src/np/activity/np_activity.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/abstract_context_manager.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/common/activity_lock_manager.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/common/activity_simple_lock.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/common/activity_mutex.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/common/activity_object.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/common/activity_memory.cpp
	${PSP2_SRC}/vsh/app/common/src/np/activity/common/activity_debug.cpp
	# Embedded NP Friend Privacy Level
	${PSP2_SRC}/vsh/app/common/src/np/np_friend_privacylevel/privacy_level.c
	${PSP2_SRC}/vsh/app/common/src/np/np_friend_privacylevel/status_client.c
	# Embedded CommonGuiDialog, PopupList & FurlStack
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/layouts.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/error_dialog.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/common_gui_dialog.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/dialog.cpp
	${PSP2_SRC}/vsh/app/shell/shell_regmgr_error.cpp
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog/msg_dialog_util.cpp
	${PSP2_SRC}/vsh/app/shell/popup_list.cpp
	${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/furl_stack.cpp
	# Embedded Launch White List (CEX)
	${PSP2_SRC}/vsh/app/game/game_plugin/white_list.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/white_list_util.cpp
	# Embedded NP Utility, NP Community & NP SNS Facebook client
	${PSP2_SRC}/vsh/app/common/src/np/np_utility/xml.c
	${PSP2_SRC}/vsh/app/common/src/np/np_utility/client.c
	${PSP2_SRC}/vsh/app/common/src/np/np_utility/memory.c
	${PSP2_SRC}/vsh/app/common/src/np/np_utility/request.c
	${PSP2_SRC}/vsh/app/common/src/np/np_utility/title.c
	${PSP2_SRC}/vsh/app/common/src/np/np_utility/trans.c
	${PSP2_SRC}/vsh/app/common/src/np/np_utility/util.c
	${PSP2_SRC}/vsh/app/common/src/np/np_community/np_community.c
	${PSP2_SRC}/vsh/app/common/src/np/np_community/np_community_profile.c
	checkout_np_heap.c
	${PSP2_SRC}/vsh/app/common/src/np/np_sns_facebook/np_sns_facebook.c
	# Embedded crypto & SNC runtime
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha256.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/sdk/target/src/sha256/libsha256.c
	${PSP2_SRC}/sys/sdk/target/src/sha256/sha256.S
	${PSP2_SRC}/sys/sdk/target/src/base64/base64.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceNpDrm_stub/npdrm_act_stub.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceSblSsUpdateMgr_stub/update_mgr_stub.c
	${PSP2_SRC}/vsh/app/shell/vshbridge_wrappers.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
)

target_include_directories(vs0_sys_external_store_checkout_plugin PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/sys/internal/usermode/src"
	"${PSP2_SRC}/vsh/cdlg/src/np_sns_fb_dialog"
	"${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog"
	"${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog"
	"${PSP2_SRC}/vsh/cdlg/src/msg_dialog"
	"${PSP2_SRC}/vsh/cdlg/src/savedata_dialog"
	"${PSP2_SRC}/vsh/app/common/src/signin_ext"
	"${PSP2_SRC}/vsh/app/common/src/np/activity/common"
	"${PSP2_SRC}/vsh/app/common/src/np/np_utility"
	"${PSP2_SRC}/vsh/app/common/src/np/np_sns_facebook"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/app/shell"
	"${PSP2_SRC}/vsh/app/shell/src"
	"${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin"
	"${PSP2_SRC}/vsh/app/game/game_plugin"
	"${PSP2_SRC}/vsh/lowlayer/src"
)

target_compile_definitions(vs0_sys_external_store_checkout_plugin PRIVATE
	PSP2_STRIP_UNUSED
	SIGNIN_EXT_NO_FORMAT_MESSAGE
	PAF_EVENTCB_INLINE_CTOR
	NP_XML_VALUE_SIZE=1025
)

target_link_options(vs0_sys_external_store_checkout_plugin PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=_Z15shellFormatTextPKwS0_S0_S0_S0_S0_S0_S0_S0_S0_S0_S0_=_Z15MsgDialogFormatPKwS0_S0_S0_S0_S0_S0_S0_S0_S0_S0_S0_
	-Wl,--defsym=_Z22SigninExtFormatMessagePKwS0_S0_S0_S0_S0_S0_S0_S0_S0_S0_S0_=_Z15MsgDialogFormatPKwS0_S0_S0_S0_S0_S0_S0_S0_S0_S0_S0_
	-Wl,--defsym=SceIpmi_1372C7B7=_ZN11BlockingIpc6Client9getClientEv
	-Wl,--defsym=SceIpmi_296D44D4=_ZN11BlockingIpc6Client13getBufferSizeEPKNS0_6ConfigE
	-Wl,--defsym=SceIpmi_7C002FEC=_ZN11BlockingIpc6Client16beginBlockingIpcEiPNS0_6HandleE
	-Wl,--defsym=SceIpmi_7E079E19=_ZN11BlockingIpc6Client15waitBlockingIpcEPKNS0_6HandleEPj
	-Wl,--defsym=sceClibMemcpy=sceClibMemcpy_safe
	-Wl,--undefined=_ZN22CheckoutJobManagerBaseC1EP15CheckoutManager
	-Wl,--undefined=sceSblUsVerifyPup
	-Wl,--defsym=_ZN3paf6vectorIjNS_9allocatorIjEEED1Ev=_ZN3paf6vectorIP16CheckoutCartItemNS_9allocatorIS2_EEED1Ev
)

set_source_files_properties(
	${PSP2_SRC}/vsh/cdlg/src/np_sns_fb_dialog/fb_dialog_base.cpp
	${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/furl_stack.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=28"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_plugin.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_ctrl.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_ui.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_jobs.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_sysupchk_plugin.cpp
	checkout_analytics.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_app.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/list_edge.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/plane_shadow.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_model.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_http.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_job_queue.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/list_edge_obj.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_eula.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_ui.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0;-Xnoinline=_ZN3paf6vectorI12CountryEntryNS_9allocatorIS1_EEE9push_backERKS1_"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_ui.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_IDPARAM_INLINE_CSTR_HASH"
)
set_source_files_properties(
	checkout_page_misc.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_signin_plugin.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_VECTOR_INLINE_DTOR"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/signin_ext/list_edge_shader.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=40"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_commerce.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=15"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_image_manager.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=25"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_reg.cpp
	checkout_page_download.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=10"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/popup_list.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0"
	COMPILE_DEFINITIONS "POPUP_LIST_CDLG_HASHES;POPUP_LIST_INLINE_COL_DTOR;POPUP_LIST_USE_PAF_SHOW_HELD;PAF_IDPARAM_NOINLINE_DEFAULT;PAF_HANDLER_NOINLINE_INTERVAL;PAF_WIDGET_NOINLINE_HIDE;PAF_STRING_NOINLINE_DTOR"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/sdk/target/src/sha256/libsha256.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	${PSP2_SRC}/vsh/app/shell/vshbridge_wrappers.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha256.c
	${PSP2_SRC}/sys/sdk/target/src/base64/base64.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceNpDrm_stub/npdrm_act_stub.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/lib/libSceSblSsUpdateMgr_stub/update_mgr_stub.c
	PROPERTIES COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;UPDATE_MGR_STUB_VSH;UPDATE_MGR_STUB_ALL_CALLS"
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/np/np_friend_privacylevel/privacy_level.c
	${PSP2_SRC}/vsh/app/common/src/np/np_friend_privacylevel/status_client.c
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/np/np_sns_facebook/np_sns_facebook.c
	PROPERTIES COMPILE_DEFINITIONS NP_SNS_FACEBOOK_EMBEDDED
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sha256/sha256.S
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
)

include("${PSP2_SRC}/vsh/paf/cg/cg.cmake")
psp2_paf_cg(vs0_sys_external_store_checkout_plugin "${PSP2_SRC}/vsh/app/common/src/signin_ext/cg")
