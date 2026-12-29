enable_language(CXX)
# SceContentManager (vs0:app/NPXS10026/eboot.bin): the Content Manager application and its
# account_bind_plugin and host_select_plugin. Sony built it with SNC 3.57 in C++ on PAF and
# linked in SQLite 3.7.6.3, CommonGuiDialog, PageWizard, dbutil, livespace_db, mtp_client,
# filelist base classes, and the SDK's crt0.
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
	vsh/app/common/src/host_collabo/backup_restore/exports.yml
	vsh/app/common/src/bXCe/exports.yml
)
set(cm_crt ${PSP2_SRC}/sys/internal/usermode/src/crt)
set(cm_common ${PSP2_SRC}/vsh/app/common/src)
set(cm_shell ${PSP2_SRC}/vsh/app/shell/src)
set(cm_dialog ${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog)
set(cm_wizard ${cm_common}/page_wizard)
set(cm_mtp ${cm_common}/mtp_client)

# SQLite's amalgamation, built with the same options and Sony patches as SceGameManual
set(cm_sqlite_upstream "${PSP2_SRC}/contrib/sqlite-3.7.6.3/upstream/sqlite-src-3070603")
set(cm_sqlite "${cm_common}/sqlite")
set(cm_sqlite_generated "${CMAKE_CURRENT_BINARY_DIR}/sqlite-config")
file(MAKE_DIRECTORY "${cm_sqlite_generated}")
find_program(cm_native_make NAMES gmake make REQUIRED)
find_program(cm_native_cc NAMES cc clang REQUIRED)
find_program(cm_native_patch NAMES patch REQUIRED)
set(cm_sqlite_keyword_options "-DSQLITE_OMIT_ANALYZE -DSQLITE_OMIT_REINDEX -DSQLITE_OMIT_VACUUM -DSQLITE_OMIT_AUTOVACUUM -DSQLITE_OMIT_WAL -DSQLITE_OMIT_VIRTUALTABLE -DSQLITE_OMIT_EXPLAIN")
set(cm_sqlite_parser_options "${cm_sqlite_keyword_options} -DSQLITE_ENABLE_UPDATE_DELETE_LIMIT")
set(cm_sqlite_patches
	"${cm_sqlite}/mutex-appdef.patch"
	"${cm_sqlite}/journal-alignment.patch"
	"${cm_sqlite}/lookaside-default.patch"
	"${cm_sqlite}/open-flags-mask.patch"
	"${cm_sqlite}/line-offsets.patch")
set(cm_sqlite_patch_commands)
foreach(cm_patch IN LISTS cm_sqlite_patches)
	list(APPEND cm_sqlite_patch_commands
		COMMAND "${cm_native_patch}" sqlite3.c "${cm_patch}")
endforeach()
add_custom_command(OUTPUT "${cm_sqlite_generated}/sqlite3.c"
	COMMAND "${CMAKE_COMMAND}" -E env "CC=${cm_native_cc}"
		"${cm_sqlite_upstream}/configure" --disable-shared --disable-readline
	COMMAND "${CMAKE_COMMAND}" -E rm -f keywordhash.h parse.c parse.h
		opcodes.c opcodes.h sqlite3.c
	COMMAND "${cm_native_make}" keywordhash.h "OPTS=${cm_sqlite_keyword_options}"
	COMMAND "${cm_native_make}" sqlite3.c "OPTS=${cm_sqlite_parser_options}"
	${cm_sqlite_patch_commands}
	WORKING_DIRECTORY "${cm_sqlite_generated}"
	DEPENDS "${cm_sqlite_upstream}/src/parse.y"
		"${cm_sqlite_upstream}/tool/mkkeywordhash.c"
		${cm_sqlite_patches}
	VERBATIM)

set(cm_sysupchk ${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_sysupchk_plugin.cpp)
set_source_files_properties(${cm_sysupchk} PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=0
	COMPILE_DEFINITIONS "NC_SYSUPCHK_NO_SHELL_SIZE_TEXT;SigninExtFormatMessage=MsgDialogFormat"
)

psp2_module(vs0_app_NPXS10026_eboot KIND user COMPILER snc SOURCES
	content_manager_main.cpp
	content_manager_net.cpp
	content_manager_mtp.cpp
	content_manager_ui.cpp
	content_manager_shell_ui.cpp
	content_manager_sys.cpp
	content_manager_net_check.cpp
	content_manager_dialogs.cpp
	content_manager_storage_list.cpp
	content_manager_pages.cpp
	content_manager_state.cpp
	content_manager_backup.cpp
	content_size_checker.cpp
	content_size_manager.cpp
	src/account_bind_plugin/account_bind_plugin.cpp
	src/account_bind_plugin/account_bind.cpp
	src/account_bind_plugin/account_bind_job.cpp
	src/account_bind_plugin/account_bind_wizard.cpp
	src/host_select_plugin/host_select_plugin.cpp
	src/host_select_plugin/host_select_model.cpp
	src/host_select_plugin/host_select_jobs.cpp
	src/host_select_plugin/host_select_ui.cpp
	src/host_select_plugin/host_select_controller.cpp
	src/host_select_plugin/host_select_pages.cpp
	${cm_shell}/host_collabo/account_link_checker/bind_job.cpp
	${cm_wizard}/page_base.cpp
	${cm_wizard}/page_toolbar.cpp
	${cm_wizard}/page_wizard.cpp
	${cm_dialog}/layouts.cpp
	${cm_dialog}/common_gui_dialog.cpp
	${cm_dialog}/dialog.cpp
	${cm_dialog}/error_dialog.cpp
	${cm_dialog}/list_dialog_param.cpp
	${cm_sysupchk}
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog/msg_dialog_util.cpp
	${cm_shell}/livespace_db/appinfo_sclient_g.cpp
	${cm_shell}/livespace_db/appinfo_sclient_impl_g.cpp
	${cm_shell}/livespace_db/appdb.cpp
	${PSP2_SRC}/vsh/app/settings/common/appdb_lsdb_keys.cpp
	${PSP2_SRC}/vsh/app/settings/common/appinfo_ipc_client.cpp
	${PSP2_SRC}/vsh/app/game/src/gamedata_plugin/gamedata_sfo_util.cpp
	${cm_common}/dbutil/connection.cpp
	${cm_common}/dbutil/statement.cpp
	${cm_common}/dbutil/dcn_client.cpp
	${cm_sqlite}/sqlite3.c
	${cm_sqlite}/os_psp2.c
	${cm_mtp}/mtp_client_lib.cpp
	${cm_mtp}/mtp_client_context.cpp
	${cm_mtp}/mtp_client_api.cpp
	${cm_mtp}/mtp_client_rpc.cpp
	${cm_common}/mtp/mtpr3/mtpr3.cpp
	${cm_shell}/filelist/basic_segment_source.cpp
	${cm_shell}/filelist/basic_visualizer.cpp
	${cm_shell}/filelist/null_cell_source.cpp
	${cm_common}/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp
	${cm_common}/signin_ext/signin_ext_reg.cpp
	${PSP2_SRC}/vsh/app/shell/sfo.cpp
	${PSP2_SRC}/vsh/app/shell/shell_text_util.cpp
	${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/furl_stack.cpp
	${PSP2_SRC}/vsh/app/telephony/common/src/telephony_internal.cpp
	${PSP2_SRC}/vsh/app/settings/telephony_settings_plugin/src/common/tel_settings_ipc_ext.cpp
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/i64mod.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${cm_crt}/crt0_main.c
	${cm_crt}/crt0_start.S
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
)
add_custom_target(vs0_app_NPXS10026_eboot_sqlite_core DEPENDS "${cm_sqlite_generated}/sqlite3.c")
add_dependencies(vs0_app_NPXS10026_eboot vs0_app_NPXS10026_eboot_sqlite_core)

target_include_directories(vs0_app_NPXS10026_eboot PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${CMAKE_CURRENT_SOURCE_DIR}/src/account_bind_plugin"
	"${CMAKE_CURRENT_SOURCE_DIR}/src/host_select_plugin"
	"${CMAKE_CURRENT_BINARY_DIR}"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/app/common/include"
	"${cm_common}"
	"${cm_common}/dbutil"
	"${cm_wizard}"
	"${cm_mtp}"
	"${cm_common}/webbrowser/xcommon/web_ui_plugin"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/vsh/app/shell"
	"${cm_shell}"
	"${cm_shell}/livespace_db"
	"${PSP2_SRC}/vsh/app/settings/common"
	"${PSP2_SRC}/vsh/app/game/src/gamedata_plugin"
	"${PSP2_SRC}/vsh/app/telephony/common/include"
	"${PSP2_SRC}/vsh/app/shell/src/telephony_plugin/src/common"
	"${PSP2_SRC}/vsh/app/settings/telephony_settings_plugin/src/common"
	"${cm_dialog}"
	"${PSP2_SRC}/vsh/cdlg/src"
	"${PSP2_SRC}/vsh/cdlg/src/msg_dialog"
	"${PSP2_SRC}/vsh/cdlg/src/savedata_dialog"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub"
)
target_compile_definitions(vs0_app_NPXS10026_eboot PRIVATE
	PSP2_STRIP_UNUSED
	PAGE_WIZARD_SETTINGS_EXTRA
	PAGE_WIZARD_ACCESSORS
	LSDB_SETTINGS_EXTRA
	LSDB_CM_EXTRA
	POPUP_LIST_VIEW_INLINE_DTOR
	POPUP_LIST_VIEW_INLINE_VECTOR_DTORS
	POPUP_LIST_VIEW_THEME_POINTER
	POPUP_LIST_VIEW_THEME_RULES
	FILELIST_BASIC_VISUALIZER_SET_TEXT
	FILELIST_BASIC_VISUALIZER_SET_IMAGE_SURFACE
	FILELIST_NULL_CELL_GET_VISUAL_SIZE
)
target_link_options(vs0_app_NPXS10026_eboot PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=module_start=_start
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--undefined=_stop
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv
	-Wl,--undefined=sceSysmoduleUnloadModuleInternalWithArgUser
)
set_source_files_properties(content_manager_storage_list.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN3paf6vectorI14CmStorageEntryNS_9allocatorIS1_EEEC1ERKS3_"
)
set_source_files_properties(content_manager_backup.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z18cmBackupHideWidgetPN3paf2ui6WidgetEff+_Z19cmBackupParseUint64PKcPy"
)
set_source_files_properties(content_manager_ui.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z22cmLookupPageTitleForIdRKN3paf7IDParamEPNS_12basic_stringIwNS_11char_traitsIwEENS_9allocatorIwEEEE+_ZN3paf2ui7Handler16SetEventCallbackEiPFviPS1_PNS0_5EventEPvES5_+_ZN3paf7IDParamC1ERKS0_"
)
set_source_files_properties(content_manager_state.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z22cmGetMtpStatusSnapshotP19CmMtpStatusSnapshot+_Z19cmScheduleStateTickPN3paf2ui7HandlerEf"
)
set_source_files_properties(content_manager_pages.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z9cmFurlPopP13CmFurlManager"
)
set_source_files_properties(${cm_crt}/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit"
)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x400000;PAF_PRX_LOADER_STUB_SYSMODULE"
)
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)
set_source_files_properties(${cm_mtp}/mtp_client_api.cpp PROPERTIES
	COMPILE_DEFINITIONS MTP_CLIENT_EXTERNAL_LIFECYCLE
)
set_source_files_properties(${cm_wizard}/page_wizard.cpp PROPERTIES
	COMPILE_DEFINITIONS PAF_V3_ALWAYS_INLINE
)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/shell_text_util.cpp PROPERTIES
	COMPILE_DEFINITIONS SHELL_TEXT_UTIL_SIZE_ONLY
)
set_source_files_properties(${PSP2_SRC}/vsh/app/game/src/gamedata_plugin/gamedata_sfo_util.cpp PROPERTIES
	COMPILE_DEFINITIONS "GAMEDATA_NO_ADDCONT_QUERY;SHELL_SKIP_LSDB_KEYS_INIT"
)
if(FW_TYPE STREQUAL "TOOL")
	set_source_files_properties(${cm_shell}/host_collabo/account_link_checker/bind_job.cpp PROPERTIES
		COMPILE_DEFINITIONS "BIND_JOB_NO_IDU_CHECK;BIND_JOB_EXTERNAL_ENQUEUE;BIND_JOB_USE_MTPR3;SHELL_SKIP_LSDB_KEYS_INIT"
		COMPILE_OPTIONS -Xautoinlinesize=0
	)
else()
	set_source_files_properties(${cm_shell}/host_collabo/account_link_checker/bind_job.cpp PROPERTIES
		COMPILE_DEFINITIONS "BIND_JOB_EXTERNAL_ENQUEUE;BIND_JOB_USE_MTPR3;SHELL_SKIP_LSDB_KEYS_INIT"
		COMPILE_OPTIONS -Xautoinlinesize=0
	)
endif()
set_source_files_properties(content_size_checker.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN18ContentSizeJobBaseC2EPKcPFvyiPvES2_+_ZN18ContentSizeJobBaseD2Ev+_Z20cmGetDeviceFreeSpacePKcPyS1_+_Z17getMediaTableNamei+_Z14getMediaDbPathi"
)
set_source_files_properties(src/account_bind_plugin/account_bind_plugin.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z23accountBindFiniJobQueuev"
)
set_source_files_properties(src/host_select_plugin/host_select_plugin.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z25host_select_plugin_createPN3paf6PluginE+_Z26host_select_plugin_destroyv+_Z14hsJobQueueInitP9MtpClient+_Z14hsJobQueueFiniv+_ZN20HostSelectController5StartEv+_ZN20HostSelectController6CancelEv+_Z17hsStartControllerv"
)
set_source_files_properties(src/host_select_plugin/host_select_model.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z16hsDestroyContextv+_Z17hsDestroyConnInfov+_Z23hsDestroyRegisteredListv+_Z25hsDestroyUnregisteredListv+_Z23hsDestroySelectedDevicev+_Z19hsDestroyDeleteListv+_Z18hsGetConnectedHostPiS_+_Z20hsClassifyHostStatusPK15MtpClientStatus+_Z21hsClassifyRawHostTypePK17HostSelectRawHost+_Z23hsGetMaxRegisteredHostsv+_ZN18HostConnectionInfo10SetNetHostEPK17HostSelectRawHost+_Z16hsUpdateConnInfov+_ZN12HostPinInputC1Eii+_ZN12HostListBase3AddEPK17HostSelectRawHost+_ZN12HostListBase5ClearEv+_ZN12HostListBase15SortByTimestampEv+_ZN3paf6vectorI15HostDeviceEntryNS_9allocatorIS1_EEE9push_backERKS1_+_Z17hsHostTypeTitleIdi+_Z19hsHostTypeTextureIdi+_ZN12HostListBase16SelectByDeviceIdEPK17HostSelectRawHost"
)
set_source_files_properties(src/host_select_plugin/host_select_jobs.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN8HsMtpJobC2EP18HostSelectCallback+_ZN16HostSelectMtpJobD2Ev+_ZN15HsShellUtilLockC1Ev+_ZN15HsShellUtilLockC2Ev+_ZN15HsShellUtilLockD1Ev+_ZN15HsShellUtilLockD2Ev+_ZN15HsShellUtilLock10WaitUnlockEv+_ZN15HsShellUtilLock4LockEv+_Z11hsLaunchJobP21HostSelectJobListener+_ZN16HsPluginLoadTaskD1Ev+_Z20hsGetShellUtilResultv"
)
set_source_files_properties(src/host_select_plugin/host_select_ui.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z8hsBgInitv+_Z18hsHeaderFooterInitv+_Z17hsErrorDialogInitv+_Z16hsBusyDialogInitv+_Z9hsImeInitv+_Z11hsPopupInitv+_Z17hsHeaderGetButtoni+_Z18hsHeaderSetVisibleb+_ZN16HsHeaderListener9GetButtonEi+_Z12hsImeEndEditv+_Z12hsPopupClosev+_Z19hsBusyDialogDismissv+_Z20hsErrorDialogDismissv+_Z11hsPopupTermv+_Z9hsImeTermv+_Z16hsBusyDialogTermv+_Z17hsErrorDialogTermv+_Z18hsHeaderFooterTermv+_Z8hsBgTermv+_ZN8HsBgPageC1Ev+_ZN8HsBgPageC2Ev+_ZN8HsBgPageD1Ev+_ZN8HsBgPageD2Ev+_ZN12HsBusyDialogC1Ev+_ZN12HsBusyDialogC2Ev+_ZN12HsBusyDialogD1Ev+_ZN12HsBusyDialogD2Ev+_ZN12HsBusyDialog5SetupEjPKw"
)
set_source_files_properties(src/host_select_plugin/host_select_controller.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN8HsMtpJobC2EP18HostSelectCallback+_ZN14HostSelectStepC2Ev+_ZN14HostSelectStepD2Ev+_ZN14HostSelectStep5EnterEP18HostSelectCallback"
)
set_source_files_properties(src/host_select_plugin/host_select_pages.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN8HsMtpJobC2EP18HostSelectCallback+_ZN18HostSelectPageBaseC2ERKN3paf7IDParamE+_ZN18HostSelectPageBaseD2Ev+_ZN18HostSelectPageBase14ShowTransitionEv+_ZN18HostSelectPageBase14HideTransitionEv+_ZN18HostSelectPageBase16UpdateTransitionEv+_ZN18HostSelectPageBase4ExitEv+_ZN18HostSelectPageBase15CloseWithResultEi+_ZN17HsItemFactoryBaseC2EP16HsWidgetCallbackP18HostSelectCallback+_ZN17HsItemFactoryBaseD2Ev+_ZN22HsUnregisteredListPage10UpdateListEv+_ZN3paf6vectorI17PopupListItemDataNS_9allocatorIS1_EEED1Ev"
)
set_source_files_properties(src/account_bind_plugin/account_bind_plugin.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z23accountBindInitJobQueuev+_Z23accountBindFiniJobQueuev"
)
set_source_files_properties(src/account_bind_plugin/account_bind.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN11AccountBind17ShowMessageDialogERKN3paf7IDParamEPKw+_ZN11AccountBind15ShowErrorDialogERKN3paf7IDParamEi"
)
set_source_files_properties(src/account_bind_plugin/account_bind_wizard.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN21AccountBindWizardBaseC1Ev+_ZN21AccountBindWizardBase20InitWizardAndToolbarEv+_ZN21AccountBindWizardBase23DestroyWizardAndToolbarEv+_ZN21AccountBindWizardBase16InitializeWizardEv+_ZN21AccountBindWizardBase14FinalizeWizardEv+_ZN21AccountBindWizardBase12RegisterPageERKN3paf7IDParamE+_ZN21AccountBindWizardBase14UnregisterPageERKN3paf7IDParamE+_ZN21AccountBindWizardBase17ShowMessageDialogERKN3paf7IDParamEPKw+_ZN21AccountBindWizardBase15ShowErrorDialogERKN3paf7IDParamEi+_ZN21AccountBindWizardBase12NotifyResultEii+_ZN21AccountBindWizardBaseD2Ev"
)
set_source_files_properties(${cm_common}/mtp/mtpr3/mtpr3.cpp PROPERTIES
	COMPILE_DEFINITIONS "MTPR3_NO_MODULE_ENTRY"
)
set_source_files_properties(${cm_common}/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp PROPERTIES
	COMPILE_DEFINITIONS POPUP_LIST_VIEW_USE_PAF_SHOW_HELD
	COMPILE_OPTIONS "-Xautoinlinesize=0;-Xinlinemaxsize=1600"
)
set_source_files_properties(${cm_common}/signin_ext/signin_ext_reg.cpp PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=0
)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/sfo.cpp PROPERTIES
	COMPILE_DEFINITIONS "SHELL_TEL_RESULT_OUT_OF_LINE;SFO_SORT_ENTRIES_INLINE"
	COMPILE_OPTIONS -Xautoinlinesize=0
)
set_source_files_properties(${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/furl_stack.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_EVENTCB_INLINE_CTOR;FURL_STACK_OUTLINE_NOTIFY"
	COMPILE_OPTIONS -Xautoinlinesize=28
)
set_source_files_properties(content_manager_pages.cpp PROPERTIES
	COMPILE_DEFINITIONS "FURL_STACK_OUTLINE_NOTIFY"
)
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i64ops.c PROPERTIES
	COMPILE_OPTIONS -Xssp=all
)
