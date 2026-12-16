enable_language(CXX)
# SceLibLocationProvider (vs0_tarpatch:vsh/shell/liblocation_provider.suprx), built by
# Sony with SNC 3.57 in C++ with exceptions and static SceLibc + libsnc.
set(MODULE_IMPORT_NAMES vsh/paf/exports.yml vsh/app/common/src/bXCe/exports.yml)
set(LIBC_DIR ${PSP2_SRC}/sys/internal/usermode/src/libc)
set(LIBSNC_DIR ${PSP2_SRC}/toolchains/libsnc)
set(ZLIB_DIR ${PSP2_SRC}/contrib/cp/zlib-1.2.3)

psp2_module(vs0_tarpatch_vsh_shell_liblocation_provider KIND user COMPILER snc SOURCES
	src/history_for_game.cpp
	src/provider_command_scheduler.cpp
	../location_service/location_logger.cpp
	src/history_scan_manager.cpp
	src/provider_heap.cpp
	../location_service/location_timer.cpp
	../location_service/location_log_writer.cpp
	src/provider_stats.cpp
	src/provider_controller.cpp
	src/provider_main.cpp
	src/provider_state_machine.cpp
	src/xps_controller.cpp
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_prx.c
	src/psp_spi.cpp
	../location_service/location_util.cpp
	src/history_checksum.cpp
	${LIBC_DIR}/psp2io_static.c
	${LIBC_DIR}/xfiles.c
	${LIBC_DIR}/xlock.c
	${LIBC_DIR}/xmtx.c
	${LIBC_DIR}/dinkumtls.c
	${LIBC_DIR}/fclose.c
	${LIBC_DIR}/fflush.c
	src/skyhook/gps_fix.cpp
	src/skyhook/logger.cpp
	src/skyhook/mac.cpp
	src/skyhook/psp_accelerometer_adapter.cpp
	src/skyhook/psp_event.cpp
	src/skyhook/psp_file.cpp
	src/skyhook/psp_mutex.cpp
	src/skyhook/psp_directory.cpp
	src/skyhook/psp_power_status.cpp
	src/skyhook/file_preferences.cpp
	src/skyhook/psp_periodic_timer.cpp
	src/skyhook/psp_time.cpp
	src/skyhook/psp_util.cpp
	src/skyhook/zlib_gzip_compression.cpp
	src/skyhook/psp_thread.cpp
	src/skyhook/psp_dom_parser.cpp
	src/skyhook/callback_target.cpp
	src/skyhook/psp_gps_adapter.cpp
	src/skyhook/psp_gsm_adapter.cpp
	src/skyhook/psp_skyhook_spi.cpp
	src/skyhook/psp_wifi_adapter.cpp
	src/skyhook/bit_reader.cpp
	src/skyhook/offline_token.cpp
	src/skyhook/tile_search.cpp
	src/skyhook/tile_format_wps2.cpp
	src/skyhook/tile_format_wps3.cpp
	${ZLIB_DIR}/deflate.c
	${ZLIB_DIR}/trees.c
	${ZLIB_DIR}/zutil.c
	${ZLIB_DIR}/inflate.c
	${ZLIB_DIR}/inftrees.c
	${ZLIB_DIR}/inffast.c
	${ZLIB_DIR}/adler32.c
	${ZLIB_DIR}/compress.c
	${ZLIB_DIR}/crc32.c
	src/skyhook/md4c.c
	src/skyhook/rijndael-alg-fst.c
	src/skyhook/rijndael-api-fst.c
	src/skyhook/gps_fix_filter.cpp
	src/skyhook/xml_protocol.cpp
	src/skyhook/config.cpp
	src/skyhook/positioning_file.cpp
	src/skyhook/positioning_file_collection.cpp
	src/skyhook/rest_client.cpp
	src/skyhook/psp_xml_http_request.cpp
	src/skyhook/cell_positioning.cpp
	src/skyhook/rest_requests.cpp
	src/skyhook/registration.cpp
	src/skyhook/periodic_remote_location.cpp
	src/skyhook/measurement_cache.cpp
	src/skyhook/tile_collection.cpp
	src/skyhook/wps_api.cpp
	src/skyhook/tiling.cpp
	src/skyhook/tiling_client.cpp
	src/skyhook/motion_detector.cpp
	src/skyhook/location_smoother.cpp
	src/skyhook/wps_algorithm.cpp
	src/skyhook/xps_switching_algorithm.cpp
	src/skyhook/location_determination_local.cpp
	src/skyhook/geofencing.cpp
	src/skyhook/xps_api.cpp
	src/skyhook/skyhook_xps.cpp
	${LIBC_DIR}/unwind_pr.cpp
	${LIBC_DIR}/unwind_pr_static.c
	${LIBC_DIR}/cppsemantics_static.cpp
	${LIBC_DIR}/unwinder_static.c
	${LIBC_DIR}/unwinder_asm.S
	${LIBC_DIR}/snc_personality.c
	${LIBC_DIR}/cxxabi_typeinfo.cpp
	${LIBSNC_DIR}/rtti.c
	${LIBSNC_DIR}/i64ops.c
	${LIBSNC_DIR}/i32ops.c
	${LIBSNC_DIR}/aeabi_div0.c
	${LIBC_DIR}/bsearch.c
	${LIBC_DIR}/abs.c
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/strncpy.S
	${LIBC_DIR}/xstod.c
	${LIBC_DIR}/xstoflt.c
	${LIBC_DIR}/xstopfx.c
	${LIBC_DIR}/xstoul.c
	${LIBC_DIR}/xstoxflt.c
	${LIBC_DIR}/xctype.c
	${LIBC_DIR}/xtolower.c
	${LIBC_DIR}/xfloat.c
	${LIBC_DIR}/xdtento.c
	${LIBC_DIR}/xdscale.c
	${LIBC_DIR}/xdnorm.c
	${LIBC_DIR}/atan2.c
	${LIBC_DIR}/atan.c
	${LIBC_DIR}/xatan.c
	${LIBC_DIR}/pow.c
	${LIBC_DIR}/xlog.c
	${LIBC_DIR}/fmod.c
	${LIBC_DIR}/sqrt.c
	${LIBC_DIR}/xdint.c
	${LIBC_DIR}/xdtest.c
	${LIBC_DIR}/xexp.c
	${LIBC_DIR}/xferaise.c
	${LIBC_DIR}/xprec.c
	${LIBC_DIR}/xsin.c
	${LIBC_DIR}/feraiseexcept.c
	${LIBC_DIR}/fesetenv.c
	${LIBC_DIR}/xquad.c
	${LIBC_DIR}/fegetenv.c
	${LIBC_DIR}/xdunscal.c
	${LIBC_DIR}/xvalues.c
	${LIBC_DIR}/terminate.cpp
	${LIBC_DIR}/exception.cpp
	${LIBC_DIR}/typeinfo.cpp
	${LIBC_DIR}/rtglobals.cpp
	${LIBC_DIR}/xthrow.cpp
	${LIBC_DIR}/badalloc.cpp
	${LIBC_DIR}/stdexcept.cpp
	${LIBC_DIR}/syserror.cpp
	${LIBC_DIR}/statics.cpp
)

set(LOC_PROVIDER_SRCS
	src/history_for_game.cpp
	src/provider_command_scheduler.cpp
	../location_service/location_logger.cpp
	src/history_scan_manager.cpp
	src/provider_heap.cpp
	../location_service/location_timer.cpp
	../location_service/location_log_writer.cpp
	src/provider_stats.cpp
	src/provider_controller.cpp
	src/provider_main.cpp
	src/provider_state_machine.cpp
	src/xps_controller.cpp
	src/psp_spi.cpp
	../location_service/location_util.cpp
	src/history_checksum.cpp
)
set_source_files_properties(${LOC_PROVIDER_SRCS} PROPERTIES
	INCLUDE_DIRECTORIES "${PSP2_SRC}/vsh/paf/include;${PSP2_SRC}/vsh/paf;${PSP2_SRC}/contrib/sqlite-3.7.6.3;${PSP2_SRC}/vsh/app/common/src;${PSP2_SRC}/sys/internal/usermode/src;${PSP2_SRC}/vsh/lowlayer/src;${PSP2_SRC}/vsh/app/shell/src"
)

set_source_files_properties(src/history_for_game.cpp src/history_scan_manager.cpp PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=0
)
set_source_files_properties(../location_service/location_logger.cpp PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=28
	COMPILE_DEFINITIONS LIBLOCATION_PROVIDER
)

set(ZLIB_SRCS
	${ZLIB_DIR}/deflate.c
	${ZLIB_DIR}/trees.c
	${ZLIB_DIR}/zutil.c
	${ZLIB_DIR}/inflate.c
	${ZLIB_DIR}/inftrees.c
	${ZLIB_DIR}/inffast.c
	${ZLIB_DIR}/adler32.c
	${ZLIB_DIR}/compress.c
	${ZLIB_DIR}/crc32.c
)
set_source_files_properties(${ZLIB_SRCS} PROPERTIES
	INCLUDE_DIRECTORIES "${ZLIB_DIR};${LIBC_DIR}/include"
	COMPILE_OPTIONS -Os
)
set_source_files_properties(src/skyhook/md4c.c src/skyhook/rijndael-alg-fst.c src/skyhook/rijndael-api-fst.c PROPERTIES
	INCLUDE_DIRECTORIES "${LIBC_DIR}/include"
	COMPILE_OPTIONS -Os
)
set(SKYHOOK_CXX_SRCS
	src/skyhook/gps_fix.cpp
	src/skyhook/logger.cpp
	src/skyhook/mac.cpp
	src/skyhook/psp_accelerometer_adapter.cpp
	src/skyhook/psp_event.cpp
	src/skyhook/psp_file.cpp
	src/skyhook/psp_mutex.cpp
	src/skyhook/psp_directory.cpp
	src/skyhook/psp_power_status.cpp
	src/skyhook/file_preferences.cpp
	src/skyhook/psp_periodic_timer.cpp
	src/skyhook/psp_time.cpp
	src/skyhook/psp_util.cpp
	src/skyhook/zlib_gzip_compression.cpp
	src/skyhook/psp_thread.cpp
	src/skyhook/psp_dom_parser.cpp
	src/skyhook/callback_target.cpp
	src/skyhook/psp_gps_adapter.cpp
	src/skyhook/psp_gsm_adapter.cpp
	src/skyhook/psp_skyhook_spi.cpp
	src/skyhook/psp_wifi_adapter.cpp
	src/skyhook/bit_reader.cpp
	src/skyhook/offline_token.cpp
	src/skyhook/tile_search.cpp
	src/skyhook/tile_format_wps2.cpp
	src/skyhook/tile_format_wps3.cpp
	src/skyhook/gps_fix_filter.cpp
	src/skyhook/xml_protocol.cpp
	src/skyhook/config.cpp
	src/skyhook/positioning_file.cpp
	src/skyhook/positioning_file_collection.cpp
	src/skyhook/rest_client.cpp
	src/skyhook/psp_xml_http_request.cpp
	src/skyhook/cell_positioning.cpp
	src/skyhook/rest_requests.cpp
	src/skyhook/registration.cpp
	src/skyhook/periodic_remote_location.cpp
	src/skyhook/measurement_cache.cpp
	src/skyhook/tile_collection.cpp
	src/skyhook/wps_api.cpp
	src/skyhook/tiling.cpp
	src/skyhook/tiling_client.cpp
	src/skyhook/motion_detector.cpp
	src/skyhook/location_smoother.cpp
	src/skyhook/wps_algorithm.cpp
	src/skyhook/xps_switching_algorithm.cpp
	src/skyhook/location_determination_local.cpp
	src/skyhook/geofencing.cpp
	src/skyhook/xps_api.cpp
	src/skyhook/skyhook_xps.cpp
)
set_source_files_properties(${SKYHOOK_CXX_SRCS} PROPERTIES
	INCLUDE_DIRECTORIES "$ENV{PSP2_SDK}/target/include;${LIBC_DIR}/include;${ZLIB_DIR};${PSP2_SRC}/vsh/app/shell/src;${PSP2_SRC}/vsh/app/common/src"
	COMPILE_OPTIONS "-Os;-Xinlinemethod=0;-Xinlinemaxsize=32"
)
set_source_files_properties(src/skyhook/psp_xml_http_request.cpp PROPERTIES
	INCLUDE_DIRECTORIES "$ENV{PSP2_SDK}/target/include;${LIBC_DIR}/include;${ZLIB_DIR};${PSP2_SRC}/vsh/app/shell/src;${PSP2_SRC}/vsh/app/common/src"
	COMPILE_OPTIONS "-O0;-Xc+=exceptions;-Xc+=rtti"
)

set(LIBC_C_SRCS
	${LIBC_DIR}/psp2io_static.c
	${LIBC_DIR}/xfiles.c
	${LIBC_DIR}/xlock.c
	${LIBC_DIR}/xmtx.c
	${LIBC_DIR}/dinkumtls.c
	${LIBC_DIR}/fclose.c
	${LIBC_DIR}/fflush.c
	${LIBC_DIR}/unwind_pr_static.c
	${LIBC_DIR}/unwinder_static.c
	${LIBC_DIR}/snc_personality.c
	${LIBC_DIR}/bsearch.c
	${LIBC_DIR}/abs.c
	${LIBC_DIR}/xstod.c
	${LIBC_DIR}/xstoflt.c
	${LIBC_DIR}/xstopfx.c
	${LIBC_DIR}/xstoul.c
	${LIBC_DIR}/xstoxflt.c
	${LIBC_DIR}/xctype.c
	${LIBC_DIR}/xtolower.c
	${LIBC_DIR}/xfloat.c
	${LIBC_DIR}/xdtento.c
	${LIBC_DIR}/xdscale.c
	${LIBC_DIR}/xdnorm.c
	${LIBC_DIR}/atan2.c
	${LIBC_DIR}/atan.c
	${LIBC_DIR}/xatan.c
	${LIBC_DIR}/pow.c
	${LIBC_DIR}/xlog.c
	${LIBC_DIR}/fmod.c
	${LIBC_DIR}/sqrt.c
	${LIBC_DIR}/xdint.c
	${LIBC_DIR}/xdtest.c
	${LIBC_DIR}/xexp.c
	${LIBC_DIR}/xferaise.c
	${LIBC_DIR}/xprec.c
	${LIBC_DIR}/xsin.c
	${LIBC_DIR}/feraiseexcept.c
	${LIBC_DIR}/fesetenv.c
	${LIBC_DIR}/xquad.c
	${LIBC_DIR}/fegetenv.c
	${LIBC_DIR}/xdunscal.c
	${LIBC_DIR}/xvalues.c
)
set_source_files_properties(${LIBC_C_SRCS} PROPERTIES
	INCLUDE_DIRECTORIES "${LIBC_DIR}/include;${LIBC_DIR}"
)

set(LIBC_CXX_SRCS
	${LIBC_DIR}/unwind_pr.cpp
	${LIBC_DIR}/cppsemantics_static.cpp
	${LIBC_DIR}/cxxabi_typeinfo.cpp
	${LIBC_DIR}/terminate.cpp
	${LIBC_DIR}/exception.cpp
	${LIBC_DIR}/typeinfo.cpp
	${LIBC_DIR}/rtglobals.cpp
	${LIBC_DIR}/xthrow.cpp
	${LIBC_DIR}/badalloc.cpp
	${LIBC_DIR}/stdexcept.cpp
	${LIBC_DIR}/syserror.cpp
	${LIBC_DIR}/statics.cpp
)
set_source_files_properties(${LIBC_CXX_SRCS} PROPERTIES
	INCLUDE_DIRECTORIES "$ENV{PSP2_SDK}/target/include;${LIBC_DIR}/include;${LIBC_DIR}"
	COMPILE_OPTIONS "-Xc+=exceptions;-Xstd=cpp11"
)
set_source_files_properties(
	${LIBC_DIR}/terminate.cpp
	${LIBC_DIR}/badalloc.cpp PROPERTIES
	COMPILE_OPTIONS "-Xc+=exceptions;-Xstd=cpp11;-include;${CMAKE_CURRENT_SOURCE_DIR}/src/libc_sti.h"
)
set_source_files_properties(
	${LIBC_DIR}/cppsemantics_static.cpp
	${LIBC_DIR}/unwind_pr.cpp
	${LIBC_DIR}/cxxabi_typeinfo.cpp
	${LIBC_DIR}/rtglobals.cpp PROPERTIES
	COMPILE_OPTIONS "-Xc+=exceptions;-Xblxcall=1"
)
set_source_files_properties(${LIBSNC_DIR}/i64ops.c PROPERTIES
	COMPILE_OPTIONS "-Xssp=all"
)
set_source_files_properties(
	${LIBC_DIR}/snc_personality.c
	${LIBC_DIR}/unwind_pr_static.c
	${LIBC_DIR}/unwinder_static.c PROPERTIES
	COMPILE_OPTIONS -Xblxcall=1
)
set_source_files_properties(${LIBC_DIR}/typeinfo.cpp PROPERTIES
	COMPILE_DEFINITIONS SCE_LIBC_STATIC_VOID_ONLY
)
set_source_files_properties(${LIBSNC_DIR}/rtti.c PROPERTIES
	LANGUAGE CXX
	INCLUDE_DIRECTORIES "$ENV{PSP2_SDK}/target/include;${LIBC_DIR}"
	COMPILE_OPTIONS "-Tp;-Xc+=exceptions;-Xstd=cpp11;-Xblxcall=1"
)

target_compile_definitions(vs0_tarpatch_vsh_shell_liblocation_provider PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_tarpatch_vsh_shell_liblocation_provider PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=atexit
	-Wl,--undefined=malloc
	-Wl,--undefined=free
	-Wl,--undefined=_Znwj
	-Wl,--undefined=_Znaj
	-Wl,--undefined=_ZnwjRKSt9nothrow_t
	-Wl,--undefined=_ZdlPv
	-Wl,--undefined=_ZdaPv
	-Wl,--undefined=vsnprintf
	-Wl,--undefined=snprintf
	-Wl,--undefined=strlen
	-Wl,--undefined=memchr
	-Wl,--undefined=memmove
	-Wl,--undefined=memcmp
	-Wl,--undefined=printf
	-Wl,--undefined=_Z22providerStatsStartTtffP18LocationStatsBlock
	-Wl,--undefined=_Z23providerStatsRecordTtffP18LocationStatsBlock
	-Wl,--undefined=_Z23providerStatsCancelTtffP18LocationStatsBlock
	-Wl,--undefined=_Z22providerStatsFlushTtffP18LocationStatsBlock
	-Wl,--undefined=_Z26providerStatsCountXpsStartPh
	-Wl,--undefined=_Z26providerStatsReportTileNumv
	-Wl,--undefined=_ZN18ProviderControllerC1EPFvPK23SceLocationLocationInfoiiPK10SceRtcTickE
	-Wl,--undefined=_ZN18ProviderControllerC2EPFvPK23SceLocationLocationInfoiiPK10SceRtcTickE
	-Wl,--undefined=_ZN18ProviderControllerD1Ev
	-Wl,--undefined=_ZN18ProviderControllerD0Ev
	-Wl,--undefined=_ZN18ProviderControllerD2Ev
	-Wl,--undefined=_ZN18ProviderController11IsSuspendedEv
	-Wl,--undefined=_ZN18ProviderController14NotifyCallbackEPK23SceLocationLocationInfoiiPK10SceRtcTick
	-Wl,--undefined=_ZN18ProviderController23NotifyObserversLocationEPKd
	-Wl,--undefined=_ZN18ProviderController20NotifyObserversStateEv
	-Wl,--undefined=_ZN24ProviderCommandScheduler13CancelCommandEi
	-Wl,--undefined=_ZN24ProviderCommandScheduler15PostponeCommandEii
	-Wl,--undefined=_ZN24ProviderCommandScheduler18PeekPendingCommandEv
	-Wl,--undefined=_ZN24ProviderCommandScheduler11HandleEventEP18ProviderStateEvent
	-Wl,--undefined=_Z22locationGetCurrentTickP10SceRtcTick
	-Wl,--undefined=_Z19locationCompareTickPK10SceRtcTickS1_
	-Wl,--undefined=sceLocationGetAccumulativeTime
	-Wl,--undefined=scePosHttpSetAutoRedirect
	-Wl,--undefined=scePosNetCtlInetRegisterCallback
	-Wl,--undefined=sceLocationGetDeviceUniqueId
	-Wl,--undefined=sceLocationGetPowerSupply
	-Wl,--undefined=sceLocationGetNetworkType
	-Wl,--undefined=scePosGpsOpen
	-Wl,--undefined=scePosGpsStart
	-Wl,--undefined=scePosGpsStop
	-Wl,--undefined=scePosGpsClose
	-Wl,--undefined=scePosGpsGetState
	-Wl,--undefined=scePosGpsGetData
	-Wl,--undefined=scePosHttpCreateTemplate
	-Wl,--undefined=scePosHttpDeleteTemplate
	-Wl,--undefined=scePosHttpCreateConnectionWithURL
	-Wl,--undefined=scePosHttpDeleteConnection
	-Wl,--undefined=scePosHttpCreateRequestWithURL
	-Wl,--undefined=scePosHttpDeleteRequest
	-Wl,--undefined=scePosHttpSendRequest
	-Wl,--undefined=scePosHttpAbortRequest
	-Wl,--undefined=scePosHttpGetStatusCode
	-Wl,--undefined=scePosHttpGetAllResponseHeaders
	-Wl,--undefined=scePosHttpReadData
	-Wl,--undefined=scePosHttpAddRequestHeader
	-Wl,--undefined=scePosHttpRemoveRequestHeader
	-Wl,--undefined=scePosNetCtlInetGetResult
	-Wl,--undefined=scePosNetCtlInetUnregisterCallback
	-Wl,--undefined=scePosNetCtlInetScan
	-Wl,--undefined=scePosNetCtlInetGetScanInfoNum
	-Wl,--undefined=scePosNetCtlInetGetScanInfoByBssid
	-Wl,--undefined=scePosNetCtlInetGetScanInfo
	-Wl,--undefined=scePosBbmcSubscribeFeatureId
	-Wl,--undefined=scePosBbmcUnsubscribeFeature
	-Wl,--undefined=scePosBbmcClearEvent
	-Wl,--undefined=scePosBbmcResumeSubscriberCallback
	-Wl,--undefined=scePosBbmcReqCellLocationInfo
	-Wl,--undefined=scePosBbmcGetCellLocationInfo
	-Wl,--undefined=scePosMotionGetState
	-Wl,--undefined=sceLocationIoOpen
	-Wl,--undefined=sceLocationIoClose
	-Wl,--undefined=sceLocationIoRead
	-Wl,--undefined=sceLocationIoWrite
	-Wl,--undefined=sceLocationIoRemove
	-Wl,--undefined=sceLocationIoMkdir
	-Wl,--undefined=sceLocationIoDopen
	-Wl,--undefined=sceLocationIoDclose
	-Wl,--undefined=sceLocationIoDread
	-Wl,--undefined=sceLocationIoGetstat
	-Wl,--undefined=sceLocationIoPread
	-Wl,--undefined=_ZN18HistoryScanManager11GetInstanceEv
	-Wl,--undefined=_ZN18HistoryScanManager4InitEv
	-Wl,--undefined=_ZN18HistoryScanManager4TermEv
	-Wl,--undefined=_ZN18HistoryScanManager7SetModeEi
	-Wl,--undefined=_ZN18HistoryScanManager8SetTokenEPKvj
	-Wl,--undefined=_ZN18HistoryScanManager11SaveHistoryEPKc10SceRtcTickh
	-Wl,--undefined=_ZN18HistoryScanManager15LoadHistoryDataEPKcPK10SceRtcTickP14History4gTokenh
	-Wl,--undefined=abs
	-Wl,--undefined=_Stod
	-Wl,--undefined=_Stoul
	-Wl,--undefined=atan2
	-Wl,--undefined=atan
	-Wl,--undefined=pow
	-Wl,--undefined=sqrt
	-Wl,--undefined=_Sinx
	-Wl,--undefined=_ZSt14_Xlength_errorPKc
	-Wl,--undefined=_ZSt14_Xout_of_rangePKc
	-Wl,--undefined=_ZSt11_Xbad_allocv
	-Wl,--undefined=_ZSt13_Syserror_mapi
	-Wl,--undefined=deflateInit2_
	-Wl,--undefined=deflate
	-Wl,--undefined=deflateBound
	-Wl,--undefined=deflateEnd
	-Wl,--undefined=inflateInit2_
	-Wl,--undefined=inflate
	-Wl,--undefined=inflateEnd
	-Wl,--undefined=MD4Init
	-Wl,--undefined=MD4Update
	-Wl,--undefined=MD4Final
	-Wl,--undefined=rijndaelKeySetupEnc
	-Wl,--undefined=rijndaelKeySetupDec
	-Wl,--undefined=rijndaelEncrypt
	-Wl,--undefined=rijndaelDecrypt
	-Wl,--undefined=makeKey
	-Wl,--undefined=cipherInit
	-Wl,--undefined=padEncrypt
	-Wl,--undefined=padDecrypt
	-Wl,--undefined=_ZNK3WPS6Logger5errorEPKcz
	-Wl,--undefined=_ZNK3WPS6Logger4warnEPKcz
	-Wl,--undefined=_ZNK3WPS6Logger4infoEPKcz
	-Wl,--undefined=_ZNK3WPS6Logger5debugEPKcz
	-Wl,--undefined=_ZN3WPS3MACC1Ev
	-Wl,--undefined=_ZN3WPS3MACC1EPKh
	-Wl,--undefined=_ZN3WPS3MACC2EPKh
	-Wl,--undefined=_ZN3WPS3MACC1ERKS0_
	-Wl,--undefined=_ZN3WPS3MACaSERKS0_
	-Wl,--undefined=_ZNK3WPS3MACeqERKS0_
	-Wl,--undefined=_ZNK3WPS3MACltERKS0_
	-Wl,--undefined=_ZNK3WPS3MAC8toStringEv
	-Wl,--undefined=_ZNK3WPS3MAC8toUint64Ev
	-Wl,--undefined=_ZN3WPS3SPI19getCurrentUtcTimeMsEPy
	-Wl,--undefined=_ZN3WPS3SPI3absEi
	-Wl,--undefined=_ZN3WPS3SPI4fabsEd
	-Wl,--undefined=_ZN3WPS3SPI3powEdd
	-Wl,--undefined=_ZN3WPS3SPI4sqrtEd
	-Wl,--undefined=_ZN3WPS3SPI3sinEd
	-Wl,--undefined=_ZN3WPS3SPI3cosEd
	-Wl,--undefined=_ZN3WPS3SPI5atan2Edd
	-Wl,--undefined=_ZN3WPS3SPI4atanEd
	-Wl,--undefined=_ZN3WPS3SPI5isnanEd
	-Wl,--undefined=_ZN3WPS3SPI5isinfEd
	-Wl,--undefined=_ZN3WPS3SPI9getLoggerEv
	-Wl,--undefined=_ZN3WPS3SPI7strtoulERKSs
	-Wl,--undefined=_ZN3WPS3SPI6strtodERKSs
	-Wl,--undefined=_ZN3WPS3SPI4ltoaEli
	-Wl,--undefined=_ZN3WPS3SPI5Event11newInstanceEv
	-Wl,--undefined=_ZN3WPS3SPI5Mutex11newInstanceEv
	-Wl,--undefined=_ZN3WPS3SPI9Directory11newInstanceEv
	-Wl,--undefined=_ZN3WPS3SPI9Directory19getDefaultDirectoryEv
	-Wl,--undefined=_ZN3WPS3SPI11PowerStatus11newInstanceEv
	-Wl,--undefined=_ZN3WPS3SPI13PeriodicTimer11newInstanceEPNS0_21PeriodicTimerListenerE
	-Wl,--undefined=_ZN3WPS3SPI11Compression11newInstanceENS1_4TypeE
	-Wl,--undefined=_ZN3WPS3SPI4File11newInstanceEv
	-Wl,--undefined=_ZN3WPS3SPI20AccelerometerAdapter11newInstanceEv
	-Wl,--undefined=_ZN3WPS3SPI11Preferences11newInstanceEv
	-Wl,--undefined=_ZN3WPS3SPI9DOMParser11newInstanceEv
	-Wl,--undefined=_ZN3WPS3SPI10GPSAdapter11newInstanceEv
	-Wl,--undefined=_ZN3WPS3SPI10GSMAdapter11newInstanceEv
	-Wl,--undefined=_ZN3WPS3SPI11WifiAdapter11newInstanceEv
	-Wl,--undefined=_ZN3WPS3SPI14XmlHttpRequest11newInstanceEv
	-Wl,--undefined=_ZN3WPS3SPI29skyhook_network_allows_tilingEjj
	-Wl,--undefined=_ZN3WPS9BitReader9readInt32Eh
	-Wl,--undefined=_ZN3WPS10searchTileEyPNS_3SPI8FileViewERKNS_13TileSubheaderERKhRdS8_RSt6vectorImSaImEERb
	-Wl,--undefined=_ZN3WPS12shiftRight64Eyj
	-Wl,--undefined=_ZN3WPS17replaceHighBits64Eyjj
	-Wl,--undefined=_ZN3WPS11fitsInInt32Ex
	-Wl,--undefined=_ZN3WPS14TileFormatWPS24initEPNS_3SPI8FileViewERKSs
	-Wl,--undefined=_ZN3WPS14TileFormatWPS34initEPNS_3SPI8FileViewERKSs
	-Wl,--undefined=_ZTVN3WPS14TileFormatWPS2E
	-Wl,--undefined=_ZTVN3WPS14TileFormatWPS3E
	-Wl,--undefined=_ZN3WPS27compareTileDescriptorBySizeERKNS_14TileDescriptorES2_
)
