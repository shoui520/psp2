# SceDailyCheckerBg (vs0:app/NPXS10079/eboot.bin), built with SNC 3.57 in C++.
enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/app/common/src/bXCe/exports.yml
	vsh/app/common/src/dbutil/exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
	sys/internal/usermode/src/libnet/exports.yml
	sys/internal/kernel/src/compat/exports.yml
	sys/internal/usermode/src/psmkdc/exports.yml
	sys/internal/kernel/src/npdrm/exports.yml
)

set(dc_crt ${PSP2_SRC}/sys/internal/usermode/src/crt)
set(dc_sdk ${PSP2_SRC}/sys/sdk/target)
set(dc_os ${PSP2_SRC}/vsh/app/online_storage/src)
set(dc_br ${PSP2_SRC}/vsh/app/common/src/host_collabo/backup_restore)
set(dc_zlib ${PSP2_SRC}/contrib/zlib-1.2.5)
set(dc_ces ${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src)

psp2_module(vs0_app_NPXS10079_eboot KIND user COMPILER snc SOURCES
	dailychecker_bg_job.cpp
	dailychecker_bg_main.cpp
	dailychecker_bg_util.cpp
	dailychecker_bg_bgdl.cpp
	dailychecker_bg_commerce.cpp
	dailychecker_bg_notify.cpp
	dailychecker_bg_calendar.cpp
	dailychecker_bg_compat.cpp
	compat_info_updater.cpp
	dailychecker_bg_whitelist.cpp
	dailychecker_bg_podl.cpp
	dailychecker_bg_sysupdate.cpp
	dailychecker_bg_trophy.cpp
	dailychecker_bg_psm.cpp
	psm_update.cpp
	dailychecker_bg_updatecheck.cpp
	dailychecker_bg_license.cpp
	dailychecker_bg_aclicense.cpp
	dailychecker_bg_uploadsd.cpp
	dailychecker_bg_remotedl.cpp
	dailychecker_bg_vshbridge.c
	# Confirmed donor TUs
	${PSP2_SRC}/vsh/app/common/src/lsdb_new_event/lsdb_new_event.cpp
	app_common_net.cpp
	${PSP2_SRC}/vsh/app/settings/common/bgdl_client.cpp
	${PSP2_SRC}/vsh/app/settings/system_update_plugin/src/system_update_plugin_viewctrl.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/white_list.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/white_list_util.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/license_server.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/addcont_info.cpp
	${PSP2_SRC}/vsh/app/shell/src/download_plugin/src/podl_cache.cpp
	${PSP2_SRC}/vsh/app/shell/src/download_plugin/src/download_service_drm.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appdb.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_g.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_impl_g.cpp
	${PSP2_SRC}/vsh/app/shell/src/npdrm_package/npdrm_syscalls.cpp
	${PSP2_SRC}/vsh/app/shell/src/npdrm_package/npdrm_install_api.cpp
	${PSP2_SRC}/vsh/app/shell/src/npdrm_package/npdrm_pkg_meta.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/game_update.cpp
	${PSP2_SRC}/vsh/app/game/src/gamedata_plugin/gamedata_patch_util.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/bgdl_patch_client.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/community/np_community_xml.cpp
	${PSP2_SRC}/vsh/app/common/src/np/np_utility/xml.c
	${PSP2_SRC}/vsh/app/common/src/np/np_utility/client.c
	${PSP2_SRC}/vsh/app/common/src/np/np_utility/memory.c
	${PSP2_SRC}/vsh/app/common/src/np/np_utility/request.c
	${PSP2_SRC}/vsh/app/common/src/np/np_utility/title.c
	${PSP2_SRC}/vsh/app/common/src/np/np_utility/trans.c
	${PSP2_SRC}/vsh/app/common/src/np/np_utility/util.c
	${PSP2_SRC}/vsh/app/common/src/np/np_community/np_community.c
	${PSP2_SRC}/vsh/app/common/src/np/np_community/np_community_profile.c
	${PSP2_SRC}/vsh/cdlg/src/npprofile2_dialog/npp2_flbl_json.cpp
	${PSP2_SRC}/vsh/app/common/src/np/np_trophy/np_trophy_runtime.cpp
	${PSP2_SRC}/vsh/app/common/src/np/np_trophy/np_trophy_api.cpp
	${PSP2_SRC}/vsh/app/common/src/np/np_trophy/np_trophy_manager.cpp
	${PSP2_SRC}/vsh/app/common/src/np/np_trophy/np_trophy_ipc.cpp
	${PSP2_SRC}/vsh/app/common/src/np/np_trophy/np_trophy_rpc.cpp
	${PSP2_SRC}/vsh/app/store/checkout/checkout_xml.cpp
	${PSP2_SRC}/vsh/app/store/checkout/checkout_http.cpp
	${PSP2_SRC}/vsh/app/store/checkout/checkout_psm.cpp
	${PSP2_SRC}/vsh/app/store/checkout/checkout_psm_xml.cpp
	${PSP2_SRC}/vsh/app/store/checkout/checkout_ftt_license.cpp
	${PSP2_SRC}/vsh/app/store/checkout/checkout_string.cpp
	${PSP2_SRC}/vsh/app/common/src/bXCe/allocator.cpp
	${PSP2_SRC}/vsh/app/common/src/bXCe/attr.cpp
	${PSP2_SRC}/vsh/app/common/src/bXCe/attribute.cpp
	${PSP2_SRC}/vsh/app/common/src/bXCe/attribute_list.cpp
	${PSP2_SRC}/vsh/app/common/src/bXCe/clib.cpp
	${PSP2_SRC}/vsh/app/common/src/bXCe/document.cpp
	${PSP2_SRC}/vsh/app/common/src/bXCe/mem_allocator.cpp
	${PSP2_SRC}/vsh/app/common/src/bXCe/name_table.cpp
	${PSP2_SRC}/vsh/app/common/src/bXCe/node_list.cpp
	${PSP2_SRC}/vsh/app/common/src/bXCe/parser.cpp
	${PSP2_SRC}/vsh/app/common/src/bXCe/result.cpp
	${PSP2_SRC}/vsh/app/common/src/bXCe/serializer.cpp
	${PSP2_SRC}/vsh/app/common/src/bXCe/stack.cpp
	${PSP2_SRC}/vsh/app/common/src/bXCe/tokenizer.cpp
	${PSP2_SRC}/vsh/app/online_storage/src/plus_savedata_exec.cpp
	${PSP2_SRC}/vsh/app/online_storage/src/plus_auto_upload_app.cpp
	${PSP2_SRC}/vsh/app/online_storage/src/plus_auto_upload_sd.cpp
	${PSP2_SRC}/vsh/app/online_storage/src/plus_local_backup.cpp
	${PSP2_SRC}/vsh/app/online_storage/src/directory_archive.cpp
	${PSP2_SRC}/vsh/app/online_storage/src/directory_archive_create_buf.cpp
	${PSP2_SRC}/vsh/app/online_storage/src/directory_archive_extract_buf.cpp
	${PSP2_SRC}/vsh/app/online_storage/src/plus_file_copy.cpp
	${PSP2_SRC}/vsh/app/online_storage/src/np_ubs.cpp
	${PSP2_SRC}/vsh/app/online_storage/src/np_ubs_client.cpp
	${dc_br}/backup_restore_ring_buffer.cpp
	${dc_br}/backup_restore_tar_header.cpp
	${PSP2_SRC}/vsh/app/game/src/gamedata_plugin/plus_error_log.cpp
	${PSP2_SRC}/vsh/app/shell/sfo.cpp
	${dc_zlib}/inflate.c
	${dc_zlib}/inffast.c
	${dc_zlib}/inftrees.c
	${PSP2_SRC}/sys/internal/usermode/src/libhttp/zlib/checksum.c
	${PSP2_SRC}/sys/internal/usermode/src/libhttp/zlib/checksum_neon.S
	${dc_zlib}/zutil.c
	${dc_zlib}/deflate.c
	${dc_zlib}/trees.c
	${dc_ces}/ces_context.c
	${dc_ces}/UCS/ces_ucs_context.c
	${dc_ces}/UCS/ces_ucs_callback.c
	${dc_ces}/UCS/UTF32_UTF8.c
	${dc_ces}/UCS/UTF8.c
	${dc_ces}/UCS/Str_UTF8_UCS2.c
	${PSP2_SRC}/vsh/app/common/src/console_info/console_info_file.cpp
	${PSP2_SRC}/vsh/app/common/src/console_info/console_info_int.cpp
	${PSP2_SRC}/vsh/app/shell/vshbridge_wrappers.c
	# Runtime, crypto, crt0
	${dc_sdk}/src/sha1/libsha1.c
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${dc_sdk}/src/sha256/libsha256.c
	${dc_sdk}/src/sha256/sha256.S
	${dc_sdk}/src/md5/libmd5.c
	${dc_sdk}/src/md5/md5.S
	${dc_sdk}/src/hmac/sha1.c
	${dc_sdk}/src/hmac/sha256.c
	${dc_sdk}/src/hmac/libhmac.c
	${dc_sdk}/src/base64/base64.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S
	${PSP2_SRC}/sys/internal/usermode/src/driver_us/fios.c
	${dc_sdk}/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	${dc_sdk}/lib/libSceSblSsUpdateMgr_stub/update_mgr_stub.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i64mod.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${dc_crt}/crt0_main.c
	${dc_crt}/crt0_start.S
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
)

target_include_directories(vs0_app_NPXS10079_eboot BEFORE PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${PSP2_SRC}"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/src"
	"${PSP2_SRC}/vsh/app/common/include"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/app/online_storage/src"
	"${PSP2_SRC}/vsh/app/shell"
	"${PSP2_SRC}/vsh/app/shell/src"
	"${PSP2_SRC}/vsh/app/shell/src/livespace_db"
	"${PSP2_SRC}/vsh/app/shell/src/download_plugin/src"
	"${PSP2_SRC}/vsh/app/game/game_plugin"
	"${PSP2_SRC}/vsh/app/settings/common"
	"${PSP2_SRC}/vsh/cdlg/src"
	"${PSP2_SRC}/vsh/cdlg/src/friendlist_dialog"
	"${PSP2_SRC}/vsh/cdlg/src/friendlist2_dialog/src"
	"${PSP2_SRC}/vsh/app/safemode"
	"${PSP2_SRC}/vsh/app/shell/src/np/trophy"
	"${PSP2_SRC}/vsh/app/common/src/np/np_trophy"
	"${PSP2_SRC}/vsh/app/common/src/np/np_utility"
	"${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin"
	"${PSP2_SRC}/vsh/app/store/checkout"
	"${PSP2_SRC}/vsh/app/game/src/gamedata_plugin"
	"${PSP2_SRC}/vsh/app/common/src/host_collabo/backup_restore"
	"${dc_zlib}"
	"${PSP2_SRC}/cmake/compat/zlib"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/sys/internal/usermode/src"
	"${PSP2_SRC}/sys/internal/include"
	"${dc_sdk}/lib/libSceSysmodule_stub"
)

target_compile_definitions(vs0_app_NPXS10079_eboot PRIVATE
	PSP2_STRIP_UNUSED
	APP_COMMON_NET_NP
	NP_UBS_CHILD_SIZES
	NP_TROPHY_NAMED_HEAP
	BGDL_CLIENT_ENABLE_TASK_DETAIL
	CHECKOUT_XML_NOINLINE_RESET_BUFFER
	CHECKOUT_HTTP_UPDATER
	DIRECTORY_ARCHIVE_RESTORE_PATH
	DIRECTORY_ARCHIVE_SKIP_SEALED_KEY
	DIRECTORY_ARCHIVE_SHARED_BUFFERS
	CONSOLE_INFO_ENABLE_READ
	DOWNLOAD_SERVICE_PODL_EXTRA
	GAME_ADDCONT_INFO_ENABLE_READ
	LSDB_DAILYCHECKER_EXTRA
	LSDB_GAMEDATA_EXTRA
	NPP2_FLBL_JSON_ENABLE_PARSE
	NPP2_FLBL_JSON_ENABLE_ARRAY_UINT64
	NPP2_FLBL_JSON_INLINE_ASSIGN
	PLUS_AUTO_UPLOAD_ENABLE_READ
	PLUS_AUTO_UPLOAD_ENABLE_ERROR_LOG
	PLUS_INLINE_INIT_LANGUAGE
	PLUS_USE_BXCE_MEM_ALLOCATOR
	PLUS_LOCAL_BACKUP_ENABLE_FULL
	PLUS_EXPORT_LOCAL_SAVE_PATH
	sceClibMemcpy=sceClibMemcpy_safe
)

target_link_options(vs0_app_NPXS10079_eboot PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--defsym,ScePafStdc__Znwj=_Znwj
	-Wl,--defsym,ScePafStdc__ZdlPv=_ZdlPv
	-Wl,--defsym,ScePafStdc___aeabi_atexit=__aeabi_atexit
	-Wl,--defsym=SceLsdb_A6D8772C=_ZN15AppInfoSClientGC1Ev
	-Wl,--defsym=SceLsdb_E2101B03=_ZN15AppInfoSClientGD1Ev
	-Wl,--defsym=SceLsdb_E90B81CD=_ZN15AppInfoSClientG10InitializeEv
	-Wl,--defsym=SceLsdb_7AF9008C=_ZN15AppInfoSClientG13FindTitleIconEPKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEPNS0_6common9SharedPtrI8LsdbIconEEb
	-Wl,--defsym=SceLsdb_D239031A=_ZN15AppInfoSClientG10GetAppInfoEPKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEPNS0_6common9SharedPtrINS0_3mapIj9LsdbValueNS0_4lessIjEENS4_ISC_EEEEEE
	-Wl,--defsym=SceIpmi_1372C7B7=_ZN11BlockingIpc6Client9getClientEv
	-Wl,--defsym=SceIpmi_296D44D4=_ZN11BlockingIpc6Client13getBufferSizeEPKNS0_6ConfigE
	-Wl,--defsym=SceIpmi_7C002FEC=_ZN11BlockingIpc6Client16beginBlockingIpcEiPNS0_6HandleE
	-Wl,--defsym=SceIpmi_7E079E19=_ZN11BlockingIpc6Client15waitBlockingIpcEPKNS0_6HandleEPj
	-Wl,--undefined=_stop
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv
	-Wl,--undefined=sceSysmoduleUnloadModuleInternalWithArgUser
	# Unreferenced static-library functions linked by Sony without --gc-sections
	-Wl,--undefined=sceMd5Digest
	-Wl,--undefined=sceBase64Decoder
	-Wl,--undefined=sceHmacSha1BlockInit
	-Wl,--undefined=sceHmacSha1BlockUpdate
	-Wl,--undefined=sceHmacSha1BlockResult
	-Wl,--undefined=sceAesScheduleKey
	-Wl,--undefined=sceAesEncrypt
	-Wl,--undefined=sceAesDecrypt
	-Wl,--undefined=sceNpDrmCheckDrmReset
	-Wl,--undefined=sceNpDrmGetFixedRifName
	-Wl,--undefined=sceNpDrmGetRifNameForInstall
	-Wl,--undefined=sceNpDrmRemoveActData
	-Wl,--undefined=sceNpDrmPackageDecrypt
	-Wl,--undefined=sceNpDrmPackageTransform
	-Wl,--undefined=sceNpDrmPackageInstallStarted
	-Wl,--undefined=sceNpDrmPackageInstallFinished
	-Wl,--undefined=sceNpDrmPackageUninstallStarted
	-Wl,--undefined=sceNpDrmPackageUninstallFinished
	-Wl,--undefined=sceNpDrmSaveDataInstallStarted
	-Wl,--undefined=sceNpDrmSaveDataInstallFinished
	-Wl,--undefined=sceNpDrmSaveDataFormatStarted
	-Wl,--undefined=sceNpDrmSaveDataFormatFinished
	-Wl,--undefined=sceFiosOverlayAddForProcess02
	-Wl,--undefined=sceFiosOverlayRemoveForProcess02
	-Wl,--undefined=sceFiosOverlayGetInfoForProcess02
	-Wl,--undefined=sceFiosOverlayModifyForProcess02
	-Wl,--undefined=sceFiosOverlayGetList02
	-Wl,--undefined=sceFiosOverlayResolveSync02
	-Wl,--undefined=sceFiosOverlayResolveWithRangeSync02
	-Wl,--undefined=sceFiosOverlayThreadSetDisabled02
	-Wl,--undefined=sceFiosOverlayThreadIsDisabled02
	-Wl,--undefined=sceFiosOverlayGetRecommendedScheduler02
	-Wl,--undefined=vshSblAimgrGetConsoleId
	-Wl,--undefined=vshSblAuthMgrVerifySpsfo
	-Wl,--undefined=vshAppMgrCloudDataDstCreateMount
	-Wl,--undefined=vshAppMgrCloudDataVerifyHeader
	-Wl,--undefined=vshAppMgrLocalBackupVerifyOfflineHeader
)

set_source_files_properties(${dc_crt}/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit"
)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x80000;PAF_PRX_LOADER_STUB_SYSMODULE"
)
set_source_files_properties(
	${dc_sdk}/src/sha1/libsha1.c
	${dc_sdk}/src/sha256/libsha256.c
	${dc_sdk}/src/md5/libmd5.c
	${dc_sdk}/src/hmac/sha1.c
	${dc_sdk}/src/hmac/sha256.c
	${dc_sdk}/src/hmac/libhmac.c
	${dc_sdk}/src/base64/base64.c
	${PSP2_SRC}/sys/internal/usermode/src/driver_us/fios.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	${dc_sdk}/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)
set_source_files_properties(
	${dc_sdk}/lib/libSceSblSsUpdateMgr_stub/update_mgr_stub.c
	PROPERTIES COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;UPDATE_MGR_STUB_VSH;UPDATE_MGR_STUB_ALL_CALLS"
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder"
)
set_source_files_properties(
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${dc_sdk}/src/sha256/sha256.S
	${dc_sdk}/src/md5/md5.S
	${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
)
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i64mod.c
	PROPERTIES COMPILE_OPTIONS -Xssp=all
)
set_source_files_properties(
	compat_info_updater.cpp
	psm_update.cpp
	dailychecker_bg_whitelist.cpp
	dailychecker_bg_podl.cpp
	dailychecker_bg_sysupdate.cpp
	dailychecker_bg_updatecheck.cpp
	dailychecker_bg_remotedl.cpp
	${PSP2_SRC}/vsh/app/common/src/np/np_trophy/np_trophy_runtime.cpp
	${PSP2_SRC}/vsh/app/common/src/np/np_trophy/np_trophy_manager.cpp
	${PSP2_SRC}/vsh/app/common/src/np/np_trophy/np_trophy_ipc.cpp
	${PSP2_SRC}/vsh/app/common/src/np/np_trophy/np_trophy_rpc.cpp
	${PSP2_SRC}/vsh/cdlg/src/friendlist_dialog/fl_trophy_client.cpp
	${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/game_update.cpp
	${PSP2_SRC}/vsh/app/shell/src/npdrm_package/npdrm_install_api.cpp
	${PSP2_SRC}/vsh/app/shell/src/download_plugin/src/download_service_drm.cpp
	${PSP2_SRC}/vsh/app/online_storage/src/np_ubs.cpp
	${PSP2_SRC}/vsh/app/online_storage/src/np_ubs_client.cpp
	${PSP2_SRC}/vsh/app/online_storage/src/directory_archive.cpp
	${PSP2_SRC}/vsh/app/online_storage/src/plus_local_backup.cpp
	${PSP2_SRC}/vsh/app/online_storage/src/plus_auto_upload_app.cpp
	${PSP2_SRC}/vsh/app/online_storage/src/plus_auto_upload_sd.cpp
	${PSP2_SRC}/vsh/app/online_storage/src/plus_savedata_exec.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0
)
set_property(SOURCE ${PSP2_SRC}/vsh/app/common/src/np/np_trophy/np_trophy_api.cpp APPEND PROPERTY COMPILE_OPTIONS
	"-Xinline=_Z25openTitleSessionWithRetryP6RefPtrI17NpTrophyHandleObjEiiyPi" "-Xnoinline=_Z9checkInitv")
set_property(SOURCE dailychecker_bg_trophy.cpp APPEND PROPERTY COMPILE_OPTIONS
	"-Xnoinline=_Z18dcTrophyClientTermv+_Z18dcTrophyClientInitv")
set_property(SOURCE dailychecker_bg_uploadsd.cpp APPEND PROPERTY COMPILE_OPTIONS
	"-Xnoinline=_ZN18UploadSdBackupList14FinalizeBackupERKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEES8_y+_Z19uploadSdPrepareListPN3paf6vectorI13PlusSdusEntryNS_9allocatorIS1_EEEE+_Z26uploadSdShouldDisableTitlei+_Z22uploadSdSeedPendingLogRKN3paf6vectorI13PlusSdusEntryNS_9allocatorIS1_EEEE+_Z22uploadSdIsValidTitleIdRKN3paf12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEE+_Z23uploadSdUploadWithMtimePK17PlusSaveAppTargetPhPN3paf12basic_stringIcNS3_11char_traitsIcEENS3_9allocatorIcEEEEPy+_Z25uploadSdLoadTelephonyUtilv+_Z27uploadSdUnloadTelephonyUtilv+_Z25uploadSdSetSessionExpiredv+_Z28uploadSdNotifyBackupFinishedRKN3paf12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEE+_ZN18UploadSdBackupListC1Ev+_ZN3paf6vectorI20UploadSdBackupTargetNS_9allocatorIS1_EEED1Ev+_ZN18UploadSdBackupList12DeleteBackupERKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE+_ZNK18UploadSdBackupList8ContainsERKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE+_ZNK18UploadSdBackupList14GetStorageTypeERKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE")
set_property(SOURCE dailychecker_bg_psm.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z7psmInitv+_Z7psmTermv+_Z9psmFinishi+_Z18psmInitKdcAndCheckv")
set_property(SOURCE dailychecker_bg_license.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z9licFinishi")
set_property(SOURCE dailychecker_bg_aclicense.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z11acLicFinishi+_Z17acUpdateAllDrivesv")
set_property(SOURCE dailychecker_bg_bgdl.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN17DcBgdlClientGuardC1Ev")
set_property(SOURCE ${PSP2_SRC}/vsh/app/store/checkout/checkout_psm_xml.cpp
	APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN15CheckoutXmlBaseD2Ev")
set_property(SOURCE dailychecker_bg_remotedl.cpp ${PSP2_SRC}/vsh/cdlg/src/npprofile2_dialog/npp2_flbl_json.cpp
	APPEND PROPERTY COMPILE_DEFINITIONS "PAF_MAP_INLINE_INDEX")
set_property(SOURCE dailychecker_bg_remotedl.cpp dailychecker_bg_podl.cpp
	APPEND PROPERTY COMPILE_DEFINITIONS "PAF_LIST_INLINE_POP_FRONT")
set_property(SOURCE dailychecker_bg_remotedl.cpp dailychecker_bg_podl.cpp ${PSP2_SRC}/vsh/app/shell/src/download_plugin/src/podl_cache.cpp
	APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN12PodlTempFileC1EPKc+_ZN12PodlTempFile7GetPathEv")
set_property(SOURCE dailychecker_bg_updatecheck.cpp
	APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN3paf5_TreeINS_12_Tmap_traitsIj9LsdbValueNS_4lessIjEEEEE4findERKj")
if(FW STREQUAL "3.650.011-TOOL")
	set_property(SOURCE ${PSP2_SRC}/vsh/app/common/src/np/np_trophy/np_trophy_runtime.cpp
		APPEND PROPERTY COMPILE_DEFINITIONS "NP_TROPHY_NO_DEBUG_MODE")
endif()
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/game_update.cpp PROPERTIES
	COMPILE_DEFINITIONS GAME_UPDATE_TERM_EX
)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/src/patch_chk_plugin/bgdl_patch_client.cpp PROPERTIES
	COMPILE_DEFINITIONS "BGDL_PATCH_USE_SHARED_CLIENT;PAF_VECTOR_INLINE_DTOR"
	COMPILE_OPTIONS -Xautoinlinesize=16
)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/src/np/community/np_community_xml.cpp PROPERTIES
	COMPILE_DEFINITIONS NP_COMMUNITY_INLINE_BASE64_ENCODE
	COMPILE_OPTIONS -Xautoinlinesize=0
)
set_property(SOURCE ${PSP2_SRC}/vsh/app/game/src/gamedata_plugin/plus_error_log.cpp
	APPEND PROPERTY COMPILE_DEFINITIONS PLUS_ERROR_LOG_STRING_PATHS PAF_STRING_NOINLINE_CTOR_CSTR)
set_source_files_properties(dailychecker_bg_main.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z18dcDispatchAppParamPN3paf3job8JobQueueEPKc"
)
set_source_files_properties(${dc_br}/backup_restore_tar_header.cpp PROPERTIES
	COMPILE_DEFINITIONS DIRECTORY_ARCHIVE_QUIET_DUMP
)
set_source_files_properties(${dc_zlib}/zutil.c PROPERTIES
	COMPILE_OPTIONS "-include;${dc_br}/zlib_weak_alloc.h"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/sfo.cpp PROPERTIES
	COMPILE_DEFINITIONS SFO_SORT_ENTRIES_INLINE
	COMPILE_OPTIONS "-Xautoinlinesize=0;-Xrelaxalias=1"
)
set_source_files_properties(${PSP2_SRC}/vsh/cdlg/src/friendlist_dialog/fl_trophy_client.cpp PROPERTIES
	COMPILE_DEFINITIONS PAF_VECTOR_INLINE_WSTRING_DTOR
)
