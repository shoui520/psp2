enable_language(CXX)
# SceGameDataPlugin (vs0:vsh/game/gamedata_plugin.suprx), built by Sony
# with SNC 3.57 in C++: Content Manager / Game Data / Saved Data / Plus Backup plugin.
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/cdlg/src/npeula_dialog/state_check.imports.yml
	vsh/app/common/src/bXCe/exports.yml
	vsh/app/common/src/dbutil/exports.yml
	vsh/app/common/src/libmtphttp_wrapper/exports.yml
	vsh/app/common/src/mtp_client/exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
	sys/internal/usermode/src/libnet/exports.yml
)
set(gd_zlib ${PSP2_SRC}/contrib/zlib-1.2.5)
set(gd_br ${PSP2_SRC}/vsh/app/common/src/host_collabo/backup_restore)
set(gd_os ${PSP2_SRC}/vsh/app/online_storage/src)
set(gd_ces ${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src)

psp2_module(vs0_vsh_game_gamedata_plugin KIND user COMPILER snc SOURCES
	gamedata_plugin.cpp
	gamedata_util.cpp
	gamedata_host.cpp
	host_export_view.cpp
	host_import_view.cpp
	host_import_item_visualizer.cpp
	host_export_action_bar.cpp
	plus_finalize_job.cpp
	vmc_slot_view.cpp
	emu_list_util.cpp
	host_category_view.cpp
	plus_upload_exec_job.cpp
	plus_upload_prepare_job.cpp
	vmc_list_view.cpp
	host_import_group_view.cpp
	gamedata_vmc.cpp
	gamedata_mtp.cpp
	mtp_host_cell_source.cpp
	mtp_metadata_xml.cpp
	host_export_sub_ctrl.cpp
	vmc_slot_cell_source.cpp
	vmc_slot_item_visualizer.cpp
	default_menu_view.cpp
	gamedata_furl.cpp
	vmc_cell_source.cpp
	vmc_item_visualizer.cpp
	appdata_cell_source.cpp
	appdata_item_visualizer.cpp
	gamedata_calc_size.cpp
	gamedata_sfo_util.cpp
	content_detail_dialog.cpp
	default_category_ctrl.cpp
	gamedata_remove_dir.cpp
	job_auto_upload_setting.cpp
	job_calc_size.cpp
	job_sync_net_connect.cpp
	job_sync_server.cpp
	job_calc_selected_all_size.cpp
	job_check_patch.cpp
	job_delay_check_patch.cpp
	job_delay_promote_patch.cpp
	job_delay_update_patch.cpp
	job_get_content_info_source.cpp
	job_operate_contents.cpp
	job_operate_contents_base.cpp
	job_operate_host_contents.cpp
	job_operate_ps1_savedata_contents.cpp
	job_overwrite_confirmation.cpp
	job_prepare_bg_copy_task.cpp
	job_show_copy_errors.cpp
	job_show_free_space.cpp
	job_update_patch.cpp
	gamedata_patch_util.cpp
	gamedata_pipe.cpp
	gamedata_sysupchk.cpp
	gamedata_backup_restore.cpp
	confirm_checkbox_dialog.cpp
	overwrite_confirm_dialog.cpp
	job_delete_cloud_exec.cpp
	job_download_exec.cpp
	job_download_prepare.cpp
	host_error_log_view.cpp
	item_error_dialog.cpp
	gamedata_host_util.cpp
	delete_action_bar.cpp
	gamedata_mtp_http.cpp
	gamedata_psv_util.cpp
	gamedata_license_info.cpp
	addcont_sublist_view.cpp
	addcont_item_visualizer.cpp
	addcont_cell_source.cpp
	gamedata_host_export_engine.cpp
	gamedata_host_operate_engine.cpp
	mtp_console_info.cpp
	new_indicator_toast.cpp
	psv_hmac.cpp
	vmc_core.cpp
	plus_error_log.cpp
	# Embedded Online Storage / Plus Savedata / Backup-Restore donor TUs
	${gd_os}/plus_savedata_exec.cpp
	${gd_os}/plus_auto_upload_app.cpp
	${gd_os}/plus_auto_upload_sd.cpp
	${gd_os}/plus_local_backup.cpp
	${gd_os}/directory_archive.cpp
	${gd_os}/directory_archive_create_buf.cpp
	${gd_os}/directory_archive_extract_buf.cpp
	${gd_os}/plus_file_copy.cpp
	${gd_br}/backup_restore_ring_buffer.cpp
	${gd_br}/backup_restore_tar_header.cpp
	${gd_os}/np_ubs.cpp
	${gd_os}/np_ubs_client.cpp
	${gd_os}/plus_vshbridge.c
	# Embedded CommonGuiDialog, FurlStack, FileList, PopupList, AppDB, ConsoleInfo
	${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/furl_stack.cpp
	${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/basic_segment_source.cpp
	${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/basic_visualizer.cpp
	${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/null_cell_source.cpp
	${PSP2_SRC}/vsh/app/shell/shell_text_util.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/layouts.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/error_dialog.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/common_gui_dialog.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/dialog.cpp
	${PSP2_SRC}/vsh/app/shell/popup_list.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appdb.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_g.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_impl_g.cpp
	${PSP2_SRC}/vsh/app/common/src/console_info/console_info_file.cpp
	${PSP2_SRC}/vsh/app/common/src/console_info/console_info_int.cpp
	# Embedded NPDRM package, SFO, Patch Check, NP Community XML, Sysupchk
	${PSP2_SRC}/vsh/app/shell/src/npdrm_package/npdrm_install_api.cpp
	${PSP2_SRC}/vsh/app/shell/src/npdrm_package/npdrm_pkg_meta.cpp
	${PSP2_SRC}/vsh/app/shell/src/npdrm_package/npdrm_pkg_unpack.cpp
	${PSP2_SRC}/vsh/app/shell/src/npdrm_package/npdrm_syscalls.cpp
	${PSP2_SRC}/vsh/app/shell/sfo.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/game_update.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/bgdl_patch_client.cpp
	${PSP2_SRC}/vsh/cdlg/src/twitter_dialog/tw_appinfo_client.cpp
	${PSP2_SRC}/vsh/cdlg/src/twitter_dialog/tw_appinfo_ipc.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/community/np_community_xml.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_sysupchk_plugin.cpp
	# Embedded zlib-1.2.5
	${gd_zlib}/inflate.c
	${gd_zlib}/inffast.c
	${gd_zlib}/inftrees.c
	${PSP2_SRC}/sys/internal/usermode/src/libhttp/zlib/checksum.c
	${PSP2_SRC}/sys/internal/usermode/src/libhttp/zlib/checksum_neon.S
	${gd_zlib}/zutil.c
	${gd_zlib}/deflate.c
	${gd_zlib}/trees.c
	# Embedded libces (UCS + ShiftJIS/JIS)
	${gd_ces}/ces_context.c
	${gd_ces}/UCS/ces_ucs_context.c
	${gd_ces}/UCS/ces_ucs_callback.c
	${gd_ces}/UCS/UTF32_UTF8.c
	${gd_ces}/UCS/UTF8.c
	${gd_ces}/UCS/Str_UTF8_UCS2.c
	${gd_ces}/JIS/JisProfile_SJis1997_CP932.c
	${gd_ces}/JIS/SJis_FromUCS.c
	${gd_ces}/JIS/SJis_ToUCS.c
	${gd_ces}/MBCS/Mbcs_FromUTF32.c
	${gd_ces}/MBCS/ces_mbcs_context.c
	${gd_ces}/MBCS/ces_mbcs_callback.c
	${gd_ces}/MBCS/MbcsCtx_Ucs.c
	${gd_ces}/MBCS/Mbcs_ToUCS4.c
	${gd_ces}/MBCS/Mbcs_ToUTF8.c
	${gd_ces}/MBCS/MbcsStr_ToUTF8.c
	${gd_ces}/SBCS/Sbc_UCS.c
	${gd_ces}/SBCS/ISO_646/ASCII.c
	${gd_ces}/JIS/jis1990_Ext_FromUcs.c
	${gd_ces}/JIS/jis1990_Ext_row85_94.c
	${gd_ces}/JIS/jis2004_row01_08.c
	${gd_ces}/JIS/jis2004_row13.c
	${gd_ces}/JIS/jis2004_row16_84.c
	${gd_ces}/JIS/jis2004_UcsCJKExB.c
	${gd_ces}/JIS/Jis_FromUCS.c
	${gd_ces}/JIS/JIS_X_0201_Katakana.c
	${gd_ces}/JIS/JisMenKuTen.c
	${gd_ces}/JIS/ShiftJIS.c
	${gd_ces}/MBCS/Mbcs_FromUCS4.c
	${gd_ces}/SBCS/ces_sbcs_profile.c
	${gd_ces}/JIS/jis2004_FromUcs.c
	# Embedded crypto, FIOS, UpdateMgr stub & SNC runtime
	${PSP2_SRC}/sys/internal/usermode/src/driver_us/fios.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha256.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/sdk/target/src/sha256/libsha256.c
	${PSP2_SRC}/sys/sdk/target/src/sha256/sha256.S
	${PSP2_SRC}/sys/sdk/target/src/md5/libmd5.c
	${PSP2_SRC}/sys/sdk/target/src/md5/md5.S
	${PSP2_SRC}/sys/sdk/target/lib/libSceSblSsUpdateMgr_stub/update_mgr_stub.c
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i64mod.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
)

target_include_directories(vs0_vsh_game_gamedata_plugin BEFORE PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/src"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/app/online_storage/src"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/vsh/app/shell"
	"${PSP2_SRC}/vsh/app/shell/src"
	"${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/vsh/cdlg/src"
	"${PSP2_SRC}/vsh/cdlg/src/msg_dialog"
	"${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog"
	"${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/sys/internal/usermode/src"
	"${PSP2_SRC}/sys/internal/include"
	${gd_zlib}
	"${PSP2_SRC}/cmake/compat/zlib"
)

target_compile_definitions(vs0_vsh_game_gamedata_plugin PRIVATE
	PSP2_STRIP_UNUSED
	CONSOLE_INFO_ENABLE_READ
	PHOTOIMPORT_NOINLINE_CHECKBOX_PARAM
	BASIC_VISUALIZER_HAS_CHECKBOX_VISIBLE
	NC_SYSUPCHK_NO_SHELL_SIZE_TEXT
	LSDB_GAMEDATA_EXTRA
	NPDRM_INSTALL_GAMEDATA_EXTRA
	PLUS_GAMEDATA_EXTRA
	sceClibMemcpy=sceClibMemcpy_safe
)

set_source_files_properties(gamedata_plugin.cpp PROPERTIES
	COMPILE_DEFINITIONS PAF_WIDGET_NOINLINE_HIDE_FLOAT
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/sdk/target/src/sha256/libsha256.c
	${PSP2_SRC}/sys/sdk/target/src/md5/libmd5.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha256.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/internal/usermode/src/driver_us/fios.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/lib/libSceSblSsUpdateMgr_stub/update_mgr_stub.c
	PROPERTIES COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;UPDATE_MGR_STUB_VSH;UPDATE_MGR_STUB_ALL_CALLS"
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder"
)
set_source_files_properties(
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/sdk/target/src/sha256/sha256.S
	${PSP2_SRC}/sys/sdk/target/src/md5/md5.S
	${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
)
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i64mod.c
	PROPERTIES COMPILE_OPTIONS -Xssp=all
)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/sfo.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0;-Xrelaxalias=1"
)
set_source_files_properties(${gd_zlib}/zutil.c PROPERTIES
	COMPILE_OPTIONS "-include;${gd_br}/zlib_weak_alloc.h"
)
set_source_files_properties(${gd_br}/backup_restore_tar_header.cpp PROPERTIES
	COMPILE_DEFINITIONS DIRECTORY_ARCHIVE_QUIET_DUMP
)
set_source_files_properties(${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/furl_stack.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=28"
)
set_source_files_properties(psv_hmac.cpp vmc_core.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=0"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/bgdl_patch_client.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=0"
	COMPILE_DEFINITIONS "PAF_VECTOR_INLINE_DTOR"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/game_update.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=0"
	COMPILE_DEFINITIONS
		"GAME_UPDATE_TERM_EX;sceHttpCreateTemplate=sceMtpHttpWrapperCreateTemplate;sceHttpDeleteTemplate=sceMtpHttpWrapperDeleteTemplate;sceHttpSetConnectTimeOut=sceMtpHttpWrapperSetConnectTimeOut;sceHttpSetRecvTimeOut=sceMtpHttpWrapperSetRecvTimeOut;sceHttpSetSendTimeOut=sceMtpHttpWrapperSetSendTimeOut;sceHttpRemoveRequestHeader=sceMtpHttpWrapperRemoveRequestHeader;sceHttpsEnableOptionPrivate=sceMtpHttpsWrapperEnableOptionPrivate;sceHttpsDisableOptionPrivate=sceMtpHttpsWrapperDisableOptionPrivate;SceHttp_53B722F2=sceMtpHttpWrapperSetProxy;sceHttpSetAuthInfoCallback=sceMtpHttpWrapperSetAuthInfoCallback;sceHttpCreateConnectionWithURL=sceMtpHttpWrapperCreateConnectionWithURL;sceHttpDeleteConnection=sceMtpHttpWrapperDeleteConnection;sceHttpCreateRequestWithURL=sceMtpHttpWrapperCreateRequestWithURL;sceHttpDeleteRequest=sceMtpHttpWrapperDeleteRequest;sceHttpSendRequest=sceMtpHttpWrapperSendRequest;sceHttpGetStatusCode=sceMtpHttpWrapperGetStatusCode;sceHttpGetResponseContentLength=sceMtpHttpWrapperGetResponseContentLength;sceHttpReadData=sceMtpHttpWrapperReadData;sceHttpAbortRequest=sceMtpHttpWrapperAbortRequest"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/src/np/community/np_community_xml.cpp PROPERTIES
	COMPILE_DEFINITIONS NP_COMMUNITY_INLINE_BASE64_ENCODE
	COMPILE_OPTIONS "-Xautoinlinesize=0"
)
set_source_files_properties(
	${gd_os}/np_ubs.cpp
	${gd_os}/np_ubs_client.cpp
	${gd_os}/directory_archive.cpp
	${gd_os}/plus_local_backup.cpp
	${gd_os}/plus_auto_upload_app.cpp
	${gd_os}/plus_auto_upload_sd.cpp
	${gd_os}/plus_savedata_exec.cpp
	${PSP2_SRC}/vsh/app/shell/src/npdrm_package/npdrm_install_api.cpp
	${PSP2_SRC}/vsh/cdlg/src/netcheck_dialog/nc_sysupchk_plugin.cpp
	gamedata_mtp_http.cpp
	new_indicator_toast.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/popup_list.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=0"
	COMPILE_DEFINITIONS "POPUP_LIST_CDLG_HASHES;POPUP_LIST_NO_FOCUS_SHAPE_PUSH_BACK;POPUP_LIST_USE_PAF_SHOW_HELD;POPUP_LIST_INLINE_COL_DTOR;PAF_HANDLER_NOINLINE_CB;PAF_HANDLER_NOINLINE_INTERVAL;PAF_WIDGET_NOINLINE_HIDE"
)
set_source_files_properties(host_export_view.cpp PROPERTIES
	COMPILE_DEFINITIONS "FILELIST_NOINLINE_SEGMENT_CTOR;PAF_VECTOR_INLINE_DTOR"
	COMPILE_OPTIONS "-Xnoinline=_ZN3paf2ui8filelist19SegmentListAccessor11OptionParamC1ENS0_8ListView10LayoutTypeEPNS0_6WidgetEbb"
)
set_source_files_properties(
	host_import_view.cpp
	host_export_action_bar.cpp
	host_import_group_view.cpp
	job_show_copy_errors.cpp
	host_error_log_view.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_VECTOR_INLINE_DTOR"
)

target_link_options(vs0_vsh_game_gamedata_plugin PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=_Z15MsgDialogFormatPKwS0_S0_S0_S0_S0_S0_S0_S0_S0_S0_S0_=_Z15shellFormatTextPKwS0_S0_S0_S0_S0_S0_S0_S0_S0_S0_S0_
	-Wl,--defsym=_Z22SigninExtFormatMessagePKwS0_S0_S0_S0_S0_S0_S0_S0_S0_S0_S0_=_Z15shellFormatTextPKwS0_S0_S0_S0_S0_S0_S0_S0_S0_S0_S0_
	-Wl,--defsym=SceLsdb_A6D8772C=_ZN15AppInfoSClientGC1Ev
	-Wl,--defsym=SceLsdb_E2101B03=_ZN15AppInfoSClientGD1Ev
	-Wl,--defsym=SceLsdb_E90B81CD=_ZN15AppInfoSClientG10InitializeEv
	-Wl,--defsym=SceLsdb_7AF9008C=_ZN15AppInfoSClientG13FindTitleIconEPKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEPNS0_6common9SharedPtrI8LsdbIconEEb
	-Wl,--defsym=SceLsdb_D239031A=_ZN15AppInfoSClientG10GetAppInfoEPKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEPNS0_6common9SharedPtrINS0_3mapIj9LsdbValueNS0_4lessIjEENS4_ISC_EEEEEE
	-Wl,--defsym=SceLsdb_76B75713=_ZN15AppInfoSClientG10FindTitlesEP18LsdbQueryConditionPN3paf6vectorINS2_12basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEENS7_IS9_EEEEj
	-Wl,--defsym=_Z44SceThreadmgrCoredumpTime_sceKernelExitThreadi=SceThreadmgrCoredumpTime_sceKernelExitThread
	-Wl,--defsym=_Z21gamedataDeleteJobItemPN3paf3job7JobItemE=_ZN3paf6common9SharedPtrI23GetContentInfoSourceJobE14DefaultDeleterEPS2_
	-Wl,--undefined=_Z12psvStubZero0v
	-Wl,--undefined=_Z15psvSha1InitWrapP14SceSha1Context
	-Wl,--undefined=_Z16psvSha1FinalWrapP14SceSha1ContextPv
	-Wl,--undefined=_Z17psvHmacSha1DigestPvPKvjS1_j
	-Wl,--undefined=_Z17psvSha1UpdateWrapP14SceSha1ContextjPKv
	-Wl,--undefined=_Z20psvAesCbcDecryptWrapPhPKhjPKviS1_
	-Wl,--undefined=_Z20psvAesCbcEncryptWrapPhPKhjPKviS1_
	-Wl,--undefined=_Z27onCancelBackupConfirmButtoniiPv
	-Wl,--undefined=_ZN19GameDataLicenseInfo5ResetEv
	-Wl,--undefined=_ZN19HostExportActionBar15OnToastCompleteEPv
	-Wl,--undefined=_ZN19HostExportActionBar9ShowToastEj
	-Wl,--undefined=_ZN49_GLOBAL__N__25_content_detail_dialog_cpp_e7d7bb9923HeaderDetailItemFactory6CreateERN3paf2ui8listview11ItemFactory11CreateParamE
	-Wl,--undefined=_ZN49_GLOBAL__N__25_content_detail_dialog_cpp_e7d7bb9923HeaderDetailItemFactoryD0Ev
	-Wl,--undefined=_ZN49_GLOBAL__N__25_content_detail_dialog_cpp_e7d7bb9923HeaderDetailItemFactoryD1Ev
	-Wl,--undefined=__divsi3
	-Wl,--undefined=__divdi3
	-Wl,--undefined=gamedataPsvHmacOneShot
	-Wl,--undefined=sceFiosOverlayAddForProcess02
	-Wl,--undefined=sceFiosOverlayGetInfoForProcess02
	-Wl,--undefined=sceFiosOverlayGetList02
	-Wl,--undefined=sceFiosOverlayGetRecommendedScheduler02
	-Wl,--undefined=sceFiosOverlayModifyForProcess02
	-Wl,--undefined=sceFiosOverlayRemoveForProcess02
	-Wl,--undefined=sceFiosOverlayResolveSync02
	-Wl,--undefined=sceFiosOverlayResolveWithRangeSync02
	-Wl,--undefined=sceFiosOverlayThreadIsDisabled02
	-Wl,--undefined=sceFiosOverlayThreadSetDisabled02
	-Wl,--undefined=sceHmacSha256BlockInit
	-Wl,--undefined=sceHmacSha256BlockResult
	-Wl,--undefined=sceHmacSha256BlockUpdate
	-Wl,--undefined=sceMd5Digest
	-Wl,--undefined=sceNpDrmCheckActData
	-Wl,--undefined=sceNpDrmCheckDrmReset
	-Wl,--undefined=sceNpDrmGetRifNameForInstall
	-Wl,--undefined=sceNpDrmPackageInstallFinished
	-Wl,--undefined=sceNpDrmPackageInstallStarted
	-Wl,--undefined=sceNpDrmPackageUninstallFinished
	-Wl,--undefined=sceNpDrmPackageUninstallStarted
	-Wl,--undefined=sceNpDrmRemoveActData
	-Wl,--undefined=sceNpDrmSaveDataFormatFinished
	-Wl,--undefined=sceNpDrmSaveDataFormatStarted
	-Wl,--undefined=sceNpDrmSaveDataInstallFinished
	-Wl,--undefined=sceNpDrmSaveDataInstallStarted
	-Wl,--undefined=vmcCatStr
	-Wl,--undefined=vmcChmod
	-Wl,--undefined=vmcFormat
	-Wl,--undefined=vmcFormatCard
	-Wl,--undefined=vmcGetCardIdWrap
	-Wl,--undefined=vmcLibInit
	-Wl,--undefined=vmcLibLock
	-Wl,--undefined=vmcLibTerm
	-Wl,--undefined=vmcReadU64
	-Wl,--undefined=vmcRenameEntry
	-Wl,--undefined=vmcSetCardIdWrap
	-Wl,--undefined=vmcStat
	-Wl,--undefined=vmcWriteU64
	-Wl,--undefined=vshAppMgrLocalBackupGetOfflineId
	-Wl,--undefined=vshAppMgrLocalBackupVerifyOfflineHeader
	-Wl,--undefined=vshSblAuthMgrVerifySpsfo
)
if(FW_TYPE STREQUAL "TOOL")
	target_link_options(vs0_vsh_game_gamedata_plugin PRIVATE
		-Wl,--undefined=openConfirmCheckboxDialog
		-Wl,--undefined=_ZN19GameDataLicenseInfo15LoadToolRifInfoERKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE
	)
endif()
set_property(SOURCE gamedata_pipe.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN15ScopedTimeAccumC1EPy+_ZN15ScopedTimeAccumD1Ev+_ZN22GameDataPipeRingBuffer15GetReadableSizeEv+_ZN22GameDataPipeRingBuffer15GetWritableSizeEv+_ZN22GameDataPipeRingBufferD1Ev")
set_property(SOURCE gamedata_psv_util.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z22gamedataPsvParseHeaderPvPP9PsvHeaderPP11PsvMetadataPP11PsvPs1EntryPy+_Z29gamedataPsvInitHeaderPointersPvPP9PsvHeaderPP11PsvMetadataPP11PsvPs1EntryPy")
