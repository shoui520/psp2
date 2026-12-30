enable_language(CXX)
# SceShell (vs0:vsh/shell/shell.self), built by Sony with SNC 3.57 in C++: the system software's
# shell, with its resident plugins linked in. Its paf imports take libpaf's link names.
# Sony linked SceShell with psp2ld Identical Code Folding (--icf), collapsing identical C++
# destructors, no-op callbacks, mutex/memory helpers and template instantiations to one address.
# GNU ld 2.27 lacks --icf; use ld.lld when available.
find_program(PSP2_LLD ld.lld)
set(SHELL_KEEP_SYMS
	KdcGetActInfo KdcGetRifInfo KdcGetRifKey KdcGetRifName KdcRemoveActData
	_ZN16DriverController8OnUnusedEv _ZN20LocationIntervalCtrl8OnUnusedEv
	_Z13mtpDialogNoopv _Z15mediaDetectNoopv _Z17shellDesIsWeakKeyy
	_Z18mailResidentOnExitv _Z18mailResidentOnInitv _Z19mailResidentAppNoopv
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
	_ZN23SystemUpdateDownloadJob10OnFinishedEi
	_ZN24LiveAreaContentParserJob15CancelAndDetachEv _ZN24LiveAreaRequestUpdateJob9CancelJobEv
	_ZN24ProviderGpsEventCloseRaw8DispatchEP16ProviderGpsStateP23ProviderGpsStateMachine
	_ZN25FlyingStartEventTimerStop8DispatchEP16FlyingStartStateP23FlyingStartStateMachine
	_ZN26ProviderGpsEventStopSimple8DispatchEP16ProviderGpsStateP23ProviderGpsStateMachine
	_ZN28ProviderGpsEventStatusClosed8DispatchEP16ProviderGpsStateP23ProviderGpsStateMachine
	_ZN29ProviderGpsEventRestartOnStop8DispatchEP16ProviderGpsStateP23ProviderGpsStateMachine
	_ZN29ProviderGpsEventStatusStarted8DispatchEP16ProviderGpsStateP23ProviderGpsStateMachine
	_ZN9telephony14TelBbmcAdapter16WriteDebugStringEPKc
	_ZN30ProviderGpsEventStatusReqStart8DispatchEP16ProviderGpsStateP23ProviderGpsStateMachine
	_ZN31ProviderGpsEventStatusWaitStart8DispatchEP16ProviderGpsStateP23ProviderGpsStateMachine
	_ZN45_GLOBAL__N__21_shell_util_server_cpp_0289778019ShellUtilIntRequestD0Ev
	_ZN45_GLOBAL__N__21_shell_util_server_cpp_0289778019ShellUtilIntRequestD1Ev
	_ZN8filelist27basicVisualizerDeleteObjectEPv
	_sceSfmt19937FillArrayCore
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
	_Z20npUtilityProfileInitjPFPvjEPFvS_EjS_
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
	_ZN18LocationRegWatcher4StopEv
	_ZN18PatchChkController19StopMinDisplayTimerEv
	_ZN19LiveAreaUpdatorImpl11RemoveEntryERK20LiveAreaUpdatorEntry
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
	_ZN8filelist26activityUiInvokeNetConnectEv
	_ZN9telephony13TelObservableC2Ev _ZN9telephony13TelSmsMessage15SetConcatenatedEb
	_ZN9telephony15TelTimerManagerC1Ev
	_ZN9telephony19TelSmsMessageHelper19RequiresUcs2DefaultERKN3paf12basic_stringIwNS1_11char_traitsIwEENS1_9allocatorIwEEEE
	_ZNK17IdDatStateManager19IsMemoryCardChangedEv
	_ZNK9telephony14TelNetScanInfo15GetOperatorNameEPN3paf12basic_stringIwNS1_11char_traitsIwEENS1_9allocatorIwEEEE
	_ZNK9telephony14TelNetworkInfo13GetSignalRssiEPi
	_ZN18ConsoleInfoEntries5WriteEPv
	_ZN3paf6common9SharedPtrINS_4FileEE14DefaultDeleterEPS2_
	__divdi3
	_Z19shellNpHasAccountIdPi
	_Z22nsxGetAnnotationStringRKN3paf3mapINS_12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEES6_NS_4lessIS6_EENS4_IS6_EEEERKS6_SE_
	_Z19nsxFreeMaterialListPN3paf6vectorIP15NsxMaterialItemNS_9allocatorIS2_EEEE
	_ZN20NsxWhatsNewXmlParser16ValidateRootNodeEPK10NsxXmlNode
	sceSblUsExtractSpackage sceSblUsInspectSpackage vshCoredumpCreateDump
)
if(PSP2_LLD)
	set(_SHELL_LLD_KEEP "")
	foreach(_sym IN LISTS SHELL_KEEP_SYMS)
		string(APPEND _SHELL_LLD_KEEP " --undefined=${_sym}")
	endforeach()
	string(APPEND _SHELL_LLD_KEEP
		" --defsym=_ZN3sce2Np4Push13HttpTransBaseC2EPvS3_=SceNpCommonPs4_3FC6688C"
		" --defsym=_ZN3sce2Np4Push13HttpTransBaseD2Ev=SceNpCommonPs4_47D94EF0"
		" --defsym=_ZN3sce2Np4Push14HttpTransBase012OnTransStartEv=SceNpCommonPs4_47443DCE"
		" --defsym=_ZN3sce2Np4Push14HttpTransBase010OnTransEndEv=SceNpCommonPs4_F81085EE"
		" --defsym=_ZN3sce2Np4Push21HttpTransListenerBase15OnTransCallbackEv=SceNpCommonPs4_8EBA83E1")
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
	src/musiccore_plugin/src/musiccore_evflag.cpp
	src/musiccore_plugin/src/musiccore_heap.cpp
	src/musiccore_plugin/src/musiccore_order_list.cpp
	src/musiccore_plugin/src/musiccore_pool.cpp
	src/musiccore_plugin/src/musiccore_rejlist.cpp
	src/musiccore_plugin/src/musiccore_db_mgr.cpp
	src/musiccore_plugin/src/musiccore_player_base.cpp
	src/musiccore_plugin/src/musiccore_player_types.cpp
	src/musiccore_plugin/src/musiccore_slot_pool.cpp
	src/musiccore_plugin/src/musiccore_audio_output.cpp
	src/musiccore_plugin/src/musiccore_track_meta.cpp
	src/musiccore_plugin/src/musiccore_playlist_base.cpp
	src/musiccore_plugin/src/musiccore_playlists.cpp
	src/musiccore_plugin/src/musiccore_engine_pool.cpp
	src/musiccore_plugin/src/musiccore_codec_helper.cpp
	src/musiccore_plugin/src/musiccore_codecs.cpp
	src/musiccore_plugin/src/musiccore_file_stream.cpp
	src/musiccore_plugin/src/musiccore_cache_io_engine.cpp
	src/musiccore_plugin/src/musiccore_wav_parser.cpp
	src/musiccore_plugin/src/musiccore_at9_parser.cpp
	src/musiccore_plugin/src/musiccore_mp3_parser.cpp
	src/musiccore_plugin/src/musiccore_mp3_sub.cpp
	src/musiccore_plugin/src/musiccore_mp4_parser.cpp
	src/musiccore_plugin/src/musiccore_mp4_sub.cpp
	src/musiccore_plugin/src/musiccore_thread_base.cpp
	src/musiccore_plugin/src/musiccore_pipeline.cpp
	src/musiccore_plugin/src/musiccore_aif.cpp
	src/musiccore_plugin/src/musiccore_decoder_mgr.cpp
	src/musiccore_plugin/src/musiccore_wav_factory.cpp
	src/musiccore_plugin/src/musiccore_at9_decoder.cpp
	src/musiccore_plugin/src/musiccore_at9_factory.cpp
	src/musiccore_plugin/src/musiccore_mp3_decoder.cpp
	src/musiccore_plugin/src/musiccore_mp3_factory.cpp
	src/musiccore_plugin/src/musiccore_mp4_decoder.cpp
	src/musiccore_plugin/src/musiccore_mp4_factory.cpp
	src/musiccore_plugin/src/musiccore_state_mgr.cpp
	src/musiccore_plugin/src/musiccore_state_machine.cpp
	src/musiccore_plugin/src/musiccore_states.cpp
	src/musiccore_plugin/src/musiccore_engine.cpp
	src/musiccore_plugin/src/musiccore_sema.cpp
	src/musiccore_plugin/src/musiccore_thread.cpp
	src/musiccore_plugin/src/musiccore_thread_mgr.cpp
	src/musiccore_plugin/src/musiccore_util.cpp
	src/musiccore_plugin/src/musiccore_bufpool.cpp
	src/musiccore_plugin/src/musiccore_plugin_main.cpp
	src/musiccore_plugin/src/musiccore_msgqueue.cpp
	src/np/csla/np_csla.cpp
	src/np/np_websocket/np_websocket_api.cpp
	src/np/np_websocket/np_websocket_core.cpp
	src/np/np_websocket/np_websocket_http.cpp
	src/np/np_websocket/np_websocket_util_stream.cpp
	src/np/np_websocket/np_websocket_filters.cpp
	src/np/np_websocket/np_websocket_net.cpp
	src/np/np_push_vsh/core/np_push_callout.cpp
	src/np/np_push_vsh/core/np_push_connection.cpp
	src/np/np_push_vsh/core/np_push_context.cpp
	src/np/np_push_vsh/core/np_push_core.cpp
	src/np/np_push_vsh/core/np_push_ctl.cpp
	src/np/np_push_vsh/core/np_push_ctl_cmd.cpp
	src/np/np_push_vsh/core/np_push_get_server_addr_trans.cpp
	src/np/np_push_vsh/core/np_push_net.cpp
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
	src/np/np_ipc2/np_ipc2_heap.cpp
	src/np/np_ipc2/np_ipc2_ipmi_server.cpp
	src/np/np_ipc2/np_ipc2_server_blocking.cpp
	src/np/np_ipc2/np_ipc2_server_eventflag.cpp
	src/np/np_ipc2/np_ipc2_server_eventqueue.cpp
	src/np/np_ipc2/np_ipc2_service_server.cpp
	src/np/np_ipc2/np_ipc2_server_core.cpp
	src/np/np_ipc2/np_ipc2_service_api.cpp
	src/np/roster/np_roster_client.cpp
	src/np/roster/np_roster_xml_node.cpp
	src/np/roster/np_roster_xml.cpp
	src/np/sns_fb/np_sns_fb_heap.cpp
	src/np/sns_fb/np_sns_fb_client_node.cpp
	src/np/sns_fb/np_sns_fb_jobs.cpp
	src/np/sns_fb/np_sns_fb_reg.cpp
	src/np/sns_fb/np_sns_fb_req.cpp
	src/np/sns_fb/np_sns_fb_util.cpp
	src/np/sns_fb/np_sns_fb_http_sub.cpp
	src/np/sns_fb/np_sns_fb_http_client.cpp
	src/np/sns_fb/np_sns_fb_fmt.cpp
	src/np/sns_fb/np_sns_fb_rest.cpp
	src/np/sns_fb/np_sns_fb_account.cpp
	src/np/sns_fb/np_sns_fb_graph.cpp
	src/np/sns_fb/np_sns_fb_async.cpp
	src/np/sns_fb/np_sns_fb_server.cpp
	src/np/sns_fb/np_sns_fb_dispatch.cpp
	src/np/oauth/np_oauth_req.cpp
	src/np/oauth/np_oauth.cpp
	src/nsx/nsx_whats_new_api.cpp
	src/nsx/nsx_whats_new_update.cpp
	src/nsx/nsx_push_info.cpp
	src/nsx/nsx_xml_http.cpp
	src/nsx/nsx_xml_parser.cpp
	src/nsx/nsx_xml_sax.cpp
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
	src/np/trophy/nptrophy_core_util.cpp
	src/np/trophy/nptrophy_core_mgr.cpp
	src/np/trophy/nptrophy_core_api.cpp
	src/np/trophy/nptrophy_journal_file.cpp
	src/np/trophy/nptrophy_user_index_storage.cpp
	src/np/trophy/nptrophy_conf_storage.cpp
	src/np/trophy/nptrophy_user_storage.cpp
	src/np/trophy/nptrophy_sfm_stripper.cpp
	src/np/trophy/nptrophy_sfm_data.cpp
	src/np/trophy/nptrophy_sfm_parser.cpp
	src/np/trophy/nptrophy_signed_sfm.cpp
	src/np/trophy/nptrophy_recovery.cpp
	src/np/trophy/nptrophy_net_client.cpp
	src/np/trophy/nptrophy_http.cpp
	src/np/trophy/nptrophy_conf_stream.cpp
	src/np/imps/np_imps_util_server.cpp
	src/np/imps/np_imps_util_mpstate.cpp
	src/np/imps/np_imps_svc.cpp
	src/np/imps/np_imps_svc_presence.cpp
	src/np/imps/np_imps_svc_ctxmgr.cpp
	src/np/imps/np_imps_cache_core.cpp
	src/np/imps/np_imps_cache_stores.cpp
	src/np/imps/np_imps_cache_events.cpp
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
	src/telephony_plugin/src/tel_sms_manager_attribute_factory.cpp
	src/telephony_plugin/src/tel_sms_manager_id_storage_attribute.cpp
	src/telephony_plugin/src/tel_sms_manager_ini_file_attribute.cpp
	src/telephony_plugin/src/tel_sms_manager_registory_attribute.cpp
	src/telephony_plugin/src/tel_sms_manager_memory_attribute.cpp
	src/telephony_plugin/src/sms/tel_sms_logic_mediator_mini.cpp
	src/telephony_plugin/src/sms/tel_sms_logic_mediator.cpp
	src/telephony_plugin/src/sms/tel_sms_logic_sm.cpp
	src/telephony_plugin/src/sms/tel_sms_sender.cpp
	src/telephony_plugin/src/sms/tel_sms_receiver.cpp
	src/telephony_plugin/src/sms/tel_sms_logic_gui.cpp
	src/telephony_plugin/src/general/tel_general_logic_mediator_mini.cpp
	src/telephony_plugin/src/general/tel_general_logic_dialog_manager.cpp
	src/telephony_plugin/src/general/tel_general_logic_gui.cpp
	src/telephony_plugin/src/dbmanager/tel_sms_db_migrator.cpp
	src/telephony_plugin/src/dbmanager/tel_sms_dbmanager.cpp
	src/telephony_plugin/src/sms_pdu_transcoder/wms_ts_gw.cpp
	src/telephony_plugin/src/sms_pdu_transcoder/wms_ts_cdma.cpp
	src/telephony_plugin/src/sms_pdu_transcoder/tel_sms_pdu_transcoder.cpp
	src/telephony_plugin/src/bbmc/tel_bbmc_shared_data.cpp
	src/telephony_plugin/src/bbmc/tel_bbmc_handler.cpp
	src/telephony_plugin/src/bbmc/tel_bbmc_sync.cpp
	src/telephony_plugin/src/bbmc/tel_bbmc_packet_handler.cpp
	src/telephony_plugin/src/bbmc/tel_bbmc_sms_handler.cpp
	src/telephony_plugin/src/bbmc/tel_bbmc_sim_handler.cpp
	src/telephony_plugin/src/bbmc/tel_bbmc_general_handler.cpp
	src/telephony_plugin/src/bbmc/tel_bbmc_adapter.cpp
	src/telephony_plugin/src/bbmc/tel_bbmc_adapter_loopback.cpp
	src/telephony_plugin/src/tel_logic_factory.cpp
	src/telephony_plugin/src/telephony_plugin.cpp
	src/telephony_plugin/src/general/tel_general_logic_netctl.cpp
	src/telephony_plugin/src/general/tel_general_logic_action_api_param.cpp
	src/telephony_plugin/src/general/tel_general_logic_action.cpp
	src/telephony_plugin/src/general/tel_general_logic_mediator.cpp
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
	src/np/asm/np_service_base_url_cache.cpp
	src/np/game_presence/np_game_presence.cpp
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
	${PSP2_SRC}/sys/sdk/target/src/des/des.S
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/ces_context.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/ces_ucs_context.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/ces_ucs_callback.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/Str_UTF8_UCS2.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF8.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF32_UTF8.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/Str_UCS2_UTF8.c
	${PSP2_SRC}/toolchains/libgcc/udiv.S
	${PSP2_SRC}/toolchains/libgcc/idiv.S
	${PSP2_SRC}/toolchains/libgcc/umod.S
	${PSP2_SRC}/toolchains/libgcc/mod.S
	${PSP2_SRC}/toolchains/libgcc/ashldi3.S
	${PSP2_SRC}/toolchains/libgcc/div64.c
	${PSP2_SRC}/toolchains/libgcc/udiv64.c
	shell_i64ops.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceSblSsUpdateMgr_stub/update_mgr_stub.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_stub.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_io_stub.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_nvs_stub.c
	vshbridge_wrappers.c
	fios2_kernel_wrappers.c
)
target_link_options(vs0_vsh_shell_shell PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=_ZN3sce2Np4Push13HttpTransBaseC2EPvS3_=SceNpCommonPs4_3FC6688C
	-Wl,--defsym=_ZN3sce2Np4Push13HttpTransBaseD2Ev=SceNpCommonPs4_47D94EF0
	-Wl,--defsym=_ZN3sce2Np4Push14HttpTransBase012OnTransStartEv=SceNpCommonPs4_47443DCE
	-Wl,--defsym=_ZN3sce2Np4Push14HttpTransBase010OnTransEndEv=SceNpCommonPs4_F81085EE
	-Wl,--defsym=_ZN3sce2Np4Push21HttpTransListenerBase15OnTransCallbackEv=SceNpCommonPs4_8EBA83E1
)
target_compile_definitions(vs0_vsh_shell_shell PRIVATE PSP2_STRIP_UNUSED SHELL_TEL_RESULT_OUT_OF_LINE)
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
	src/np/polling/np_polling.cpp
	src/np/rt/np_rt_basic.cpp
	src/np/rt/np_rt_core.cpp
	src/np/rt/np_rt_ext.cpp
	src/np/rt/np_rt_stanza.cpp
	src/np/rt/np_rt_util.cpp
	src/np/rt/np_rt_xmpp.cpp
	src/np/trophy/nptrophy_runtime.cpp
	src/np/trophy/nptrophy_io.cpp
	src/np/trophy/nptrophy_core_util.cpp
	src/np/trophy/nptrophy_core_mgr.cpp
	src/np/trophy/nptrophy_core_api.cpp
	src/np/trophy/nptrophy_journal_file.cpp
	src/np/trophy/nptrophy_user_index_storage.cpp
	src/np/trophy/nptrophy_conf_storage.cpp
	src/np/trophy/nptrophy_user_storage.cpp
	src/np/trophy/nptrophy_sfm_stripper.cpp
	src/np/trophy/nptrophy_sfm_data.cpp
	src/np/trophy/nptrophy_sfm_parser.cpp
	src/np/trophy/nptrophy_signed_sfm.cpp
	src/np/trophy/nptrophy_recovery.cpp
	src/np/trophy/nptrophy_net_client.cpp
	src/np/trophy/nptrophy_http.cpp
	src/np/trophy/nptrophy_conf_stream.cpp
	src/npdrm_package/npdrm_install_api.cpp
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
# SceNpWebSocket is built at -O0 in Sony's original binary
set_source_files_properties(
	src/np/np_websocket/np_websocket_api.cpp
	src/np/np_websocket/np_websocket_core.cpp
	src/np/np_websocket/np_websocket_http.cpp
	src/np/np_websocket/np_websocket_util_stream.cpp
	src/np/np_websocket/np_websocket_filters.cpp
	src/np/np_websocket/np_websocket_net.cpp
	PROPERTIES COMPILE_OPTIONS -O0)
# the SDK's start code
set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS SCE_CRT0_SDK_VERSION=0x03650011)
# marlin_hci/rsa.h uses C11 _Static_assert; enable EDG C11 mode in SNC
set_source_files_properties(
	${PSP2_SRC}/sys/internal/kernel/src/gcauthmgr/rsa_verify.c
	${PSP2_SRC}/sys/internal/kernel/src/gcauthmgr/rsa_digest.c
	${PSP2_SRC}/sys/internal/driver/src/marlin_hci/rsa_public_operation.c
	PROPERTIES COMPILE_OPTIONS "-Wf,--c11")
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
	${PSP2_SRC}/sys/sdk/target/src/des/des.S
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
# 32-bit and 64-bit integer helpers built with GCC 4.8 libgcc
set_source_files_properties(
	${PSP2_SRC}/toolchains/libgcc/udiv.S
	${PSP2_SRC}/toolchains/libgcc/idiv.S
	${PSP2_SRC}/toolchains/libgcc/umod.S
	${PSP2_SRC}/toolchains/libgcc/mod.S
	${PSP2_SRC}/toolchains/libgcc/ashldi3.S
	PROPERTIES
	COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48"
	INCLUDE_DIRECTORIES "${PSP2_SRC}/contrib/gcc-4.8-2014.05/libgcc/config/arm")
set_source_files_properties(
	${PSP2_SRC}/toolchains/libgcc/div64.c
	${PSP2_SRC}/toolchains/libgcc/udiv64.c
	shell_i64ops.c
	PROPERTIES
	COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;IN_LIBGCC2"
	COMPILE_OPTIONS "-O2;-fno-stack-protector;-fbuilding-libgcc"
	INCLUDE_DIRECTORIES "${PSP2_SRC}/toolchains/libgcc;${PSP2_SRC}/toolchains/libgcc/target;${PSP2_SRC}/contrib/gcc-4.8-2014.05/gcc;${PSP2_SRC}/contrib/gcc-4.8-2014.05/gcc/ginclude;${PSP2_SRC}/contrib/gcc-4.8-2014.05/libgcc;${PSP2_SRC}/contrib/gcc-4.8-2014.05/include")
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

# Keep selected internal helpers out of line via -Xnoinline (replaces source __attribute__((noinline)) spam)
set_property(SOURCE app_event_server.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z22shellAppEventServerAddiPFviPKvjPvES1_+_Z25shellAppEventServerRemoveiPFviPKvjPvES1_")
set_property(SOURCE event_server.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z25shellEventServerSendEventiPKvj+_Z27shellEventServerAddListeneriPFviPKvjPvES1_+_Z30shellEventServerRemoveListeneriPFviPKvjPvES1_")
set_property(SOURCE exclusive_func_mgr.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN16ExclusiveFuncMgr6RemoveEPN3paf6common9SharedPtrI13ExclusiveFuncEE")
set_property(SOURCE np_friend_importer.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN3paf4listINS_13intrusive_ptrI21NpFriendImporterEventEE25NpFriendImporterAllocatorIS3_EE9push_backERKS3_")
set_property(SOURCE playlog.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z16shellPlaylogInitv+_ZN35_GLOBAL__N__11_playlog_cpp_9a1c83c814PlaylogManager14GetCurrentTickEP10SceRtcTick+_ZN35_GLOBAL__N__11_playlog_cpp_9a1c83c814PlaylogManagerC1Ev+_ZN35_GLOBAL__N__11_playlog_cpp_9a1c83c819playlogDispatchSyncEPN4IPMI7SessionEjPKNS0_8DataInfoEjPNS0_10BufferInfoEj")
set_property(SOURCE process_event_server.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z26shellProcessEventServerAddiPFviPKvjPvES1_+_Z27shellProcessEventServerSendiPKvi+_Z29shellProcessEventServerRemoveiPFviPKvjPvES1_")
set_property(SOURCE shutter_sound_server.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN48_GLOBAL__N__24_shutter_sound_server_cpp_613dbd5619ShutterSoundManager4PlayEji")
set_property(SOURCE src/applauncher_plugin/src/applauncher_deletedialog.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z32applauncherDeleteDialogDeleteAppP23ApplauncherDeleteDialog+_Z35applauncherDeleteDialogShowCoreDoneP23ApplauncherDeleteDialog+_Z38applauncherDeleteDialogShowCoreConfirmP23ApplauncherDeleteDialog")
set_property(SOURCE src/applauncher_plugin/src/applauncher_iconeffect.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z15iconEffectUnit3N3paf4math2v4E+_Z16iconEffectCross3N3paf4math2v4ES1_+_Z18iconEffectIdentityv+_ZN19ApplauncherIconTilt5BeginEP19ApplauncherIconView")
set_property(SOURCE src/applauncher_plugin/src/applauncher_pages.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z17iduLayoutJobStartb+_Z18fileDeleteJobStartPKc+_Z25getIconCacheImageJobStartRKN3paf12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEEPFvPNS_13intrusive_ptrINS_5cache19CacheImageInterfaceEEEPvESD_+_Z31reloadFolderIconCaptureJobStartRKN3paf6vectorI22ApplauncherRemovedIconNS_9allocatorIS1_EEEEy+_ZN13FileDeleteJobD1Ev+_ZN20GetIconCacheImageJobD1Ev")
set_property(SOURCE src/console_info/console_info_ci_fields.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z17consoleInfoCiMsIdPK9SceMsInfoPN3paf12basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEE+_Z25consoleInfoCiCountFoldersv+_Z27consoleInfoCiCountBtDevicesv")
set_property(SOURCE src/console_info/console_info_ci_values.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN16ConsoleInfoCiKeyD1Ev+_ZN25ConsoleInfoCiRegValueFile7ReadKeyEPK21ConsoleInfoCiRegFieldPi+_ZN25ConsoleInfoCiRegValueFile8StoreKeyEPK21ConsoleInfoCiRegField")
set_property(SOURCE src/download_plugin/src/download_service.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z13Bgdl_8113A714PN4IPMI7SessionE+_ZN15DownloadService13Bgdl_8113A434Ev+_ZN15DownloadService13Bgdl_8113A4FCERN3paf6common9SharedPtrINS0_3job7JobItemEEE")
set_property(SOURCE src/download_plugin/src/download_service_drm.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z13DrmAddLoginIdP10DrmRequestPKc+_Z15DrmAddProductIdP10DrmRequestPKc+_Z16DrmAddConsoleKeyP10DrmRequestPKh+_Z16DrmAddEnableFlagP10DrmRequesti+_Z16DrmCreateRequestPP10DrmRequestPKc+_Z16DrmDeleteRequestP10DrmRequest+_Z17DrmCreateTemplatev+_Z17DrmDeleteTemplatev+_Z7DrmSendP10DrmRequestPKc+_Z8DrmAbortP10DrmRequest+_Z9DrmGetUrliPPc")
set_property(SOURCE src/esecron/src/esetask.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z19bgdlTaskTitleFolderP7EseTask")
set_property(SOURCE src/impose_plugin/src/impose_zoom.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN10ImposeZoom6FinishEv")
set_property(SOURCE src/livearea_plugin/src/livearea_page_inner.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z23liveareaTickFrameSwitchP18LiveAreaFrameStateP7LiFrameb+_ZN3paf12basic_stringIwNS_11char_traitsIwEENS_9allocatorIwEEE6assignERKS5_jj+_ZNK3paf5graph8PlaneObj12GetScaleModeERNS1_9ScaleModeES3_+_ZN3paf5graph18TextLayoutLineInfoC1Ev")
set_property(SOURCE src/lsdb_job/src/lsdb_jobs.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN14SetIconInfoJobC1EiRKN3paf6common9SharedPtrI12LsdbIconInfoEEiPFvPvS7_ES7_")
set_property(SOURCE src/media_detect/src/media_detect_mgr.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN14MediaDetectMgr11GetInstanceEv+_ZN14MediaDetectMgr11UnmaskEventEi+_ZN14MediaDetectMgr12IsGroMountedEv+_ZN14MediaDetectMgr9MaskEventEi")
set_property(SOURCE src/mtp/src/mtp_marlin_service.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN16MtpMarlinService11finalizeMtpEv+_ZN16MtpMarlinService13getDeviceInfoEijjPvPj+_ZN16MtpMarlinService13initializeMtpEv+_ZN16MtpMarlinService13setDeviceInfoEijPKvj")
set_property(SOURCE src/musiccore_plugin/src/musiccore_at9_factory.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN24MusicCoreAt9CodecFactoryD1Ev+_ZN24MusicCoreAt9ParserThread14InitFirstBlockEP18MusicCorePipeChunkiii")
set_property(SOURCE src/musiccore_plugin/src/musiccore_codec_helper.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z24musicCoreLocalFileExistsPKc+_Z29musicCoreParserFactoryDestroyPvPP19MusicCoreParserBase+_ZN18MusicCoreCodecBase12SetCallbacksEPvS0_S0_S0_S0_+_ZN18MusicCoreCodecBase17SetAudioCallbacksEPvS0_S0_S0_+_ZN19MusicCoreParserBaseC1EPKcj")
set_property(SOURCE src/musiccore_plugin/src/musiccore_db_mgr.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN14MusicCoreDbMgr16HandleCmdSetMuteEPKiPv+_ZN14MusicCoreDbMgrD1Ev")
set_property(SOURCE src/musiccore_plugin/src/musiccore_engine.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN15MusicCoreEngine12FindBusySlotEa+_ZN15MusicCoreEngine12SetAudioMuteEhPj+_ZN15MusicCoreEngine16FindInactiveSlotEa+_ZN15MusicCoreEngine16HandleCmdDbStateEPK16MusicCoreMsgItemPh+_ZN15MusicCoreEngine16SaveSlotSnapshotEPK21MusicCoreSlotSnapshot+_ZN15MusicCoreEngine17GetSlotByCategoryEahh+_ZN15MusicCoreEngine18DidSlotTrackChangeEPK21MusicCoreSlotSnapshot+_ZN15MusicCoreEngine21IsCmdBlockedByPendingEPK16MusicCoreMsgItem+_ZN15MusicCoreEngine7GetMetaEhP20MusicCoreMetaBufDesc+_ZN15MusicCoreEngine8MapErrorEi+_ZN19MusicCorePlayerBase8PopErrorEPjiPvPh+_ZN20MusicCoreIdleTracker12CheckTimeoutEy+_ZN20MusicCoreIdleTracker12UpdateStatusEay")
set_property(SOURCE src/musiccore_plugin/src/musiccore_engine_pool.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN19MusicCoreEnginePool15CalcPayloadSizeEiii+musicCoreEngineCalcAllocSize+musicCoreEngineCalcMsgQueueSize")
set_property(SOURCE src/musiccore_plugin/src/musiccore_file_stream.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z20musicCoreCacheIoOpenPvS_+_Z21musicCoreCacheIoClosePv+_Z22musicCoreCacheIoCreatehPKihS0_hPvS1_iPS1_+_Z22musicCoreCacheIoIsOpenPvPh+_Z23musicCoreCacheIoDestroyPv+_Z23musicCoreCacheIoGetSizePvPx+_Z23musicCoreCacheIoSetPathPvPKc+_Z24musicCoreCacheIoAllocU32j+_Z24musicCoreCacheIoPrefetchPvhPi+_Z24musicCoreCacheIoReadSyncPvhxiPS_Phi+_Z25musicCoreCacheIoReadAsyncPvhxihPS_PiPhi+_Z26musicCoreCacheIoAllocBytesj+_Z26musicCoreCacheIoResetErrorPvPi+_Z28musicCoreCacheIoSetCallbacksPvS_S_S_S_S_S_+_Z28musicCoreCacheIoSetReadAheadPvi+_ZN19MusicCoreStreamBaseC1Ev")
set_property(SOURCE src/musiccore_plugin/src/musiccore_heap.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z27musicCoreCodecMp3GetFactoryv+_Z27musicCoreCodecMp4GetFactoryv+_Z29musicCoreCodecAtracGetFactoryv+_Z30musicCoreCodecMp3GetStackSizesPjS_S_+_Z30musicCoreCodecMp4GetStackSizesPjS_S_+_Z30musicCoreCodecWavGetStackSizesPjS_S_+_Z32musicCoreCodecAtracGetStackSizesPjS_S_+_Z32musicCoreCodecMp3QueryStackSizesPjS_S_+_Z32musicCoreCodecMp4QueryStackSizesPjS_S_+_Z32musicCoreCodecWavQueryStackSizesPjS_S_+_Z34musicCoreCodecAtracQueryStackSizesPjS_S_")
set_property(SOURCE src/musiccore_plugin/src/musiccore_mp3_parser.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z13mp3GetBitRatej+_Z16mp3GetSampleRatej+_ZN18MusicCoreMp3ParserC1EPKci+_ZN22MusicCoreMp3ReaderBaseC1Ev+_ZNK14Mp3FrameHeader10GetBitRateEv+_ZNK14Mp3FrameHeader13GetSampleRateEv")
set_property(SOURCE src/musiccore_plugin/src/musiccore_mp3_sub.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z16isId3v2HeadMagicPKh+_ZN14Mp3Id3v2Header5ParseEPKh+_ZN14Mp3Id3v2HeaderC1Ev+_ZNK14Mp3Id3v2Parser6HasTagEv")
set_property(SOURCE src/musiccore_plugin/src/musiccore_mp4_sub.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN10Mp4BoxBase5ResetEv+_ZN14Mp4FullBoxBase12ResetFullBoxEv+_ZN25Mp4ContainerBoxParserBase20ParseContainerHeaderEPK10Mp4BoxBasePKcP14Mp4FullBoxBasePi")
set_property(SOURCE src/musiccore_plugin/src/musiccore_pipeline.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN13MusicCorePipeD1Ev+_ZN21MusicCorePipeConsumerD1Ev+_ZN21MusicCorePipeProducerD1Ev+_ZN25MusicCoreFilterThreadBaseC1EiPKc+_ZN25MusicCoreParserThreadBaseC1EiPKc+_ZN25MusicCoreSourceThreadBaseC1EiPKc+_ZN25MusicCoreSourceThreadBaseD1Ev")
set_property(SOURCE src/musiccore_plugin/src/musiccore_playlists.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z16readRecordStringPN6dbutil6RefPtrINS_6RecordEEEiPcj+_Z32musicCoreConvertMusicPathToLocalPKcPcj+_ZN19MusicCoreDbPlaylist14FindRowidIndexExjjPj+_ZN27MusicCoreShuffleRowidResultC1Ev")
set_property(SOURCE src/musiccore_plugin/src/musiccore_plugin_main.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z10svc03ClosePN4IPMI7SessionEPK13Svc0dHandleIn+_Z12svc03ControlPN4IPMI7SessionEPK13Svc0dHandleInii+_Z12svc03OpenUriPN4IPMI7SessionEPK13Svc0dHandleInPKcPKv+_Z14svc03OpenUriExPN4IPMI7SessionEPK13Svc0dHandleInPKcPKvt+_Z14svc03ResumeBgmPN4IPMI7SessionEPK13Svc0dHandleIn+_Z14svc03SetEqModePN4IPMI7SessionEPK13Svc0dHandleIni+_Z14svc03SetParam3PN4IPMI7SessionEPK13Svc0dHandleIni+_Z14svc03SetParam4PN4IPMI7SessionEPK13Svc0dHandleIni+_Z14svc03SetParam5PN4IPMI7SessionEPK13Svc0dHandleIni+_Z14svc03SetRepeatPN4IPMI7SessionEPK13Svc0dHandleInj+_Z14svc03SetVolumePN4IPMI7SessionEPK13Svc0dHandleIni+_Z15svc03SetBgmModePN4IPMI7SessionEPK13Svc0dHandleInh+_Z15svc03SetShufflePN4IPMI7SessionEPK13Svc0dHandleInj+_Z15svc03SuspendBgmPN4IPMI7SessionEPK13Svc0dHandleIn+_Z16musicCoreCopyUriPKcPc+_Z16svc0dMapPlayModejPh+_Z17svc03GetAudioTypePN4IPMI7SessionEPK13Svc0dHandleInPi+_Z17svc03MapAudioTypejPi+_Z17svc03MapCodecTypejPi+_Z17svc03MapControlOpiPiS_+_Z17svc03MapLastError12Svc0dErrInfoP11Svc0dErrOut+_Z17svc03OpenPlaylistPN4IPMI7SessionEPK13Svc0dHandleInPK17Svc03PlaylistSpec+_Z17svc03SetAudioMutePN4IPMI7SessionEPK13Svc0dHandleInj+_Z17svc03SetEqualizerPN4IPMI7SessionEPK13Svc0dHandleIniii+_Z17svc0dMapControlOpiPiS_+_Z17svc0dMapLastError12Svc0dErrInfoP11Svc0dErrOut+_Z17svc0dMapPlayStateiPi+_Z18svc03MapEventError12Svc0dErrInfoP16Svc03EventErrOut+_Z18svc03SetRejectListPN4IPMI7SessionEPK13Svc0dHandleInPK15Svc03RejectList+_Z18svc0dMapEventError12Svc0dErrInfoP11Svc0dErrOut+_Z19svc03OpenPlaylistExPN4IPMI7SessionEPK13Svc0dHandleInPK17Svc03PlaylistSpect+_Z19svc03ResetBlacklistPN4IPMI7SessionEPK13Svc0dHandleIn+_Z20musicCoreMapBoolFlagjPi+_Z20musicCoreSendControlPK15MusicCoreHandleji+_Z21musicCoreMapAudioType23MusicCoreAudioTypeParamPj+_Z21musicCoreMapCodecTypeiPi+_Z21musicCoreMapPlayStateaPj+_Z22musicCoreCopyTrackInfoPKcPKhPc+_Z22musicCoreMapRepeatFlagiPi+_Z22musicCoreMapSourceModejPi+_Z23musicCoreMapShuffleModeiPj+_Z23svc03MapPlaylistTypeOutjPj+_Z25musicCoreMapPriorityStateaPi+_Z9svc03OpenPN4IPMI7SessionEPK13Svc0dHandleIn+_ZN19MusicCoreController11InitGlobalsEv+_ZN19MusicCoreController11SetMuteFlagEPK15MusicCoreHandleh+_ZN19MusicCoreController12GetErrorInfoEPK15MusicCoreHandlePi+_ZN19MusicCoreController12GetRawStatusEPK15MusicCoreHandlePh+_ZN19MusicCoreController12GetTrackMetaEPK15MusicCoreHandlePhS3_+_ZN19MusicCoreController12SetAudioMuteEPK15MusicCoreHandleh+_ZN19MusicCoreController12SetSlotMutedEjih+_ZN19MusicCoreController13ClearMuteFlagEPK15MusicCoreHandleh+_ZN19MusicCoreController13GetActiveListEPK15MusicCoreHandlePh+_ZN19MusicCoreController13ResolveSlotIdEjiPh+_ZN19MusicCoreController14GetImposeFlagsEPK15MusicCoreHandlePh+_ZN19MusicCoreController14SendCommandTagEj16MusicCoreCtrlTagPKvj+_ZN19MusicCoreController15HandleLoadTrackEPK16MusicCoreMsgItem+_ZN19MusicCoreController15HandleSetConfigEPK16MusicCoreMsgItem+_ZN19MusicCoreController15HandleSetEffectEPK16MusicCoreMsgItem+_ZN19MusicCoreController15HandleSetEqModeEPK16MusicCoreMsgItem+_ZN19MusicCoreController16DecodeHandleSlotEPK16MusicCoreMsgItemPiPh+_ZN19MusicCoreController16HandleSystemMuteEPK16MusicCoreMsgItem+_ZN19MusicCoreController16SetSlotPlayStateEjih+_ZN19MusicCoreController17GetImposeMetadataEPK15MusicCoreHandlePh+_ZN19MusicCoreController17HandleAcquireSlotEPK16MusicCoreMsgItem+_ZN19MusicCoreController17HandleEvent2PauseEPK16MusicCoreMsgItem+_ZN19MusicCoreController17HandleReleaseSlotEPK16MusicCoreMsgItem+_ZN19MusicCoreController18HandleEvent3ResumeEPK16MusicCoreMsgItem+_ZN19MusicCoreController19HandleSetRepeatModeEPK16MusicCoreMsgItem+_ZN19MusicCoreController20GetSlotEffectiveFlagEjiPh+_ZN19MusicCoreController20HandleAppFocusChangeEPK16MusicCoreMsgItem+_ZN19MusicCoreController20HandleSetShuffleModeEPK16MusicCoreMsgItem+_ZN19MusicCoreController22RegisterNotifyCallbackEPFiiiiiE+_ZN19MusicCoreController24UnregisterNotifyCallbackEPFiiiiiE+_ZN19MusicCoreController6GetUriEPK15MusicCoreHandlePc+_ZN19MusicCoreController7RunLoopEv+_ZN19MusicCoreController8PopErrorEPK15MusicCoreHandlePi+_ZN19MusicCoreController9GetExInfoEPK15MusicCoreHandlePh+_ZN19MusicCoreController9GetVolumeEPK15MusicCoreHandlePi+_ZN19MusicCoreControllerC1EPi+_ZN19MusicCoreControllerD1Ev")
set_property(SOURCE src/musiccore_plugin/src/musiccore_pool.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN13MusicCorePoolD1Ev+_ZN18MusicCorePoolEntryC1Ejjj")
set_property(SOURCE src/musiccore_plugin/src/musiccore_state_machine.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z17calcSkipDirectionjiiiPiS_+_ZN21MusicCoreStateStoppedC1EP28MusicCoreSessionStateMachinePv")
set_property(SOURCE src/netctl/net_dhcp.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z11dhcpBufFreeP10NetDhcpBuf+_Z12dhcpBufAllocPKvj+_Z15dhcpTimerCancelP17NetDhcpTimerQueueP12NetDhcpTimer+_Z16dhcpSendArpProbeijj+_Z18dhcpBeginLinkLocalP13NetDhcpClient+_Z19dhcpTimerDestroyAllP17NetDhcpTimerQueue+_Z20dhcpSendRenewRequestP13NetDhcpClientjjj+_Z21dhcpGenerateUniqueXidv+_Z22dhcpGetInterfaceHwInfoiP15SceNetEtherAddrPj+_Z23dhcpStartLinkLocalProbeP13NetDhcpClient+_Z26dhcpSelectLinkLocalAddressP13NetDhcpClientt")
set_property(SOURCE src/np/asm/np_service_base_url_cache.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN3sce2Np4Push18CalloutHandlerBaseC1Ev+_ZN3sce2np16BaseUrlCacheList10CreateNodeENS0_21BaseUrlCacheRecordRefE+_ZN3sce2np16BaseUrlCacheList5ClearEv+_ZN3sce2np16BaseUrlCacheList5EraseEPNS0_16BaseUrlCacheNodeE+_ZN3sce2np16BaseUrlCacheList7PopBackEv+_ZN3sce2np16BaseUrlCacheListD1Ev")
set_property(SOURCE src/np/csla/np_csla.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z11cslaCoreGetiPvh+_Z11cslaInitRngv+_Z12cslaCoreInitPK15NpCslaAllocator+_Z12cslaCoreTermv+_Z12cslaFreePairPvS_S_+_Z12cslaGetAllocv+_Z12cslaHttpInitv+_Z12cslaHttpTermv+_Z13cslaCoreAborti+_Z13cslaHttpAbortP11CslaHttpReq+_Z14cslaClientInitPK15NpCslaAllocator+_Z14cslaCoreCreatePi+_Z15cslaCoreDestroyi+_Z15cslaHttpSubTermv+_Z15cslaSignRequestPvPPcPKcS3_jy+_Z16cslaHttpAbortReqP11CslaHttpReq+_Z16cslaHttpOpenPostP11CslaHttpReqPKcy+_Z17cslaHttpCreateReqPvPP11CslaHttpReq+_Z18cslaHttpDestroyReqP11CslaHttpReq+_Z18cslaParseErrorJsoniPKcjPj+_Z18cslaParseTokenJsonPKcjPcj+_Z19cslaParseJwtPayloadP10SceRtcTickPKcj+_Z20cslaExtractJwtExpiryPvP10SceRtcTickPKc+_Z20cslaGetEncodedTicketPvPPc+_Z20cslaHttpRequestTokenP11CslaHttpReqPKcS2_S2_S2_jjyS2_Pcj+_Z24cslaGetEncryptedOpenPsIdPvPPcS1_+_Z25cslaFormatSystemSwVersionPc+_ZN10CslaClient10AddRequestEP11CslaRequest+_ZN10CslaClient10HasRequestEi+_ZN10CslaClient11FindRequestEi+_ZN10CslaClient11GetInstanceEv+_ZN10CslaClient13RemoveRequestEP11CslaRequest+_ZN10CslaClient4LockEv+_ZN10CslaClient6UnlockEv+_ZN11CslaRequest5AbortEv+_ZN11CslaRequest7SetBusyEv+_ZN11CslaRequestC1EPKiP10CslaClient+_ZN12WsObjectBaseC1Ev+_ZN14CslaTokenCache5ClearEv+_ZN14CslaTokenCacheC1EP10CslaClient+_ZNK11CslaRequest6IsBusyEv+_ZNK11CslaRequest9IsAbortedEv")
set_property(SOURCE src/np/game_presence/np_game_presence.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN16GamePresenceTask12NotifyFinishEv+_ZN16GamePresenceTaskC1E18GamePresenceAction+_ZN16GamePresenceTaskC1E18GamePresenceActioniiPN4IPMI7SessionEPFiS3_iEPKc+_ZN16GamePresenceTaskD1Ev+_ZN21NpGamePresenceJobBaseD1Ev+_ZN21NpGamePresenceJobItemD1Ev")
set_property(SOURCE src/np/imps/np_imps_util_mpstate.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN14NpImpsHsmStateC1EPKc+_ZN15NpImpsSingletonI25HsmActionNotifyPushOnlineE11GetInstanceEv+_ZN15NpImpsSingletonI33HsmActionEnterOnlineAndNotifyPushE11GetInstanceEv")
set_property(SOURCE src/np/ipc/np_job_queue.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z12npLwCondDtorP11NpIpcLwCond+_Z14npLwCondCreateP11NpIpcLwCondPKcP12NpIpcLwMutex+_Z15npLwCondDestroyP11NpIpcLwCond+_Z15npLwMutexCreateP12NpIpcLwMutexPKci+_Z16npLwMutexDestroyP12NpIpcLwMutex+_ZN12NpThreadBase4JoinEPi+_ZN12NpThreadBase5StartEv+_ZN12NpThreadBase6CreateEPKcij+_ZN12NpThreadBase6DeleteEv")
set_property(SOURCE src/np/np_ipc2/np_ipc2_server_core.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN3sce2Np4Ipc214ServerRegistry4InitEv+_ZN3sce2Np4Ipc214ServerRegistry7StopAllEv+_ZN3sce2Np4Ipc214ServerRegistry8StartAllEv+_ZN3sce2Np4Ipc214ServerRegistryC1Ev+_ZN3sce2Np4Ipc214ServerRegistryD1Ev")
set_property(SOURCE src/np/np_push_vsh/core/np_push_ctl.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN3sce2Np4Push3Ctl14DestroyContextEiPi+_ZN3sce2Np4Push3Ctl18NotifyContextEventEiiiiPPv+_ZN3sce2Np4Push3Ctl20NotifySessionPacket1EiPPv+_ZN3sce2Np4Push3Ctl20NotifySessionPacket2EiPPv+_ZN3sce2Np4Push3Ctl20NotifySessionPacket3EiPPv+_ZN3sce2Np4Push3Ctl22CompleteUserRequestCmdEPKNS1_6CtlCmdEi+_ZN3sce2Np4Push3Ctl51StateConnecting_ProcessUserRequestSetPresenceOnlineEi+_ZN3sce2Np4Push3Ctl52StateEstablished_ProcessUserRequestSetPresenceOnlineEi+_ZN3sce2Np4Push3Ctl7PostCmdEPKNS1_6CtlCmdEPKj")
set_property(SOURCE src/np/np_push_vsh/core/np_push_packet.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN3sce2Np4Push10CopyTranIdEPcPKc+_ZN3sce2Np4Push6PacketC1Ev")
set_property(SOURCE src/np/np_push_vsh/core/np_push_session.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN3sce2Np4Push7Session15HandleAckPacketEPPv+_ZN3sce2Np4Push7Session15HandleCmdCancelEPKNS1_10SessionCmdE+_ZN3sce2Np4Push7Session22DrainCompletedRequestsEv")
set_property(SOURCE src/np/np_push_vsh/service/np_push_ipc_context.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN3sce2Np4Push16MatchServiceNameEPKcPKv+_ZN3sce2Np4Push16PushBackRegEntryEPPNS1_10IpcRegNodeEPNS1_13IpcRefPtrListEPKNS1_11IpcRegEntryE+_ZN3sce2Np4Push17IpcProcessContext18FindIpcUserContextEPPvPKv+_ZNK3sce2Np4Push13IpcRefPtrList9PeekFrontEPPv")
set_property(SOURCE src/np/np_push_vsh/service/np_push_ipc_server.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN21PushNotificationEntryD1Ev+_ZN3sce2Np4Push18DispatchSyncMethodEP15PushIpmiSessionjPK16PushIpmiDataInfojPS4_i+_ZN3sce2Np4Push24PeekNotificationDataTypeEP15PushIpmiSessioniiiii+_ZN3sce2Np4Push24PeekNotificationOnlineIdEP15PushIpmiSessioniiiii+_ZN3sce2Np4Push28RegisterNotificationDataTypeEP15PushIpmiSessionPKci+_ZN3sce2Np4Push28RegisterNotificationOnlineIdEP15PushIpmiSessionPKv+_ZN3sce2Np4Push29HandleGetNotificationDataTypeEP15PushIpmiSessionPK16PushIpmiDataInfojPS4_i+_ZN3sce2Np4Push29HandleGetNotificationOnlineIdEP15PushIpmiSessionPK16PushIpmiDataInfojPS4_i+_ZN3sce2Np4Push30UnregisterNotificationDataTypeEP15PushIpmiSessionPKc+_ZN3sce2Np4Push30UnregisterNotificationOnlineIdEP15PushIpmiSessionPKv+_ZN3sce2Np4Push8DataType3SetEPKc+_ZN3sce2Np4Push8DataTypeC1Ev")
set_property(SOURCE src/np/oauth/np_oauth.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z19npOAuthMapHttpErroriii+_Z20npOAuthDecodeIdTokenPKcP20NpOAuthIdTokenClaims+_Z24npOAuthCheckClearSessioni+_Z25npOAuthParseIdTokenClaimsPKcjP20NpOAuthIdTokenClaims+_Z25npOAuthParseNpssoResponseP14NpOAuthRequestiiyP20NpOAuthNpssoResponse+_Z29npOAuthParseAuthorizeResponseP14NpOAuthRequestiiyP24NpOAuthAuthorizeResponse+_Z30npOAuthParseAccessTokenWrapperP14NpOAuthRequestiiyP26NpOAuthAccessTokenResponse+_ZN17NpOAuthScopedLockC1EPK14NpOAuthRequest+_ZN17NpOAuthScopedLockD1Ev")
set_property(SOURCE src/np/roster/np_roster_client.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z12npRosterFreePv+_Z12readHttpDataiPvjPh+_Z14npRosterMallocj+_Z15getTicketBase64iPPc+_Z16freeTicketBase64Pc+_Z17initClientContextv+_Z17termClientContextv+_Z18abortClientRequesti+_Z18releaseRequestSlotP15NpRosterRequest+_Z18updateServerStatusPKvP15NpRosterRequest+_Z19createClientRequestv+_Z20destroyClientRequesti+_Z21npRosterAllocatorInitPK17NpRosterInitParam+_Z21npRosterAllocatorTermv+_Z24destroyAllClientRequestsv")
set_property(SOURCE src/np/roster/np_roster_xml.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z10formatUIntPcjj+_Z10freeXmlPtrPc+_Z11initBufPoolP13RosterBufPool+_Z12setupBufPoolP13RosterBufPoolPvj+_Z14acquireBufPoolP13RosterBufPoolPPc+_Z14formatJidToBufPK7SceNpIdPcjPh+_Z14releaseBufPoolP13RosterBufPool+_Z14xmlBuilderOpenP16RosterXmlBuilder+_Z15xmlBuilderCloseP16RosterXmlBuilder+_Z17xmlBuilderDestroyP16RosterXmlBuilder+_Z18buildSingleItemXmlP16RosterXmlBuilderPK7SceNpIdPKcjS5_S5_+_Z19xmlBuilderConstructP16RosterXmlBuilder+_Z19xmlBuilderSerializeP16RosterXmlBuilderPPcPj+_Z20buildDeleteFriendXmlP16RosterXmlBuilderPK7SceNpIdPKcjS5_S5_+_Z20buildGetBlockListXmlP16RosterXmlBuilderjjPKcjS2_S2_+_Z21buildGetFriendListXmlP16RosterXmlBuilderiPKcjS2_S2_+_Z21buildRequestFriendXmlP16RosterXmlBuilderPK7SceNpIdPKcS5_jS5_S5_+_Z23buildUpdateBlockListXmlP16RosterXmlBuilderPK22NpRosterBlockListEntryjPKcjS5_S5_+_ZN12RosterSaxBuf9SetBufferEPvj+_ZN12RosterSaxBufC1Ev+_ZN12RosterSaxCtx10ParseChunkEPKvjh+_ZN12RosterSaxCtx4OpenEv+_ZN12RosterSaxCtx5CloseEv+_ZN12RosterSaxCtx5ResetEv+_ZN12RosterSaxCtx8EndParseEv+_ZN14RosterItemNodeC1Ev+_ZN14RosterListNode15SetSizeDelegateEP12RosterSaxBuf+_ZN14RosterListNodeC1Ev+_ZN15BlockListParser11SetCountBufEPj+_ZN15BlockListParser11SetTotalBufEPj+_ZN15BlockListParser12SetResultBufEPi+_ZN15BlockListParser13SetEntriesBufEP7SceNpIdj+_ZN15BlockListParserC1Ev+_ZN16FriendListParser11SetCountBufEPj+_ZN16FriendListParser11SetTotalBufEPj+_ZN16FriendListParser12SetResultBufEPi+_ZN16FriendListParser13SetEntriesBufEP19NpRosterFriendEntryj+_ZN16FriendListParserC1Ev+_ZN17BlockListRootNodeC1Ev+_ZN17BlockListRootNodeD1Ev+_ZN17ResultAttrHandler14ParseResultHexEPKc+_ZN17RosterXmlNodeBase10EndElementEPKc+_ZN17RosterXmlNodeBase12StartElementEPKcPKv+_ZN17RosterXmlNodeBase15AddOptionalAttrEP21RosterAttrHandlerBase+_ZN17RosterXmlNodeBase15AddRequiredAttrEP21RosterAttrHandlerBase+_ZN18AcceptFriendParser12SetResultBufEPi+_ZN18AcceptFriendParserC1Ev+_ZN18DeleteFriendParserC1Ev+_ZN18FriendListRootNodeC1Ev+_ZN18FriendListRootNodeD1Ev+_ZN19RequestFriendParserC1Ev+_ZN21RosterAttrHandlerBaseC1Ev+_ZN21UpdateBlockListParserC1Ev")
set_property(SOURCE src/np/sns_fb/np_sns_fb_account.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z14verifyFacebookiPKc+_Z19fetchAccountProfileiPi")
set_property(SOURCE src/np/sns_fb/np_sns_fb_graph.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z16feedPostInternaliPKcS0_S0_S0_iiPi+_Z22snsFbNotifyLoginFailedv+_Z23snsFbFormatCountWstringj+_Z27snsFbCalcTrophyBatchBufSizePKcS0_PK20SnsFbTrophyBatchItemi")
set_property(SOURCE src/np/sns_fb/np_sns_fb_heap.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN3sce2Np5SnsFb10SnsFbMutex4LockEv+_ZN3sce2Np5SnsFb10SnsFbMutex6UnlockEv+_ZN3sce2Np5SnsFb11snsFbMallocEj+_ZN3sce2Np5SnsFb15SnsFbHeapObjectC1Ev+_ZN3sce2Np5SnsFb15SnsFbHeapObjectD1Ev+_ZN3sce2Np5SnsFb9snsFbFreeEPv")
set_property(SOURCE src/np/sns_fb/np_sns_fb_http_client.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN11SnsFbXmlBufC1Ev+_ZN49_GLOBAL__N__25_np_sns_fb_http_client_cpp_faf08f2812sendHttpBodyEiPKhy+_ZN49_GLOBAL__N__25_np_sns_fb_http_client_cpp_faf08f2813sendAuthLoginEPK21SnsFbHttpClientConfigP16SnsFbSessionDataPNS_21SnsFbJsonClientHandleEPNS_14SnsFbParamListEPNS_20SnsFbJsonResponseCtxE+_ZN49_GLOBAL__N__25_np_sns_fb_http_client_cpp_faf08f2815SnsFbTextBuffer5c_strEv+_ZN49_GLOBAL__N__25_np_sns_fb_http_client_cpp_faf08f2815SnsFbTextBuffer5clearEv+_ZN49_GLOBAL__N__25_np_sns_fb_http_client_cpp_faf08f2815SnsFbTextBuffer6appendEPKvj+_ZN49_GLOBAL__N__25_np_sns_fb_http_client_cpp_faf08f2815SnsFbTextBufferD1Ev+_ZN49_GLOBAL__N__25_np_sns_fb_http_client_cpp_faf08f2815copySessionDataEP16SnsFbSessionDataPKS0_+_ZN49_GLOBAL__N__25_np_sns_fb_http_client_cpp_faf08f2817encodeRequestBodyEPKNS_14SnsFbParamListEPKcPcj+_ZN49_GLOBAL__N__25_np_sns_fb_http_client_cpp_faf08f2819SnsFbSaxHandlerBaseC1EP17SnsFbRestErrorOut+_ZN49_GLOBAL__N__25_np_sns_fb_http_client_cpp_faf08f2819SnsFbSaxHandlerBaseD1Ev+_ZN49_GLOBAL__N__25_np_sns_fb_http_client_cpp_faf08f2819feedClientResetJsonEPNS_21SnsFbFeedClientHandleEPPNS_21SnsFbJsonClientHandleE+_ZN49_GLOBAL__N__25_np_sns_fb_http_client_cpp_faf08f2819sendGetLoggedInUserEPK21SnsFbHttpClientConfigPK16SnsFbSessionDataPNS_21SnsFbJsonClientHandleEPNS_14SnsFbParamListEPNS_20SnsFbJsonResponseCtxE+_ZN49_GLOBAL__N__25_np_sns_fb_http_client_cpp_faf08f2820SnsFbJsonHandlerBaseC1Ev+_ZN49_GLOBAL__N__25_np_sns_fb_http_client_cpp_faf08f2821callGrantExtendedPermEPK21SnsFbHttpClientConfigPK16SnsFbSessionDataPNS_21SnsFbJsonClientHandleEPNS_14SnsFbParamListEP17SnsFbRestErrorOut+_ZN49_GLOBAL__N__25_np_sns_fb_http_client_cpp_faf08f2821sendGrantExtendedPermEPK21SnsFbHttpClientConfigPK16SnsFbSessionDataPNS_21SnsFbJsonClientHandleEPNS_14SnsFbParamListEPNS_20SnsFbJsonResponseCtxE")
set_property(SOURCE src/np/sns_fb/np_sns_fb_server.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z15npSnsFbHttpInitv+_Z15npSnsFbResetAllv+_Z15npSnsFbSubInitDi+_Z15npSnsFbSubTermDv+_Z17npSnsFbUtilIsInitv+_Z19npSnsFbAbortRequesti+_Z19npSnsFbResetSessionv+_Z20npSnsFbCreateContextv+_Z21npSnsFbDestroyContexti+_Z21npSnsFbGetAccessTokenPci+_Z21npSnsFbGetSessionInfoPc+_Z23npSnsFbGetShareSettingsPiS_S_S_+_Z23npSnsFbSetShareSettingsPKiS0_S0_S0_+_Z25npSnsFbResetShareSettingsv+_Z27npSnsFbIsShareRatingEnabledPi+_Z27npSnsFbIsShareTrophyEnabledPi+_Z29npSnsFbIsSharePurchaseEnabledPi")
set_property(SOURCE src/np/trophy/nptrophy_recovery.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN23TrophyTrpSpaceEstimator11EstimateUr0EP12TrophyHandleP13TrophyTrpFilePK20TrophyExtractOptionsPy+_ZN23TrophyTrpSpaceEstimator11EstimateUx0EP12TrophyHandleP13TrophyTrpFilePK20TrophyExtractOptionsPy+_ZN23TrophyTrpSpaceEstimator11FilterEntryEP12TrophyHandleP13TrophyTrpFilePK20TrophyExtractOptionsjPbP15TrophyAssetDesc+_ZN23TrophyTrpSpaceEstimator13HashEntryOnlyEP12TrophyHandleP13TrophyTrpFilejP14TrophyHashSinkPy+_ZN23TrophyTrpSpaceEstimator18ExtractSingleEntryEP12TrophyHandleP13TrophyTrpFilejPK20TrophyExtractOptionsP14TrophyHashSinkPyP15TrophyAssetDescPP16TrophyConfHandle+_ZN23TrophyTrpSpaceEstimator19TakeDefaultConfDataEPP14TrophyConfData+_ZN23TrophyTrpSpaceEstimator23TakeLocalizedConfHandleEPP16TrophyConfHandle")
set_property(SOURCE src/nsx/nsx_push_info.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN18NsxPushInfoChecker14ProcessEntriesERKN3paf6vectorIP15NsxMaterialItemNS0_9allocatorIS3_EEEES8_+_ZN18NsxPushInfoChecker26BuildNotificationActionUrlEPK15NsxMaterialItem+_ZN18NsxPushInfoChecker3RunEv+_ZN18NsxPushInfoChecker6CommitEv+_ZN18NsxPushInfoChecker9ParseXmlsEPN3paf6vectorIP15NsxMaterialItemNS0_9allocatorIS3_EEEES7_+_ZN18NsxPushInfoCheckerC1Ev+_ZN18NsxPushInfoCheckerD1Ev+_ZN20NsxPushInfoXmlParserC1EPKy")
set_property(SOURCE src/nsx/nsx_whats_new_api.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z15nsxPushInfoInitv+_Z20nsxWhatsNewLoadCachev+_Z22nsxGetAnnotationStringRKN3paf3mapINS_12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEES6_NS_4lessIS6_EENS4_IS6_EEEERKS6_SE_+_ZN18NsxUpdateNsxObjJobC1EPvPFvS0_ES0_b+_ZN19NsxPushInfoCheckJobC1Ev+_ZN23NsxWhatsNewAccessorImpl20LoadMaterialsWrapperEPN3paf6vectorIP15NsxMaterialItemNS0_9allocatorIS3_EEEEPy+_ZN23NsxWhatsNewAccessorImplC1EPFvPvES0_+_ZN23NsxWhatsNewAccessorImplD1Ev")
set_property(SOURCE src/nsx/nsx_whats_new_update.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z17nsxWriteXmlFooterRKN3paf6common9SharedPtrINS_4FileEEE+_Z17nsxWriteXmlHeaderRKN3paf6common9SharedPtrINS_4FileEEEPK10NsxXmlNode+_Z17nsxWriteXmlSpacesRKN3paf6common9SharedPtrINS_4FileEEEP10NsxXmlNodePNS_4listI12NsxImagePairNS_9allocatorIS9_EEEEb+_Z27nsxCommitFileWithTimestampsPN3paf6thread5MutexEPKcS4_PKyS6_")
set_property(SOURCE src/nsx/nsx_xml_sax.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN16NsxXmlSaxBuilderC1EP10NsxXmlNode")
set_property(SOURCE src/telephony_plugin/src/common/src/tel_attribute_manager.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN9telephony19TelAttributeManager10InitStoresEv+_ZN9telephony19TelAttributeManager10TermStoresEv+_ZN9telephony19TelAttributeManagerC1EPNS_19TelAttributeFactoryE")
set_property(SOURCE src/telephony_plugin/src/general/tel_general_logic_action.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN9telephony20TelGeneralLpmManager10SetBbmcLpmEbb+_ZN9telephony20TelGeneralLpmManager18GetCurrentLpmStateEPb+_ZN9telephony20TelGeneralLpmManager24SetLowPowerModeImmediateEb+_ZN9telephony27TelGeneralComFailureCounter12SetThresholdEii+_ZN9telephony27TelGeneralComFailureCounterC1Ev+_ZN9telephony27TelGeneralComFailureCounterD1Ev+_ZN9telephony31TelGeneralLogicActionEventParamC1Ev+_ZNK9telephony27TelGeneralComFailureCounter16GetFailureCodeAtEj+_ZNK9telephony31TelGeneralLogicActionEventParam8GetEventEPNS_12TelEventInfoE")
set_property(SOURCE src/telephony_plugin/src/general/tel_general_logic_mediator.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN9telephony23TelGeneralLogicMediator19HandleBbmcComBootNgERKNS_12TelEventInfoE+_ZN9telephony23TelGeneralLogicMediator19HandleBbmcComBootOkERKNS_12TelEventInfoE+_ZN9telephony23TelGeneralLogicMediator20HandleAttributeErrorERKNS_12TelEventInfoE+_ZN9telephony23TelGeneralLogicMediator20HandleBbmcNetScanFinERKNS_12TelEventInfoE+_ZN9telephony23TelGeneralLogicMediator20HandleBbmcSetupReadyERKNS_12TelEventInfoE+_ZN9telephony23TelGeneralLogicMediator22HandleBbmcExceedHiTempERKNS_12TelEventInfoE+_ZN9telephony23TelGeneralLogicMediator22HandleBbmcNetworkReadyERKNS_12TelEventInfoE+_ZN9telephony23TelGeneralLogicMediator23HandleBbmcNetScanFailedERKNS_12TelEventInfoE+_ZN9telephony23TelGeneralLogicMediator32HandleBbmcNeedUpdatingDeviceInfoERKNS_12TelEventInfoE")
set_property(SOURCE src/telephony_plugin/src/general/tel_general_logic_netctl.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN9telephony52_GLOBAL__N__28_tel_general_logic_netctl_cpp_b2f8688024TelGeneralLogicNetCtlAttC1EPNS_23TelBbmcAdapterInterfaceE+_ZN9telephony52_GLOBAL__N__28_tel_general_logic_netctl_cpp_b2f8688027TelGeneralLogicNetCtlCanadaC1EPNS_23TelBbmcAdapterInterfaceE+_ZN9telephony52_GLOBAL__N__28_tel_general_logic_netctl_cpp_b2f8688027TelGeneralLogicNetCtlDocomoC1EPNS_23TelBbmcAdapterInterfaceE+_ZN9telephony52_GLOBAL__N__28_tel_general_logic_netctl_cpp_b2f8688028TelGeneralLogicNetCtlDefaultC1EPNS_23TelBbmcAdapterInterfaceE+_ZN9telephony52_GLOBAL__N__28_tel_general_logic_netctl_cpp_b2f8688029TelGeneralLogicNetCtlVodafoneC1EPNS_23TelBbmcAdapterInterfaceE+_ZN9telephony52_GLOBAL__N__28_tel_general_logic_netctl_cpp_b2f8688030TelGeneralLogicNetCtlRegionAltC1EPNS_23TelBbmcAdapterInterfaceE")
set_property(SOURCE src/telephony_plugin/src/sms/tel_sms_logic_mediator.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN9telephony17TelSmsLogicActionC1EPNS_19TelSmsLogicMediatorEPNS_12TelSmsSenderEPNS_14TelSmsReceiverE+_ZN9telephony19TelSmsLogicMediator16HandleSendResultERKNS_12TelEventInfoE+_ZN9telephony19TelSmsLogicMediator18HandleResendResultERKNS_12TelEventInfoE+_ZN9telephony23telCheckSmsBodyEncodingEv")
set_property(SOURCE src/telephony_plugin/src/sms_pdu_transcoder/tel_sms_pdu_transcoder.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN9telephony15TelSmsPduParser10InitializeEi+_ZN9telephony15TelSmsPduParserC1Ev+_ZN9telephony18TelSmsPduGenerator10InitializeEi+_ZN9telephony18TelSmsPduGeneratorC1Ev+_ZN9telephony50_GLOBAL__N__26_tel_sms_pdu_transcoder_cpp_0c1a5e6419fillUtcBcdTimestampEPNS_12WmsTimestampE+_ZNK9telephony15TelSmsPduParser18ValidateGsmDeliverERKNS_15WmsClientTsDataE")
set_property(SOURCE src/telephony_plugin/src/sms_pdu_transcoder/wms_ts_cdma.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN9telephony39_GLOBAL__N__15_wms_ts_cdma_cpp_0ac3ef3412decodeIs91EpEjhPKhPNS_17WmsCdmaBearerDataE+_ZN9telephony39_GLOBAL__N__15_wms_ts_cdma_cpp_0ac3ef3412encodeIs91EpEPKNS_17WmsCdmaBearerDataE+_ZN9telephony39_GLOBAL__N__15_wms_ts_cdma_cpp_0ac3ef3420calcCdmaUdhTotalSizeEhPKNS_12WmsUdhHeaderE")
set_property(SOURCE src/telephony_plugin/src/sms_pdu_transcoder/wms_ts_gw.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN9telephony37_GLOBAL__N__13_wms_ts_gw_cpp_2815358414decodeGwSubmitEPKNS_12WmsRawTsDataEPNS_11WmsGwSubmitE+_ZN9telephony37_GLOBAL__N__13_wms_ts_gw_cpp_2815358414decodeValidityEPKhPNS_11WmsValidityE+_ZN9telephony37_GLOBAL__N__13_wms_ts_gw_cpp_2815358414encodeGwSubmitEPKNS_11WmsGwSubmitEPNS_12WmsRawTsDataE+_ZN9telephony37_GLOBAL__N__13_wms_ts_gw_cpp_2815358414encodeValidityEPKNS_11WmsValidityEPh+_ZN9telephony37_GLOBAL__N__13_wms_ts_gw_cpp_2815358415decodeGwCommandEPKNS_12WmsRawTsDataEPNS_12WmsGwCommandE+_ZN9telephony37_GLOBAL__N__13_wms_ts_gw_cpp_2815358415decodeGwDeliverEPKNS_12WmsRawTsDataEPNS_12WmsGwDeliverE+_ZN9telephony37_GLOBAL__N__13_wms_ts_gw_cpp_2815358415encodeGwCommandEPKNS_12WmsGwCommandEPNS_12WmsRawTsDataE+_ZN9telephony37_GLOBAL__N__13_wms_ts_gw_cpp_2815358415encodeGwDeliverEPKNS_12WmsGwDeliverEPNS_12WmsRawTsDataE+_ZN9telephony37_GLOBAL__N__13_wms_ts_gw_cpp_2815358415encodeUdhVarPicEPh+_ZN9telephony37_GLOBAL__N__13_wms_ts_gw_cpp_2815358418calcGwUserDataSizeEPKNS_6WmsDcsEPKNS_13WmsGwUserDataE+_ZN9telephony37_GLOBAL__N__13_wms_ts_gw_cpp_2815358418encodeUdhExtObjectEPh+_ZN9telephony37_GLOBAL__N__13_wms_ts_gw_cpp_2815358419encodeUdhTextFormatEPh+_ZN9telephony37_GLOBAL__N__13_wms_ts_gw_cpp_2815358420decodeGwStatusReportEPKNS_12WmsRawTsDataEPNS_17WmsGwStatusReportE+_ZN9telephony37_GLOBAL__N__13_wms_ts_gw_cpp_2815358420encodeGwStatusReportEPKNS_17WmsGwStatusReportEPNS_12WmsRawTsDataE+_ZN9telephony37_GLOBAL__N__13_wms_ts_gw_cpp_2815358423decodeGwSubmitReportAckEPKNS_12WmsRawTsDataEPNS_20WmsGwSubmitReportAckE+_ZN9telephony37_GLOBAL__N__13_wms_ts_gw_cpp_2815358423encodeGwSubmitReportAckEPKNS_20WmsGwSubmitReportAckEPNS_12WmsRawTsDataE+_ZN9telephony37_GLOBAL__N__13_wms_ts_gw_cpp_2815358424decodeGwDeliverReportAckEPKNS_12WmsRawTsDataEPNS_21WmsGwDeliverReportAckE+_ZN9telephony37_GLOBAL__N__13_wms_ts_gw_cpp_2815358424encodeGwDeliverReportAckEPKNS_21WmsGwDeliverReportAckEPNS_12WmsRawTsDataE+_ZN9telephony37_GLOBAL__N__13_wms_ts_gw_cpp_2815358425decodeGwSubmitReportErrorEPKNS_12WmsRawTsDataEPNS_22WmsGwSubmitReportErrorE+_ZN9telephony37_GLOBAL__N__13_wms_ts_gw_cpp_2815358425encodeGwSubmitReportErrorEPKNS_22WmsGwSubmitReportErrorEPNS_12WmsRawTsDataE+_ZN9telephony37_GLOBAL__N__13_wms_ts_gw_cpp_2815358426decodeGwDeliverReportErrorEPKNS_12WmsRawTsDataEPNS_23WmsGwDeliverReportErrorE+_ZN9telephony37_GLOBAL__N__13_wms_ts_gw_cpp_2815358426encodeGwDeliverReportErrorEPKNS_23WmsGwDeliverReportErrorEPNS_12WmsRawTsDataE")
set_property(SOURCE src/telephony_plugin/src/telephony_plugin.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN9telephony12migrateSmsDbERKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEES8_+_ZN9telephony23telephonyPluginInitImplEPN3paf6PluginE+_ZN9telephony23telephonyPluginStopImplEv+_ZN9telephony24telephonyPluginStartImplEv")
set_property(SOURCE src/teleport/teleport_multicast.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN18TeleportNetMonitor21StartServersIfEnabledEv+_ZN23TeleportMulticastServer11ReconfigureEPKhS1_t+_ZN23TeleportMulticastServer4StopEv")
set_property(SOURCE src/liblocation/src/location_service/driver_manager.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=sceGpsGetDeviceInfo+sceGpsIsDevice")
set_property(SOURCE accessibility.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z28accessibilityRegistryChangedv")
set_property(SOURCE exclusive_func_ime.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z26exclusiveFuncImeOnUnloadedPv")
set_property(SOURCE np_friend_storage.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN15NpFriendStorage5CloseEv")
set_property(SOURCE src/applauncher_plugin/src/applauncher_changeinfo_handler.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z33applauncherChangeInfoParseVersionPKcjPj")
set_property(SOURCE src/applauncher_plugin/src/applauncher_changelog.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN20ApplauncherChangeLogC1EPKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEPvPFiS8_iS9_iEiS9_")
set_property(SOURCE src/applauncher_plugin/src/applauncher_contextmenu.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z31applauncherContextMenuJobCreateN3paf6common9SharedPtrI15ApplauncherIconEEP22ApplauncherContextMenu")
set_property(SOURCE src/applauncher_plugin/src/applauncher_home.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN3paf5_TreeINS_12_Tmap_traitsIj9LsdbValueNS_4lessIjEEEEEaSERKS6_")
set_property(SOURCE src/applauncher_plugin/src/applauncher_iconinfo.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z28applauncherIconInfoJobCreateN3paf6common9SharedPtrINS_3mapIj9LsdbValueNS_4lessIjEENS_9allocatorIS3_EEEEEEP19ApplauncherIconInfo")
set_property(SOURCE src/applauncher_plugin/src/applauncher_iconinfo_basic.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN31ApplauncherIconInfoBasicFactory10CreateItemERN3paf2ui8listview11ItemFactory11CreateParamE")
set_property(SOURCE src/applauncher_plugin/src/applauncher_iconinfo_list.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z33applauncherIconInfoCheckJobCreateRKN3paf12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEEbP28ApplauncherIconInfoCheckItem+_ZN35ApplauncherIconInfoSaveDataSlotItem13ReadSlotChunkEPcijPiPj")
set_property(SOURCE src/applauncher_plugin/src/applauncher_idulayout.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z22iduLayoutHasSystemIconPKN3paf6common9SharedPtrINS_6vectorINS1_I8LsdbIconEENS_9allocatorIS4_EEEEEE")
set_property(SOURCE src/applauncher_plugin/src/applauncher_theme.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z32applauncherThemeSelectorSetImageRKN3paf13intrusive_ptrINS_5graph7SurfaceEEE+_ZN13DxtConvertJobC1EPKcii")
set_property(SOURCE src/console_info/console_info_media_info_writer_job.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN18MediaInfoWriterJob10CountUsageEv")
set_property(SOURCE src/console_info/console_info_record.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z19consoleInfoTypeNamei")
set_property(SOURCE src/console_info/console_info_sender.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z27consoleInfoSenderSendRecordiiP17ConsoleInfoRecordj")
set_property(SOURCE src/dbsetup/dbrecovery_notify.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z22dbRecoveryDispatchSyncPN4IPMI7SessionEjPKNS_8DataInfoEjPNS_10BufferInfoEj+_Z27dbRecoveryReportFromSessionPN4IPMI7SessionEPKcji")
set_property(SOURCE src/download_plugin/src/fgdl_manager.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z13Fgdl_8112A090PKcPN3paf6common9SharedPtrINS1_3mapIj9LsdbValueNS1_4lessIjEENS1_9allocatorIS5_EEEEEE")
set_property(SOURCE src/download_plugin/src/log_job_manager.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z13Bgdl_81123BC0PKcPN3paf6common9SharedPtrINS1_3mapIj9LsdbValueNS1_4lessIjEENS1_9allocatorIS5_EEEEEE")
set_property(SOURCE src/download_plugin/src/podl_cache.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN12PodlTempFile7GetPathEv+_ZN12PodlTempFileC1EPKc")
set_property(SOURCE src/ime_server/ime_config.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN9ImeConfig4LoadEyj")
set_property(SOURCE src/impose_plugin/src/impose_psmenu.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z23imposePsMenuHasPlayTimev+_ZN12ImposePsMenu7SetIconERKN3paf13intrusive_ptrINS0_5cache19CacheImageInterfaceEEEPNS0_2ui6WidgetE")
set_property(SOURCE src/impose_plugin/src/impose_psmenu_bgm.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN15ImposePsMenuBgm6OnPlayEiPN3paf2ui7HandlerEPNS1_5EventEPv")
set_property(SOURCE src/impose_plugin/src/impose_touch_emulation.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z26imposeTouchEmulationIsGamePKc+_Z28imposeTouchEmulationIsNeededPKci")
set_property(SOURCE src/indicator_plugin/src/indicator_event_transfer.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z29indicatorTransferOnMenuChoseniRKN3paf6common9SharedPtrI12LsdbNewEventEE")
set_property(SOURCE src/indicator_plugin/src/indicator_inhale_anim.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z23indicatorInhaleAnimOpenPK19IndicatorInhaleAnim")
set_property(SOURCE src/indicator_plugin/src/indicator_label.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z20indicatorLabelUpdateiiP14IndicatorLabel")
set_property(SOURCE src/indicator_plugin/src/indicator_new_event.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z25indicatorNewEventHasPopupv+_ZN17IndicatorNewEvent10UpdateBusyERN3paf6vectorINS0_6common9SharedPtrI12LsdbNewEventEENS0_9allocatorIS5_EEEE")
set_property(SOURCE src/indicator_plugin/src/indicator_notice_cache.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z23indicatorNoticeSetSoundN3paf6common9SharedPtrI12LsdbNewEventEE")
set_property(SOURCE src/indicator_plugin/src/indicator_notice_dialogs.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN3paf5_TreeINS_12_Tmap_traitsIxiNS_4lessIxEEEEEC1Ev")
set_property(SOURCE src/indicator_plugin/src/indicator_util.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z18indicatorGetStringRKN3paf7IDParamE")
set_property(SOURCE src/liblocation/src/location_service/location_server.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN14LocationServerC1Ev")
set_property(SOURCE src/liblocation/src/location_service/location_service.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z22locationGpsFlyingStartPKN3paf6common9SharedPtrINS_3mapIj9LsdbValueNS_4lessIjEENS_9allocatorIS3_EEEEEEi")
set_property(SOURCE src/liblocation/src/location_service/qualcomm_adapter.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN15QualCommAdapter12AgpsCallbackEiii+_ZN15QualCommAdapter15StartAGpsThreadEv")
set_property(SOURCE src/livearea_plugin/src/livearea_mgr.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z26liveareaMgrIsPendingLaunchPKc")
set_property(SOURCE src/mtp/src/mtp_event_handler.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN15MtpEventHandler14SetCmaIconLockEh")
set_property(SOURCE src/musiccore_plugin/src/musiccore_aif.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN19MusicCoreBufRefPipeD1Ev+_ZN26MusicCoreDecoderThreadBaseC1EiPKc")
set_property(SOURCE src/musiccore_plugin/src/musiccore_cache_io_engine.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z15allocInt64Arrayj+_ZN22MusicCoreCacheIoEngine9FindBlockExiiiPKxPKiiPi")
set_property(SOURCE src/musiccore_plugin/src/musiccore_decoder_mgr.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN26MusicCoreDecoderEventQueue4PushE21MusicCoreDecoderEvent")
set_property(SOURCE src/musiccore_plugin/src/musiccore_order_list.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN25MusicCoreOrderListFactory14CalcBufferSizeEjjjj")
set_property(SOURCE src/musiccore_plugin/src/musiccore_player_base.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z25musicCoreNotifyStateEventP19MusicCorePlayerBasetjjPh")
set_property(SOURCE src/musiccore_plugin/src/musiccore_player_types.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=musicCorePlayerBaseCalcOrderListSize")
set_property(SOURCE src/musiccore_plugin/src/musiccore_slot_pool.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN17MusicCoreSlotPoolD1Ev")
set_property(SOURCE src/musiccore_plugin/src/musiccore_wav_factory.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN24MusicCoreWavParserThreadC1EPKc")
set_property(SOURCE src/netctl/netctl_api.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=SceShell_05D6FCB0+SceShell_3E737FBE+SceShell_449348B6+SceShell_EC75C2F3+netCtlApiAdhocGetInfo+netCtlApiGetIfStat+netCtlApiGetScanResultByIndex")
set_property(SOURCE src/np/community/np_community_ipc_common.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z24npCommunityReleaseClientP24NpCommunityClientContext")
set_property(SOURCE src/np/np_push_vsh/core/np_push_connection.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN3sce2Np4Push10Connection16GetRetryIntervalEPi")
set_property(SOURCE src/np/np_push_vsh/core/np_push_get_server_addr_trans.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN3sce2Np4Push18GetServerAddrTransC1EPvS3_+_ZN3sce2Np4Push18GetServerAddrTransD1Ev")
set_property(SOURCE src/np/np_push_vsh/core/np_push_request.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN3sce2Np4Push7Request17RemoveFromPendingEPPvPS2_")
set_property(SOURCE src/np/np_push_vsh/core/np_push_user_request.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN3sce2Np4Push14SetRunningImplEPNS1_15UserRequestListEPNS1_15UserRequestNodeE+_ZN3sce2Np4Push25UserRequestListUnregisterEPNS1_15UserRequestListEPPNS1_15UserRequestNodeE")
set_property(SOURCE src/np/np_push_vsh/service/np_push_dispatcher.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN3sce2Np4Push21GetDispatcherInstanceEv")
set_property(SOURCE src/np/profile/np_utility_profile.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z20npUtilityProfileInitjPFPvjEPFvS_EjS_")
set_property(SOURCE src/np/sns_fb/np_sns_fb_jobs.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN3sce2Np5SnsFb13SnsFbJobQueue11CompleteJobEPNS1_12SnsFbJobBaseE")
set_property(SOURCE src/np/sns_fb/np_sns_fb_util.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z18npSnsFbMapSysErrori")
set_property(SOURCE src/nsx/nsx_xml_parser.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z14getXmlNodeAttrPK10NsxXmlNodeRKN3paf12basic_stringIcNS2_11char_traitsIcEENS2_9allocatorIcEEEE+_Z16parseAnnotationsRKN3paf12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEEPNS_3mapIS5_S5_NS_4lessIS5_EENS3_IS5_EEEE+_ZN16NsxXmlParserBase14ValidateWindowEPK15NsxMaterialItem+_ZN16NsxXmlParserBase16ValidateMaterialEPK15NsxMaterialItem+_ZN20NsxWhatsNewXmlParser19GetMaterialOperatorEPK15NsxMaterialItem+_ZN20NsxWhatsNewXmlParserC1EPKyi")
set_property(SOURCE src/picture_file_creator/picture_stream.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN17PictureFileStream11FlushBufferEv")
set_property(SOURCE src/power_manage_plugin/src/power_manage_keylock.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN12power_manage16KeyLockTestEventC1Ev")
set_property(SOURCE src/telephony_plugin/src/bbmc/tel_bbmc_adapter_loopback.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN9telephony26TelBbmcAdapterLoopbackCore15SetLowPowerModeEb+_ZN9telephony26TelBbmcAdapterLoopbackCore6TurnOnEv")
set_property(SOURCE src/telephony_plugin/src/common/src/tel_string_util.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN9telephony17TelAttributeStoreC1Ev")
set_property(SOURCE src/telephony_plugin/src/common/src/tel_timer_manager.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN9telephony15TelTimerManagerC1Ev")
set_property(SOURCE src/teleport/teleport_service.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z22teleportHandleIpmiSyncPN4IPMI7SessionEjPKNS_8DataInfoEjPNS_10BufferInfoEj")
