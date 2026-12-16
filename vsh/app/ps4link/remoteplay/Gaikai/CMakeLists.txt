enable_language(CXX)
# one Sony build, shipped as vs0:app/NPXS10013 and vs0:app/NPXS10098: the target is named from the rel
string(REPLACE "/" "_" PSP2_TARGET "${m}")
include("${CMAKE_CURRENT_SOURCE_DIR}/opus.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/openssl.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/protobuf.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/usrsctp.cmake")
set(gaikai_cjson_source "${CMAKE_CURRENT_BINARY_DIR}/cJSON.c")
configure_file("${PSP2_SRC}/contrib/cjson-70984d4/cJSON.c" "${gaikai_cjson_source}" COPYONLY)
execute_process(COMMAND patch -f -s "${gaikai_cjson_source}"
	"${CMAKE_CURRENT_SOURCE_DIR}/cjson-70984d4-sce.patch"
	RESULT_VARIABLE gaikai_cjson_patch_result ERROR_VARIABLE gaikai_cjson_patch_error)
if(NOT gaikai_cjson_patch_result EQUAL 0)
	message(FATAL_ERROR "Gaikai cJSON patch failed: ${gaikai_cjson_patch_error}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
	"${PSP2_SRC}/contrib/cjson-70984d4/cJSON.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/cjson-70984d4-sce.patch")
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	gaikai-player.c
	player.cpp
	PlayerImpl.cpp
	MediaDecoderVita.cpp
	MediaFrame.cpp
	DebugManager.cpp
	VideoFileIo.cpp
	AvcDecoderVita.cpp
	AudioOutVita.cpp
	HttpClientVita.cpp
	RendererBase.cpp
	FileUtil.cpp
	CryptOpenSsl.cpp
	EventMgr.cpp
	BufferedFileWriter.cpp
	heap.cpp
	network.cpp
	gaikai-utils/src/Base64.cpp
	gaikai-utils/src/ByteOrder.cpp
	gaikai-utils/src/DeviceIdVita.cpp
	gaikai-utils/src/GaikaiError.cpp
	gaikai-utils/src/GaikaiHttp.cpp
	gaikai-utils/src/GaikaiHttpBase.cpp
	gaikai-utils/src/GaikaiHttpVita.cpp
	gaikai-utils/src/GaikaiLog.cpp
	gaikai-utils/src/GaikaiProfiler.cpp
	gaikai-utils/src/GaikaiSocket.cpp
	gaikai-utils/src/GaikaiSocketVita.cpp
	gaikai-utils/src/GaikaiTimeSync.cpp
	gaikai-utils/src/GaikaiTimer.cpp
	gaikai-utils/src/H264Util.cpp
	gaikai-utils/src/IpAddress.cpp
	gaikai-utils/src/IpcChannel.cpp
	gaikai-utils/src/JsonUtil.cpp
	gaikai-utils/src/NetBuffer.cpp
	gaikai-utils/src/PerfStats.cpp
	gaikai-utils/src/StringUtil.cpp
	gaikai-utils/src/Crypt.cpp
	gaikai-utils/src/CryptWorker.cpp
	gaikai-utils/src/FecCodec.cpp
	gaikai-utils/src/FecFrameCodec.cpp
	gaikai-utils/src/PredecErc.c
	gaikai-utils/src/ReedSolomon.c
	gaikai-utils/src/thread/CriticalSectionVita.cpp
	gaikai-utils/src/thread/GaikaiConditionVita.cpp
	gaikai-utils/src/thread/GaikaiEvent.cpp
	gaikai-utils/src/thread/ThreadVita.cpp
	tak-p/PacketCodec.cpp
	tak-p/PacketCodecV4.cpp
	tak-p/PacketCodecV5.cpp
	tak-p/PacketCodecV6.cpp
	tak-p/PacketCodecV7.cpp
	tak-p/InputCodecV4.cpp
	tak-p/InputCodecV6.cpp
	tak-p/VideoHeaderV4.cpp
	tak-p/VideoHeaderV5.cpp
	tak-p/VideoHeaderV7.cpp
	tak-p/AudioHeaderV4.cpp
	tak-p/AudioHeaderV5.cpp
	tak-p/AudioHeaderV7.cpp
	tak-c/InputPacketHistory.cpp
	tak-c/TakionConnection.cpp
	tak-c/SocketReceiver.cpp
	tak-c/SocketSender.cpp
	tak-c/TrpSocket.cpp
	tak-c/TakionClock.cpp
	tak-c/CongestionControl.cpp
	tak-c/SctpSocket.cpp
	tak-c/SctpTransport.cpp
	tak-c/SenkushaClient.cpp
	client/AudioStreamHeader.cpp
	client/ClientConfig.cpp
	client/MediaPacketQueue.cpp
	client/TakionNetConnection.cpp
	client/ClientEventMgr.cpp
	client/FrameProcessor.cpp
	client/OpusAudioDecoder.cpp
	client/StaticAudioHeader.cpp
	client/LogSender.cpp
	client/fsm/ClientFsmBase.cpp
	client/fsm/ForceLogoutFsm.cpp
	client/fsm/FsmBase.cpp
	client/fsm/RequestClientIdFsm.cpp
	client/fsm/RequestGameFsm.cpp
	client/fsm/RequestGameStates.cpp
	client/fsm/SimulationStates.cpp
	client/fsm/TestConnectionFsm.cpp
	client/fsm/HttpStateBase.cpp
	client/ClientConfigParser.cpp
	client/GaikaiClient.cpp
	client/StreamClient.cpp
	${GAIKAI_OPUS_SOURCES}
	${GAIKAI_OPENSSL_SOURCES}
	${GAIKAI_PROTOBUF_SOURCES}
	${GAIKAI_USRSCTP_SOURCES}
	${gaikai_cjson_source}
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i64mod.c
	${PSP2_SRC}/toolchains/libsnc/pure_virt.c
	${PSP2_SRC}/toolchains/libsnc/error.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_prx.c
)
target_compile_definitions(${PSP2_TARGET} PRIVATE PSP2_STRIP_UNUSED SCE_CRT0_LIBC_TLS)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=atexit
	-Wl,--undefined=at_quick_exit
)
target_include_directories(${PSP2_TARGET} PRIVATE "${PSP2_SRC}/sys/internal/usermode/src")
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/error.c PROPERTIES LANGUAGE CXX COMPILE_OPTIONS "-Tp")
set_source_files_properties(player.cpp PlayerImpl.cpp MediaDecoderVita.cpp MediaFrame.cpp DebugManager.cpp VideoFileIo.cpp AvcDecoderVita.cpp AudioOutVita.cpp HttpClientVita.cpp RendererBase.cpp FileUtil.cpp PROPERTIES COMPILE_OPTIONS "-O0;-fno-rtti;-fno-exceptions")
set_property(SOURCE player.cpp PlayerImpl.cpp MediaDecoderVita.cpp MediaFrame.cpp DebugManager.cpp VideoFileIo.cpp AvcDecoderVita.cpp AudioOutVita.cpp HttpClientVita.cpp RendererBase.cpp FileUtil.cpp heap.cpp APPEND PROPERTY INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR};${CMAKE_CURRENT_SOURCE_DIR}/client;${CMAKE_CURRENT_SOURCE_DIR}/client/fsm;${CMAKE_CURRENT_SOURCE_DIR}/gaikai-utils/include;${CMAKE_CURRENT_SOURCE_DIR}/tak-p;${CMAKE_CURRENT_SOURCE_DIR}/tak-c;${PSP2_SRC}/contrib/cjson-70984d4;${PSP2_SRC}/contrib/opus-1.1/include;${GAIKAI_OPENSSL_CONFIG_DIR};${GAIKAI_OPENSSL_DIR}/include;${GAIKAI_PROTOBUF_CONFIG_DIR};${GAIKAI_PROTOBUF_DIR}/src;$ENV{PSP2_SDK}/target/include")
set_source_files_properties(heap.cpp PROPERTIES COMPILE_OPTIONS "-fno-rtti;-fno-exceptions")
set_source_files_properties(
	gaikai-utils/src/ByteOrder.cpp
	gaikai-utils/src/DeviceIdVita.cpp
	gaikai-utils/src/GaikaiError.cpp
	gaikai-utils/src/GaikaiHttpBase.cpp
	gaikai-utils/src/GaikaiProfiler.cpp
	gaikai-utils/src/GaikaiSocket.cpp
	gaikai-utils/src/GaikaiTimer.cpp
	gaikai-utils/src/H264Util.cpp
	gaikai-utils/src/IpAddress.cpp
	gaikai-utils/src/IpcChannel.cpp
	gaikai-utils/src/JsonUtil.cpp
	gaikai-utils/src/NetBuffer.cpp
	gaikai-utils/src/PerfStats.cpp
	gaikai-utils/src/Crypt.cpp
	gaikai-utils/src/CryptWorker.cpp
	gaikai-utils/src/FecCodec.cpp
	gaikai-utils/src/FecFrameCodec.cpp
	gaikai-utils/src/PredecErc.c
	gaikai-utils/src/ReedSolomon.c
	gaikai-utils/src/thread/CriticalSectionVita.cpp
	gaikai-utils/src/thread/GaikaiConditionVita.cpp
	gaikai-utils/src/thread/GaikaiEvent.cpp
	gaikai-utils/src/thread/ThreadVita.cpp
	tak-p/PacketCodec.cpp
	tak-p/PacketCodecV4.cpp
	tak-p/PacketCodecV5.cpp
	tak-p/PacketCodecV6.cpp
	tak-p/PacketCodecV7.cpp
	tak-p/InputCodecV4.cpp
	tak-p/InputCodecV6.cpp
	tak-p/VideoHeaderV4.cpp
	tak-p/VideoHeaderV5.cpp
	tak-p/VideoHeaderV7.cpp
	tak-p/AudioHeaderV4.cpp
	tak-p/AudioHeaderV5.cpp
	tak-p/AudioHeaderV7.cpp
	tak-c/InputPacketHistory.cpp
	tak-c/TakionConnection.cpp
	tak-c/SocketReceiver.cpp
	tak-c/SocketSender.cpp
	tak-c/TrpSocket.cpp
	tak-c/TakionClock.cpp
	tak-c/CongestionControl.cpp
	client/AudioStreamHeader.cpp
	client/StaticAudioHeader.cpp
	PROPERTIES
	COMPILE_OPTIONS "-O2;-fno-rtti;-fno-exceptions"
	INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR};${CMAKE_CURRENT_SOURCE_DIR}/client;${CMAKE_CURRENT_SOURCE_DIR}/gaikai-utils/include;${CMAKE_CURRENT_SOURCE_DIR}/tak-p;${CMAKE_CURRENT_SOURCE_DIR}/tak-c;${PSP2_SRC}/contrib/cjson-70984d4;${PSP2_SRC}/contrib/opus-1.1/include;${GAIKAI_OPENSSL_CONFIG_DIR};${GAIKAI_OPENSSL_DIR}/include;${GAIKAI_PROTOBUF_CONFIG_DIR};${GAIKAI_PROTOBUF_DIR}/src;$ENV{PSP2_SDK}/target/include"
)
set_source_files_properties(
	gaikai-utils/src/GaikaiLog.cpp
	client/ClientConfig.cpp
	client/MediaPacketQueue.cpp
	client/TakionNetConnection.cpp
	client/ClientEventMgr.cpp
	client/FrameProcessor.cpp
	client/OpusAudioDecoder.cpp
	client/LogSender.cpp
	client/fsm/ClientFsmBase.cpp
	client/fsm/ForceLogoutFsm.cpp
	client/fsm/FsmBase.cpp
	client/fsm/RequestClientIdFsm.cpp
	client/fsm/RequestGameFsm.cpp
	client/fsm/RequestGameStates.cpp
	client/fsm/SimulationStates.cpp
	client/fsm/TestConnectionFsm.cpp
	client/fsm/HttpStateBase.cpp
	client/ClientConfigParser.cpp
	client/GaikaiClient.cpp
	client/StreamClient.cpp
	PROPERTIES
	COMPILE_OPTIONS "-O3;-fno-rtti;-fno-exceptions"
	INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR};${CMAKE_CURRENT_SOURCE_DIR}/client;${CMAKE_CURRENT_SOURCE_DIR}/client/fsm;${CMAKE_CURRENT_SOURCE_DIR}/gaikai-utils/include;${CMAKE_CURRENT_SOURCE_DIR}/tak-p;${CMAKE_CURRENT_SOURCE_DIR}/tak-c;${PSP2_SRC}/contrib/cjson-70984d4;${PSP2_SRC}/contrib/opus-1.1/include;${GAIKAI_OPENSSL_CONFIG_DIR};${GAIKAI_OPENSSL_DIR}/include;${GAIKAI_PROTOBUF_CONFIG_DIR};${GAIKAI_PROTOBUF_DIR}/src;$ENV{PSP2_SDK}/target/include"
)
set_source_files_properties(
	gaikai-utils/src/Base64.cpp
	CryptOpenSsl.cpp
	EventMgr.cpp
	BufferedFileWriter.cpp
	gaikai-utils/src/GaikaiHttp.cpp
	gaikai-utils/src/GaikaiHttpVita.cpp
	gaikai-utils/src/GaikaiSocketVita.cpp
	gaikai-utils/src/GaikaiTimeSync.cpp
	gaikai-utils/src/StringUtil.cpp
	PROPERTIES
	COMPILE_OPTIONS "-O3;-fno-rtti;-fno-exceptions"
	INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR};${CMAKE_CURRENT_SOURCE_DIR}/gaikai-utils/include;${PSP2_SRC}/contrib/cjson-70984d4;${GAIKAI_OPENSSL_CONFIG_DIR};${GAIKAI_OPENSSL_DIR}/include;$ENV{PSP2_SDK}/target/include"
)
set_source_files_properties(
	tak-c/SctpSocket.cpp
	PROPERTIES
	COMPILE_DEFINITIONS "__Userspace__;__Userspace_os_Vita__;INET;INET6;HAVE_SA_LEN;HAVE_SIN_LEN"
	COMPILE_OPTIONS "-O1;-fno-rtti;-fno-exceptions"
	INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR};${CMAKE_CURRENT_SOURCE_DIR}/gaikai-utils/include;${CMAKE_CURRENT_SOURCE_DIR}/tak-c;${GAIKAI_USRSCTP_PATCHED_DIR};${GAIKAI_USRSCTP_CONFIG_DIR};${GAIKAI_USRSCTP_DIR};$ENV{PSP2_SDK}/target/include"
)
set_source_files_properties(
	tak-c/TrpSocket.cpp
	PROPERTIES
	COMPILE_DEFINITIONS "GAIKAI_NO_IPV6"
	COMPILE_OPTIONS "-O2;-fno-rtti;-fno-exceptions"
	INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR};${CMAKE_CURRENT_SOURCE_DIR}/gaikai-utils/include;${CMAKE_CURRENT_SOURCE_DIR}/tak-c;$ENV{PSP2_SDK}/target/include"
)
set_source_files_properties(
	tak-c/SctpTransport.cpp
	PROPERTIES
	COMPILE_DEFINITIONS "GAIKAI_NO_IPV6"
	COMPILE_OPTIONS "-O1;-fno-rtti;-fno-exceptions"
	INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR};${CMAKE_CURRENT_SOURCE_DIR}/gaikai-utils/include;${CMAKE_CURRENT_SOURCE_DIR}/tak-c;$ENV{PSP2_SDK}/target/include"
)
set_source_files_properties(
	tak-c/InputPacketHistory.cpp
	PROPERTIES
	COMPILE_OPTIONS "-O2;-fno-rtti;-fno-exceptions"
	INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR};${CMAKE_CURRENT_SOURCE_DIR}/gaikai-utils/include;${CMAKE_CURRENT_SOURCE_DIR}/tak-c;${CMAKE_CURRENT_SOURCE_DIR}/tak-p;${GAIKAI_PROTOBUF_CONFIG_DIR};${GAIKAI_PROTOBUF_DIR}/src;$ENV{PSP2_SDK}/target/include"
)
set_source_files_properties(
	tak-c/TakionConnection.cpp
	PROPERTIES
	COMPILE_DEFINITIONS "__Userspace__;__Userspace_os_Vita__;INET;INET6;HAVE_SA_LEN;HAVE_SIN_LEN"
	COMPILE_OPTIONS "-O2;-fno-rtti;-fno-exceptions"
	INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR};${CMAKE_CURRENT_SOURCE_DIR}/gaikai-utils/include;${CMAKE_CURRENT_SOURCE_DIR}/tak-c;${CMAKE_CURRENT_SOURCE_DIR}/tak-p;${GAIKAI_PROTOBUF_CONFIG_DIR};${GAIKAI_PROTOBUF_DIR}/src;${GAIKAI_OPENSSL_CONFIG_DIR};${GAIKAI_OPENSSL_DIR}/include;${GAIKAI_USRSCTP_PATCHED_DIR};${GAIKAI_USRSCTP_CONFIG_DIR};${GAIKAI_USRSCTP_DIR};$ENV{PSP2_SDK}/target/include"
)
set_source_files_properties(
	tak-c/SenkushaClient.cpp
	PROPERTIES
	COMPILE_OPTIONS "-O0;-fno-rtti;-fno-exceptions"
	INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR};${CMAKE_CURRENT_SOURCE_DIR}/gaikai-utils/include;${CMAKE_CURRENT_SOURCE_DIR}/tak-c;${CMAKE_CURRENT_SOURCE_DIR}/tak-p;${GAIKAI_PROTOBUF_CONFIG_DIR};${GAIKAI_PROTOBUF_DIR}/src;${GAIKAI_OPENSSL_CONFIG_DIR};${GAIKAI_OPENSSL_DIR}/include;$ENV{PSP2_SDK}/target/include"
)
set_source_files_properties(${gaikai_cjson_source} PROPERTIES
	COMPILE_DEFINITIONS "malloc=gk_malloc;free=gk_free"
	INCLUDE_DIRECTORIES "${PSP2_SRC}/contrib/cjson-70984d4;$ENV{PSP2_SDK}/target/include"
)
# Keep entry points until the remaining player clients are linked.
set(GAIKAI_KEEP_RSP "${CMAKE_CURRENT_BINARY_DIR}/gaikai_keep.rsp")
file(WRITE "${GAIKAI_KEEP_RSP}" "
-u gk_create_heap
-u gk_destroy_heap
-u gk_calloc
-u _Znwj
-u _ZdlPv
-u _ZN9GaikaiLog5errorEPKcz
-u _ZN9GaikaiLog4warnEPKcz
-u _ZN9GaikaiLog4infoEPKcz
-u _ZN9GaikaiLog5debugEPKcz
-u _ZN9GaikaiLog5traceEPKcz
-u _ZN9GaikaiLog8setLevelEi
-u _ZN9GaikaiLog5flushEv
-u _ZN9GaikaiLog7hexDumpEPKhj
-u _ZN9GaikaiLog12hexDumpRangeEPKhS1_
-u _ZN9GaikaiLog14setLogCallbackEPFvPKciS1_PvES2_
-u _ZN9GaikaiLog18defaultLogCallbackEPKciS1_PSt14basic_ofstreamIcSt11char_traitsIcEE
-u _ZN9GaikaiLog16getCategoryCountEv
-u _ZN9GaikaiLog9getLoggerEPKc
-u _ZN9GaikaiLog9getLoggerEi
-u _ZN9GaikaiLog14setLevelByNameEPKci
-u _ZN9GaikaiLog15setLevelByIndexEii
-u _ZN11GaikaiEventC1EbPKc
-u _ZN11GaikaiEventC2EbPKc
-u _ZN11GaikaiEventD1Ev
-u _ZN11GaikaiEventD2Ev
-u _ZNK11GaikaiEvent7getNameEv
-u _ZN11GaikaiEvent3setEv
-u _ZN11GaikaiEvent5resetEv
-u _ZN11GaikaiEvent4waitEv
-u _ZN11GaikaiEvent9timedWaitEi
-u _ZN11GaikaiEvent8isNotSetEv
-u _ZN11GaikaiEvent5isSetEv
-u _ZN11GaikaiEventaSEb
-u _ZN11GaikaiEventcvbEv
-u _ZN11GaikaiEvent6signalEv
-u _ZN5CryptC1EjjjPFvPhjPKhES2_S2_
-u _ZN5CryptC2EjjjPFvPhjPKhES2_S2_
-u _ZN5CryptD1Ev
-u _ZN5CryptD2Ev
-u _ZN5Crypt8xorBytesEPhPKhj
-u _ZN5Crypt11xorFromRingEPhjj
-u _ZN5Crypt15ensureKeystreamEy
-u _ZN5Crypt11alignKeyPosEv
-u _ZN5Crypt7encryptEPhjPy
-u _ZN5Crypt7decryptEPhjy
-u _ZN5Crypt15calculateSha256EPKvjPh
-u _ZN5Crypt4initEv
-u _ZN5Crypt10deriveKeysEPhS0_hPKhPKvPFbS0_S2_iS4_iE
-u _ZN5Crypt9getKeyPosEPy
-u _ZN5Crypt9getKeyPosEjPy
-u _ZN5Crypt15advanceKeyPos32Ej
-u _ZN5Crypt13getGmacKeyPosEj
-u _ZN5Crypt21advanceAndAlignKeyPosEj
-u _ZN5Crypt16setupGmacContextEj
-u _ZN5Crypt11calculateIvEyPh
-u _ZN5Crypt21calculateIvFromKeyPosEyPh
-u _ZN5Crypt14generateNewKeyEyPh
-u _ZN5Crypt13calculateGmacEPKvjyPhPKhPi
-u _ZN11CryptWorkerC2EPhjjPFvS0_jPKhES2_S2_
-u _ZN11CryptWorker16incrementCounterEv
-u _ZN11CryptWorkerD2Ev
-u _ZN9GaikaiLogC2EPKcib
-u _ZN9GaikaiLogD2Ev
-u _ZN8FileUtilC1Ev
-u _ZN8FileUtilC2Ev
-u _ZN8FileUtilD1Ev
-u _ZN8FileUtilD2Ev
-u _ZN8FileUtil8readFileEPKcPPv
-u _ZN8FileUtil10replaceAllESsRKSsS1_
-u _Z13base64_encodePKhj
-u _Z13base64_decodeRKSs
-u _Z14gk_isBigEndianv
-u _Z12gk_writeBE16Pht
-u _Z12gk_writeBE24Phj
-u _Z12gk_writeBE32Phj
-u _Z12gk_writeBE64Phy
-u _Z16gk_writeBEDoublePhd
-u _Z12gk_writeLE16Pht
-u _Z12gk_writeLE32Phj
-u _Z11gk_readBE16PKh
-u _Z11gk_readBE24PKh
-u _Z11gk_readBE32PKh
-u _Z11gk_readBE64PKh
-u _Z15gk_readBEDoublePKh
-u _Z11gk_readLE16PKh
-u _Z11gk_readLE32PKh
-u _Z9gk_hton16t
-u _Z9gk_hton32j
-u _Z9gk_hton64y
-u _Z13gk_htonDoubled
-u _Z14gk_getDeviceIdv
-u _ZN9PerfStats7reserveEj
-u _ZN9PerfStatsC1Ej
-u _ZN9PerfStatsC2Ej
-u _ZN9PerfStats5resetEv
-u _ZN9PerfStats12recordSampleEP19SystemInfoInterface
-u _ZN9PerfStats7computeEv
-u _ZN14GaikaiTimeSyncC1Ev
-u _ZN14GaikaiTimeSyncC2Ev
-u _ZN14GaikaiTimeSync11getInstanceEv
-u _ZN14GaikaiTimeSync15destroyInstanceEv
-u _ZN14GaikaiTimeSync14syncServerTimeERKSs
-u _ZN8FecCodecC1Ev
-u _ZN8FecCodecC2Ev
-u _ZN8FecCodecD1Ev
-u _ZN8FecCodecD2Ev
-u _ZN8FecCodec4initEiii
-u _ZN8FecCodec6encodeEPPhS1_
-u _ZN8FecCodec6decodeEPPhS1_Pi
-u _ZN8FecCodec9writeBE16EPht
-u _ZN8FecCodec8readBE16EPKh
-u _ZN10ScopedJsonC1EP5cJSON
-u _ZN10ScopedJsonC2EP5cJSON
-u _ZN10ScopedJsonD1Ev
-u _ZN10ScopedJsonD2Ev
-u _ZN10JsonReaderC1Ev
-u _ZN10JsonReaderC2Ev
-u _ZN10JsonReaderC1EPvPFvS0_PKcE
-u _ZN10JsonReaderC2EPvPFvS0_PKcE
-u _ZN10JsonReader12getTypedItemEP5cJSONPKcib
-u _Z24gk_cJSON_AddBoolToObjectP5cJSONPKcb
-u _Z12cJSON_IsBoolPK5cJSON
-u _Z13cJSON_GetBoolPK5cJSON
-u _Z19cJSON_DuplicateItemP5cJSON
-u _Z14cJSON_ToStringP5cJSONb
-u _Z18cJSON_LinkSiblingsP5cJSONS0_
-u _Z18cJSON_MergeObjectsP5cJSONS0_b
-u _ZN19SystemInfoInterface11sampleUsageEv
-u _ZNK19SystemInfoInterface6toJsonEP5cJSON
-u _Z15gk_malloc_statsPSt19malloc_managed_size
-u _Z20gk_malloc_stats_fastPSt19malloc_managed_size
-u _Z21gk_malloc_usable_sizePv
-u _Z14user_new_alignjj
-u _Z22user_new_align_nothrowjRKSt9nothrow_tj
-u _Z20user_new_array_alignj
-u _Z28user_new_array_align_nothrowjRKSt9nothrow_t
-u _Z19user_delete_nothrowPvRKSt9nothrow_t
-u _Z25user_delete_array_nothrowPvRKSt9nothrow_t
-u _Z17user_delete_alignPvj
-u _Z23user_delete_array_alignPvj
-u _ZnwjRKSt9nothrow_t
-u _ZnajRKSt9nothrow_t
-u _ZN9HeapEntry6mallocEj
-u _ZN9HeapEntry4freeEPv
-u _ZNK9HeapEntry8containsEPKv
-u _ZN9HeapEntry6callocEjj
-u _ZN9HeapEntry7reallocEPvj
-u _ZN9HeapEntry8memalignEjj
-u _ZN9HeapEntry12reallocalignEPvjj
-u _ZN9HeapEntry12malloc_statsEPSt19malloc_managed_size
-u _ZN9HeapEntry17malloc_stats_fastEPSt19malloc_managed_size
-u _Z18gaikai_malloc_initv
-u _Z22gaikai_malloc_finalizev
-u _Z14gk_user_mallocj
-u _Z12gk_user_freePv
-u _Z14gk_user_callocjj
-u _Z15gk_user_reallocPvj
-u _Z16gk_user_memalignjj
-u _Z20gk_user_malloc_statsPSt19malloc_managed_size
-u _Z25gk_user_malloc_stats_fastPSt19malloc_managed_size
-u _Z26gk_user_malloc_usable_sizePv
-u _Z23gk_realloc_for_memalignPvj
-u _Z10avcdecInitiii
-u _Z10avcdecTermv
-u _Z18avcdecSetupPictureP14AvcDecodeFrame
-u _Z14avcdecDecodeAuPvji
-u _Z22avcdecDecodeGetPictureP14AvcDecodeFramei
-u _Z14avcdecLogErrorPKci
-u _Z16videodecLogErrorPKci
-u _Z12audioOutInitii
-u _Z13audioOutWritePcj
-u _Z12audioOutTermv
-u _ZN14HttpClientVitaC1Ev
-u _ZN14HttpClientVitaC2Ev
-u _ZN14HttpClientVitaD1Ev
-u _ZN14HttpClientVitaD2Ev
-u _ZN14HttpClientVita4initEv
-u _ZN14HttpClientVita4termEv
-u _ZN14HttpClientVita14downloadToFileEPKcS1_
-u _ZN14HttpClientVita16downloadToBufferEPKcPPvPj
-u _ZN11PacketCodec6createEj
-u _ZN11PacketCodec18isVersionSupportedEj
-u _ZN11PacketCodec13getPacketTypeEPKh
-u _ZNK11PacketCodec10getVersionEv
-u _ZN11PacketCodec20decodeControlMessageEPKhjPN6google8protobuf11MessageLiteE
-u _ZN11PacketCodec20encodeControlMessageEPKN6google8protobuf11MessageLiteEPhjj
-u _ZN11PacketCodec25getControlMessageWireSizeEPKN6google8protobuf11MessageLiteE
-u _ZN11PacketCodec21decodeSenkushaMessageEPKhjPN6google8protobuf11MessageLiteE
-u _ZN11PacketCodec21encodeSenkushaMessageEPKN6google8protobuf11MessageLiteEPhjj
-u _ZN11PacketCodec26getSenkushaMessageWireSizeEPKN6google8protobuf11MessageLiteE
-u _ZN11PacketCodecC1Ev
-u _ZN18RumbleFeedbackBaseD0Ev
-u _ZN18RumbleFeedbackBaseD1Ev
-u _ZN13PacketCodecV7C2Ev
-u _ZN13PacketCodecV7D2Ev
-u _ZN12InputCodecV6C2Ev
-u _ZN13VideoHeaderV7C2Ev
-u _ZN13VideoHeaderV7D2Ev
-u _ZN13AudioHeaderV7C2Ev
-u _ZN13AudioHeaderV7D2Ev
-u galois_logtable_multiply
-u galois_logtable_divide
-u galois_ilog
-u galois_log
-u galois_inverse
-u jerasure_make_decoding_matrix
-u jerasure_erasures_to_erased
-u jerasure_print_matrix
-u predec_erc_init
-u predec_erc_free
-u predec_erc_conceal
-u predec_erc_get_log2_max_frame_num
-u predec_erc_get_frame_num
-u predec_erc_conceal_frame
-u _ZN13FecFrameCodec12ensureBufferEjb
-u _ZN13FecFrameCodecC1Ev
-u _ZN13FecFrameCodecC2Ev
-u _ZN13FecFrameCodec13freePredecErcEv
-u _ZN13FecFrameCodecD0Ev
-u _ZN13FecFrameCodecD1Ev
-u _ZN13FecFrameCodecD2Ev
-u _ZN13FecFrameCodec13errorToStringENS_11ErrorResultE
-u _ZN13FecFrameCodec5resetEjjjb
-u _ZN13FecFrameCodec9addPacketEPKvjjiPK12FecSliceInfo
-u _ZN13FecFrameCodec15setEncodePacketEPKvjj
-u _ZN13FecFrameCodec13assembleFrameEbPj
-u _ZN13FecFrameCodec14collectPacketsERSt6vectorIPhSaIS1_EERS0_IiSaIiEERS0_IjSaIjEE
-u _ZN13FecFrameCodec24collectMultiSlicePacketsERSt6vectorIPhSaIS1_EERS0_IiSaIiEERS0_IjSaIjEEj
-u _ZN13FecFrameCodec9decodeFecEv
-u _ZN13FecFrameCodec11decodeFrameEPj
-u _ZN13FecFrameCodec20concealMissingFramesEPjiRSt6vectorIjSaIjEES4_
-u _ZN13FecFrameCodec11encodeFrameEv
-u _ZNK13FecFrameCodec17getBufferCapacityEv
-u _ZN13FecFrameCodec9align4PadEj
-u _ZN13FecFrameCodec13initPredecErcEPhi
-u _ZN13FecFrameCodec20appendConcealedFrameEPjRSt6vectorIjSaIjEE
-u _Z19gk_createRenderableiPv
-u _Z20gk_destroyRenderableP10Renderable
-u _Z13gk_unpackFontP13FontGlyphInfoPhii
-u _ZN12RendererBaseC1Ev
-u _ZN12RendererBaseC2Ev
-u _ZN12RendererBaseD0Ev
-u _ZN12RendererBaseD1Ev
-u _ZN12RendererBaseD2Ev
-u _ZN12RendererBase17startRenderThreadEv
-u _ZN12RendererBase16stopRenderThreadEv
-u _ZN12RendererBase11setInstanceEPS_
-u _ZN12RendererBase11getInstanceEv
-u _ZN12RendererBase13addRenderableEP10Renderable
-u _ZN12RendererBase16removeRenderableEP10Renderable
-u _ZN12RendererBase11renderFrameEv
-u _ZN12RendererBase11layoutGlyphEcPKfS1_ffPfS2_S2_S2_S2_S2_S2_S2_S2_S2_
-u _ZN12RendererBase13onThreadStartEPv
-u _ZN12RendererBase11onThreadEndEPv
-u _ZN12RendererBase12onThreadTickEPv
-u _ZN12RendererBase18processDeleteQueueEv
-u opus_decoder_create
-u opus_decode
-u opus_decoder_destroy
-u opus_strerror
-u opus_get_version_string
-u compute_band_energies
-u ec_enc_icdf
-u ec_enc_init
-u ec_enc_patch_initial_bits
-u ec_enc_shrink
-u ec_encode_bin
-u ec_laplace_encode
-u encode_size
-u haar1
-u hysteresis_decision
-u kf_bfly5
-u normalise_bands
-u opus_decode_float
-u opus_decoder_get_nb_samples
-u opus_fft
-u opus_packet_get_bandwidth
-u opus_packet_get_nb_channels
-u opus_packet_get_nb_frames
-u opus_packet_get_nb_samples
-u opus_packet_parse
-u quant_coarse_energy
-u amp2Log2
-u quant_energy_finalise
-u quant_fine_energy
-u silk_gains_ID
-u silk_gains_quant
-u silk_insertion_sort_increasing
-u silk_lin2log
-u spreading_decision
-u cJSON_GetErrorPtr
-u cJSON_InitHooks
-u cJSON_Parse
-u cJSON_Print
-u cJSON_PrintUnformatted
-u cJSON_Delete
-u cJSON_CreateObject
-u cJSON_CreateArray
-u cJSON_CreateIntArray
-u cJSON_CreateString
-u cJSON_CreateNumber
-u cJSON_CreateBool
-u cJSON_CreateTrue
-u cJSON_CreateFalse
-u cJSON_CreateNull
-u cJSON_AddItemToObject
-u cJSON_AddItemToArray
-u cJSON_AddItemReferenceToArray
-u cJSON_AddItemReferenceToObject
-u cJSON_DetachItemFromArray
-u cJSON_DeleteItemFromArray
-u cJSON_DetachItemFromObject
-u cJSON_DeleteItemFromObject
-u cJSON_ReplaceItemInArray
-u cJSON_ReplaceItemInObject
-u cJSON_GetObjectItem
-u cJSON_GetArraySize
-u cJSON_GetArrayItem
-u _Z17gkNetShowIfconfigPvi
-u _ZN11Ipv6AddressaNERKS_
-u _ZN12GaikaiSocket10getLocalIpER9IpAddress
-u _ZN12GaikaiSocket10ipToStringERK9IpAddress
-u _ZN12GaikaiSocket10setNoDelayEb
-u _ZN12GaikaiSocket10setTimeoutEi
-u _ZN12GaikaiSocket11getHostNameEv
-u _ZN12GaikaiSocket11getRemoteIpER9IpAddress
-u _ZN12GaikaiSocket11receiveFromEPvjP9IpAddressPt
-u _ZN12GaikaiSocket11resolveHostERKSs
-u _ZN12GaikaiSocket11sendBuffersERK9NetBufferRK9IpAddresst
-u _ZN12GaikaiSocket12getLastErrorEv
-u _ZN12GaikaiSocket12getLocalPortEv
-u _ZN12GaikaiSocket13getMacAddressEv
-u _ZN12GaikaiSocket13getRemotePortEv
-u _ZN12GaikaiSocket14fillReadBufferEv
-u _ZN12GaikaiSocket15getDefaultErrorEv
-u _ZN12GaikaiSocket15setDontFragmentEb
-u _ZN12GaikaiSocket15setReuseAddressEb
-u _ZN12GaikaiSocket16getInterfaceNameEv
-u _ZN12GaikaiSocket16getLocalIpStringEv
-u _ZN12GaikaiSocket17getRemoteIpStringEv
-u _ZN12GaikaiSocket20setReceiveBufferSizeEi
-u _ZN12GaikaiSocket4sendEPKvj
-u _ZN12GaikaiSocket5abortEv
-u _ZN12GaikaiSocket5closeEv
-u _ZN12GaikaiSocket6acceptEv
-u _ZN12GaikaiSocket6createEv
-u _ZN12GaikaiSocket6isOpenEv
-u _ZN12GaikaiSocket6listenEtii
-u _ZN12GaikaiSocket6sendToEPKvjRK9IpAddresst
-u _ZN12GaikaiSocket7connectERKSstii
-u _ZN12GaikaiSocket7receiveEPvj
-u _ZN12GaikaiSocket9getLoggerEv
-u _ZN12GaikaiSocket9readExactEPvji
-u _ZN12GaikaiSocketC1Ev
-u _ZN12GaikaiSocketC2Ev
-u _ZN12GaikaiSocketD0Ev
-u _ZN12GaikaiSocketD1Ev
-u _ZN12GaikaiSocketD2Ev
-u _ZN12GaikaiThread19registerEndCallbackEPFvPS_Eb
-u _ZN12GaikaiThread21registerStartCallbackEPFvPS_Eb
-u _ZN14GaikaiProfiler10beginScopeEii
-u _ZN14GaikaiProfiler10recordTimeEhix
-u _ZN14GaikaiProfiler10setEnabledEb
-u _ZN14GaikaiProfiler11getInstanceEv
-u _ZN14GaikaiProfiler11recordFloatEhif
-u _ZN14GaikaiProfiler11recordInt32Ehii
-u _ZN14GaikaiProfiler11recordInt64Ehix
-u _ZN14GaikaiProfiler12onThreadExitEP12GaikaiThread
-u _ZN14GaikaiProfiler12recordUint32Ehij
-u _ZN14GaikaiProfiler15getCategoryNameEi
-u _ZN14GaikaiProfiler15releaseInstanceEv
-u _ZN14GaikaiProfiler8endScopeEv
-u _ZN14GaikaiProfiler9isEnabledEv
-u _ZN14GaikaiProfiler9markEventEhi
-u _ZN14GaikaiProfilerC1Ev
-u _ZN14GaikaiProfilerC2Ev
-u _ZN14GaikaiProfilerD1Ev
-u _ZN14GaikaiProfilerD2Ev
-u _ZN14MpscEventQueueC1Ev
-u _ZN14MpscEventQueueD1Ev
-u _ZN15ProfilerCleanupC1Ev
-u _ZN15ProfilerCleanupD1Ev
-u _ZN16GaikaiSocketVita10getLocalIpER9IpAddress
-u _ZN16GaikaiSocketVita11getRemoteIpER9IpAddress
-u _ZN16GaikaiSocketVita11receiveFromEPvjP9IpAddressPt
-u _ZN16GaikaiSocketVita11resolveHostERKSs
-u _ZN16GaikaiSocketVita11sendBuffersERK9NetBufferRK9IpAddresst
-u _ZN16GaikaiSocketVita12getLastErrorEv
-u _ZN16GaikaiSocketVita12getLocalPortEv
-u _ZN16GaikaiSocketVita13getMacAddressEv
-u _ZN16GaikaiSocketVita13getRemotePortEv
-u _ZN16GaikaiSocketVita14ipToStringVitaERK9IpAddress
-u _ZN16GaikaiSocketVita14resolveAddressEPKctiP16SceNetSockaddrIn
-u _ZN16GaikaiSocketVita16getLocalIpStringEv
-u _ZN16GaikaiSocketVita17getRemoteIpStringEv
-u _ZN16GaikaiSocketVita18getLastErrorStringEv
-u _ZN16GaikaiSocketVita20setReceiveBufferSizeEi
-u _ZN16GaikaiSocketVita21setSocketDontFragmentEib
-u _ZN16GaikaiSocketVita4sendEPKvj
-u _ZN16GaikaiSocketVita5closeEv
-u _ZN16GaikaiSocketVita6acceptEv
-u _ZN16GaikaiSocketVita6isOpenEv
-u _ZN16GaikaiSocketVita6listenEtii
-u _ZN16GaikaiSocketVita7connectERKSstii
-u _ZN16GaikaiSocketVita7receiveEPvj
-u _ZN16GaikaiSocketVitaC1Ev
-u _ZN16GaikaiSocketVitaC2Ev
-u _ZN16GaikaiSocketVitaD0Ev
-u _ZN16GaikaiSocketVitaD1Ev
-u _ZN16GaikaiSocketVitaD2Ev
-u _ZN24GaikaiProfilerAggregator13processEventsEv
-u _ZN24GaikaiProfilerAggregator14clearCompletedEv
-u _ZN24GaikaiProfilerAggregator14computeSummaryEP21GaikaiProfilerSummary
-u _ZN24GaikaiProfilerAggregatorC1Ev
-u _ZN24GaikaiProfilerAggregatorC2Ev
-u _ZN24GaikaiProfilerAggregatorD1Ev
-u _ZN24GaikaiProfilerAggregatorD2Ev
-u _ZN9IpAddressC1ERK12SceNetInAddr
-u _ZN9IpAddressC1ERKS_
-u _ZN9IpAddressC1Ev
-u _ZN9IpAddressC2ERK12SceNetInAddr
-u _ZN9IpAddressC2ERKS_
-u _ZN9IpAddressC2Ev
-u _ZN9IpAddressaSERK12SceNetInAddr
-u _ZN9NetBuffer6appendEPvj
-u _ZN9NetBuffer6appendERKS_
-u _ZN9NetBuffer8truncateEj
-u _ZN9NetBufferC1Ev
-u _ZN9NetBufferC2Ev
-u _ZN9NetBufferD1Ev
-u _ZN9NetBufferD2Ev
-u _ZNK11Ipv6AddressanERKS_
-u _ZNK11Ipv6AddresseqERKS_
-u _ZNK11Ipv6AddressltERKS_
-u _ZNK9IpAddress6isZeroEv
-u _ZNK9IpAddress7getAddrEv
-u _ZNK9IpAddress9getFamilyEv
-u _ZNK9IpAddresseqERKS_
-u _ZNK9IpAddressltERKS_
-u _ZNK9NetBuffer13getBufferSizeEj
-u _ZNK9NetBuffer14getBufferCountEv
-u _ZNK9NetBuffer9getBufferEj
-u _ZlsRSoRK9IpAddress
-u _Z11gk_snprintfPcjPKcz
-u _ZN10GaikaiHttpC1Ev
-u _ZN10GaikaiHttpC2Ev
-u _ZN10GaikaiHttpD1Ev
-u _ZN10GaikaiHttpD2Ev
-u _ZN10GaikaiHttp4initEv
-u _ZN10GaikaiHttp5resetEv
-u _ZN10GaikaiHttp3getERKSsRKSt3mapISsSsSt4lessISsESaISt4pairIS0_SsEEE
-u _ZN10GaikaiHttp4postERKSsPKvjRKSt3mapISsSsSt4lessISsESaISt4pairIS0_SsEEE
-u _ZN10GaikaiHttp9setHeaderERKSsS1_
-u _ZN10GaikaiHttp12removeHeaderERKSs
-u _ZN10GaikaiHttp17setConnectTimeoutEj
-u _ZN10GaikaiHttp14setSendTimeoutEj
-u _ZN10GaikaiHttp14setRecvTimeoutEj
-u _ZN10GaikaiHttp7isReadyEv
-u _ZN10GaikaiHttp7getBodyEv
-u _ZN10GaikaiHttp11getBodySizeEv
-u _ZN10GaikaiHttp12getErrorCodeEv
-u _ZN10GaikaiHttp17getResponseHeaderERKSs
-u _ZN10GaikaiHttp5abortEv
-u _ZN10GaikaiHttp18getLastErrorStringEv
-u _ZN10GaikaiHttp11isSupportedEv
-u _ZN14GaikaiHttpBaseD0Ev
-u _ZN14GaikaiHttpBaseD1Ev
-u _ZN14GaikaiHttpBaseD2Ev
-u _ZN14GaikaiHttpBase5resetEv
-u _ZN14GaikaiHttpBase9setHeaderERKSsS1_
-u _ZN14GaikaiHttpBase12removeHeaderERKSs
-u _ZN14GaikaiHttpBase17setConnectTimeoutEj
-u _ZN14GaikaiHttpBase14setSendTimeoutEj
-u _ZN14GaikaiHttpBase14setRecvTimeoutEj
-u _ZN14GaikaiHttpBase9abortImplEv
-u _ZN14GaikaiHttpBase5abortEv
-u _ZN14GaikaiHttpBase9clearBodyEv
-u _ZN14GaikaiHttpBase15appendBodyChunkEPKcj
-u _ZN14GaikaiHttpBase12finalizeBodyEv
-u _ZN14GaikaiHttpVitaC1Ev
-u _ZN14GaikaiHttpVitaC2Ev
-u _ZN14GaikaiHttpVitaD0Ev
-u _ZN14GaikaiHttpVitaD1Ev
-u _ZN14GaikaiHttpVitaD2Ev
-u _ZN10StringUtil5splitERKSsS1_
-u _ZN10StringUtil10replaceAllESsRKSsS1_
-u _ZN10StringUtil4trimERSs
-u _ZN10StringUtil19findCaseInsensitiveERKSsS1_
-u _ZN10StringUtil10startsWithERKSsS1_b
-u cJSON_CreateFloatArray
-u cJSON_CreateDoubleArray
-u cJSON_CreateStringArray
-u _ZN14GaikaiTimeSync13getServerTimeEv
-u _Z19gk_aes128EcbEncryptPhjPKh
-u _Z13gk_hmacSha256PhPKhiPKvi
-u _Z22gk_ecdhGenerateKeyPairPhS_
-u _Z26gk_ecdhComputeSharedSecretPhPKhS1_
-u _ZN17EventMgrInterfaceD0Ev
-u _ZN17EventMgrInterfaceD1Ev
-u _ZN17EventMgrInterfaceD2Ev
-u _ZN8EventMgrC1EjPKjS1_PKPK9EventDescRKSsS8_
-u _ZN8EventMgrC2EjPKjS1_PKPK9EventDescRKSsS8_
-u _ZN8EventMgrD0Ev
-u _ZN8EventMgrD1Ev
-u _ZN8EventMgrD2Ev
-u _ZN8EventMgr12setEndpointsERKSsb
-u _ZN8EventMgr5startEv
-u _ZN8EventMgr14setFastTimeoutEv
-u _ZN8EventMgr12setSessionIdERKSs
-u _ZN8EventMgr13setSessionKeyERKSs
-u _ZN8EventMgr15formatEventCodeEj
-u _ZN8EventMgr12getEventNameEj
-u _ZN8EventMgr9sendEventEjP5cJSONRKSs
-u _ZN8EventMgr15sendEventStringEjRKSs
-u _ZN8EventMgr18getEventCodeStringEj
-u _ZN8EventMgr16getEventSeverityEj
-u _ZN8EventMgr12getEventFlagEj
-u _ZN8EventMgr12getEventJsonEj
-u _ZN8EventMgr14buildEventDataEP5cJSON9EventItemRKSsS4_
-u _ZN8EventMgr3runEv
-u _ZThn4_N8EventMgrD0Ev
-u _ZThn4_N8EventMgrD1Ev
-u _ZThn4_N8EventMgr5startEv
-u _ZThn4_N8EventMgr9sendEventEjP5cJSONRKSs
-u _ZN18BufferedFileWriterC1ERKSsj
-u _ZN18BufferedFileWriterC2ERKSsj
-u _ZN18BufferedFileWriter5closeEv
-u _ZN18BufferedFileWriterD1Ev
-u _ZN18BufferedFileWriterD2Ev
-u _ZN18BufferedFileWriter4openEv
-u _ZN18BufferedFileWriter5writeEPKvj
-u _ZN18BufferedFileWriter15setStreamBufferEj
-u _ZN18BufferedFileWriter9writeLoopEv
-u _ZN18BufferedFileWriter10threadFuncEPv
-u _ZN14SocketReceiverC1EP12GaikaiSocket
-u _ZN14SocketReceiverC2EP12GaikaiSocket
-u _ZN17MuxSocketReceiverC1EP12GaikaiSocket
-u _ZN17MuxSocketReceiverC2EP12GaikaiSocket
-u _ZN12SocketSenderC1EP12GaikaiSocket
-u _ZN12SocketSenderC2EP12GaikaiSocket
-u _ZN15UdpSocketSenderC1EP12GaikaiSocketRK9IpAddresst
-u _ZN15UdpSocketSenderC2EP12GaikaiSocketRK9IpAddresst
-u _ZN21ConnectedSocketSenderC1EP12GaikaiSocket
-u _ZN21ConnectedSocketSenderC2EP12GaikaiSocket
-u _ZN15MuxSocketSenderC1EP12GaikaiSocketj
-u _ZN15MuxSocketSenderC2EP12GaikaiSocketj
-u _ZN11TakionClockC1Ev
-u _ZN11TakionClockC2Ev
-u _ZN11TakionClockC1ERKS_
-u _ZN11TakionClockC2ERKS_
-u _ZN11TakionClockD1Ev
-u _ZN11TakionClockD0Ev
-u _ZN11TakionClockD2Ev
-u _ZN11TakionClock3nowEv
-u _ZN11TakionClock5deltaEv
-u _ZN17CongestionControlC1Ev
-u _ZN17CongestionControlC2Ev
-u _ZN17CongestionControlD1Ev
-u _ZN17CongestionControlD2Ev
-u _ZN17CongestionControl12recordPacketEPK17VideoPacketHeaderjj
-u _ZN17CongestionControl12computeStatsEv
-u _ZN17CongestionControl5resetEv
-u _ZN17CongestionControl20getLastKeyFrameIndexEv
-u _ZN10SctpSocketC1Ev
-u _ZN10SctpSocketC2Ev
-u _ZN10SctpSocketD1Ev
-u _ZN10SctpSocketD0Ev
-u _ZN10SctpSocketD2Ev
-u _ZN10SctpSocketC1EPKS_P6socketPK8sockaddr
-u _ZN10SctpSocketC2EPKS_P6socketPK8sockaddr
-u sctp_userspace_get_mtu_from_ifn
-u sctp_get_mtu_from_ifn
-u sctp_source_address_selection
-u recv_thread_init
-u recv_thread_destroy
-u sctp_gaikai_ip_output
-u _Z17sctpTransportInitRK9IpAddress
-u _Z26sctpTransportAddPeerSenderP16SctpPacketSenderRK9IpAddresst
-u _Z26sctpTransportAddPortSenderP16SctpPacketSendert
-u _Z25sctpTransportRemoveSenderP16SctpPacketSender
-u _Z20sctpTransportReceivePKvjRK9IpAddresstb
-u _ZN13SctpInterfaceC2EjRK9IpAddressRKSs
-u _ZN13SctpInterfaceD2Ev
-u _ZN18InputPacketHistoryC1EjP16TakionConnection
-u _ZN18InputPacketHistoryC2EjP16TakionConnection
-u _ZN18InputPacketHistoryD1Ev
-u _ZN18InputPacketHistoryD2Ev
-u _ZN18InputPacketHistory5clearEv
-u _ZN18InputPacketHistory8setCountEj
-u _ZN18InputPacketHistory9addPacketERK10InputEvent
-u _ZN18InputPacketHistory14encodeToPacketER10InputEvent
-u _ZN18InputPacketHistory7nextSeqEPi
-u _ZN18InputPacketHistory9serializeEP11InputHeaderPhj
-u _ZN18InputPacketHistory11encodeInputEPK10InputEventP11InputHeaderPhj
-u _ZN16TakionConnectionC1ERKSsthjP9TrpSocket
-u _ZN16TakionConnectionC2ERKSsthjP9TrpSocket
-u _ZN16TakionConnectionC1EP14ReliableSocketP12PacketSenderPS_S1_
-u _ZN16TakionConnectionC2EP14ReliableSocketP12PacketSenderPS_S1_
-u _ZN16TakionConnectionD1Ev
-u _ZN16TakionConnectionD0Ev
-u _ZN16TakionConnectionD2Ev
-u _ZN16TakionConnection8initSctpEt
-u _ZN16TakionConnection10finishSctpEv
-u _ZN16TakionConnection13acceptSocketsEv
-u _ZN16TakionConnection19calculateGmacHelperEP5CryptPKvjyPhPKhPi
-u _ZN16TakionConnection16setMaxPacketSizeEt
-u _ZN16TakionConnection11getHostNameEv
-u _ZN16TakionConnection15setProtoVersionEj
-u _ZN16TakionConnection21attachAcceptedSocketsEP14ReliableSocketP12PacketSenderPS_S1_
-u _ZN16TakionConnection12setSendCryptEP5Crypt
-u _ZN16TakionConnection12setRecvCryptEP5Crypt
-u _ZNK16TakionConnection12getSendCryptEv
-u _ZNK16TakionConnection12getRecvCryptEv
-u _ZN16TakionConnection11compareTagsEPhiP5Crypt
-u _ZNK16TakionConnection20getGmacMismatchCountEv
-u _ZN16TakionConnection20addGmacMismatchCountEj
-u _ZN16TakionConnection20setAudioGmacCallbackEPvPFvS0_jE
-u _ZN16TakionConnection12addRecvBytesEy
-u _ZN16TakionConnection20resetAndGetRecvBytesEv
-u _ZNK16TakionConnection7isMuxedEv
-u _ZN16TakionConnection16onReliablePacketEPKhiRK9IpAddresst
-u _ZN9TrpSocketC1Ejjj
-u _ZN9TrpSocketC2Ejjj
-u _ZN9TrpSocketC1EPS_PKhRK9IpAddressb
-u _ZN9TrpSocketC2EPS_PKhRK9IpAddressb
-u _ZN9TrpSocketD1Ev
-u _ZN9TrpSocketD0Ev
-u _ZN9TrpSocketD2Ev
-u _ZN9TrpSocket7sendRawEPvj
-u _ZN9TrpSocket9sendRawToEPvjRK9IpAddresst
-u _ZN14SenkushaClientC1ERK14SenkushaConfig
-u _ZN14SenkushaClientC2ERK14SenkushaConfig
-u _ZN14SenkushaClientD1Ev
-u _ZN14SenkushaClientD2Ev
-u _ZN14SenkushaClient7connectERKSst
-u _ZN14SenkushaClient5closeEv
-u _ZN14SenkushaClient7testRttEPSt6vectorIiSaIiEE
-u _ZN14SenkushaClient7testMtuEi
-u _ZN14SenkushaClient15testUpstreamMtuEPii
-u _ZN14SenkushaClient13testBandwidthEPiPf
-u _ZN14SenkushaClient5abortEv
-u _ZN14SenkushaClient10resetAbortEv
-u gk_alloc
-u gk_dealloc
-u _ZN10MediaFrameC1EPKvjidbiib
-u _ZN10MediaFrameC2EPKvjidbiib
-u _ZN10MediaFrameC1ERKS_
-u _ZN10MediaFrameC2ERKS_
-u _ZN10MediaFrameD1Ev
-u _ZN10MediaFrameD2Ev
-u _ZN10MediaFrame15downsampleAudioERKS_
-u _ZN10MediaFrame11allocBufferEj
-u _ZN10MediaFrame18allocAlignedBufferEjj
-u _ZN10MediaFrame10freeBufferEPv
-u _ZN10MediaFrame17freeAlignedBufferEPv
-u _ZN10MediaFrame13setAllocatorsEP14MediaAllocatorS1_
-u _ZN15AudioFileWriterC1EP15GaikaiStopwatchPKcS3_
-u _ZN15AudioFileWriterC2EP15GaikaiStopwatchPKcS3_
-u _ZN15AudioFileWriterD1Ev
-u _ZN15AudioFileWriterD2Ev
-u _ZN15AudioFileWriter10writeFrameEPKvj
-u _ZN15AudioFileWriter4openEjjjbj
-u _ZN15AudioFileReaderC1EPKcS1_
-u _ZN15AudioFileReaderC2EPKcS1_
-u _ZN15AudioFileReaderD1Ev
-u _ZN15AudioFileReaderD2Ev
-u _ZN15AudioFileReader9readFrameEPPvPj
-u _ZN15AudioFileReader6rewindEv
-u _ZN15VideoFileWriterC1EP15GaikaiStopwatchPKcS3_S3_
-u _ZN15VideoFileWriterC2EP15GaikaiStopwatchPKcS3_S3_
-u _ZN15VideoFileWriterD1Ev
-u _ZN15VideoFileWriterD2Ev
-u _ZN15VideoFileWriter14writeH264FrameEPKvj
-u _ZN15VideoFileWriter13writeYuvFrameEPKvj
-u _ZN15VideoFileWriter4openEjjj
-u _ZN15VideoFileWriter9setFormatEjjj
-u _ZN15VideoFileWriter7openYuvEv
-u _ZN15VideoFileReaderC1EPKcS1_
-u _ZN15VideoFileReaderC2EPKcS1_
-u _ZN15VideoFileReaderD1Ev
-u _ZN15VideoFileReaderD2Ev
-u _ZN15VideoFileReader9readFrameEPPvPj
-u _ZN15VideoFileReader6rewindEv
-u _ZN12DebugManagerC1EP10PlayerImpl
-u _ZN12DebugManagerC2EP10PlayerImpl
-u _ZN12DebugManagerD1Ev
-u _ZN12DebugManagerD2Ev
-u _ZN12DebugManager8getFlagsEv
-u _ZN12DebugManager11runPlaybackEv
-u _ZN12DebugManager12stopPlaybackEv
-u _ZN12DebugManager18resetPlaybackClockEv
-u _ZN12DebugManager15openVideoWriterEjjj
-u _ZN12DebugManager15openAudioWriterEjjjbj
-u _ZN12DebugManager15writeVideoFrameERK10MediaFrame
-u _ZN12DebugManager15writeAudioFrameERK10MediaFrame
-u _ZN12DebugManager13writeYuvFrameEPKvj
-u _ZN12DebugManager17dumpCategoryStatsEPK27GaikaiProfilerCategoryStats
-u _ZN12DebugManager17dumpFrameSnapshotEPK27GaikaiProfilerFrameSnapshot
-u _ZN12DebugManager19dumpProfilerSummaryEPK21GaikaiProfilerSummary
-u _ZN12DebugManager14fadeOutLoadingEv
-u _ZN12DebugManager15setCurrentFrameEi
-u _ZN12DebugManager18configureFromFlagsEv
-u _ZN12DebugManager18readNextVideoFrameEP17StreamVideoPacketi
-u _ZN12DebugManager12generateToneEif
-u _ZN12DebugManager18readNextAudioFrameEP17StreamAudioPacketi
-u _ZN12DebugManager15videoFeedThreadEPv
-u _ZN12DebugManager15audioFeedThreadEPv
-u _ZN12DebugManager16waitForTimestampEf
-u _ZN12DebugOverlayC1EP12DebugManager
-u _ZN12DebugOverlayC2EP12DebugManager
-u _ZN12DebugOverlayD1Ev
-u _ZN12DebugOverlayD2Ev
-u _ZN12DebugOverlayD0Ev
-u _ZN12DebugOverlay6updateEv
-u _ZN12DebugOverlay6renderEv
-u _ZN12DebugOverlay10loadAssetsEv
-u _ZN12DebugOverlay12unloadAssetsEv
-u _ZN12DebugOverlay12startFadeOutEv
-u _ZN8H264Util15findNextNalUnitEPKhS1_
-u _ZN8H264Util18getStartCodeLengthEPKh
-u _ZN8H264Util21isFirstSliceOfPictureEPKhS1_
-u _ZN8H264Util18findNextAccessUnitEPKhS1_
-u _ZN10IpcChannelC1EPKcbb
-u _ZN10IpcChannelC2EPKcbb
-u _ZN10IpcChannelD1Ev
-u _ZN10IpcChannelD2Ev
-u _ZN10IpcChannel4openEPi
-u _ZN10IpcChannel7connectEi
-u _ZN10IpcChannel4readERSsPi
-u _ZN10IpcChannel7readRawEPvjPi
-u _ZN10IpcChannel5writeEPKvjPi
-u _ZN10IpcChannel5closeEv
-u _ZN10IpcChannel6cancelEv
-u _Z24gk_audioStreamHeaderSizev
-u _Z29gk_serializeAudioStreamHeaderRK17AudioStreamHeaderPhj
-u _ZN10BoolOption11parseStringERKSs
-u _ZN10BoolOption9parseJsonEPK5cJSON
-u _ZN10BoolOptionC1EbPKcS1_
-u _ZN10BoolOptionC2EbPKcS1_
-u _ZN10BoolOptionD0Ev
-u _ZN10BoolOptionD1Ev
-u _ZN10BoolOptionaSEb
-u _ZN10CharOption11parseStringERKSs
-u _ZN10CharOption9parseJsonEPK5cJSON
-u _ZN10CharOptionC1EhPKcS1_PFbSsPhE
-u _ZN10CharOptionC2EhPKcS1_PFbSsPhE
-u _ZN10CharOptionD0Ev
-u _ZN10CharOptionD1Ev
-u _ZN11MediaPacketC1EP11MediaHeaderPhj
-u _ZN11MediaPacketC1Ev
-u _ZN11MediaPacketC2EP11MediaHeaderPhj
-u _ZN11MediaPacketC2Ev
-u _ZN11MediaPacketD1Ev
-u _ZN11MediaPacketD2Ev
-u _ZN11MediaPacketaSERS_
-u _ZN12ClientConfigC1Ev
-u _ZN12ClientConfigC2Ev
-u _ZN12DoubleOption11parseStringERKSs
-u _ZN12DoubleOption9parseJsonEPK5cJSON
-u _ZN12DoubleOptionC1EdPKcS1_
-u _ZN12DoubleOptionC2EdPKcS1_
-u _ZN12DoubleOptionD0Ev
-u _ZN12DoubleOptionD1Ev
-u _ZN12DoubleOptionaSEd
-u _ZN12StringOption11parseStringERKSs
-u _ZN12StringOption9parseJsonEPK5cJSON
-u _ZN12StringOptionC1ERKSsPKcS3_
-u _ZN12StringOptionC2ERKSsPKcS3_
-u _ZN12StringOptionD0Ev
-u _ZN12StringOptionD1Ev
-u _ZN12StringOptionaSERKSs
-u _ZN14ClientEventMgrC1ERKSsS1_
-u _ZN14ClientEventMgrC1Ev
-u _ZN14ClientEventMgrC2ERKSsS1_
-u _ZN14ClientEventMgrC2Ev
-u _ZN14ClientEventMgrD0Ev
-u _ZN14ClientEventMgrD1Ev
-u _ZN14FrameProcessor10checkCodecEi
-u _ZN14FrameProcessor13decodePayloadEPKhiiiPhiRSt6vectorIiSaIiEES6_
-u _ZN14FrameProcessor17handleDecodeErrorEi
-u _ZN14FrameProcessor17resetCorruptRangeEv
-u _ZN14FrameProcessor5resetEv
-u _ZN14FrameProcessor8decodeFBEPhiRSt6vectorIiSaIiEES4_ib
-u _ZN14FrameProcessor8feedNaluEP17VideoPacketHeaderPKhjPhiS4_iPiRSt6vectorIiSaIiEES9_
-u _ZN14FrameProcessorC1EbP17EventMgrInterfaceP19ClientEventListenerib
-u _ZN14FrameProcessorC2EbP17EventMgrInterfaceP19ClientEventListenerib
-u _ZN14FrameProcessorD0Ev
-u _ZN14FrameProcessorD1Ev
-u _ZN14FrameProcessorD2Ev
-u _ZN16MediaPacketQueue10eraseRangeERSt4listIP11MediaPacketSaIS2_EESt14_List_iteratorISt9_List_valISt18_List_simple_typesIS2_ES3_SaIPSt10_List_nodeIS2_PvEESaISC_EEESH_
-u _ZN16MediaPacketQueue10pushLockedEP11MediaPacket
-u _ZN16MediaPacketQueue11flushLockedERSt4listIP11MediaPacketSaIS2_EE
-u _ZN16MediaPacketQueue12createPacketEP11MediaHeaderPhj
-u _ZN16MediaPacketQueue12deletePacketEP11MediaPacketb
-u _ZN16MediaPacketQueue3addEP11MediaHeaderPhjPi
-u _ZN16MediaPacketQueue3popER11MediaPacketi
-u _ZN16MediaPacketQueue4initEPKcj
-u _ZN16MediaPacketQueue5clearEv
-u _ZN16MediaPacketQueue5flushEv
-u _ZN16MediaPacketQueueC1Ei
-u _ZN16MediaPacketQueueC2Ei
-u _ZN16MediaPacketQueueD0Ev
-u _ZN16MediaPacketQueueD1Ev
-u _ZN16MediaPacketQueueD2Ev
-u _ZN16OpusAudioDecoder6decodeEPKhiiiPhiRSt6vectorIiSaIiEES6_
-u _ZN16OpusAudioDecoder6reinitEv
-u _ZN16OpusAudioDecoder7destroyEv
-u _ZN16OpusAudioDecoderC1EPKhj
-u _ZN16OpusAudioDecoderC2EPKhj
-u _ZN16OpusAudioDecoderD1Ev
-u _ZN16OpusAudioDecoderD2Ev
-u _ZN17AudioStreamHeaderC1EPKhj
-u _ZN17AudioStreamHeaderC2EPKhj
-u _ZN17StaticAudioHeader4initEv
-u _ZN17StaticAudioHeader7encryptEPKvjPv
-u _ZN17StaticAudioHeaderC1Ev
-u _ZN17StaticAudioHeaderC2Ev
-u _ZN17StaticAudioHeaderD1Ev
-u _ZN17StaticAudioHeaderD2Ev
-u _ZN19TakionNetConnection11enqueueSendEP19TakionMessagePacket
-u _ZN19TakionNetConnection11sendMetricsEPK17ClientMetricEntry
-u _ZN19TakionNetConnection12handlePacketEv
-u _ZN19TakionNetConnection12sendFeedbackEPK10InputEvent
-u _ZN19TakionNetConnection12setRecvCryptEP5Crypt
-u _ZN19TakionNetConnection12setSendCryptEP5Crypt
-u _ZN19TakionNetConnection13releaseBufferEP19TakionMessagePacket
-u _ZN19TakionNetConnection13resetAvTimersEv
-u _ZN19TakionNetConnection13sendFpsChangeEb
-u _ZN19TakionNetConnection14drainSendQueueEi
-u _ZN19TakionNetConnection14sendDisconnectEv
-u _ZN19TakionNetConnection14sendPacketLossEjjj
-u _ZN19TakionNetConnection14sendXmbCommandEi
-u _ZN19TakionNetConnection14setGmacEnabledEb
-u _ZN19TakionNetConnection15handleFpsChangeERKN2GK6takion5proto13TakionMessageE
-u _ZN19TakionNetConnection15recvThreadEntryEPv
-u _ZN19TakionNetConnection15sendStreamStartEv
-u _ZN19TakionNetConnection15sendThreadEntryEPv
-u _ZN19TakionNetConnection15setPlaybackModeEi
-u _ZN19TakionNetConnection16handleCongestionERKN2GK6takion5proto13TakionMessageE
-u _ZN19TakionNetConnection16handleStreamInfoERKN2GK6takion5proto13TakionMessageE
-u _ZN19TakionNetConnection16sendAudioCaptureEb
-u _ZN19TakionNetConnection16sendCorruptFrameEjj
-u _ZN19TakionNetConnection16sendInputHistoryEv
-u _ZN19TakionNetConnection16sendVideoCaptureEib
-u _ZN19TakionNetConnection17sendClientInfoMsgEv
-u _ZN19TakionNetConnection17setEncryptEnabledEb
-u _ZN19TakionNetConnection19handleDisconnectMsgERKN2GK6takion5proto13TakionMessageE
-u _ZN19TakionNetConnection19handleTakionMessageERKN2GK6takion5proto13TakionMessageE
-u _ZN19TakionNetConnection19onGmacErrorCallbackEPvj
-u _ZN19TakionNetConnection19onRecvErrorCallbackEPvRKSs
-u _ZN19TakionNetConnection19onSendErrorCallbackEPvRKSs
-u _ZN19TakionNetConnection21handleKeyFrameRequestERKN2GK6takion5proto13TakionMessageE
-u _ZN19TakionNetConnection23sendBitrateDebugMessageEbf
-u _ZN19TakionNetConnection24onAudioGmacErrorCallbackEPvj
-u _ZN19TakionNetConnection24sendControllerConnectionEib
-u _ZN19TakionNetConnection26sendLogOverlayDebugMessageEbih
-u _ZN19TakionNetConnection5closeEv
-u _ZN19TakionNetConnection7connectERK12ClientConfigPK10EcdhCryptoPvPKh
-u _ZN19TakionNetConnection8sendLogsERKSs
-u _ZN19TakionNetConnection8sendPingEv
-u _ZN19TakionNetConnection8setReadyEv
-u _ZN19TakionNetConnection9getBufferEv
-u _ZN19TakionNetConnectionC1EP16MediaPacketQueueS1_P17TakionNetListenerP14FrameProcessorS5_
-u _ZN19TakionNetConnectionC2EP16MediaPacketQueueS1_P17TakionNetListenerP14FrameProcessorS5_
-u _ZN19TakionNetConnectionD0Ev
-u _ZN19TakionNetConnectionD1Ev
-u _ZN19TakionNetConnectionD2Ev
-u _ZN23TakionCaptureConnection12decodePacketEPhiP19TakionMessagePacket
-u _ZN23TakionCaptureConnectionC1ERKSsthjS1_
-u _ZN23TakionCaptureConnectionD0Ev
-u _ZN23TakionCaptureConnectionD1Ev
-u _ZN23TakionCaptureConnectionD2Ev
-u _ZN24TakionPlaybackConnection15setPlaybackModeEi
-u _ZN24TakionPlaybackConnection3runEv
-u _ZN24TakionPlaybackConnection4sendERK19TakionMessagePacket
-u _ZN24TakionPlaybackConnection5closeEv
-u _ZN24TakionPlaybackConnection7connectERKSsS1_S1_tPvPN2GK6takion5proto9EventCodeEbPFvS2_S1_ES2_S9_PFvS2_jE
-u _ZN24TakionPlaybackConnectionC1ERKSs
-u _ZN24TakionPlaybackConnectionC2ERKSs
-u _ZN24TakionPlaybackConnectionD0Ev
-u _ZN24TakionPlaybackConnectionD1Ev
-u _ZN24TakionPlaybackConnectionD2Ev
-u _ZN9IntOption11parseStringERKSs
-u _ZN9IntOption9parseJsonEPK5cJSON
-u _ZN9IntOptionC1EiPKcS1_
-u _ZN9IntOptionC2EiPKcS1_
-u _ZN9IntOptionD0Ev
-u _ZN9IntOptionD1Ev
-u _ZN9IntOptionaSEi
-u _ZN9LogSender11getInstanceEv
-u _ZN9LogSender14setSessionInfoERKSsS1_S1_
-u _ZN9LogSender5flushEv
-u _ZN9LogSender5onLogEiRKSs
-u _ZN9LogSender6onStopEv
-u _ZN9LogSender7onStartEv
-u _ZN9LogSender8sendPostERKSsb
-u _ZN9LogSender8shutdownEv
-u _ZN9LogSender9waitReadyEv
-u _ZN9LogSenderC1Ev
-u _ZN9LogSenderC2Ev
-u _ZN9LogSenderD1Ev
-u _ZN9LogSenderD2Ev
-u _ZNK10BoolOption7getTypeEv
-u _ZNK10CharOption7getTypeEv
-u _ZNK11ConfigValueISsE5isSetEv
-u _ZNK11ConfigValueISsE8getNamesEv
-u _ZNK11ConfigValueIbE5isSetEv
-u _ZNK11ConfigValueIbE8getNamesEv
-u _ZNK11ConfigValueIdE5isSetEv
-u _ZNK11ConfigValueIdE8getNamesEv
-u _ZNK11ConfigValueIhE5isSetEv
-u _ZNK11ConfigValueIhE8getNamesEv
-u _ZNK11ConfigValueIiE5isSetEv
-u _ZNK11ConfigValueIiE8getNamesEv
-u _ZNK12DoubleOption7getTypeEv
-u _ZNK12StringOption5c_strEv
-u _ZNK12StringOption7getTypeEv
-u _ZNK14FrameProcessor15hasAudioDecoderEv
-u _ZNK14FrameProcessor16getAudioChannelsEv
-u _ZNK14FrameProcessor18getAudioFrameBytesEv
-u _ZNK14FrameProcessor18getAudioSampleRateEv
-u _ZNK14FrameProcessor21getAudioBitsPerSampleEv
-u _ZNK17StaticAudioHeader7getDataEv
-u _ZNK17StaticAudioHeader7getSizeEv
-u _ZNK9IntOption7getTypeEv
-u _ZThn4_N14ClientEventMgrD0Ev
-u _ZThn4_N14ClientEventMgrD1Ev
-u _ZThn756_N24TakionPlaybackConnection3runEv
-u _ZThn756_N24TakionPlaybackConnectionD0Ev
-u _ZThn756_N24TakionPlaybackConnectionD1Ev
-u _ZN14ForceLogoutFsmC1EP10StreamDataP8EventMgr
-u _ZN18RequestClientIdFsmC1EP10StreamDataP8EventMgr
-u _ZN14RequestGameFsmC1EP10StreamDataP8EventMgr
-u _ZN17TestConnectionFsmC1EP10StreamDataP8EventMgr
-u _ZN11StringGuardC2ERKSs
-u _ZN11StringGuardD2Ev
-u _ZN12GetLockStateC2ESsP13ClientFsmBaseb
-u _ZN13ClientFsmBaseC1EP10StreamDataP8EventMgr
-u _ZN13ClientFsmBase9setActiveEb
-u _ZN13PollWaitStateC2ESsP13ClientFsmBaseb
-u _ZN14ClientFsmStateC1ESsP13ClientFsmBaseb
-u _ZN14CompletedStateC2ESsP13ClientFsmBaseb
-u _ZN14ForceLogoutFsmC2EP10StreamDataP8EventMgr
-u _ZN14ForceLogoutFsmD2Ev
-u _ZN14RequestGameFsmC2EP10StreamDataP8EventMgr
-u _ZN14RequestGameFsmD2Ev
-u _ZN16GetClustersStateC2ESsP13ClientFsmBaseb
-u _ZN16ReportErrorStateC2ESsP13ClientFsmBaseb
-u _ZN17AllocateSlotStateC2ESsP13ClientFsmBaseb
-u _ZN17PingClustersStateC2ESsP13ClientFsmBaseb
-u _ZN17PingClustersStateD2Ev
-u _ZN17SlotCycleFsmStateC2ESsP13ClientFsmBaseb
-u _ZN17TestConnectionFsmC2EP10StreamDataP8EventMgr
-u _ZN17TestConnectionFsmD2Ev
-u _ZN18RequestClientIdFsmC2EP10StreamDataP8EventMgr
-u _ZN18RequestClientIdFsmD2Ev
-u _ZN18SelectClusterStateC2ESsP13ClientFsmBaseb
-u _ZN19GetPSNClientIdStateC2ESsP13ClientFsmBaseb
-u _ZN20ForceLogoutInitStateC2ESsP13ClientFsmBaseb
-u _ZN20RequestGameInitStateC2ESsP13ClientFsmBaseb
-u _ZN21GetAuthorizationStateC2ESsP13ClientFsmBaseb
-u _ZN22CancelRequestGameStateC2ESsP13ClientFsmBaseb
-u _ZN23TestConnectionInitState23validateRequiredOptionsER12ClientConfigRSs
-u _ZN23TestConnectionInitStateC2ESsP13ClientFsmBaseb
-u _ZN24GenerateEndpointUrlStateC2ESsP13ClientFsmBaseb
-u _ZN24RequestClientIdInitState23validateRequiredOptionsER12ClientConfigRSs
-u _ZN24RequestClientIdInitStateC2ESsP13ClientFsmBaseb
-u _ZN24StreamTestAuthorizeStateC2ESsP13ClientFsmBaseb
-u _ZN25GetAnonymousClientIdStateC2ESsP13ClientFsmBaseb
-u _ZN25PerformBandwidthTestStateC2ESsP13ClientFsmBaseb
-u _ZN25PerformBandwidthTestStateD2Ev
-u _ZN25ReportConnectionTestStateC2ESsP13ClientFsmBaseb
-u _ZN26ForceLogoutSimulationStateC2ESsP13ClientFsmBaseb
-u _ZN26RequestGameSimulationStateC2ESsP13ClientFsmBaseb
-u _ZN29TestConnectionSimulationStateC2ESsP13ClientFsmBaseb
-u _ZN30RequestClientIdSimulationStateC2ESsP13ClientFsmBaseb
-u _ZN7FsmBaseC1Ev
-u _ZN7FsmBase6cancelEv
-u _ZN8FsmEventC2ERKSs
-u _ZNK8FsmState10isTerminalEv
-u _Z26gk_client_send_packet_lossP12StreamClientjjj
-u _Z28gk_client_send_playback_modeP12StreamClienti
-u _Z28gk_client_send_corrupt_frameP12StreamClientjj
-u _ZN10PlayerImplC2ERKSsS1_bbb
-u _ZN10PlayerImplD2Ev
-u _ZN10PlayerImpl14platformUpdateEv
-u _ZN20PictureDecodeContextC2EP10PlayerImpl
-u _ZN20PictureDecodeContextD2Ev
-u _ZN12GaikaiClient10initQueuesEv
-u _ZN12GaikaiClient13resetAfkTimerEPK10InputEvent
-u _ZN12GaikaiClient14onAudioDecodedEPKvji
-u _ZN12GaikaiClient15closeConnectionEv
-u _ZN12GaikaiClient15feedAudioFramesEv
-u _ZN12GaikaiClient16recordPerfSampleEv
-u _ZN12GaikaiClient16sendConnectErrorEv
-u _ZN12GaikaiClient17checkCorruptFrameEb
-u _ZN12GaikaiClient17checkFsmAvailableEv
-u _ZN12GaikaiClient18initAudioProcessorEv
-u _ZN12GaikaiClient19feedNaluToProcessorEP14FrameProcessorP17VideoPacketHeaderPKhjPhiS6_iPiRSt6vectorIiSaIiEESB_
-u _ZN12GaikaiClient20startConnectInternalEv
-u _ZN12GaikaiClient22checkControllerChangesEv
-u _ZN12GaikaiClient23updateConnectionQualityEv
-u _ZN12GaikaiClientC2ERKSsS1_
-u _ZN12GaikaiClientD2Ev
-u _ZN13DecodeThreadsC2Ev
-u _ZNK12GaikaiClient14isShuttingDownEv
")
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,@${GAIKAI_KEEP_RSP}
	${GAIKAI_OPENSSL_KEEP_OPTS}
	${GAIKAI_PROTOBUF_KEEP_OPTS}
	${GAIKAI_USRSCTP_KEEP_OPTS}
)
