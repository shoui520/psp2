enable_language(CXX)
# SceShell (vs0:vsh/shell/shell.self), built by Sony with SNC 3.57 in C++: the system software's
# shell, with its resident plugins linked in. Its paf imports take libpaf's link names.
# Sony linked SceShell with psp2ld Identical Code Folding (--icf), collapsing identical C++
# destructors, no-op callbacks, mutex/memory helpers and template instantiations to one address.
# GNU ld 2.27 lacks --icf; use ld.lld when available.
find_program(PSP2_LLD ld.lld)
set(SHELL_KEEP_SYMS
	KdcGetActInfo KdcGetRifInfo KdcGetRifKey KdcGetRifName KdcRemoveActData
	_Z13mtpDialogNoopv _Z15mediaDetectNoopv _Z17musicCoreMainNoopv _Z17shellDesIsWeakKeyy
	_Z18mailResidentOnExitv _Z18mailResidentOnInitv _Z19mailResidentAppNoopv _Z20musicCoreConvertNoopv
	_Z20sceNetEthSetLinkModeii _Z21sceNetNotifyLinkStatei _Z21sceNetWlanGetCardInfoiPv
	_Z21sceNetWlanSetWakeScaniPv _Z21shellSvcAppInfoDbNoopv _Z22sceNetWlanGetGpioInputitPj
	_Z22sceNetWlanGetWakePeersiPv _Z22sceNetWlanReadSettingsiPv _Z22sceNetWlanSetWakeAdhociPv
	_Z22shellDesCheckKeyParityy _Z23applauncherHeapReservedv _Z23liveareaInterfaceUnusedv
	_Z23sceNetEthGetPromiscuousiPi _Z23sceNetEthSetPromiscuousii _Z23sceNetWlanGetWakeStatusiPv
	_Z23sceNetWlanSetGpioOutputitj _Z23sceNetWlanWriteSettingsiPv
	_Z23shellSvcDisp_08_DisconnPN4IPMI7SessionE _Z24applauncherInputReservedv
	_Z24pafPrxLoaderUnloadModulejjPvjPi _Z24sceNetWlanClearWakeAdhoci
	_Z24sceNetWlanSetWakeNetworkiPvj _Z25sceNetWlanSetManagementIeiPvj
	_Z25sceNetWlanSetTransmitRateiPv _Z26sceNetWlanAdhocScanAndJoiniPKvPvjPS1_
	_Z26sceNetWlanClearWakeNetworki _Z26sceNetWlanGetChannelConfigiPv
	_Z26sceNetWlanSetChannelConfigiPv _Z28applauncherInterfaceReservedv
	_Z28sceNetWlanReadBackgroundScaniPvjPS_Pj _Z29applauncherChangeInfoReservedv
	_Z29applauncherIconEffectReservedv _Z29sceNetWlanStartBackgroundScaniPvj
	_Z31sceNetWlanGetSecurityPreferenceiPv _Z31sceNetWlanSetSecurityPreferenceiPv
	_Z32sceNetWlanDisableEnergyDetectioni _Z32sceNetWlanGetWakeDiscoveredSsidsiPv
	_Z34sceNetWlanSetEnergyDetectionOffsetis _ZN12power_manage23AuthActionViewInterfaceD1Ev
	_ZN12power_manage24powerManageGetPageWidgetEv _ZN13BgdlSizeAlignC1Eii
	_ZN14HeadingManager14UpdateLocationEPKd _ZN17LiveAreaStatusDlg15OnStatusUpdatedEv
	_ZN17XmlElementHandlerD0Ev _ZN23SystemUpdateDownloadJob10OnFinishedEi
	_ZN24LiveAreaContentParserJob15CancelAndDetachEv _ZN24LiveAreaRequestUpdateJob9CancelJobEv
	_ZN24ProviderGpsEventCloseRaw8DispatchEP16ProviderGpsStateP23ProviderGpsStateMachine
	_ZN25FlyingStartEventTimerStop8DispatchEP16FlyingStartStateP23FlyingStartStateMachine
	_ZN26ProviderGpsEventStopSimple8DispatchEP16ProviderGpsStateP23ProviderGpsStateMachine
	_ZN28ProviderGpsEventStatusClosed8DispatchEP16ProviderGpsStateP23ProviderGpsStateMachine
	_ZN29ProviderGpsEventRestartOnStop8DispatchEP16ProviderGpsStateP23ProviderGpsStateMachine
	_ZN29ProviderGpsEventStatusStarted8DispatchEP16ProviderGpsStateP23ProviderGpsStateMachine
	_ZN30ProviderGpsEventStatusReqStart8DispatchEP16ProviderGpsStateP23ProviderGpsStateMachine
	_ZN31ProviderGpsEventStatusWaitStart8DispatchEP16ProviderGpsStateP23ProviderGpsStateMachine
	_ZN3sce9MusicCore10FilterBaseD0Ev _ZN3sce9MusicCore13PipeInterfaceD0Ev
	_ZN3sce9MusicCore18CodecEventListenerD0Ev _ZN3sce9MusicCore21PipelineEventListenerD0Ev
	_ZN3sce9MusicCore22PositionChangeListenerD0Ev
	_ZN45_GLOBAL__N__21_shell_util_server_cpp_0289778019ShellUtilIntRequestD0Ev
	_ZN45_GLOBAL__N__21_shell_util_server_cpp_0289778019ShellUtilIntRequestD1Ev
	_ZN8filelist27basicVisualizerDeleteObjectEPv
	_ZN9telephony14TelBbmcAdapter16WriteDebugStringEPKc
	_ZN9telephony23TelGeneralLogicMediator10IsComExistEv
	_ZN9telephony23TelGeneralLogicMediator14GetNetworkInfoEPNS_14TelNetworkInfoE
	_ZN9telephony23TelGeneralLogicMediator14GetRoamingInfoEPNS_14TelRoamingInfoE
	_ZN9telephony23TelGeneralLogicMediator14GetSignalLevelEPNS_24TelAntennaLevelThresholdE
	_ZNK3sce9MusicCore8CmdQueue13getTotalBytesEv _sceSfmt19937FillArrayCore
	_stop getargc getargv
	motionCalibAsinf motionCalibAtan2f motionCalibClearMagnCalib motionCalibConvertGyroRaw
	motionCalibGetCurrentOffset motionCalibGetFitPoints motionCalibGetResidual
	motionCalibGetRingSamples motionCalibGetStabilityLevel motionCalibLoadGyroCalib
	motionCalibMeanFloats motionCalibResetFitWindow motionCalibResetStability
	motionCalibSetSpreadRange motionCalibSpherePointError motionCalibVarianceFloats
	motionCalibVec3Distance
	sceFiosKernelOverlayAddForProcess sceFiosKernelOverlayGetInfoForProcess
	sceFiosKernelOverlayGetList sceFiosKernelOverlayGetRecommendedScheduler
	sceFiosKernelOverlayModifyForProcess sceFiosKernelOverlayRemoveForProcess
	sceFiosKernelOverlayResolveWithRangeSync sceFiosKernelOverlayThreadIsDisabled
	sceFiosKernelOverlayThreadSetDisabled sceGpsSelectDevice
	sceNetConfigAddArp sceNetConfigDelArp sceNetConfigDelRoute
	sceNetDhcpGetInfo sceNetDhcpGetLinkLocalInfo
	sceNpDrmCheckActData sceNpDrmPackageInstallFinished sceNpDrmPackageInstallStarted
	sceNpDrmPackageUninstallFinished sceNpDrmPackageUninstallStarted
	sceNpDrmPresetRifProvisionalFlag sceNpDrmRemoveActData
	sceNpDrmSaveDataFormatFinished sceNpDrmSaveDataFormatStarted
	sceNpDrmSaveDataInstallFinished sceNpDrmSaveDataInstallStarted
	sceSblUsCheckSystemIntegrity sceSblUsGetApplicableVersion sceSblUsGetUpdateMode
	sceSblUsInformUpdateFinished sceSblUsInformUpdateOngoing sceSblUsInformUpdateStarted
	sceSblUsPowerControl sceSblUsSetSwInfoBin sceSblUsSetSwInfoInt sceSblUsSetSwInfoStr
	sceSblUsSetUpdateMode sceSblUsUpdateSpackage sceSblUsVerifyPup
	sceSblUsVerifyPupAdditionalSign sceSblUsVerifyPupHeader sceSblUsVerifyPupSegment
	sceSblUsVerifyPupSegmentById sceSblUsVerifyPupWatermark
	sceSfmt19937FillArray32 sceSfmt19937FillArray64 sceSfmt19937InitByArray
	shellMotionCalibPeekState vshSysconGetTemperatureLog
	KdcGetRifNameForInstall MarlinShiftRightIntegerWords _Z13Fgdl_8112824Ev _Z13Fgdl_811282CEv
	_Z14wmmExtrapolateP10WmmContextiiff
	_Z18gameCategoryIsEgMeRKN3paf12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEE
	_Z18npImpsUtilShutdownv _Z20npCommunityLinkEntryPviP24NpCommunityClientContext
	_Z20npUtilityProfileInitjPFPvjEPFvS_EjS_ _Z20shellXmlNodeGetChildPK10NsxXmlNodePKc
	_Z21shellCloudDataGetMcIdiPv _Z21shellCloudDataSetMcIdiPKv _Z22consoleInfoFileAddTimeiy
	_Z24shellPlaylogGetPlayStatsPKcjP12PlaylogStats _Z25activityUiGetItemCategoryPP14ActivityRecord
	_Z25npImpsSvcParsePlatformTagPKv _Z26DbCheckGetMemoryCardStatusv _Z26applauncherHomeGetLiveareav
	_Z28activityUiGetItemDisplayModeP20ActivityFeedItemBase
	_Z28remoteDownloadGetNetworkTickPyPFvPvES0_ _Z29telClientGetDownloadSizeLimitiPx
	_Z30shellSvcLiveAreaHandleSetMultiPN4IPMI7SessionEjPKNS_8DataInfoE
	_Z31shellSoundOutExclusiveGetStatusP28ShellSoundOutExclusiveStatus
	_Z31shellSvcAppInfoDbHandleSetMultiPN4IPMI7SessionEjPKNS_8DataInfoE
	_Z33dbRecoveryClassifyMemoryCardStatev _Z35shellPlaylogGetMostRecentPlayedAppsjjPjPc
	_ZN10NpJobQueueC1Ev _ZN12BgdlTaskList4FindEP7EseTask _ZN12LsdbNewEventD1Ev _ZN12PodlTempFileD1Ev
	_ZN13ClientManager21CheckHeadingConditionEP10ClientSlotPK22SceLocationHeadingInfoi
	_ZN13TopTabAppData18ReportLiveAreaOpenEv _ZN13TopTabAppData19ReportLiveAreaCloseEv
	_ZN14LocationLogger4VLogEiPKcPc _ZN14MediaDetectMgr11GetInstanceEv
	_ZN14MediaDetectMgr11UnmaskEventEi _ZN14MediaDetectMgr12IsGroMountedEv
	_ZN14MediaDetectMgr17IsInternalStorageEv _ZN14MediaDetectMgr9MaskEventEi
	_ZN14ShellSvcServer5StartEv
	_ZN15LiveAreaSubItemC1EPN3paf2ui6WidgetERKNS0_6common9SharedPtrIN8filelist13Live2IteratorEEExRKNS0_13intrusive_ptrINS6_11Live2RecordEEERKNS5_IyEE
	_ZN15MtpEventHandlerC1Ev _ZN15QualCommAdapter15StartAGpsThreadEv
	_ZN15TeleportService11GetInstanceEv
	_ZN16LiveAreaCacheMgr11CreateCacheERKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEERNS0_13intrusive_ptrINS0_5cache19CacheImageInterfaceEEEPKNSA_10CacheImage6OptionEPNS0_3job8JobQueueE
	_ZN16PatchChkSysUpChk19StartSysUpChkPluginEv
	_ZN17LiveAreaPageInner14SetupPlaneSizeEP15LiPlacedElementPN3paf5graph8PlaneObjE
	_ZN17LocationLogWriter8FlushOneEv _ZN17NpImpsUtilMpState15PostGlobalEventEii
	_ZN17NpImpsUtilMpState16PostProcessEventEii _ZN17NpImpsUtilMpState21PostProcessErrorEventEiii
	_ZN17PictureFileStream16WaitPendingWriteEv _ZN17TopmenuBootScreen16ClearSplashImageEv
	_ZN17TrophyClientState14SuspendStreamsEi _ZN18LocationRegWatcher4StopEv
	_ZN18PatchChkController19StopMinDisplayTimerEv
	_ZN19LiveAreaUpdatorImpl11RemoveEntryERK20LiveAreaUpdatorEntry
	_ZN19TrophyXmlDocBuilder26AppendPlatformMaskElementsEjj
	_ZN20MtpServiceSessionMgr19findSlotByProcessIdEiPj _ZN20TeleportHttpProtocol16HasPendingLaunchEv
	_ZN20TeleportHttpProtocol16IsUpperHexStringERKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEb
	_ZN20TeleportHttpProtocol16SetPendingLaunchERK21TeleportPendingLaunch
	_ZN20TeleportHttpProtocol20LaunchVideoStreamingEPKc _ZN22DownloadServiceRequest10GetString1Ev
	_ZN22DownloadServiceRequest7SetKindEi _ZN24ImportSaveDataJobManagerC1Ev
	_ZN24LocationPermissionServer4StopEv _ZN24TeleportHttpServerThread13BindAndListenEv
	_ZN25LiveAreaContentUpdateTask15GetLastModifiedEPN3paf4FileEP10SceRtcTick
	_ZN26ApplauncherIconInfoFactoryC1EPN3paf6PluginERKNS0_6common9SharedPtrI15ApplauncherIconEEPNS4_INS0_3mapIj9LsdbValueNS0_4lessIjEENS0_9allocatorISA_EEEEEE
	_ZN3paf3mapIj9LsdbValueNS_4lessIjEENS_9allocatorIS1_EEED1Ev
	_ZN3paf6common9SharedPtrINS_5graph3arl14ShaderInstanceI29ActivityLinkIconVertInterfaceNS3_16VertShaderObjectEEEEC1IS7_EEPT_
	_ZN3paf6vectorI17GamePspPbootTitleNS_9allocatorIS1_EEE9push_backERKS1_
	_ZN3paf6vectorI22ApplauncherRemovedIconNS_9allocatorIS1_EEEC1ERKS4_
	_ZN3paf6vectorIN9telephony23TelSmsLegacyEventRecordENS_9allocatorIS2_EEEC1ERKS5_
	_ZN3paf6vectorIN9telephony27TelGeneralLegacyEventRecordENS_9allocatorIS2_EEEC1ERKS5_
	_ZN3paf6vectorINS_2ui14ResolutionDataENS_9allocatorIS2_EEEC1ERKS5_
	_ZN3sce9MusicCore10PlayerPool8calcSizeEchi _ZN3sce9MusicCore11Id3v2Reader16probeTagPresenceEhPi
	_ZN3sce9MusicCore12LocalCacheIo13isRegularFileEPKc
	_ZN3sce9MusicCore15DecoderPipeline20requestQueryMetadataEPv
	_ZN3sce9MusicCore16AudioDecoderBaseC1EiPKc _ZN3sce9MusicCore18PipelineEventQueue4pushEjitt
	_ZN3sce9MusicCore20loadAudioCodecModuleEv _ZN3sce9MusicCore22unloadAudioCodecModuleEv
	_ZN3sce9MusicCore8CmdQueue15enqueueDeferredEPNS0_7CmdNodeEPj
	_ZN3sce9MusicCore9At9Parser17initFramePositionEPNS0_12At9PacketOutEiji
	_ZN3sce9MusicCore9Mp3ParserC1EPKci _ZN8filelist26activityUiInvokeNetConnectEv
	_ZN9telephony13TelObservableC2Ev _ZN9telephony13TelSmsMessage15SetConcatenatedEb
	_ZN9telephony15TelTimerManagerC1Ev _ZN9telephony15telCountSetBitsEj
	_ZN9telephony17TelSmsLogicActionC1EPNS_19TelSmsLogicMediatorEPNS_12TelSmsSenderEPNS_14TelSmsReceiverE
	_ZN9telephony18TelGeneralLogicGui19HandleMmRejectCauseERKNS_12TelEventInfoE
	_ZN9telephony18TelGeneralLogicGui20HandleDialogAcceptedERKNS_12TelEventInfoE
	_ZN9telephony19TelSmsLogicMediator16HandleSendResultERKNS_12TelEventInfoE
	_ZN9telephony19TelSmsLogicMediator18HandleResendResultERKNS_12TelEventInfoE
	_ZN9telephony19TelSmsMessageHelper19RequiresUcs2DefaultERKN3paf12basic_stringIwNS1_11char_traitsIwEENS1_9allocatorIwEEEE
	_ZN9telephony21TelGeneralLogicAction18LoadApnListForImsiEv
	_ZN9telephony21TelGeneralLogicAction21HandleBbmcSimDisabledEv
	_ZN9telephony21TelGeneralLogicAction22HandleBbmcEnterLowBattEv
	_ZN9telephony21TelGeneralLogicAction26IsSimPermanentlyBlockedNowEv
	_ZN9telephony23TelBbmcSubscriberThread12SubscribeAllEv _ZNK12TrophyHandle7HasRefsEv
	_ZNK17IdDatStateManager19IsMemoryCardChangedEv _ZNK17TrophyConfStorage6IsOpenEv
	_ZNK9telephony14TelNetScanInfo15GetOperatorNameEPN3paf12basic_stringIwNS1_11char_traitsIwEENS1_9allocatorIwEEEE
	_ZNK9telephony14TelNetworkInfo13GetSignalRssiEPi
	_ZNK9telephony15TelSmsPduParser18ValidateGsmDeliverERKNS_15WmsClientTsDataE
	sceSblUsExtractSpackage vshCoredumpCreateDump
)
if(PSP2_LLD)
	set(_SHELL_LLD_KEEP "")
	foreach(_sym IN LISTS SHELL_KEEP_SYMS)
		string(APPEND _SHELL_LLD_KEEP " --undefined=${_sym}")
	endforeach()
	set(CMAKE_CXX_LINK_EXECUTABLE
		"${PSP2_LLD} -q -T ${CMAKE_SOURCE_DIR}/cmake/prx.ld --gc-sections --icf=all --ignore-data-address-equality${_SHELL_LLD_KEEP} <OBJECTS> -o <TARGET>")
endif()
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/app/common/src/dbutil/exports.yml
	vsh/app/shell/src/livespace_db/exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
	vsh/app/common/src/activity_db/exports.yml
	vsh/app/common/src/bXCe/exports.yml
	vsh/cdlg/src/common_gui_dialog/exports.yml
	vsh/app/common/src/ini_file_processor/exports.yml
	vsh/app/common/src/sqlite/exports.yml
	vsh/cdlg/src/npeula_dialog/state_check.imports.yml)
psp2_module(vs0_vsh_shell_shell KIND user COMPILER snc SOURCES
	boot.cpp
	boot_screen.cpp
	boot_tasks.cpp
	lsdb_start.cpp
	framework.cpp
	modules.cpp
	mtp.cpp
	net.cpp
	event_server.cpp
	start.cpp
	startup.cpp
	theme.cpp
	trigger_mgr_start.cpp
	${PSP2_SRC}/sys/internal/usermode/src/psmkdc/psm_drm.c
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_start.S
	${PSP2_SRC}/vsh/app/game/game_plugin/game_plugin.cpp
	savedata_backup.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/install_cleanup.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/appinfo.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/game_lsdb.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/mounter.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/license.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/gc_promote.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/version_check.cpp
	${PSP2_SRC}/vsh/app/gamedata_plus_util/src/plus_app_list.cpp
	${PSP2_SRC}/vsh/app/gamedata_plus_util/src/plus_sd_list.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/game_main.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/param_job.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/theme_install.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/eboot_sig.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/sfo_reader.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/eboot_param.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/sfo_param.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/theme_reader.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/ps1_discinfo.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/npdrm_license.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/ur0_setup.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/theme_copy.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/up_status.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/license_file.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/promoter.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/promote_patch.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/install_job.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/install_ex_job.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/app_promoter.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/app_source.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/psp_source.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/update_checker.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/livearea_copier.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/psm_livearea_writer.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/psp_icon.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/appmeta.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/content_import.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/file_copier.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/tree_scanner.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/tree_mover.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/tree_remover.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/dir_size_counter.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/psp_license.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/game_util.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/alarm.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/license_updater.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/psm_appinfo.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/psm_promoter.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/psp_promoter.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/appmeta_promoter.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/ac_installer.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/gd_installer.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/psm_installer.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/psp_installer.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/psp_pboot_installer.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/type17_installer.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/app_installer.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/license_installer.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/psm_app_installer.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/psp_app_installer.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/promote_source.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/folder_source.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/appmeta_source.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/gd_update_check.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/gd_update_appmeta_writer.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/alarm_entry.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/ps1_savedata_copier.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/app_install_source.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/license_install_source.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/psm_app_install_source.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/psp_app_install_source.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/addcont_source.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/gd_app_source.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/gd_patch_check.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/gd_update_source.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/psm_install_source.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/psp_install_source.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/pboot_install_source.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/type17_install_source.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/psm_app_reader.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/package_installer.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/installer.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/psm_appinfo_source.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/addcont_info.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/license_server.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/white_list.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/ftt_license.cpp
	${PSP2_SRC}/vsh/app/game/game_plugin/white_list_util.cpp
	accessibility.cpp
	src/applauncher_plugin/src/applauncher_plugin.cpp
	src/applauncher_plugin/src/applauncher_home.cpp
	src/applauncher_plugin/src/applauncher_lsdb_keys.cpp
	src/applauncher_plugin/src/applauncher_pages.cpp
	src/applauncher_plugin/src/applauncher_started.cpp
	src/applauncher_plugin/src/applauncher_page.cpp
	src/applauncher_plugin/src/applauncher_changelog.cpp
	src/applauncher_plugin/src/applauncher_datacache.cpp
	src/applauncher_plugin/src/applauncher_dialog.cpp
	src/applauncher_plugin/src/applauncher_folderpage.cpp
	src/applauncher_plugin/src/applauncher_iconpool.cpp
	src/applauncher_plugin/src/applauncher_iconcache.cpp
	src/applauncher_plugin/src/applauncher_idulayout.cpp
	src/applauncher_plugin/src/applauncher_modemanager.cpp
	src/applauncher_plugin/src/applauncher_mode.cpp
	src/applauncher_plugin/src/applauncher_ipmode.cpp
	src/applauncher_plugin/src/applauncher_indicator.cpp
	src/applauncher_plugin/src/applauncher_pageview.cpp
	src/applauncher_plugin/src/applauncher_theme.cpp
	src/applauncher_plugin/src/applauncher_aboutmode.cpp
	src/applauncher_plugin/src/applauncher_changelogmode.cpp
	src/applauncher_plugin/src/applauncher_ctxmode.cpp
	src/applauncher_plugin/src/applauncher_editmode.cpp
	src/applauncher_plugin/src/applauncher_icondelmode.cpp
	src/applauncher_plugin/src/applauncher_iconinfomode.cpp
	src/applauncher_plugin/src/applauncher_setthememode.cpp
	src/applauncher_plugin/src/applauncher_launchermode.cpp
	src/applauncher_plugin/src/applauncher_defaultlayout.cpp
	src/applauncher_plugin/src/applauncher_input.cpp
	src/applauncher_plugin/src/applauncher_heap.cpp
	src/applauncher_plugin/src/applauncher_interface.cpp
	src/applauncher_plugin/src/applauncher_getinterface.cpp
	src/applauncher_plugin/src/applauncher_string.cpp
	src/applauncher_plugin/src/applauncher_changeinfo.cpp
	src/applauncher_plugin/src/applauncher_changeinfo_handler.cpp
	src/applauncher_plugin/src/applauncher_aboutthisgame.cpp
	src/applauncher_plugin/src/applauncher_iconeffect.cpp
	src/applauncher_plugin/src/applauncher_icon.cpp
	src/applauncher_plugin/src/applauncher_homepage.cpp
	src/applauncher_plugin/src/applauncher_contextmenu.cpp
	src/applauncher_plugin/src/applauncher_deletedialog.cpp
	src/applauncher_plugin/src/applauncher_folderframe.cpp
	src/applauncher_plugin/src/applauncher_iconinfo.cpp
	src/applauncher_plugin/src/applauncher_iconinfo_power.cpp
	src/applauncher_plugin/src/applauncher_ipnotice.cpp
	src/applauncher_plugin/src/applauncher_keysequence.cpp
	src/applauncher_plugin/src/applauncher_iconinfo_list.cpp
	src/applauncher_plugin/src/applauncher_iconinfo_basic.cpp
	src/applauncher_plugin/src/applauncher_iconinfo_game.cpp
	app_event_server.cpp
	calibration.cpp
	exclusive_func_mgr.cpp
	exclusive_func_mtp.cpp
	exclusive_func_net.cpp
	exclusive_func_photo_import.cpp
	exclusive_func_tel_init.cpp
	exclusive_func_wallpaper_pick.cpp
	exclusive_func.cpp
	src/coldboot_plugin/src/coldboot_plugin.cpp
	src/coldboot_plugin/src/coldboot_interface.cpp
	src/coldboot_plugin/src/coldboot.cpp
	src/console_info/console_info_init.cpp
	src/console_info/console_info.cpp
	src/console_info/console_info_record.cpp
	src/console_info/console_info_entries.cpp
	src/console_info/console_info_mi.cpp
	src/console_info/console_info_mi_proc.cpp
	src/console_info/console_info_proc_file.cpp
	src/console_info/console_info_ns.cpp
	src/console_info/console_info_ci_fields.cpp
	src/console_info/console_info_ci_media.cpp
	src/console_info/console_info_sender.cpp
	src/console_info/console_info_send_data_job.cpp
	src/console_info/console_info_proc_log.cpp
	src/console_info/console_info_media_info_writer_job.cpp
	src/console_info/console_info_ci.cpp
	src/console_info/console_info_ci_values.cpp
	src/console_info/console_info_ci_files.cpp
	src/console_info/console_info_uc.cpp
	np_friend.cpp
	np_friend_storage.cpp
	np_friend_storage_heap.cpp
	np_friend_list.cpp
	shell_error_dialog.cpp
	shell_cron.cpp
	shell_cron_impl.cpp
	bgdl_api.cpp
	bgdl_mtp.cpp
	src/esecron/src/esetask.cpp
	src/esecron/src/eseutil.cpp
	src/esecron/src/esehttp.cpp
	src/esecron/src/eseparam.cpp
	src/download_plugin/src/download_plugin.cpp
	src/download_plugin/src/log_job_manager.cpp
	src/download_plugin/src/fgdl_manager.cpp
	src/download_plugin/src/system_update_svc.cpp
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_download_updatelist.cpp
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_file.cpp
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_job.cpp
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_registry.cpp
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_updatelistprocessor.cpp
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_mtphttpfile.cpp
	${PSP2_SRC}/vsh/app/common/src/mtp/mtpr2/mtpr2.cc
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_updatelistparser.cpp
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_version.cpp
	${PSP2_SRC}/vsh/app/common/src/mtp/mtpr2/CCondvar.cc
	${PSP2_SRC}/vsh/app/common/src/mtp/mtpr2/Daemon.cc
	${PSP2_SRC}/vsh/app/common/src/mtp/mtpr2/FileBuf.cc
	${PSP2_SRC}/vsh/app/common/src/mtp/mtpr2/FileHandleTable.cc
	${PSP2_SRC}/vsh/app/common/src/mtp/mtpr2/MtpResponderHostFs.cc
	${PSP2_SRC}/vsh/app/common/src/mtp/mtpr2/MtpResponderProto2.cc
	${PSP2_SRC}/vsh/app/common/src/mtp/mtpr2/RingBuf.cc
	${PSP2_SRC}/vsh/app/common/src/mtp_client/mtp_client_lib.cpp
	${PSP2_SRC}/vsh/app/common/src/mtp_client/mtp_client_context.cpp
	src/download_plugin/src/download_service_api.cpp
	src/download_plugin/src/download_service.cpp
	src/download_plugin/src/download_service_drm.cpp
	src/download_plugin/src/podl_cache.cpp
	src/ime_server/ime_service.cpp
	exclusive_func_ime.cpp
	src/ime_server/ime_config.cpp
	src/impose_plugin/src/impose_plugin.cpp
	src/impose_plugin/src/impose.cpp
	src/impose_plugin/src/impose_parental_control.cpp
	src/impose_plugin/src/impose_touch_emulation.cpp
	src/impose_plugin/src/impose_touch_device.cpp
	src/impose_plugin/src/impose_volume.cpp
	src/impose_plugin/src/impose_volume_bar.cpp
	src/impose_plugin/src/impose_notification.cpp
	src/impose_plugin/src/impose_screenshot.cpp
	src/impose_plugin/src/impose_psmenu.cpp
	src/impose_plugin/src/impose_activation_warning.cpp
	src/impose_plugin/src/impose_busy_screen.cpp
	src/impose_plugin/src/impose_zoom_refuse.cpp
	src/impose_plugin/src/impose_shell_event.cpp
	src/impose_plugin/src/impose_incoming_dialog.cpp
	src/impose_plugin/src/impose_overlay.cpp
	src/impose_plugin/src/impose_zoom.cpp
	src/impose_plugin/src/impose_psmenu_accessibility.cpp
	src/impose_plugin/src/impose_psmenu_volume.cpp
	src/impose_plugin/src/impose_psmenu_controller.cpp
	src/impose_plugin/src/impose_psmenu_bgm.cpp
	src/impose_plugin/src/impose_psmenu_wireless.cpp
	src/impose_plugin/src/impose_psmenu_util.cpp
	src/impose_plugin/src/incoming_dialog_server_ipc.cpp
	src/indicator_plugin/src/indicator_plugin.cpp
	src/indicator_plugin/src/indicator.cpp
	src/indicator_plugin/src/indicator_interface.cpp
	src/indicator_plugin/src/indicator_label.cpp
	src/indicator_plugin/src/indicator_wireless.cpp
	src/indicator_plugin/src/indicator_new_event.cpp
	src/indicator_plugin/src/indicator_operator.cpp
	src/indicator_plugin/src/indicator_telephony.cpp
	src/indicator_plugin/src/indicator_roaming.cpp
	src/indicator_plugin/src/indicator_signal.cpp
	src/indicator_plugin/src/indicator_sim.cpp
	src/indicator_plugin/src/indicator_right_group.cpp
	src/indicator_plugin/src/indicator_notice_dialogs.cpp
	src/indicator_plugin/src/indicator_notice_cache.cpp
	src/indicator_plugin/src/indicator_notice_manager.cpp
	src/indicator_plugin/src/indicator_notice_popups.cpp
	src/indicator_plugin/src/indicator_event_text.cpp
	src/indicator_plugin/src/indicator_event_item.cpp
	src/indicator_plugin/src/indicator_event_transfer.cpp
	src/indicator_plugin/src/indicator_event_task.cpp
	src/indicator_plugin/src/indicator_event_icon.cpp
	src/indicator_plugin/src/indicator_event_friend.cpp
	src/indicator_plugin/src/indicator_event_trophy.cpp
	src/indicator_plugin/src/indicator_error_dialog.cpp
	src/indicator_plugin/src/indicator_new_event_db.cpp
	src/indicator_plugin/src/indicator_inhale_anim.cpp
	src/indicator_plugin/src/indicator_text_scroll.cpp
	src/indicator_plugin/src/indicator_notice_icon.cpp
	src/indicator_plugin/src/indicator_util.cpp
	src/indicator_plugin/src/indicator_icon_info.cpp
	src/indicator_plugin/src/indicator_push_notification.cpp
	src/indicator_plugin/src/indicator_busy_dialog.cpp
	src/indicator_plugin/src/indicator_dialog.cpp
	src/indicator_plugin/src/indicator_impose_item.cpp
	src/indicator_plugin/src/indicator_bluetooth.cpp
	src/indicator_plugin/src/indicator_busy.cpp
	src/indicator_plugin/src/indicator_clock.cpp
	src/indicator_plugin/src/indicator_battery.cpp
	src/liblocation/src/location_service/location_service.cpp
	src/liblocation/src/location_service/location_server.cpp
	src/liblocation/src/location_service/location_dispatch.cpp
	src/liblocation/src/location_service/location_confirm.cpp
	src/liblocation/src/location_service/location_logger.cpp
	src/liblocation/src/location_service/location_xtra.cpp
	src/liblocation/src/location_service/location_timer.cpp
	src/liblocation/src/location_service/location_log_writer.cpp
	src/liblocation/src/location_service/position_manager.cpp
	src/liblocation/src/location_service/location_bridge.cpp
	src/liblocation/src/location_service/location_stats.cpp
	src/liblocation/src/location_service/location_privacy.cpp
	src/liblocation/src/location_service/location_util.cpp
	src/liblocation/src/location_service/location_setting.cpp
	src/liblocation/src/location_service/location_poll.cpp
	src/liblocation/src/location_service/client_manager.cpp
	src/liblocation/src/location_service/driver_controller.cpp
	src/liblocation/src/location_service/driver_manager.cpp
	src/liblocation/src/location_service/gps_ctrl_sm.cpp
	src/liblocation/src/location_service/flying_start_sm.cpp
	src/liblocation/src/location_service/heading_manager.cpp
	src/liblocation/src/location_service/provider_gps_sm.cpp
	src/liblocation/src/location_service/qualcomm_adapter.cpp
	src/liblocation/src/location_service/wmm_geomag.cpp
	src/liblocation/src/location_service/location_perm_svc.cpp
	src/liblocation/src/location_service/location_perm_server.cpp
	src/livearea_plugin/src/livearea_plugin.cpp
	src/livearea_plugin/src/livearea_interface.cpp
	src/livearea_plugin/src/livearea_cron.cpp
	src/livearea_plugin/src/livearea_cache.cpp
	src/livearea_plugin/src/livearea_mgr.cpp
	src/livearea_plugin/src/livearea_page.cpp
	src/livearea_plugin/src/livearea_feed.cpp
	src/livearea_plugin/src/livearea_status_job.cpp
	src/livearea_plugin/src/livearea_status_dlg.cpp
	src/livearea_plugin/src/livearea_more_ctrl.cpp
	src/livearea_plugin/src/livearea_visualizer.cpp
	src/livearea_plugin/src/livearea_updater_wrap.cpp
	src/livearea_plugin/src/livearea_updater.cpp
	src/livearea_plugin/src/livearea_daily_task.cpp
	src/livearea_plugin/src/livearea_reset_job.cpp
	src/livearea_plugin/src/livearea_page_inner.cpp
	src/livearea_plugin/src/livearea_rco_loader.cpp
	src/livearea_plugin/src/livearea_cma_banner.cpp
	src/livearea_plugin/src/livearea_parental_banner.cpp
	src/livearea_plugin/src/livearea_music_banner.cpp
	src/livearea_plugin/src/livearea_task_mgr.cpp
	src/livearea_plugin/src/livearea_updator_mutex.cpp
	src/livearea_plugin/src/livearea_update_jobs.cpp
	src/livearea_plugin/src/livearea_content_parser_job.cpp
	src/livearea_plugin/src/livearea_bg_view.cpp
	src/shell_svc/src/shell_svc_server_instance.cpp
	src/shell_svc/src/shell_svc_server.cpp
	src/shell_svc/src/shell_svc_telephony.cpp
	src/shell_svc/src/shell_svc_telephony_client.cpp
	src/shell_svc/src/shell_svc_livearea.cpp
	src/shell_svc/src/shell_svc_livearea_path.cpp
	src/shell_svc/src/shell_svc_activity.cpp
	src/shell_svc/src/shell_svc_activity_dispatch.cpp
	src/shell_svc/src/shell_svc_activity_jobs.cpp
	src/shell_svc/src/shell_svc_appinfodb.cpp
	src/shell_svc/src/shell_svc_appinfodb_dispatch.cpp
	src/shell_svc/src/shell_svc_appinfodb_jobs.cpp
	src/shell_svc/src/shell_svc_newevent_jobs.cpp
	src/shell_svc/src/shell_svc_newevent.cpp
	src/shell_svc/src/shell_svc_newevent_dispatch.cpp
	src/shell_svc/src/shell_svc_patchcheck.cpp
	src/shell_svc/src/shell_svc_patchcheck_dispatch.cpp
	src/shell_svc/src/shell_svc_patchcheck_jobs.cpp
	src/lsdb_job/src/lsdb_job_mgr.cpp
	src/lsdb_job/src/lsdb_jobs.cpp
	src/mail_resident_plugin/src/mail_resident_plugin.cpp
	src/mail_resident_plugin/src/mail_resident_app.cpp
	src/mail_resident_plugin/src/mail_resident_session.cpp
	src/mail_resident_plugin/src/mail_resident_mw.cpp
	src/media_detect/src/media_detect_mgr.cpp
	src/mtp/src/mtp_event_handler.cpp
	src/mtp/src/mtp_dialog.cpp
	src/mtp/src/mtp_service_worker.cpp
	src/mtp/src/mtp_service_session_mgr.cpp
	src/mtp/src/mtp_storage_usb_handler.cpp
	src/mtp/src/mtp_service_dispatch.cpp
	src/mtp/src/mtp_server.cpp
	src/mtp/src/mtp_marlin_service.cpp
	src/mtp/src/mtp_wrapper.cpp
	src/musiccore_plugin/src/musiccore_plugin.cpp
	src/musiccore_plugin/src/musiccore_main_thread.cpp
	src/musiccore_plugin/src/musiccore_ctrl_client.cpp
	src/musiccore_plugin/src/musiccore_heap.cpp
	src/musiccore_plugin/src/musiccore_queue.cpp
	src/musiccore_plugin/src/musiccore_factory.cpp
	src/musiccore_plugin/src/musiccore_controller.cpp
	src/musiccore_plugin/src/musiccore_player_base.cpp
	src/musiccore_plugin/src/musiccore_db_manager.cpp
	src/musiccore_plugin/src/musiccore_state_manager.cpp
	src/musiccore_plugin/src/musiccore_state_machine.cpp
	src/musiccore_plugin/src/musiccore_audio_output.cpp
	src/musiccore_plugin/src/musiccore_decoder_manager.cpp
	src/musiccore_plugin/src/musiccore_worker_pool_instance.cpp
	src/musiccore_plugin/src/musiccore_mp3_media.cpp
	src/musiccore_plugin/src/musiccore_mp4_media.cpp
	src/musiccore_plugin/src/musiccore_wav_at9_media.cpp
	src/musiccore_plugin/src/musiccore_media_list.cpp
	src/musiccore_plugin/src/musiccore_sync_cache_io.cpp
	src/musiccore_plugin/src/musiccore_players.cpp
	src/musiccore_plugin/src/musiccore_decoder_pipeline.cpp
	src/musiccore_plugin/src/musiccore_mp3_codec.cpp
	src/musiccore_plugin/src/musiccore_mp4_codec.cpp
	src/musiccore_plugin/src/musiccore_wav_codec.cpp
	src/musiccore_plugin/src/musiccore_at9_codec.cpp
	src/musiccore_plugin/src/musiccore_state_impls.cpp
	src/musiccore_plugin/src/musiccore_mp3_readers.cpp
	src/musiccore_plugin/src/musiccore_mp4_boxes.cpp
	src/musiccore_plugin/src/musiccore_cache_io_engine.cpp
	src/musiccore_plugin/src/musiccore_filter_base.cpp
	src/musiccore_plugin/src/musiccore_codec_decoders.cpp
	src/musiccore_plugin/src/musiccore_ipc_service.cpp
	src/netctl/netctl_ipc_server.cpp
	src/netctl/netctl_api.cpp
	src/netctl/netctl_core.cpp
	src/netctl/netctl_config.cpp
	src/netctl/netctl_icm.cpp
	src/netctl/net_config.cpp
	src/netctl/net_dhcp.cpp
	src/netctl/net_wlan.cpp
	src/netctl/net_pppoe.cpp
	src/netctl/net_stun.cpp
	src/netctl/net_upnp.cpp
	src/netctl/net_wispr.cpp
	src/netctl/net_indicator.cpp
	src/np/ipc/jga_msg_server.cpp
	src/np/ipc/npauth_ipc_server.cpp
	src/np/ipc/npmanager/ipc_server/npmanager_ipc_server.cpp
	src/np/ipc/npmanager/ipc_server/npmanager_job.cpp
	src/np/ipc/npcommerce2_session_mgr.cpp
	src/np/commerce2/np_commerce2_core.cpp
	src/np/commerce2/np_commerce2_http.cpp
	src/np/ipc/rt_netinfo_udpp2p.cpp
	src/np/ipc/nptrophy/nptrophy_ipc_server.cpp
	src/np/ipc/nptrophy/nptrophy_job.cpp
	src/np/ipc/nptrophy/nptrophy_notify.cpp
	src/np/trophy/nptrophy_runtime.cpp
	src/np/trophy/nptrophy_io.cpp
	src/np/trophy/nptrophy_sfm.cpp
	src/np/trophy/nptrophy_data_files.cpp
	src/np/trophy/nptrophy_storage.cpp
	src/np/trophy/nptrophy_http.cpp
	src/np/trophy/nptrophy_net_client.cpp
	src/np/trophy/nptrophy_trp.cpp
	src/np/trophy/nptrophy_arbiter.cpp
	src/np/trophy/nptrophy_service.cpp
	src/np/trophy/nptrophy_core_api.cpp
	src/np/imps/np_imps_util_server.cpp
	src/np/imps/np_imps_util_mpstate.cpp
	src/np/imps/np_imps_svc.cpp
	src/np/imps/np_imps_svc_presence.cpp
	src/np/imps/np_imps_svc_ctxmgr.cpp
	src/np/imps/np_imps_cache_core.cpp
	src/np/imps/np_imps_cache_stores.cpp
	src/np/imps/np_imps_cache_events.cpp
	src/np/roster/np_roster_client.cpp
	src/np/roster/np_roster_xml.cpp
	src/np/polling/np_polling.cpp
	src/np/rt/np_rt_stanza.cpp
	src/np/rt/np_rt_core.cpp
	src/np/rt/np_rt_util.cpp
	src/np/rt/np_rt_xmpp.cpp
	src/np/rt/np_rt_basic.cpp
	src/np/rt/np_rt_imps.cpp
	src/np/rt/np_rt_ext.cpp
	src/np/imps/np_imps_core_session.cpp
	src/np/imps/np_imps_core_ctl.cpp
	src/np/imps/np_imps_core_notif.cpp
	src/np/community/np_score_ipc_server.cpp
	src/np/community/np_tus_ipc_server.cpp
	src/np/community/np_community_ipc_common.cpp
	src/np/community/np_community_client.cpp
	src/np/community/np_community_profile.cpp
	src/np/community/np_community_xml.cpp
	src/np/community/np_score_backend.cpp
	src/np/community/np_tus_backend.cpp
	src/np/community/np_community_server_list.cpp
	src/np/sns_fb/np_sns_fb_util.cpp
	src/np/sns_fb/np_sns_fb_lib.cpp
	src/np/sns_fb/np_sns_fb_share.cpp
	src/np/sns_fb/np_sns_fb_server.cpp
	sfo.cpp
	shell_text_util.cpp
	shell_regmgr_error.cpp
	popup_list.cpp
	src/filelist/base_activity2_visualizer.cpp
	src/filelist/basic_segment_source.cpp
	src/filelist/basic_visualizer.cpp
	src/filelist/live2_cell_source.cpp
	src/filelist/live2_visualizer.cpp
	src/filelist/lv1status_activity2_visualizer.cpp
	src/filelist/lv2comment_activity_visualizer.cpp
	src/filelist/null_cell_source.cpp
	src/filelist/grief_report.cpp
	src/np/auth/np_auth_core.cpp
	src/np/ipc/np_job_queue.cpp
	src/np/manager/np_manager_core.cpp
	src/np/manager/np_update_clock.cpp
	src/np/manager/np_common_service.cpp
	src/nsx/nsx_clock_updater.cpp
	src/nsx/nsx_push_info.cpp
	src/nsx/nsx_whats_new.cpp
	src/nsx/nsx_xml_http.cpp
	parental_control_mgr.cpp
	playlog.cpp
	src/power_manage_plugin/src/power_manage_plugin.cpp
	src/power_manage_plugin/src/power_manage_menu.cpp
	src/power_manage_plugin/src/power_manage_auth_state.cpp
	src/power_manage_plugin/src/power_manage_auth.cpp
	src/power_manage_plugin/src/power_manage_keylock.cpp
	src/power_manage_plugin/src/power_manage_wallpaper.cpp
	src/power_manage_plugin/src/power_manage_passcode_screen.cpp
	process_event_server.cpp
	promoter_util_server.cpp
	promoter_util_lsdb_keys.cpp
	shutter_sound_server.cpp
	src/screenshot/server/screenshot_capture.cpp
	src/screenshot/server/screenshot_ipc_server.cpp
	shell_handler_table.cpp
	shell_util_server.cpp
	shell_state_watcher.cpp
	src/theme_plugin/src/theme_plugin.cpp
	src/theme_plugin/src/theme_lsdb_keys.cpp
	src/telephony_plugin/src/common/src/tel_mcc_mnc.cpp
	src/telephony_plugin/src/common/src/tel_string_util.cpp
	src/telephony_plugin/src/common/src/tel_ini_file_accessor.cpp
	src/telephony_plugin/src/common/src/tel_attribute_manager.cpp
	src/telephony_plugin/src/common/src/tel_ini_file_attribute_base.cpp
	src/telephony_plugin/src/common/src/tel_registory_accessor.cpp
	src/telephony_plugin/src/common/src/tel_registory_attribute_base.cpp
	src/telephony_plugin/src/common/src/tel_temporary_attribute_base.cpp
	src/telephony_plugin/src/common/src/tel_antenna_threshold_info_factory.cpp
	src/telephony_plugin/src/common/src/tel_operator_apn_info.cpp
	src/telephony_plugin/src/common/src/tel_apn_info_list.cpp
	src/telephony_plugin/src/common/src/tel_mcc_mnc_util.cpp
	src/telephony_plugin/src/common/src/tel_thread.cpp
	src/telephony_plugin/src/common/src/tel_message_thread.cpp
	src/telephony_plugin/src/common/src/tel_timer_manager.cpp
	src/telephony_plugin/src/common/src/tel_network_info.cpp
	src/telephony_plugin/src/common/src/tel_operator_profile.cpp
	src/telephony_plugin/src/common/src/tel_phone_number_util.cpp
	src/telephony_plugin/src/common/src/sms/tel_sms_message_helper.cpp
	src/telephony_plugin/src/common/src/sms/tel_sms_protocol_data_unit.cpp
	src/telephony_plugin/src/dbmanager/src/tel_sms_dbmanager_factory.cpp
	src/telephony_plugin/src/dbmanager/src/dbmanager/tel_sms_dbmanager.cpp
	src/telephony_plugin/src/sms_pdu_transcoder/src/tel_sms_pdu_transcoder_factory.cpp
	src/telephony_plugin/src/sms_pdu_transcoder/src/sms_pdu_transcoder/amsslib/LibWMS.cpp
	src/telephony_plugin/src/sms_pdu_transcoder/src/sms_pdu_transcoder/tel_sms_pdu_generator.cpp
	src/telephony_plugin/src/sms_pdu_transcoder/src/sms_pdu_transcoder/tel_sms_pdu_parser.cpp
	src/telephony_plugin/src/bbmc/src/tel_bbmc_adapter_factory.cpp
	src/telephony_plugin/src/bbmc/src/bbmc_adaptor/tel_bbmc_sync.cpp
	src/telephony_plugin/src/bbmc/src/bbmc_adaptor/tel_bbmc_job_items.cpp
	src/telephony_plugin/src/bbmc/src/bbmc_adaptor/tel_bbmc_shared_data.cpp
	src/telephony_plugin/src/bbmc/src/bbmc_adaptor/tel_bbmc_handler.cpp
	src/telephony_plugin/src/bbmc/src/bbmc_adaptor/tel_bbmc_general_handler.cpp
	src/telephony_plugin/src/bbmc/src/bbmc_adaptor/tel_bbmc_packet_handler.cpp
	src/telephony_plugin/src/bbmc/src/bbmc_adaptor/tel_bbmc_sim_handler.cpp
	src/telephony_plugin/src/bbmc/src/bbmc_adaptor/tel_bbmc_sms_handler.cpp
	src/telephony_plugin/src/bbmc/src/bbmc_adaptor/tel_bbmc_subscriber_thread.cpp
	src/telephony_plugin/src/bbmc/src/bbmc_adaptor/tel_bbmc_adapter.cpp
	src/telephony_plugin/src/bbmc/src/bbmc_adaptor_loopback/tel_bbmc_adapter_periodic_thread.cpp
	src/telephony_plugin/src/bbmc/src/bbmc_adaptor_loopback/tel_bbmc_adapter_loopback_core.cpp
	src/telephony_plugin/src/bbmc/src/bbmc_adaptor_loopback/tel_bbmc_adapter_loopback.cpp
	src/telephony_plugin/src/telephony_plugin.cpp
	src/telephony_plugin/src/attribute/tel_sms_manager_registory_attribute.cpp
	src/telephony_plugin/src/sms/tel_sms_manager_attribute_factory.cpp
	src/telephony_plugin/src/tel_logic_factory.cpp
	src/telephony_plugin/src/sms/tel_sms_logic_gui.cpp
	src/telephony_plugin/src/sms/tel_sms_logic_mediator.cpp
	src/telephony_plugin/src/sms/tel_sms_logic_mediator_sm.cpp
	src/telephony_plugin/src/sms/tel_sms_receiver.cpp
	src/telephony_plugin/src/sms/tel_sms_sender.cpp
	src/telephony_plugin/src/general/tel_general_logic_gui.cpp
	src/telephony_plugin/src/general/tel_general_logic_netctl.cpp
	src/telephony_plugin/src/general/tel_general_logic_comfailure.cpp
	src/telephony_plugin/src/general/tel_general_logic_action_api_param.cpp
	src/telephony_plugin/src/general/tel_general_logic_action_event_param.cpp
	src/telephony_plugin/src/general/tel_general_logic_sm.cpp
	src/telephony_plugin/src/general/tel_general_logic_action.cpp
	src/telephony_plugin/src/general/tel_general_logic_mediator.cpp
	src/telephony_plugin/src/general/tel_general_logic_mediator2.cpp
	src/telephony_plugin/src/general/tel_general_logic_mediator_mini.cpp
	src/telephony_plugin/src/general/tel_general_logic_mediator_mini2.cpp
	src/trigger_mgr/trigger_mgr.cpp
	src/trigger_mgr/periodic_timer.cpp
	src/trigger_mgr/time_of_day_timer.cpp
	src/patch_chk_plugin/game_update.cpp
	src/patch_chk_plugin/patch_chk_plugin.cpp
	src/patch_chk_plugin/patch_chk_util.cpp
	src/patch_chk_plugin/patch_chk_controller.cpp
	src/patch_chk_plugin/patch_chk_runner.cpp
	src/patch_chk_plugin/patch_chk_job_queue.cpp
	src/patch_chk_plugin/patch_chk_ui.cpp
	src/patch_chk_plugin/patch_chk_sysupchk.cpp
	src/patch_chk_plugin/patch_chk_changeinfo.cpp
	src/patch_chk_plugin/patch_chk_changeinfo_lsdb_keys.cpp
	src/patch_chk_plugin/patch_chk_jobs.cpp
	src/topmenu_plugin/src/topmenu_plugin.cpp
	src/topmenu_plugin/src/top_window.cpp
	src/topmenu_plugin/src/top_tab.cpp
	src/topmenu_plugin/src/whats_new.cpp
	src/topmenu_plugin/src/topmenu_heap.cpp
	src/topmenu_plugin/src/topmenu_interface.cpp
	src/topmenu_plugin/src/topmenu_lsdb_keys.cpp
	src/topmenu_plugin/src/topmenu_plane.cpp
	src/topmenu_plugin/src/top_window_base.cpp
	src/topmenu_plugin/src/app_info_search_job.cpp
	src/topmenu_plugin/src/debugger_check_job.cpp
	src/topmenu_plugin/src/app_check_job.cpp
	src/topmenu_plugin/src/install_job.cpp
	src/topmenu_plugin/src/uri_search_job.cpp
	src/topmenu_plugin/src/boot_screen.cpp
	src/topmenu_plugin/src/cleanup_job.cpp
	src/topmenu_plugin/src/top_tab_cache_manager.cpp
	src/topmenu_plugin/src/topmenu_dialog_mgr.cpp
	src/topmenu_plugin/src/topmenu_app_error.cpp
	src/topmenu_plugin/src/topmenu_help.cpp
	src/topmenu_plugin/src/import_savedata_launcher.cpp
	src/topmenu_plugin/src/import_savedata_launcher_lsdb_keys.cpp
	src/topmenu_plugin/src/top_tab_app_data.cpp
	src/topmenu_plugin/src/chk_ux0_free_space_job.cpp
	src/topmenu_plugin/src/np_comm_id_search_job.cpp
	src/topmenu_plugin/src/online_storage_launcher.cpp
	src/topmenu_plugin/src/topmenu_input_listener.cpp
	src/topmenu_plugin/src/patch_chk_launcher.cpp
	src/topmenu_plugin/src/patch_chk_launcher_lsdb_keys.cpp
	src/topmenu_plugin/src/topmenu_bg_app_ctrl.cpp
	src/topmenu_plugin/src/psm_update_job.cpp
	src/topmenu_plugin/src/topmenu_gesture_listener.cpp
	src/topmenu_plugin/src/spawn_process_job.cpp
	src/topmenu_plugin/src/update_addcont_license_job.cpp
	src/topmenu_plugin/src/psn_signin_dialog_job.cpp
	src/topmenu_plugin/src/update_ftt_license_job.cpp
	src/topmenu_plugin/src/update_license_job.cpp
	src/topmenu_plugin/src/remove_savedata_job.cpp
	src/topmenu_plugin/src/online_storage_delete_launcher.cpp
	src/topmenu_plugin/src/topmenu_lsdb_sync.cpp
	src/dbsetup/dbsetup_lib.cpp
	src/dbsetup/dbsetup_common.cpp
	src/dbsetup/dbrecovery_lib.cpp
	src/dbsetup/dbrecovery_state.cpp
	src/dbsetup/dbrecovery_state_lsdb_keys.cpp
	src/dbsetup/dbrecovery_card_lsdb_keys.cpp
	src/dbsetup/dbrecovery_overflow_lsdb_keys.cpp
	src/dbsetup/id_dat_manager.cpp
	src/dbsetup/id_dat_state_lsdb_keys.cpp
	src/dbsetup/id_dat_storage_lsdb_keys.cpp
	src/dbsetup/id_dat_config_lsdb_keys.cpp
	src/dbsetup/id_dat_account_lsdb_keys.cpp
	src/dbsetup/id_dat.cpp
	src/shell_svc/src/shell_svc_activity_client.cpp
	src/sysupchk_plugin/sysupchk_plugin.cpp
	src/sysupchk_plugin/sysupchk_np.cpp
	src/rtc_util/rtc_util.cpp
	src/picture_file_creator/picture_stream.cpp
	src/picture_file_creator/picture_exif_writer.cpp
	src/picture_file_creator/picture_encoder.cpp
	src/photo_export/photo_export_convert.cpp
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	src/dbsetup/dbrecovery_notify.cpp
	src/livespace_db/addcont_emu_util.cpp
	src/livespace_db/theme_param.cpp
	src/remotedownload/remote_download_lib.cpp
	src/liblocation/src/location_service/gps_emulator.cpp
	src/console_info/console_info_store.cpp
	src/console_info/console_info_file.cpp
	${PSP2_SRC}/sys/internal/kernel/src/gcauthmgr/rsa_verify.c
	${PSP2_SRC}/sys/internal/kernel/src/gcauthmgr/rsa_digest.c
	${PSP2_SRC}/sys/internal/driver/src/marlin_hci/rsa_public_operation.c
	${PSP2_SRC}/sys/internal/driver/src/marlin_hci/rsa_montgomery.c
	${PSP2_SRC}/sys/internal/driver/src/marlin_hci/rsa_integer_arithmetic.c
	${PSP2_SRC}/sys/internal/driver/src/marlin_hci/rsa_integer_multiply.c
	${PSP2_SRC}/sys/internal/driver/src/marlin_hci/rsa_integer_remainder.c
	${PSP2_SRC}/sys/internal/driver/src/marlin_hci/rsa_integer_square.c
	${PSP2_SRC}/sys/internal/driver/src/marlin_hci/rsa_integer_tail.c
	${PSP2_SRC}/sys/internal/usermode/src/updater_core/updater_core.cpp
	${PSP2_SRC}/sys/internal/usermode/src/updater_core/partition_manager.cpp
	${PSP2_SRC}/sys/internal/usermode/src/updater_core/pup_controller.cpp
	${PSP2_SRC}/sys/internal/usermode/src/updater_core/update_utility.cpp
	${PSP2_SRC}/sys/internal/usermode/src/updater_core/segment_analysis.cpp
	${PSP2_SRC}/sys/sdk/target/src/sha256/libsha256.c
	${PSP2_SRC}/sys/sdk/target/src/sha256/sha256.S
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha256.c
	${PSP2_SRC}/sys/internal/usermode/src/fsutil/fs_util.c
	${PSP2_SRC}/sys/internal/usermode/src/fsutil/partition.c
	${PSP2_SRC}/sys/internal/kernel/src/appmgr/fat_format.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S
	src/npdrm_package/npdrm_syscalls.cpp
	src/npdrm_package/npdrm_pkg_meta.cpp
	src/npdrm_package/npdrm_pkg_unpack.cpp
	src/npdrm_package/npdrm_install_api.cpp
	src/host_collabo/account_link_checker/bind_job.cpp
	src/np/asm/np_asm_client_vsh.cpp
	${PSP2_SRC}/sys/internal/usermode/src/libSceJson/json_value.cpp
	${PSP2_SRC}/sys/internal/usermode/src/libSceJson/json_container.cpp
	${PSP2_SRC}/sys/internal/usermode/src/libSceJson/json_runtime.cpp
	src/applauncher_plugin/src/icon_capture_manager.cpp
	src/bgapputil/bgapputil_server.cpp
	exclusive_func_auth_reset.cpp
	exclusive_func_location.cpp
	src/patch_chk_plugin/patch_chk_cache_enqueue.cpp
	src/np/ipc/npparty/server/np_party_vsh_service.cpp
	src/np/ipc/npparty/server/np_party_vsh_context.cpp
	src/np/ipc/npparty/server/np_party_ipc_server.cpp
	src/np/profile/np_utility_profile.cpp
	src/nsx/nsx_xml_dom.cpp
	src/activity_drawobj/activity_drawobj.cpp
	src/activity_drawobj/activity_shader.cpp
	src/activity_drawobj/cg/programs.S
	src/import_savedata_plugin/import_savedata_plugin.cpp
	src/import_savedata_plugin/import_savedata_util.cpp
	src/import_savedata_plugin/import_savedata_controller.cpp
	src/import_savedata_plugin/import_savedata_job_manager.cpp
	src/import_savedata_plugin/import_savedata_dialog.cpp
	src/import_savedata_plugin/import_savedata_jobs.cpp
	src/import_savedata_plugin/import_savedata_exec_lsdb_keys.cpp
	src/import_savedata_plugin/import_savedata_icon_lsdb_keys.cpp
	src/teleport/teleport_service.cpp
	src/teleport/teleport_app_helper.cpp
	src/teleport/teleport_http_server.cpp
	src/teleport/teleport_http_protocol.cpp
	src/teleport/teleport_multicast.cpp
	src/np/oauth/np_oauth_vsh.cpp
	src/np/oauth/np_oauth_request.cpp
	src/np/oauth/np_oauth_response.cpp
	src/np/np_push_vsh/core/np_push_core.cpp
	src/np/np_push_vsh/core/np_push_ctl.cpp
	src/np/np_push_vsh/core/np_push_ctl_cmd.cpp
	src/np/np_push_vsh/core/np_push_net.cpp
	src/np/np_push_vsh/core/np_push_packet.cpp
	src/np/np_push_vsh/core/np_push_user_request.cpp
	src/np/np_push_vsh/core/np_push_callout.cpp
	src/np/np_push_vsh/core/np_push_context.cpp
	src/np/np_push_vsh/core/np_push_session.cpp
	src/np/np_push_vsh/core/np_push_session_cmd.cpp
	src/np/np_push_vsh/core/np_push_user_context.cpp
	src/np/np_push_vsh/core/np_push_connection.cpp
	src/np/np_push_vsh/core/np_push_request.cpp
	src/np/np_push_vsh/core/np_push_get_server_addr_trans.cpp
	src/np/np_push_vsh/service/np_push_dispatcher.cpp
	src/np/np_push_vsh/service/np_push_ipc_context.cpp
	src/np/np_push_vsh/service/np_push_ipc_server.cpp
	src/np/np_push_vsh/service/np_push_ipc_data.cpp
	src/np/np_push_vsh/service/np_push_ipc_tlv.cpp
	src/np/np_websocket/np_websocket_connection.cpp
	src/np/np_websocket/np_websocket_handshake.cpp
	src/np/np_websocket/np_websocket_net.cpp
	src/np/np_websocket/util/np_websocket_util_stream.cpp
	src/np/np_ipc2/np_ipc2_server.cpp
	src/np/np_ipc2/np_ipc2_instance.cpp
	src/np/np_ipc2/np_ipc2_service_server.cpp
	src/np/np_ipc2/np_ipc2_ipmi_server.cpp
	src/np/np_ipc2/np_ipc2_server_blocking.cpp
	src/np/np_ipc2/np_ipc2_server_eventflag.cpp
	src/np/np_ipc2/np_ipc2_server_eventqueue.cpp
	src/np/asm/np_service_base_url_cache.cpp
	src/np/game_presence/np_game_presence.cpp
	src/np/csla/np_csla.cpp
	np_friend_importer.cpp
	np_friend_profile_importer.cpp
	np_friend_cache.cpp
	src/patch_chk_plugin/bgdl_patch_client.cpp
	ex_sound_out_mgr.cpp
	${PSP2_SRC}/sys/sdk/target/src/mt19937/libmt19937.c
	${PSP2_SRC}/sys/sdk/target/src/mt19937/mtrand.S
	${PSP2_SRC}/sys/sdk/target/src/sfmt19937/sfmt19937.c
	${PSP2_SRC}/sys/sdk/target/src/md5/libmd5.c
	${PSP2_SRC}/sys/sdk/target/src/md5/md5.S
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/ces_context.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/ces_ucs_context.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/ces_ucs_callback.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/Str_UTF8_UCS2.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF8.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF32_UTF8.c
	src/fsutil/ces_ucs2_to_utf8.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	src/fsutil/shell_i64ops.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceSblSsUpdateMgr_stub/update_mgr_stub.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_stub.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_io_stub.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_nvs_stub.c
	vshbridge_wrappers.c
	fios2_kernel_wrappers.c
)
target_link_options(vs0_vsh_shell_shell PRIVATE -Wl,--gc-sections)
target_compile_definitions(vs0_vsh_shell_shell PRIVATE PSP2_STRIP_UNUSED)
target_include_directories(vs0_vsh_shell_shell BEFORE PRIVATE "${PSP2_SRC}/vsh/paf/include")
target_include_directories(vs0_vsh_shell_shell PRIVATE
	"${PSP2_SRC}/vsh/paf" "${PSP2_SRC}/contrib/sqlite-3.7.6.3" "${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/sys/internal/usermode/src" "${PSP2_SRC}/vsh/lowlayer/src")
include("${PSP2_SRC}/vsh/paf/cg/cg.cmake")
psp2_paf_cg(vs0_vsh_shell_shell src/activity_drawobj/cg)
# SNC's inlining budget: map::operator[] (0x814096ac) stays out of line in Sony's callers
set_source_files_properties(boot.cpp lsdb_start.cpp net.cpp event_server.cpp app_event_server.cpp
	process_event_server.cpp
	exclusive_func_net.cpp
	exclusive_func_photo_import.cpp
	exclusive_func_tel_init.cpp
	exclusive_func_wallpaper_pick.cpp
	exclusive_func_ime.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=28)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
	PROPERTIES COMPILE_DEFINITIONS PAF_PRX_LOADER_KEEP_UNLOAD)
set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/psmkdc/psm_drm.c
	PROPERTIES INCLUDE_DIRECTORIES "${PSP2_SRC}/sys/internal/usermode/src/psmkdc")
# IsMemoryCardChanged (0x81360c58) goes into CheckAndSyncMemoryCard, the larger members stay out of line
set_source_files_properties(src/dbsetup/id_dat_manager.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=28)
# the application's row's find (0x8140cc54) stays out of line in the game factory's CreateItem
set_source_files_properties(src/applauncher_plugin/src/applauncher_iconinfo_game.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=20)
# Static library and service TUs whose internal helpers Sony keeps out of line (e.g. libSceNpPolling,
# libSceNpRt, libSceNpImps, musiccore IPC, MTP dispatch, LibWMS)
set_source_files_properties(
	calibration.cpp
	media_detect_mgr.cpp
	parental_control_mgr.cpp
	popup_list.cpp
	sfo.cpp
	shell_util_server.cpp
	shutter_sound_server.cpp
	start.cpp
	theme.cpp
	src/bgapputil/bgapputil_server.cpp
	src/dbsetup/dbsetup_lib.cpp
	src/dbsetup/dbsetup_common.cpp
	src/dbsetup/dbrecovery_lib.cpp
	src/esecron/src/esehttp.cpp
	src/filelist/base_activity2_visualizer.cpp
	src/host_collabo/account_link_checker/bind_job.cpp
	src/import_savedata_plugin/import_savedata_controller.cpp
	src/liblocation/src/location_service/gps_emulator.cpp
	src/liblocation/src/location_service/provider_gps_sm.cpp
	src/livearea_plugin/src/livearea_feed.cpp
	src/mtp/src/mtp_marlin_service.cpp
	src/mtp/src/mtp_server.cpp
	src/mtp/src/mtp_service_dispatch.cpp
	src/mtp/src/mtp_storage_usb_handler.cpp
	src/mtp/src/mtp_wrapper.cpp
	src/musiccore_plugin/src/musiccore_audio_output.cpp
	src/musiccore_plugin/src/musiccore_cache_io_engine.cpp
	src/musiccore_plugin/src/musiccore_controller.cpp
	src/musiccore_plugin/src/musiccore_db_manager.cpp
	src/musiccore_plugin/src/musiccore_decoder_manager.cpp
	src/musiccore_plugin/src/musiccore_filter_base.cpp
	src/musiccore_plugin/src/musiccore_heap.cpp
	src/musiccore_plugin/src/musiccore_ipc_service.cpp
	src/musiccore_plugin/src/musiccore_main_thread.cpp
	src/musiccore_plugin/src/musiccore_media_list.cpp
	src/musiccore_plugin/src/musiccore_mp3_media.cpp
	src/musiccore_plugin/src/musiccore_mp3_readers.cpp
	src/musiccore_plugin/src/musiccore_mp4_boxes.cpp
	src/musiccore_plugin/src/musiccore_mp4_media.cpp
	src/musiccore_plugin/src/musiccore_player_base.cpp
	src/musiccore_plugin/src/musiccore_plugin.cpp
	src/musiccore_plugin/src/musiccore_queue.cpp
	src/musiccore_plugin/src/musiccore_state_impls.cpp
	src/musiccore_plugin/src/musiccore_state_machine.cpp
	src/musiccore_plugin/src/musiccore_sync_cache_io.cpp
	src/musiccore_plugin/src/musiccore_wav_at9_media.cpp
	src/musiccore_plugin/src/musiccore_wav_codec.cpp
	src/netctl/net_config.cpp
	src/netctl/net_stun.cpp
	src/netctl/net_upnp.cpp
	src/netctl/net_wispr.cpp
	src/netctl/netctl_core.cpp
	src/netctl/netctl_icm.cpp
	src/netctl/netctl_ipc_server.cpp
	src/np/asm/np_asm_client_vsh.cpp
	src/np/asm/np_service_base_url_cache.cpp
	src/np/auth/np_auth_core.cpp
	src/np/commerce2/np_commerce2_core.cpp
	src/np/commerce2/np_commerce2_http.cpp
	src/np/community/np_community_client.cpp
	src/np/community/np_community_profile.cpp
	src/np/community/np_community_xml.cpp
	src/np/community/np_score_backend.cpp
	src/np/community/np_score_ipc_server.cpp
	src/np/community/np_tus_backend.cpp
	src/np/community/np_tus_ipc_server.cpp
	src/np/csla/np_csla.cpp
	src/np/game_presence/np_game_presence.cpp
	src/np/imps/np_imps_cache_core.cpp
	src/np/imps/np_imps_cache_events.cpp
	src/np/imps/np_imps_cache_stores.cpp
	src/np/imps/np_imps_core_ctl.cpp
	src/np/imps/np_imps_core_notif.cpp
	src/np/imps/np_imps_core_session.cpp
	src/np/imps/np_imps_svc.cpp
	src/np/imps/np_imps_svc_ctxmgr.cpp
	src/np/imps/np_imps_svc_presence.cpp
	src/np/imps/np_imps_util_mpstate.cpp
	src/np/imps/np_imps_util_server.cpp
	src/np/ipc/jga_msg_server.cpp
	src/np/ipc/npauth_ipc_server.cpp
	src/np/ipc/npcommerce2_session_mgr.cpp
	src/np/ipc/npmanager/ipc_server/npmanager_ipc_server.cpp
	src/np/ipc/npparty/server/np_party_ipc_server.cpp
	src/np/ipc/npparty/server/np_party_vsh_service.cpp
	src/np/ipc/nptrophy/nptrophy_ipc_server.cpp
	src/np/ipc/nptrophy/nptrophy_notify.cpp
	src/np/ipc/rt_netinfo_udpp2p.cpp
	src/np/manager/np_manager_core.cpp
	src/np/np_ipc2/np_ipc2_server.cpp
	src/np/np_ipc2/np_ipc2_instance.cpp
	src/np/np_ipc2/np_ipc2_service_server.cpp
	src/np/np_push_vsh/core/np_push_callout.cpp
	src/np/np_push_vsh/core/np_push_connection.cpp
	src/np/np_push_vsh/core/np_push_context.cpp
	src/np/np_push_vsh/core/np_push_ctl.cpp
	src/np/np_push_vsh/core/np_push_get_server_addr_trans.cpp
	src/np/np_push_vsh/core/np_push_packet.cpp
	src/np/np_push_vsh/core/np_push_request.cpp
	src/np/np_push_vsh/core/np_push_session.cpp
	src/np/np_push_vsh/core/np_push_session_cmd.cpp
	src/np/np_push_vsh/core/np_push_user_context.cpp
	src/np/np_push_vsh/core/np_push_user_request.cpp
	src/np/np_push_vsh/service/np_push_dispatcher.cpp
	src/np/np_push_vsh/service/np_push_ipc_context.cpp
	src/np/np_push_vsh/service/np_push_ipc_data.cpp
	src/np/np_push_vsh/service/np_push_ipc_server.cpp
	src/np/np_websocket/np_websocket_connection.cpp
	src/np/np_websocket/np_websocket_handshake.cpp
	src/np/np_websocket/np_websocket_net.cpp
	src/np/np_websocket/util/np_websocket_util_stream.cpp
	src/np/oauth/np_oauth_request.cpp
	src/np/oauth/np_oauth_response.cpp
	src/np/oauth/np_oauth_vsh.cpp
	src/np/polling/np_polling.cpp
	src/np/roster/np_roster_client.cpp
	src/np/roster/np_roster_xml.cpp
	src/np/rt/np_rt_basic.cpp
	src/np/rt/np_rt_core.cpp
	src/np/rt/np_rt_ext.cpp
	src/np/rt/np_rt_stanza.cpp
	src/np/rt/np_rt_util.cpp
	src/np/rt/np_rt_xmpp.cpp
	src/np/sns_fb/np_sns_fb_lib.cpp
	src/np/sns_fb/np_sns_fb_server.cpp
	src/np/sns_fb/np_sns_fb_util.cpp
	src/np/trophy/nptrophy_arbiter.cpp
	src/np/trophy/nptrophy_core_api.cpp
	src/np/trophy/nptrophy_data_files.cpp
	src/np/trophy/nptrophy_http.cpp
	src/np/trophy/nptrophy_io.cpp
	src/np/trophy/nptrophy_net_client.cpp
	src/np/trophy/nptrophy_runtime.cpp
	src/np/trophy/nptrophy_service.cpp
	src/np/trophy/nptrophy_sfm.cpp
	src/np/trophy/nptrophy_storage.cpp
	src/np/trophy/nptrophy_trp.cpp
	src/npdrm_package/npdrm_install_api.cpp
	src/nsx/nsx_clock_updater.cpp
	src/nsx/nsx_whats_new.cpp
	src/nsx/nsx_xml_http.cpp
	src/photo_export/photo_export_convert.cpp
	src/picture_file_creator/picture_encoder.cpp
	src/picture_file_creator/picture_exif_writer.cpp
	src/power_manage_plugin/src/power_manage_auth_state.cpp
	src/power_manage_plugin/src/power_manage_auth.cpp
	src/power_manage_plugin/src/power_manage_keylock.cpp
	src/power_manage_plugin/src/power_manage_menu.cpp
	src/power_manage_plugin/src/power_manage_plugin.cpp
	src/power_manage_plugin/src/power_manage_wallpaper.cpp
	promoter_util_server.cpp
	src/patch_chk_plugin/bgdl_patch_client.cpp
	src/patch_chk_plugin/game_update.cpp
	src/patch_chk_plugin/patch_chk_changeinfo.cpp
	src/screenshot/server/screenshot_ipc_server.cpp
	src/shell_svc/src/shell_svc_activity_client.cpp
	src/sysupchk_plugin/sysupchk_np.cpp
	src/sysupchk_plugin/sysupchk_plugin.cpp
	src/telephony_plugin/src/common/src/tel_message_thread.cpp
	src/telephony_plugin/src/common/src/tel_operator_profile.cpp
	src/telephony_plugin/src/common/src/tel_phone_number_util.cpp
	src/telephony_plugin/src/general/tel_general_logic_mediator2.cpp
	src/telephony_plugin/src/general/tel_general_logic_netctl.cpp
	src/telephony_plugin/src/sms_pdu_transcoder/src/sms_pdu_transcoder/amsslib/LibWMS.cpp
	src/filelist/live2_cell_source.cpp
	src/filelist/lv1status_activity2_visualizer.cpp
	np_friend_importer.cpp
	src/teleport/teleport_app_helper.cpp
	src/theme_plugin/src/theme_plugin.cpp
	src/topmenu_plugin/src/app_check_job.cpp
	src/topmenu_plugin/src/debugger_check_job.cpp
	src/topmenu_plugin/src/install_job.cpp
	src/topmenu_plugin/src/online_storage_delete_launcher.cpp
	src/topmenu_plugin/src/psm_update_job.cpp
	src/topmenu_plugin/src/remove_savedata_job.cpp
	src/topmenu_plugin/src/spawn_process_job.cpp
	src/topmenu_plugin/src/top_window.cpp
	src/topmenu_plugin/src/top_window_base.cpp
	src/topmenu_plugin/src/topmenu_app_error.cpp
	src/topmenu_plugin/src/update_addcont_license_job.cpp
	src/topmenu_plugin/src/update_license_job.cpp
	src/trigger_mgr/time_of_day_timer.cpp
	src/trigger_mgr/trigger_mgr.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0)
# the SDK's start code
set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS SCE_CRT0_SDK_VERSION=0x03650011)
# SNC C mode does not implement C11 _Static_assert used in marlin_hci/rsa.h
set_source_files_properties(
	${PSP2_SRC}/sys/internal/kernel/src/gcauthmgr/rsa_verify.c
	${PSP2_SRC}/sys/internal/kernel/src/gcauthmgr/rsa_digest.c
	${PSP2_SRC}/sys/internal/driver/src/marlin_hci/rsa_public_operation.c
	PROPERTIES COMPILE_OPTIONS "-include;${CMAKE_CURRENT_SOURCE_DIR}/src/fsutil/rsa_snc_compat.h")
# SDK AES, SHA1, SHA256, MD5, and MT19937 libraries (built with GCC 4.8 and GNU AS)
set_source_files_properties(
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	${PSP2_SRC}/sys/sdk/target/src/md5/libmd5.c
	${PSP2_SRC}/sys/sdk/target/src/mt19937/libmt19937.c
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/sdk/target/src/sha256/libsha256.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections")
# libSceAes as Sony built it: GCC -O3 with loop prefetching and no memcpy loop distribution.
set_property(SOURCE ${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c APPEND PROPERTY COMPILE_OPTIONS
	-O3 -fprefetch-loop-arrays -fno-tree-loop-distribute-patterns)
set_source_files_properties(
	${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S
	${PSP2_SRC}/sys/sdk/target/src/mt19937/mtrand.S
	${PSP2_SRC}/sys/sdk/target/src/md5/md5.S
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/sdk/target/src/sha256/sha256.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)
# updater_core sources: use sceClibMemcpy_safe and strip unused functions (such as sceUpdaterInitialize)
set_source_files_properties(
	${PSP2_SRC}/sys/internal/usermode/src/updater_core/updater_core.cpp
	${PSP2_SRC}/sys/internal/usermode/src/updater_core/partition_manager.cpp
	${PSP2_SRC}/sys/internal/usermode/src/updater_core/pup_controller.cpp
	${PSP2_SRC}/sys/internal/usermode/src/updater_core/update_utility.cpp
	${PSP2_SRC}/sys/internal/usermode/src/updater_core/segment_analysis.cpp
	PROPERTIES COMPILE_DEFINITIONS "PSP2_STRIP_UNUSED;UPDATER_CORE_2014;UPDATER_CORE_VSH;sceClibMemcpy=sceClibMemcpy_safe;SceLibKernel_A7819967=sceKernelLockLwMutex;SceLibKernel_499EA781=sceKernelUnlockLwMutex")
# The formatter library is the debug build that the recovery plugins also link
set_source_files_properties(
	${PSP2_SRC}/sys/internal/kernel/src/appmgr/fat_format.c
	${PSP2_SRC}/sys/internal/usermode/src/fsutil/partition.c
	PROPERTIES
	COMPILE_DEFINITIONS "memset=sceClibMemset;memcpy=sceClibMemcpy_safe"
	COMPILE_OPTIONS "-UFW_DEBUG;-DFW_DEBUG=1;-DFAT_FORMAT_USER_KEEP_INLINE;-include;${CMAKE_CURRENT_SOURCE_DIR}/src/auth_reset_plugin/auth_reset_fat_compat.h;-Xautoinlinesize=0;-Xrelaxalias=0")
# Statically linked libSceJson uses SceShell's global new/delete and ScePaf libc helpers
set_source_files_properties(
	${PSP2_SRC}/sys/internal/usermode/src/libSceJson/json_value.cpp
	${PSP2_SRC}/sys/internal/usermode/src/libSceJson/json_container.cpp
	PROPERTIES COMPILE_DEFINITIONS SCE_JSON_STATIC
	COMPILE_OPTIONS "-include;${CMAKE_CURRENT_SOURCE_DIR}/src/fsutil/json_shell_compat.h")
set_source_files_properties(
	${PSP2_SRC}/sys/internal/usermode/src/libSceJson/json_runtime.cpp
	PROPERTIES COMPILE_DEFINITIONS SCE_JSON_STATIC)
# Shell-local UCS-2 to UTF-8 CES conversion uses libSceCes internal headers
set_source_files_properties(
	src/fsutil/ces_ucs2_to_utf8.c
	PROPERTIES INCLUDE_DIRECTORIES "${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src")
# Shared stubs/sources whose user-mode import names differ in SceShell
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/lib/libSceSblSsUpdateMgr_stub/update_mgr_stub.c
	PROPERTIES COMPILE_DEFINITIONS "UPDATE_MGR_STUB_ALL_CALLS;sceClibMemcpy=sceClibMemcpy_safe")
set_source_files_properties(
	src/livespace_db/addcont_emu_util.cpp
	PROPERTIES COMPILE_DEFINITIONS "sceRegMgrGetKeyIntForUser=sceRegMgrGetKeyInt")
set_source_files_properties(
	${PSP2_SRC}/vsh/app/game/game_plugin/psp_source.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_STRING_NOINLINE_EQ_CSTR")
