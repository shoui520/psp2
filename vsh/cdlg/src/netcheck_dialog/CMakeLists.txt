enable_language(CXX)
# SceNetCheckDialogPlugin (vs0:sys/external/libcdlg_netcheck.suprx), built by Sony
# with SNC 3.57 in C++: network connectivity, Adhoc, PS3 connect, PSN sign-in,
# parental control age restriction, game patch check, and system update check.
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/cdlg/src/common_gui_dialog/exports.yml
	vsh/cdlg/src/cdlg_main/exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
	sys/internal/usermode/src/libnet/exports.yml
	vsh/app/common/src/bXCe/exports.yml
)

psp2_module(vs0_sys_external_libcdlg_netcheck KIND user COMPILER snc SOURCES
	netcheck_dialog_plugin.cpp
	nc_dialog_ctrl.cpp
	nc_gui_util.cpp
	nc_imps_nchk.cpp
	nc_mode_runner.cpp
	nc_managers.cpp
	nc_mode_adhoc.cpp
	nc_mode_error.cpp
	nc_mode_ps3.cpp
	nc_mode_psn.cpp
	nc_mode_psn_online.cpp
	nc_mode_base.cpp
	nc_subplugin_launcher.cpp
	nc_signin_plugin.cpp
	nc_signin_ctrl.cpp
	nc_signin_ui.cpp
	nc_signin_jobs.cpp
	nc_sysupchk_plugin.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/patch_chk_plugin.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/patch_chk_util.cpp
	patch_chk_controller.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/patch_chk_runner.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/patch_chk_job_queue.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/patch_chk_ui.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/patch_chk_sysupchk.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/patch_chk_changeinfo.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/patch_chk_changeinfo_lsdb_keys.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/patch_chk_jobs.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/game_update.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/bgdl_patch_client.cpp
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
	${PSP2_SRC}/vsh/app/shell/popup_list.cpp
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha256.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/sha256/libsha256.c
	${PSP2_SRC}/sys/sdk/target/src/sha256/sha256.S
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
)

target_include_directories(vs0_sys_external_libcdlg_netcheck PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/sys/internal/usermode/src"
	"${PSP2_SRC}/vsh/app/common/src/signin_ext"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/vsh/app/shell"
	"${PSP2_SRC}/vsh/app/shell/src"
	"${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin"
	"${PSP2_SRC}/vsh/lowlayer/src"
)

target_compile_definitions(vs0_sys_external_libcdlg_netcheck PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_sys_external_libcdlg_netcheck PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=_Z15shellFormatTextPKwS0_S0_S0_S0_S0_S0_S0_S0_S0_S0_S0_=_Z22SigninExtFormatMessagePKwS0_S0_S0_S0_S0_S0_S0_S0_S0_S0_S0_
)

set_source_files_properties(
	netcheck_dialog_plugin.cpp
	nc_dialog_ctrl.cpp
	nc_gui_util.cpp
	nc_imps_nchk.cpp
	nc_mode_runner.cpp
	nc_managers.cpp
	nc_mode_adhoc.cpp
	nc_mode_error.cpp
	nc_mode_ps3.cpp
	nc_mode_psn.cpp
	nc_mode_psn_online.cpp
	nc_mode_base.cpp
	nc_subplugin_launcher.cpp
	nc_signin_plugin.cpp
	nc_signin_ctrl.cpp
	nc_signin_ui.cpp
	nc_signin_jobs.cpp
	nc_sysupchk_plugin.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/patch_chk_sysupchk.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_app.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/list_edge.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/plane_shadow.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_model.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_http.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_job_queue.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/list_edge_obj.cpp
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_eula.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/bgdl_patch_client.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/game_update.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/patch_chk_changeinfo.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/signin_ext/signin_ext_ui.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0;-Xnoinline=_ZN3paf6vectorI12CountryEntryNS_9allocatorIS1_EEE9push_backERKS1_"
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
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=10"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/popup_list.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0"
	COMPILE_DEFINITIONS "POPUP_LIST_CDLG_HASHES;POPUP_LIST_INLINE_COL_DTOR;PAF_IDPARAM_NOINLINE_DEFAULT;PAF_HANDLER_NOINLINE_INTERVAL;PAF_WIDGET_NOINLINE_HIDE;PAF_STRING_NOINLINE_DTOR"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/patch_chk_plugin.cpp
	patch_chk_controller.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/patch_chk_runner.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/patch_chk_ui.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/patch_chk_jobs.cpp
	PROPERTIES COMPILE_DEFINITIONS "PATCH_CHK_NETCHECK_OUTLINE"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/patch_chk_changeinfo.cpp
	PROPERTIES COMPILE_DEFINITIONS "PATCH_CHK_CHANGEINFO_INLINE_VEC_DTOR;PATCH_CHK_NETCHECK_OUTLINE"
)
set_source_files_properties(
	nc_signin_plugin.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/bgdl_patch_client.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/patch_chk_util.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_VECTOR_INLINE_DTOR"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/sha256/libsha256.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha256.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sha256/sha256.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
)
# (shell_text_util merged with signin_ext_eula)

include("${PSP2_SRC}/vsh/paf/cg/cg.cmake")
psp2_paf_cg(vs0_sys_external_libcdlg_netcheck "${PSP2_SRC}/vsh/app/common/src/signin_ext/cg")
