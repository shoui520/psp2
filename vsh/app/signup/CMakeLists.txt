enable_language(CXX)

set(MODULE_IMPORT_NAMES
	vsh/app/common/src/bXCe/exports.yml
	vsh/paf/fw/3.650.011-CEX.exports.yml
)
set(signup_crt ${PSP2_SRC}/sys/internal/usermode/src/crt)
set(signup_sysmodule ${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub)
set(signup_webview ${PSP2_SRC}/vsh/app/common/src/webview)
set(signup_widgets ${PSP2_SRC}/vsh/app/common/src/signin_ext)
set(signup_cdlg ${PSP2_SRC}/vsh/cdlg/src)

psp2_module(vs0_app_NPXS10018_eboot KIND user COMPILER snc SOURCES
	signup_main.cpp
	signup_bgm_client.cpp
	signup_plugin.cpp
	signup_job_queue.cpp
	signup_event_manager.cpp
	signup_http.cpp
	signup_bxce.cpp
	signup_image_manager.cpp
	signup_reg.cpp
	signup_date.cpp
	signup_nsx.cpp
	signup_env.cpp
	signup_text.cpp
	signup_country.cpp
	signup_plugin_loader.cpp
	signup_background.cpp
	signup_model.cpp
	signup_address.cpp
	signup_sec_questions.cpp
	signup_commerce.cpp
	signup_dialog_base.cpp
	signup_date_select.cpp
	signup_num_spin.cpp
	signup_period_select.cpp
	signup_common_dialog.cpp
	signup_hint_dialog.cpp
	signup_list_dialog.cpp
	signup_error_dialog.cpp
	signup_ime_dialog.cpp
	signup_form_rows.cpp
	signup_checkbox.cpp
	signup_gender_row.cpp
	signup_rrn_row.cpp
	signup_password_row.cpp
	signup_signin_id_row.cpp
	signup_row_base.cpp
	signup_extra_rows.cpp
	signup_rich_text.cpp
	signup_app.cpp
	signup_scenes_legal.cpp
	signup_scenes_intro.cpp
	signup_scenes_master.cpp
	signup_scenes_billing.cpp
	signup_scenes_account.cpp
	${signup_widgets}/list_edge.cpp
	${signup_widgets}/plane_shadow.cpp
	${signup_widgets}/list_edge_obj.cpp
	${signup_widgets}/list_edge_shader.cpp
	${signup_widgets}/cg/programs.S
	${signup_widgets}/signin_ext_app.cpp
	${signup_widgets}/signin_ext_ui.cpp
	${signup_widgets}/signin_ext_model.cpp
	${signup_widgets}/signin_ext_commerce.cpp
	${signup_widgets}/signin_ext_http.cpp
	${signup_widgets}/signin_ext_reg.cpp
	${signup_widgets}/signin_ext_job_queue.cpp
	${signup_widgets}/signin_ext_image_manager.cpp
	${signup_widgets}/signin_ext_eula.cpp
	${signup_cdlg}/netcheck_dialog/nc_sysupchk_plugin.cpp
	${signup_cdlg}/netcheck_dialog/nc_signin_plugin.cpp
	${signup_cdlg}/common_gui_dialog/layouts.cpp
	${signup_cdlg}/common_gui_dialog/error_dialog.cpp
	${signup_cdlg}/common_gui_dialog/common_gui_dialog.cpp
	${signup_cdlg}/common_gui_dialog/dialog.cpp
	${signup_cdlg}/msg_dialog/msg_dialog_util.cpp
	${PSP2_SRC}/sys/sdk/target/src/base64/base64.c
	${signup_crt}/crt0_main.c
	${signup_crt}/crt0_start.S
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${signup_sysmodule}/sysmodule_internal_arg.c
	${signup_webview}/app_common_net.cpp
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
	signin_ext_ui_dtors_leaf.cpp
	signin_ext_ui_dtors_rows.cpp
	signin_ext_ui_dtors_group.cpp
	signin_ext_eula_dtors.cpp
	signin_ext_http_dtors.cpp
	signin_ext_app_dtors.cpp
	signup_http_dtors.cpp
)
target_include_directories(vs0_app_NPXS10018_eboot PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
	${CMAKE_CURRENT_SOURCE_DIR}/quick_signup
	${signup_widgets}
	${signup_cdlg}/netcheck_dialog
	${signup_cdlg}/msg_dialog
	${PSP2_SRC}/vsh/app/shell
	${PSP2_SRC}/vsh/app/shell/src
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin
	${PSP2_SRC}/vsh/app/common/src
	${PSP2_SRC}/vsh/app/common/src/bXCe
	${PSP2_SRC}/vsh/lowlayer/src/shell_svc
	${PSP2_SRC}/sys/internal/include
	${PSP2_SRC}/vsh/paf/include
	${PSP2_SRC}/vsh/paf
	${signup_sysmodule}
	${signup_webview}
)
target_compile_definitions(vs0_app_NPXS10018_eboot PRIVATE PSP2_STRIP_UNUSED SIGNUP_SEPARATE_SHARED_DTORS PAF_DRAWOBJ_BYTE_FLAGS)
target_link_options(vs0_app_NPXS10018_eboot PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=module_start=_start
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--undefined=_stop
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv
	-Wl,--undefined=sceSysmoduleUnloadModuleInternalWithArgUser
)
set_source_files_properties(
	signup_main.cpp
	signup_bgm_client.cpp
	signup_http.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0
)
set_source_files_properties(${signup_widgets}/signin_ext_eula.cpp ${signup_widgets}/signin_ext_ui.cpp ${signup_cdlg}/netcheck_dialog/nc_sysupchk_plugin.cpp
	PROPERTIES COMPILE_DEFINITIONS "SIGNIN_EXT_NO_FORMAT_MESSAGE;SigninExtFormatMessage=MsgDialogFormat"
)
set_source_files_properties(signup_scenes_intro.cpp PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN12CountryScene24UpdateKrNoticeVisibilityEv")
set_source_files_properties(signup_ime_dialog.cpp PROPERTIES COMPILE_OPTIONS "-Xnoinline=_Z17CompleteImeDialogPKw")
set_source_files_properties(signup_image_manager.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=25)
set_source_files_properties(signup_commerce.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=20)
set_source_files_properties(signup_nsx.cpp PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN16SignupNsxHandler15HandleLangCharsEPKci+_ZN16SignupNsxHandler14HandleSpcAttrsEPKN4bXCe13AttributeListE")
set_source_files_properties(signup_app.cpp PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN11SignupScene6FinishEv+_ZN13CheckEnvScene17StartCommerceInitEv+_ZN13CheckEnvScene19StartGetCountryListEv+_ZN13CheckEnvScene14StartLoadPrefsEv+_ZN11SignupSceneC1Ev+_ZN11SignupSceneD2Ev+_Z19SignupStartAuthTaskP9Callback1IiE+_ZN11SignupScene5StartEP9Callback1IiE+_ZN17SignupImageClientD1Ev")
set_source_files_properties(signup_app.cpp PROPERTIES COMPILE_DEFINITIONS "PAF_MAP_NOINLINE_INDEX")
set_source_files_properties(signup_form_rows.cpp PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN11InputButton11RefreshTextEv+_ZN13ListSelectRowC2Ev+_ZN8InputRow7RefreshEi+_ZN8CheckRowC1Ev+_ZN6RrnRow7RefreshEv+_ZN8OptInRow7RefreshEv+_ZN8CheckRow7RefreshEv")
set_source_files_properties(signup_address.cpp PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN3paf6vectorI20SignupStateListEntryNS_9allocatorIS1_EEE5clearEv+_Z25SignupStateTableHasCitiesv+_ZN3paf6vectorI15SignupCityEntryNS_9allocatorIS1_EEE9push_backERKS1_+_ZN3paf6vectorI20SignupStateListEntryNS_9allocatorIS1_EEE9push_backERKS1_")
set_source_files_properties(signup_model.cpp PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN26SignupConfirmPasswordField11CompareWithERK14TextInputField+_Z20SignupCardTypesClearv+_ZN13FullNameModelC1Ev+_ZN15PostalCodeModelC1Ev+_ZN15PostalCodeModel16SetFromBirthDateERK20SignupBirthDateModel+_ZN15PostalCodeModel16MarkDirtyIfValidEv+_Z26SignupGetCurrentYearCachedv+_ZN19SignupPasswordFieldC1Ev+_ZN26SignupConfirmPasswordFieldC1Ev+_ZN13OnlineIdFieldC1Ev+_ZN18AccountCredentials18SetConfirmPasswordEPKw+_ZN10OptInModelC1Ev+_ZN12AddressModelC1Ev+_ZN18AccountCredentials11SetPasswordEPKw+_ZN18AccountCredentials16SetPasswordErrorEi+_ZN18AccountCredentials16SetSignInIdErrorEi+_ZN18AccountCredentials16SetOnlineIdErrorEi+_ZN18AccountCredentials11SetSignInIdEPKw+_ZN18AccountCredentials11SetOnlineIdEPKw+_ZN22SignupAccountInfoModel14BuildStepListsEv+_ZN13OnlineIdField12SetErrorBitsEj+_ZN13OnlineIdField14SetServerErrorEi+_ZN13SignInIdField14SetServerErrorEi+_ZN19SignupPasswordField12SetErrorBitsEj+_ZN19SignupPasswordField14ClearErrorBitsEj+_ZN19SignupPasswordField14SetServerErrorEi+_ZNK18AccountCredentials9AreAllSetEv+_ZN13OnlineIdField7SetWideEPKw+_ZN13SignInIdField7SetWideEPKw+_ZN19SignupPasswordField7SetWideEPKw+_ZN26SignupConfirmPasswordField7SetWideEPKw+_ZN3paf6vectorI19SignupCardTypeEntryNS_9allocatorIS1_EEE5clearEv+_ZN3paf6vectorI19SignupCardTypeEntryNS_9allocatorIS1_EEE9push_backERKS1_+_ZN9NameModel7SetWideEPKw+_ZN12AddressModel11SetTextUtf8EiPKc+_ZN12AddressModel19LoadFromBillingInfoEPKv+_Z21SetAddressFormatIndexi+_ZN20AddressListFieldBase12SelectByCodeEPKc+_ZN15CreditCardModel14SetServerErrorEi+_ZN12AddressModel14SetServerErrorEi+_ZN15PostalCodeModel14SetServerErrorEi+_ZN9NameModel14SetServerErrorEi+_ZN13FullNameModel14SetServerErrorEi+_ZN11GenderModel14SetServerErrorEi+_ZNK18AccountCredentials11HasNoErrorsEv+_ZN13CardDateField8CopyFromERKS_")
set_source_files_properties(signup_scenes_account.cpp PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN12ConfirmSceneD1Ev+_ZN12AccountScene19ScrollFieldIntoViewEPv+_ZN12AccountScene16BuildSignInIdRowEv+_ZN12AccountScene16BuildPasswordRowEv+_ZN12AccountScene11BuildRrnRowEv+_ZN12AccountScene16BuildFullNameRowEv+_ZN12AccountScene14BuildGenderRowEv+_ZN12AccountScene15BuildAddressRowEv+_ZN12AccountScene13BuildOptInRowEv+_ZN12ConfirmScene6AddRowER15ConfirmRowParamiii+_ZN12ConfirmScene14AddAddressRowsEv+_ZN12ConfirmScene12AddOptInRowsEv+_ZN12ConfirmScene20StartRegisterAccountEv+_ZN3paf4listIiNS_9allocatorIiEEEC1ERKS3_")
set_source_files_properties(signup_scenes_billing.cpp PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN18VerifyBillingScene20StartRegisterAccountEv")
set_source_files_properties(signup_scenes_legal.cpp PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN10TosuaScene14ReloadDocumentEv")
set_source_files_properties(signup_date_select.cpp PROPERTIES COMPILE_OPTIONS "-Xnoinline=_Z20SignupDateSelectOpenPK21SignupDateSelectParam")
set_source_files_properties(signup_sec_questions.cpp PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN3paf6vectorI22SignupSecQuestionEntryNS_9allocatorIS1_EEE9push_backERKS1_")
set_source_files_properties(signup_country.cpp PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN3paf6vectorIiNS_9allocatorIiEEEC1ERKS3_+_ZN19SignupLanguageModel13GetLanguageIdEi+_ZN19SignupLanguageModel10FindByCodeEPKc+_ZN3paf6vectorI18SignupCountryEntryNS_9allocatorIS1_EEE5clearEv+_ZN3paf6vectorI18SignupCountryEntryNS_9allocatorIS1_EEE7reserveEj+_ZN3paf6vectorI18SignupCountryEntryNS_9allocatorIS1_EEE9push_backERKS1_+_Z22GetCountryEntryByIndexi+_Z17FindLanguageIndexPKc+_ZN18SignupCountryModel10FindByCodeEPKc+_ZN19SignupLanguageModel11BindCountryEPK18SignupCountryModel+_Z18AddFallbackCountryPKcS0_+_ZN15SelectListModel16SetSelectedIndexEi")
set_source_files_properties(signup_reg.cpp PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN13SignupJobTaskD2Ev+_ZN19SignupShellUtilLockD2Ev+_ZN19SignupShellUtilLockD1Ev+_ZN19SignupShellUtilLock4LockEv+_ZN19SignupShellUtilLock6UnlockEv+_ZN13SignupJobTaskC2EPN3paf3job8JobQueueEP9Callback1IiEPKc")
set_source_files_properties(${signup_widgets}/signin_ext_reg.cpp PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN7JobTaskC2EPN3paf3job8JobQueueEP9Callback1IiEPKc+_ZN7JobTaskD2Ev")
set_source_files_properties(signup_dialog_base.cpp PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN16SignupDialogBaseC2Ev+_ZN16SignupDialogBase5CloseEb+_ZN16SignupDialogBaseD2Ev")
set_source_files_properties(signup_error_dialog.cpp PROPERTIES COMPILE_OPTIONS "-Xnoinline=_Z29SignupErrorAddOnlineIdNoticesPN3paf2ui6WidgetEjb+_Z29SignupErrorAddPasswordNoticesPN3paf2ui6WidgetEjb")
set_source_files_properties(signup_plugin.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN12SignupPlugin6CreateEPN3paf6PluginE+_ZN12SignupPlugin7DestroyEv+_ZN12SignupPlugin12StopInstanceEv+_ZN12SignupPlugin13StartInstanceEv+_ZN12SignupPlugin5StartEv"
)
set_source_files_properties(${signup_crt}/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit"
)
set_source_files_properties(${signup_sysmodule}/sysmodule_internal_arg.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections"
)
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/base64/base64.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
)
set_source_files_properties(${signup_webview}/app_common_net.cpp PROPERTIES
	COMPILE_DEFINITIONS APP_COMMON_NET_NP
)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x480000;PAF_PRX_LOADER_STUB_SYSMODULE"
)
set_source_files_properties(
	${signup_widgets}/list_edge.cpp
	${signup_widgets}/plane_shadow.cpp
	${signup_widgets}/list_edge_obj.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0
)
set_source_files_properties(${signup_widgets}/list_edge.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=0;-Xnoinline=_ZN3paf6vectorINS_2ui6Widget12DrawObjEntryENS_9allocatorIS3_EEE9push_backERKS3_"
)
set_source_files_properties(${signup_widgets}/list_edge_shader.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=40)
set_source_files_properties(
	${signup_widgets}/signin_ext_app.cpp
	${signup_widgets}/signin_ext_model.cpp
	${signup_widgets}/signin_ext_http.cpp
	${signup_widgets}/signin_ext_job_queue.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0
)
set_source_files_properties(${signup_widgets}/signin_ext_ui.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=0;-Xnoinline=_ZN3paf6vectorI12CountryEntryNS_9allocatorIS1_EEE9push_backERKS1_"
)
set_source_files_properties(signin_ext_ui_dtors_leaf.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN9SceneBaseC2Ev+_ZN9SceneBaseD2Ev"
)
set_source_files_properties(${signup_widgets}/signin_ext_commerce.cpp PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=15
)
set_source_files_properties(${signup_widgets}/signin_ext_eula.cpp PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0")
set_source_files_properties(${signup_widgets}/signin_ext_image_manager.cpp PROPERTIES
	COMPILE_DEFINITIONS SIGNIN_EXT_INLINE_IMAGE_CACHE_ENTRY
	COMPILE_OPTIONS "-Xautoinlinesize=25;-Xinline=_ZN15ImageCacheEntryC1Ev"
)
set_source_files_properties(${signup_cdlg}/netcheck_dialog/nc_sysupchk_plugin.cpp PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=0
)
set_source_files_properties(${signup_cdlg}/netcheck_dialog/nc_signin_plugin.cpp PROPERTIES
	COMPILE_DEFINITIONS PAF_VECTOR_INLINE_DTOR
	COMPILE_OPTIONS -Xautoinlinesize=0
)
set_source_files_properties(
	${signup_cdlg}/common_gui_dialog/dialog.cpp
	${signup_cdlg}/common_gui_dialog/common_gui_dialog.cpp
	${signup_cdlg}/common_gui_dialog/error_dialog.cpp
	PROPERTIES COMPILE_DEFINITIONS PAF_EVENTCB_INLINE_CTOR
)

include("${PSP2_SRC}/vsh/paf/cg/cg.cmake")
psp2_paf_cg(vs0_app_NPXS10018_eboot "${signup_widgets}/cg")
