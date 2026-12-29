enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/app/common/src/bXCe/exports.yml
	vsh/app/common/src/dbutil/exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
	vsh/app/common/src/sqlite/exports.yml
	vsh/app/shell/src/trigger_util/exports.yml
	vsh/app/shell/src/liblocation/src/location_internal/exports.yml
	vsh/app/common/src/np/np_manager/exports.yml
	vsh/app/common/src/np/np_utility/exports.yml
)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	main.cpp
	near_bg_service_server.cpp
	near_bg_gift_downloader.cpp
	checkin_runner.cpp
	auto_checkin_trigger.cpp
	auto_checkin_param.cpp
	eula_url.cpp
	eula_downloader.cpp
	locale_num_fmt.cpp
	livearea_updater.cpp
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_start.S
	../core/geo_data_search_op.cpp
	../core/near_checkin_service.cpp
	../core/near_core.cpp
	../core/near_debug_import.cpp
	../core/near_gift_downloader.cpp
	../core/near_gift_server_api.cpp
	../core/near_lists_mgr.cpp
	../core/near_op_handler.cpp
	../core/near_server_api.cpp
	../core/near_status_update_op.cpp
	../core/near_title_filter.cpp
	../core/near_xml_http.cpp
	../auto_location/location_recorder.cpp
	../near_common/near_common_util.cpp
	../near_common/near_common_ext.cpp
	../near_common/near_db_helpers.cpp
	../near_common/near_debug_flags.cpp
	../near_common/near_db_migrator.cpp
	../near_common/near_db_manager.cpp
	../near_common/near_gift_path.cpp
	../near_common/title_app_data_mount.cpp
	../near_common/preservation_inifile.cpp
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/memory.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/scanner.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/string.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/file.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/temp_file.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/buffered_file.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/processor.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/exports.cpp
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
	${PSP2_SRC}/vsh/app/common/src/playlog/playlog_service_ipc_client.cpp
	${PSP2_SRC}/vsh/app/common/src/dbsetup/dbsetup.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appdb.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_g.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_impl_g.cpp
	${PSP2_SRC}/sys/sdk/target/src/base64/base64.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	${PSP2_SRC}/vsh/app/common/src/np/np_community/np_community.c
	${PSP2_SRC}/vsh/app/common/src/np/np_community/np_community_profile.c
)
target_include_directories(${PSP2_TARGET} PRIVATE
	"${PSP2_SRC}"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/app/common/src/bXCe"
	"${PSP2_SRC}/vsh/app/common/src/dbutil"
	"${PSP2_SRC}/vsh/app/common/src/sqlite"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/sys/sdk/target/include"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub"
)
target_compile_definitions(${PSP2_TARGET} PRIVATE
	PSP2_STRIP_UNUSED
	INI_FILE_PROCESSOR_STATIC
	DBSETUP_STATIC
	LSDB_GAMEDATA_EXTRA
	LSDB_DAILYCHECKER_EXTRA
)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--defsym,ScePafStdc__Znwj=_Znwj
	-Wl,--defsym,ScePafStdc__ZdlPv=_ZdlPv
	-Wl,--undefined=sceSysmoduleUnloadModuleInternalWithArgUser
	-Wl,--undefined=_stop
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv
)
# Keep near_common::existsFile out-of-line in isFormatting() like Sony
set_source_files_properties(../near_common/near_common_ext.cpp PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=16)
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i64ops.c PROPERTIES
	COMPILE_OPTIONS -Xssp=all)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/file.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/exports.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=16
)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x100000;PAF_PRX_LOADER_STUB_SYSMODULE"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-fno-function-sections"
)
set_source_files_properties(${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
)
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections"
)
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/base64/base64.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder"
)
set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit"
)
set_source_files_properties(near_bg_service_server.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN19NearBGServiceServer10InitializeEv+_ZN19NearBGServiceServer8FinalizeEv+_ZN19NearBGServiceServer3RunEv+_ZN19NearBGServiceServer8ShutdownEv+_ZN19NearBGServiceServer13DispatchAsyncEv+_ZN19NearBGServiceServer27HandleGetItemDownloadStatusEPN4IPMI7SessionEP22NearItemDownloadStatus+_ZN19NearBGServiceServer24HandleCancelItemDownloadEPN4IPMI7SessionE+_ZN19NearBGServiceServer22HandleGetCheckinStatusEPN4IPMI7SessionEP17NearCheckinStatus+_ZN19NearBGServiceServer19HandleCancelCheckinEPN4IPMI7SessionE+_ZN19NearBGServiceServer13HandleGetModeEPN4IPMI7SessionEPi+_ZN19NearBGServiceServer12HandleIsBusyEPN4IPMI7SessionEPb+_ZN19NearBGServiceServer14HandleGetReadyEPN4IPMI7SessionEP18NearBGServiceReady"
)
set_source_files_properties(main.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z20setNetCtlAutoConnectb+_Z19nearBgSdkUpdateTermv+_Z32nearBgSdkUpdateIsCancelRequestedv+_Z23nearBgSdkUpdateSetErrori+_Z27nearBgSdkUpdateSetCompletedb+_Z18checkContentRatingv+_Z14checkUx0ExistsPN11near_common10DebugFlagsEPb+_Z16checkHost0ExistsPN11near_common10DebugFlagsEPb+_Z15updateDummyModePN11near_common10DebugFlagsE"
)
set_source_files_properties(auto_checkin_trigger.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN20auto_checkin_trigger18truncateToMidnightEPK10SceRtcTickPS0_"
)
set_source_files_properties(checkin_runner.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z33nearUpdateDiscoverStatusTimestampv+_Z33nearUpdateDownloadStatusTimestampv+_Z24nearUpdateLiveAreaStatusv+_Z13runManualPostP8NearCoreRKN3paf12basic_stringIcNS1_11char_traitsIcEENS1_9allocatorIcEEEE+_Z15runDiscoverOnlyP8NearCoreb"
)
set_source_files_properties(../core/near_status_update_op.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN25NearStatusUpdateOpHandler16ReadStatusCountsEPiS0_S0_S0_+_ZN25NearStatusUpdateOpHandler20UpdateLastUpdateTimeEv+_ZN25NearStatusUpdateOpHandler24IncrementActivityUpdatesEv+_ZN25NearStatusUpdateOpHandler17LoadFriendUserIdsEPN3paf4listINS0_12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEENS5_IS7_EEEE+_ZN25NearStatusUpdateOpHandler11SyncFriendsEPN3paf4listINS0_12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEENS5_IS7_EEEESB_"
)
set_source_files_properties(../core/near_gift_server_api.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z24formatGiftTransferLogXmlPK19NearGiftTransferLog+_Z16encodeGiftInfoV1PK12NearGiftInfoPN3paf12basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEE+_Z16encodeGiftInfoV2PK12NearGiftInfoPN3paf12basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEE+_Z16decodeGiftInfoV1P12NearGiftInfoRKN3paf6vectorIhNS1_9allocatorIhEEEE+_Z16decodeGiftInfoV2P12NearGiftInfoRKN3paf6vectorIhNS1_9allocatorIhEEEE"
)
set_source_files_properties(../core/near_title_filter.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN15NearTitleFilter8FinalizeEv"
)
set_source_files_properties(../core/near_xml_http.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN10NearOpBaseC2Ev+_ZN10NearOpBaseD1Ev+_ZN10NearOpBaseD2Ev+_Z16nearMakeEntryKeyPN11near_common13NearDbManagerEix+_Z14containsUserIdRKN3paf12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEEPNS_4listIS5_NS3_IS5_EEEE+_Z12insertFriendiPKc+_Z12deleteFriendiPKc+_Z15updateTitleInfoPKcPK20NearTmdbTitleInfoRaw+_Z24insertPendingTitleRecordPKc+_Z14loadUserIdListiPN3paf4listINS_12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEENS3_IS5_EEEE+_Z19insertTitleMineInfoPN6dbutil10ConnectionEPKcPK20NearTmdbTitleInfoRawP10SceRtcTick+_Z19updateTitleMineInfoPN6dbutil10ConnectionEPKcPK20NearTmdbTitleInfoRawP10SceRtcTick+_Z27updateTitleMineLastPlayTimePN6dbutil10ConnectionEPKcP10SceRtcTick"
)
set_source_files_properties(../core/near_lists_mgr.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN20NearTitleInfoFetcher14FetchTitleInfoEPKcP20NearTmdbTitleInfoRawiPii"
)
set_source_files_properties(../core/geo_data_search_op.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN22GeoDataSearchOpHandler19queryTypeToRankTypeEi+_ZN22GeoDataSearchOpHandler9queryRankEP16NearPlaylogQuery"
)
set_source_files_properties(../core/near_checkin_service.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN3paf4listI17NearPositionEntryNS_9allocatorIS1_EEED1Ev+_ZN3paf4listI20NearContentPostEntryNS_9allocatorIS1_EEED1Ev+_ZN23NearContentsStatsResultC1Ev+_ZN23NearContentsStatsResultD1Ev+_ZN18NearCheckinService16loadAllFriendIdsEPN3paf4listINS0_12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEENS5_IS7_EEEE"
)
set_source_files_properties(livearea_updater.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z18sendLiveAreaFramesPPKcb"
)
set_source_files_properties(auto_checkin_param.cpp ../core/near_debug_import.cpp PROPERTIES
	COMPILE_OPTIONS "-Xinlinemaxsize=12000;-Xinline=_ZN3paf6vectorINS_6common6StringENS_9allocatorIS2_EEED1Ev"
)
set_source_files_properties(../core/near_gift_downloader.cpp PROPERTIES
	COMPILE_OPTIONS "-Xinlinemaxsize=12000;-Xnoinline=_ZN3paf4listI16NearGiftUserInfoNS_9allocatorIS1_EEED1Ev;-Xinline=_ZN12NearGiftInfoD1Ev+_ZN3paf6common9SharedPtrINS_4FileEED1Ev"
)
set_source_files_properties(../near_common/near_common_util.cpp PROPERTIES
	COMPILE_DEFINITIONS PAF_VECTOR_FILL_INLINE
)
set_source_files_properties(../core/near_server_api.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN3paf6vectorI21NearContentsStatEntryNS_9allocatorIS1_EEE9push_backERKS1_+_ZN3paf6vectorI21NearContentsStatEntryNS_9allocatorIS1_EEE5clearEv"
)
