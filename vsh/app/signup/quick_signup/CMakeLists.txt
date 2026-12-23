enable_language(CXX)

set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml)
set(signup_crt ${PSP2_SRC}/sys/internal/usermode/src/crt)
set(signup_sysmodule ${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub)
set(signup_webview ${PSP2_SRC}/vsh/app/common/src/webview)
set(signup_widgets ${PSP2_SRC}/vsh/app/common/src/signin_ext)
set(signup_widget_sources
	${signup_widgets}/signin_ext_app.cpp
	${signup_widgets}/list_edge.cpp
	${signup_widgets}/plane_shadow.cpp
	${signup_widgets}/list_edge_obj.cpp
)

psp2_module(vs0_app_NPXS10030_eboot KIND user COMPILER snc SOURCES
	quick_signup_main.cpp
	quick_signup_plugin.cpp
	quick_signup_app.cpp
	quick_signup_scene.cpp
	quick_signup_init.cpp
	quick_signup_clock.cpp
	quick_signup_reg.cpp
	quick_signup_term.cpp
	quick_signup_commerce.cpp
	${signup_widgets}/signin_ext_reg.cpp
	quick_signup_background.cpp
	quick_signup_navigation.cpp
	quick_signup_page.cpp
	quick_signup_country_scene.cpp
	quick_signup_rows.cpp
	quick_signup_list_row.cpp
	quick_signup_check.cpp
	quick_signup_date_select.cpp
	quick_signup_list_select.cpp
	quick_signup_spin.cpp
	quick_signup_complete.cpp
	quick_signup_env.cpp
	quick_signup_dialog.cpp
	quick_signup_dialog_base.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/common_gui_dialog.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/dialog.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/layouts.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/error_dialog.cpp
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog/msg_dialog_util.cpp
	quick_signup_model.cpp
	quick_signup_country.cpp
	quick_signup_date.cpp
	quick_signup_text.cpp
	quick_signup_job_queue.cpp
	${signup_widget_sources}
	${signup_widgets}/list_edge_shader.cpp
	${signup_widgets}/cg/programs.S
	${signup_crt}/crt0_main.c
	${signup_crt}/crt0_start.S
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${signup_sysmodule}/sysmodule_internal_arg.c
	${signup_webview}/app_common_net.cpp
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
)
target_include_directories(vs0_app_NPXS10030_eboot PRIVATE
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog
	${signup_widgets}
	${PSP2_SRC}/sys/internal/include
	${PSP2_SRC}/vsh/paf/include
	${PSP2_SRC}/vsh/paf
	${signup_sysmodule}
	${signup_webview}
)
target_compile_definitions(vs0_app_NPXS10030_eboot PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_app_NPXS10030_eboot PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--undefined=_stop
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv
	-Wl,--undefined=sceSysmoduleUnloadModuleInternalWithArgUser
)
set_source_files_properties(quick_signup_main.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0)
set_source_files_properties(quick_signup_plugin.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN17QuickSignupPlugin6CreateEPN3paf6PluginE+_ZN17QuickSignupPlugin7DestroyEv+_ZN17QuickSignupPlugin12StopInstanceEv+_ZN17QuickSignupPlugin13StartInstanceEv+_ZN17QuickSignupPlugin5StartEv"
)
set_source_files_properties(${signup_crt}/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit"
)
set_source_files_properties(${signup_sysmodule}/sysmodule_internal_arg.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections"
)
set_source_files_properties(${signup_webview}/app_common_net.cpp PROPERTIES
	COMPILE_DEFINITIONS APP_COMMON_NET_NP
)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x480000;PAF_PRX_LOADER_STUB_SYSMODULE"
)
set_source_files_properties(${signup_widget_sources} PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0)
set_source_files_properties(${signup_widgets}/list_edge.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=0;-Xnoinline=_ZN3paf6vectorINS_2ui6Widget12DrawObjEntryENS_9allocatorIS3_EEE9push_backERKS3_"
)
set_source_files_properties(${signup_widgets}/list_edge_shader.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=40)

include("${PSP2_SRC}/vsh/paf/cg/cg.cmake")
psp2_paf_cg(vs0_app_NPXS10030_eboot "${signup_widgets}/cg")
set_source_files_properties(quick_signup_clock.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN8TaskBaseC2EP9Callback1IiE"
)
set_source_files_properties(quick_signup_date.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN15SignupYearField8SetRangeEii+_ZN15SignupBirthDate8ValidateEv"
)
set_source_files_properties(quick_signup_country.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN3paf6vectorI18SignupCountryEntryNS_9allocatorIS1_EEE5clearEv+_Z26SigninExtFindLanguageIndexPKc+_ZN3paf6vectorIiNS_9allocatorIiEEEC1ERKS3_+_ZN3paf6vectorI18SignupCountryEntryNS_9allocatorIS1_EEE9push_backERKS1_"
)
set_source_files_properties(quick_signup_model.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z25QuickSignupAccountDestroyv"
)
set_source_files_properties(quick_signup_commerce.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z23QuickSignupCommerceInitv"
)
set_source_files_properties(quick_signup_init.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN15SignupInitScene13StartCommerceEv+_ZN15SignupInitScene14GetCountryListEv+_ZN15SignupInitScene15LoadPreferencesEv"
)
set_source_files_properties(quick_signup_dialog.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z17BuildErrorContentPN3paf2ui6WidgetEi+_Z21QuickSignupPopupClosei"
)
set_source_files_properties(quick_signup_navigation.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN15SignupFooterBarD1Ev"
)
set_source_files_properties(quick_signup_date_select.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z14ShowDateDialogRK21SignupDateDialogParam"
)
set_source_files_properties(quick_signup_list_select.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z14ShowListDialogRK21SignupListDialogParam+_Z18CompleteListDialogi"
)
