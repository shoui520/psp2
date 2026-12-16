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
-u ACCESS_DESCRIPTION_new
-u AES_options
-u ASN1_ENUMERATED_set
-u ASN1_GENERALIZEDTIME_set_string
-u ASN1_INTEGER_dup
-u ASN1_PCTX_free
-u ASN1_PCTX_get_cert_flags
-u ASN1_PCTX_get_flags
-u ASN1_PCTX_get_nm_flags
-u ASN1_PCTX_get_oid_flags
-u ASN1_PCTX_get_str_flags
-u ASN1_PCTX_set_cert_flags
-u ASN1_PCTX_set_flags
-u ASN1_PCTX_set_nm_flags
-u ASN1_PCTX_set_oid_flags
-u ASN1_PCTX_set_str_flags
-u ASN1_STRING_TABLE_add
-u ASN1_STRING_get_default_mask
-u ASN1_STRING_length
-u ASN1_STRING_length_set
-u ASN1_STRING_set_default_mask
-u ASN1_STRING_set_default_mask_asc
-u ASN1_STRING_type
-u ASN1_UTCTIME_set
-u ASN1_UTCTIME_set_string
-u ASN1_digest
-u ASN1_i2d_bio
-u ASN1_item_d2i_fp
-u ASN1_item_i2d_fp
-u ASN1_pack_string
-u ASN1_parse
-u ASN1_seq_pack
-u ASN1_seq_unpack
-u ASN1_sign
-u ASN1_verify
-u BIO_dump_cb
-u BIO_get_callback
-u BIO_get_callback_arg
-u BIO_get_ex_data
-u BIO_get_retry_reason
-u BIO_method_name
-u BIO_method_type
-u BIO_new_CMS
-u BIO_ptr_ctrl
-u BIO_set_callback
-u BIO_set_callback_arg
-u BIO_set_ex_data
-u BIO_vprintf
-u BN_BLINDING_get_flags
-u BN_BLINDING_get_thread_id
-u BN_BLINDING_set_flags
-u BN_BLINDING_set_thread_id
-u BN_GF2m_mod
-u BN_mod_exp_simple
-u BUF_memdup
-u CMAC_CTX_get0_cipher_ctx
-u CMS_ContentInfo_print_ctx
-u CMS_EncryptedData_set1_key
-u CMS_RecipientInfo_set0_password
-u CMS_RecipientInfo_type
-u CMS_SignerInfo_verify
-u CMS_add1_signer
-u CMS_add_smimecap
-u CMS_get0_type
-u CMS_signed_add1_attr_by_OBJ
-u CMS_signed_add1_attr_by_txt
-u CMS_signed_get_attr
-u CMS_unsigned_add1_attr_by_NID
-u CMS_unsigned_add1_attr_by_OBJ
-u CMS_unsigned_add1_attr_by_txt
-u CMS_unsigned_get0_data_by_OBJ
-u CMS_unsigned_get_attr
-u CMS_unsigned_get_attr_by_NID
-u CMS_unsigned_get_attr_count
-u CONF_dump_bio
-u CONF_dump_fp
-u CONF_get_number
-u CONF_imodule_get_flags
-u CONF_imodule_get_module
-u CONF_imodule_get_name
-u CONF_imodule_get_usr_data
-u CONF_imodule_get_value
-u CONF_imodule_set_flags
-u CONF_imodule_set_usr_data
-u CONF_load_bio
-u CONF_load_fp
-u CONF_module_get_usr_data
-u CONF_module_set_usr_data
-u CONF_modules_load
-u CONF_set_default_method
-u CRYPTO_dbg_free
-u CRYPTO_dbg_get_options
-u CRYPTO_dbg_realloc
-u CRYPTO_dbg_set_options
-u CRYPTO_ex_data_new_class
-u CRYPTO_get_ex_data_implementation
-u CRYPTO_mem_leaks_fp
-u CRYPTO_set_ex_data_implementation
-u DH_get_default_method
-u DH_get_ex_data
-u DH_set_ex_data
-u DHparams_dup
-u DIST_POINT_NAME_free
-u DSA_get_default_method
-u DSA_get_ex_data
-u DSA_set_ex_data
-u DSAparams_dup
-u DSO_get_default_method
-u DSO_get_method
-u DSO_load
-u DSO_new
-u DSO_new_method
-u ECDH_get_default_method
-u ECDSA_get_default_method
-u ECDSA_sign_ex
-u ECParameters_print
-u EC_KEY_get_flags
-u EC_KEY_print
-u EC_POINT_method_of
-u EDIPARTYNAME_new
-u ERR_add_error_vdata
-u ERR_lib_error_string
-u ERR_print_errors_cb
-u ERR_remove_thread_state
-u EVP_CIPHER_CTX_get_app_data
-u EVP_CIPHER_CTX_nid
-u EVP_CIPHER_CTX_set_app_data
-u EVP_DecryptFinal
-u EVP_DecryptInit
-u EVP_DigestFinal
-u EVP_PKEY_CTX_ctrl_str
-u EVP_PKEY_CTX_get_app_data
-u EVP_PKEY_CTX_get_cb
-u EVP_PKEY_CTX_get_data
-u EVP_PKEY_CTX_set0_keygen_info
-u EVP_PKEY_CTX_set_app_data
-u EVP_PKEY_CTX_set_cb
-u EVP_PKEY_CTX_set_data
-u EVP_PKEY_add1_attr_by_NID
-u EVP_PKEY_add1_attr_by_OBJ
-u EVP_PKEY_asn1_add0
-u EVP_PKEY_asn1_set_ctrl
-u EVP_PKEY_asn1_set_free
-u EVP_PKEY_base_id
-u EVP_PKEY_get0
-u EVP_PKEY_get0_asn1
-u EVP_PKEY_get_attr
-u EVP_PKEY_get_attr_by_NID
-u EVP_PKEY_get_attr_count
-u EVP_PKEY_meth_add0
-u EVP_PKEY_meth_find
-u EVP_PKEY_meth_set_cleanup
-u EVP_PKEY_meth_set_copy
-u EVP_PKEY_meth_set_ctrl
-u EVP_PKEY_meth_set_decrypt
-u EVP_PKEY_meth_set_derive
-u EVP_PKEY_meth_set_encrypt
-u EVP_PKEY_meth_set_init
-u EVP_PKEY_meth_set_keygen
-u EVP_PKEY_meth_set_paramgen
-u EVP_PKEY_meth_set_sign
-u EVP_PKEY_meth_set_signctx
-u EVP_PKEY_meth_set_verify
-u EVP_PKEY_meth_set_verify_recover
-u EVP_PKEY_meth_set_verifyctx
-u EVP_PKEY_set_type_str
-u EXTENDED_KEY_USAGE_free
-u MD5_Transform
-u NCONF_WIN32
-u OBJ_NAME_do_all
-u OBJ_NAME_do_all_sorted
-u OBJ_NAME_remove
-u OPENSSL_stderr
-u PBEPARAM_new
-u PEM_def_callback
-u PEM_read_CMS
-u PEM_read_bio_CMS
-u PEM_write_CMS
-u PEM_write_bio_CMS
-u PEM_write_bio_CMS_stream
-u PKCS12_free
-u PKCS12_pbe_crypt
-u PKCS5_PBE_add
-u PKCS5_pbe_set0_algor
-u PKCS7_add_signature
-u PKCS7_dup
-u PKCS7_print_ctx
-u RAND_get_rand_method
-u RAND_set_rand_method
-u RSA_get_default_method
-u RSA_get_ex_data
-u RSA_get_method
-u RSA_set_default_method
-u RSA_set_ex_data
-u SHA1_Transform
-u SHA224_Final
-u SHA256_Transform
-u SHA384
-u SHA384_Final
-u SMIME_crlf_copy
-u X509V3_EXT_REQ_add_nconf
-u X509V3_EXT_conf
-u X509V3_EXT_conf_nid
-u X509V3_EXT_nconf_nid
-u X509V3_add_standard_extensions
-u X509_ALGOR_dup
-u X509_ATTRIBUTE_set1_object
-u X509_CERT_AUX_new
-u X509_CRL_dup
-u X509_CRL_get_ext_by_critical
-u X509_CRL_get_ext_count
-u X509_CRL_get_meth_data
-u X509_CRL_set_meth_data
-u X509_EXTENSION_set_object
-u X509_NAME_get_text_by_NID
-u X509_NAME_get_text_by_OBJ
-u X509_NAME_hash
-u X509_NAME_hash_old
-u X509_OBJECT_idx_by_subject
-u X509_PURPOSE_get0_name
-u X509_PURPOSE_get0_sname
-u X509_PURPOSE_get_by_sname
-u X509_PURPOSE_get_id
-u X509_PURPOSE_get_trust
-u X509_REQ_add1_attr_by_NID
-u X509_REQ_add1_attr_by_OBJ
-u X509_REQ_dup
-u X509_REQ_get_attr
-u X509_REQ_get_attr_by_NID
-u X509_REQ_get_attr_count
-u X509_REQ_get_extension_nids
-u X509_REQ_set_extension_nids
-u X509_REVOKED_get_ext
-u X509_REVOKED_get_ext_by_NID
-u X509_REVOKED_get_ext_by_critical
-u X509_REVOKED_get_ext_count
-u X509_STORE_CTX_get0_current_crl
-u X509_STORE_CTX_get0_current_issuer
-u X509_STORE_CTX_get0_param
-u X509_STORE_CTX_get0_parent_ctx
-u X509_STORE_CTX_get0_policy_tree
-u X509_STORE_CTX_get_chain
-u X509_STORE_CTX_get_current_cert
-u X509_STORE_CTX_get_error
-u X509_STORE_CTX_get_error_depth
-u X509_STORE_CTX_get_ex_data
-u X509_STORE_CTX_get_explicit_policy
-u X509_STORE_CTX_new
-u X509_STORE_CTX_set0_crls
-u X509_STORE_CTX_set_cert
-u X509_STORE_CTX_set_chain
-u X509_STORE_CTX_set_depth
-u X509_STORE_CTX_set_error
-u X509_STORE_CTX_set_ex_data
-u X509_STORE_CTX_set_flags
-u X509_STORE_CTX_set_verify_cb
-u X509_STORE_set1_param
-u X509_STORE_set_flags
-u X509_STORE_set_purpose
-u X509_STORE_set_trust
-u X509_STORE_set_verify_cb
-u X509_TRUST_add
-u X509_TRUST_get0_name
-u X509_TRUST_get_flags
-u X509_TRUST_get_trust
-u X509_VERIFY_PARAM_get_depth
-u X509_VERIFY_PARAM_get_flags
-u X509_dup
-u X509_find_by_subject
-u X509_get_ex_data
-u X509_get_ext_by_critical
-u X509_issuer_name_hash
-u X509_policy_node_get0_parent
-u X509_print
-u X509_set_ex_data
-u X509_subject_name_hash
-u X509_subject_name_hash_old
-u X509_supported_extension
-u X509_time_adj
-u X509at_delete_attr
-u X509at_get_attr_by_OBJ
-u X509v3_delete_ext
-u X509v3_get_ext_by_OBJ
-u _ZN23TakionCaptureConnectionC2ERKSsthjS1_
-u _ZN2GK6takion5proto13TakionMessageC2ERKS2_
-u _ZN2GK6takion5proto13TakionMessageC2Ev
-u _ZN2GK6takion5proto8senkusha10MtuCommandC2Ev
-u _ZN2GK6takion5proto8senkusha11EchoCommand10SharedCtorEv
-u _ZN2GK6takion5proto8senkusha11EchoCommandC2Ev
-u _ZN2GK6takion5proto8senkusha15SenkushaPayloadC2Ev
-u _ZN2GK6takion5proto8senkusha15SenkushaPayloadD2Ev
-u _ZN2GK6takion5proto8senkusha16BandwidthCommandC2Ev
-u _ZN2GK6takion5proto8senkusha16ClientMtuCommandC2Ev
-u _ZN6google8protobuf10SimpleItoaEm
-u _ZN6google8protobuf10TextFormat18PrintUnknownFieldsERKNS0_15UnknownFieldSetEPNS0_2io20ZeroCopyOutputStreamE
-u _ZN6google8protobuf10TextFormat26PrintUnknownFieldsToStringERKNS0_15UnknownFieldSetEPSs
-u _ZN6google8protobuf10TextFormat5PrintERKNS0_7MessageEPNS0_2io20ZeroCopyOutputStreamE
-u _ZN6google8protobuf10TextFormat7PrinterC1Ev
-u _ZN6google8protobuf12FieldOptionsD2Ev
-u _ZN6google8protobuf14DescriptorPool14ErrorCollectorD0Ev
-u _ZN6google8protobuf14DescriptorPool23internal_generated_poolEv
-u _ZN6google8protobuf14DescriptorPool31InternalDontEnforceDependenciesEv
-u _ZN6google8protobuf14DescriptorPool6TablesC2Ev
-u _ZN6google8protobuf14DescriptorPool6TablesD2Ev
-u _ZN6google8protobuf14DynamicMessageC2EPKNS1_8TypeInfoE
-u _ZN6google8protobuf14DynamicMessageD2Ev
-u _ZN6google8protobuf14SourceCodeInfo8CopyFromERKS1_
-u _ZN6google8protobuf15DescriptorProto8CopyFromERKS1_
-u _ZN6google8protobuf15DescriptorProtoC2ERKS1_
-u _ZN6google8protobuf15DescriptorProtoC2Ev
-u _ZN6google8protobuf15DescriptorProtoD2Ev
-u _ZN6google8protobuf15UnknownFieldSetC2Ev
-u _ZN6google8protobuf17DescriptorBuilderD2Ev
-u _ZN6google8protobuf17FileDescriptorSet8CopyFromERKS1_
-u _ZN6google8protobuf19EnumDescriptorProto8CopyFromERKS1_
-u _ZN6google8protobuf19EnumDescriptorProtoD2Ev
-u _ZN6google8protobuf19FileDescriptorProtoC2ERKS1_
-u _ZN6google8protobuf19FileDescriptorProtoC2Ev
-u _ZN6google8protobuf19FileDescriptorProtoD2Ev
-u _ZN6google8protobuf19UninterpretedOption8CopyFromERKS1_
-u _ZN6google8protobuf20FieldDescriptorProto8CopyFromERKS1_
-u _ZN6google8protobuf20FieldDescriptorProtoD2Ev
-u _ZN6google8protobuf20FileDescriptorTablesC2Ev
-u _ZN6google8protobuf21DynamicMessageFactoryC2EPKNS0_14DescriptorPoolE
-u _ZN6google8protobuf21DynamicMessageFactoryC2Ev
-u _ZN6google8protobuf21DynamicMessageFactoryD2Ev
-u _ZN6google8protobuf21MethodDescriptorProto8CopyFromERKS1_
-u _ZN6google8protobuf21MethodDescriptorProtoD2Ev
-u _ZN6google8protobuf21UnescapeCEscapeStringERKSsPSs
-u _ZN6google8protobuf22ServiceDescriptorProto8CopyFromERKS1_
-u _ZN6google8protobuf22ServiceDescriptorProtoD2Ev
-u _ZN6google8protobuf23SourceCodeInfo_Location8CopyFromERKS1_
-u _ZN6google8protobuf24EnumValueDescriptorProto8CopyFromERKS1_
-u _ZN6google8protobuf24MergedDescriptorDatabaseC2ERKSt6vectorIPNS0_18DescriptorDatabaseESaIS4_EE
-u _ZN6google8protobuf24SimpleDescriptorDatabaseC2Ev
-u _ZN6google8protobuf24UnescapeCEscapeSequencesEPKcPc
-u _ZN6google8protobuf25EncodedDescriptorDatabaseC2Ev
-u _ZN6google8protobuf28UninterpretedOption_NamePart8CopyFromERKS1_
-u _ZN6google8protobuf2io15FileInputStream22CopyingFileInputStreamD2Ev
-u _ZN6google8protobuf2io16ArrayInputStreamD2Ev
-u _ZN6google8protobuf2io16FileOutputStream23CopyingFileOutputStreamD2Ev
-u _ZN6google8protobuf2io16FileOutputStream5FlushEv
-u _ZN6google8protobuf2io17CodedOutputStreamC2EPNS1_20ZeroCopyOutputStreamE
-u _ZN6google8protobuf2io18IstreamInputStream25CopyingIstreamInputStreamD2Ev
-u _ZN6google8protobuf2io18StringOutputStreamC2EPSs
-u _ZN6google8protobuf2io19OstreamOutputStream26CopyingOstreamOutputStreamD2Ev
-u _ZN6google8protobuf2io19OstreamOutputStreamC2EPSoi
-u _ZN6google8protobuf2io24ConcatenatingInputStreamD2Ev
-u _ZN6google8protobuf2io9TokenizerC2EPNS1_19ZeroCopyInputStreamEPNS1_14ErrorCollectorE
-u _ZN6google8protobuf30DescriptorProto_ExtensionRangeC2ERKS1_
-u _ZN6google8protobuf34_GLOBAL__N__10_message_cc_f62f815c23GeneratedMessageFactory9singletonEv
-u _ZN6google8protobuf34_GLOBAL__N__10_message_cc_f62f815c23GeneratedMessageFactoryC2Ev
-u _ZN6google8protobuf7Message16ParseFromIstreamEPSi
-u _ZN6google8protobuf7Message23ParseFromFileDescriptorEi
-u _ZN6google8protobuf7Message23ParsePartialFromIstreamEPSi
-u _ZN6google8protobuf7Message30ParsePartialFromFileDescriptorEi
-u _ZN6google8protobuf8internal10LogMessageD2Ev
-u _ZN6google8protobuf8internal13VersionStringEi
-u _ZN6google8protobuf8internal26GeneratedMessageReflectionD2Ev
-u _ZN6google8protobuf8internal3NaNEv
-u _ZN6google8protobuf8internal8InfinityEv
-u _ZN6google8protobuf9DoNothingEv
-u _ZN8AutoLockC2EP15CriticalSection
-u _ZN8AutoLockD2Ev
-u _ZN9PerfStatsD1Ev
-u _ZNK6google8protobuf10TextFormat7Printer13PrintToStringERKNS0_7MessageEPSs
-u _ZNK6google8protobuf10TextFormat7Printer26PrintUnknownFieldsToStringERKNS0_15UnknownFieldSetEPSs
-u _ZNK6google8protobuf11MessageLite16SerializeToArrayEPvi
-u _ZNK6google8protobuf11MessageLite22SerializeToCodedStreamEPNS0_2io17CodedOutputStreamE
-u _ZNK6google8protobuf14EnumDescriptor11DebugStringEv
-u _ZNK6google8protobuf16MethodDescriptor11DebugStringEv
-u _ZNK6google8protobuf19EnumValueDescriptor11DebugStringEv
-u _ZNK6google8protobuf7Message25SerializeToFileDescriptorEi
-u _ZNK6google8protobuf7Message32SerializePartialToFileDescriptorEi
-u _ZNKSt6vectorIiSaIiEE7_InsideEPKi
-u _ZNSaIcE10deallocateEPcj
-u _ZNSaIiE9constructEPiRKi
-u _ZNSaIiE9constructIiiEEvPT_RT0_
-u _ZNSt20back_insert_iteratorISt6vectorISsSaISsEEEaSERKSs
-u _ZNSt5_TreeISt12_Tmap_traitsISsSsSt4lessISsESaISt4pairIKSsSsEELb0EEE15_Buynode_if_nilIS5_EEPSt10_Tree_nodeIS5_PvESt4_NilRKT_
-u _ZNSt6vectorIfSaIfEED1Ev
-u _ZSt12_Uninit_moveIiiiEPT0_PT_S3_S1_RSaIS0_EPT1_St24_Scalar_ptr_iterator_tag
-u _ZSt14_Destroy_rangeISaIiEEvNT_7pointerES2_RS1_
-u d2i_ACCESS_DESCRIPTION
-u d2i_AutoPrivateKey
-u d2i_CMS_bio
-u d2i_DSAPublicKey
-u d2i_DSA_PUBKEY
-u d2i_EC_PUBKEY
-u d2i_PKCS12
-u d2i_PKCS12_bio
-u d2i_RSA_PUBKEY
-u d2i_X509_ALGORS
-u d2i_X509_EXTENSION
-u d2i_X509_NAME_ENTRY
-u ec_enc_done
-u i2d_ACCESS_DESCRIPTION
-u i2d_ASN1_BOOLEAN
-u i2d_ASN1_OBJECT
-u i2d_CMS_bio
-u i2d_CMS_bio_stream
-u i2d_DSA_SIG
-u i2d_PBEPARAM
-u i2d_PKCS12
-u i2d_PKCS12_bio
-u i2d_PKCS7_NDEF
-u i2d_PKCS8PrivateKeyInfo_fp
-u i2d_PKCS8_PRIV_KEY_INFO
-u i2d_RSA_PSS_PARAMS
-u i2d_X509_EXTENSION
-u opus_decoder_get_size
-u pem_check_suffix
-u s2i_ASN1_OCTET_STRING
-u sctp_show_key
-u silk_encode_signs
-u silk_shell_encoder
-u userspace_accept
-u userspace_connect
-u userspace_getsockopt
-u userspace_shutdown
-u ASN1_BMPSTRING_free
-u ASN1_BMPSTRING_new
-u ASN1_ENUMERATED_new
-u ASN1_GENERALIZEDTIME_free
-u ASN1_GENERALIZEDTIME_set
-u ASN1_GENERALSTRING_free
-u ASN1_GENERALSTRING_new
-u ASN1_IA5STRING_free
-u ASN1_IA5STRING_new
-u ASN1_NULL_free
-u ASN1_PRINTABLESTRING_free
-u ASN1_PRINTABLESTRING_new
-u ASN1_PRINTABLE_free
-u ASN1_PRINTABLE_new
-u ASN1_T61STRING_free
-u ASN1_T61STRING_new
-u ASN1_TIME_new
-u ASN1_TIME_set_string
-u ASN1_TYPE_get_int_octetstring
-u ASN1_UNIVERSALSTRING_free
-u ASN1_UNIVERSALSTRING_new
-u ASN1_UNIVERSALSTRING_to_string
-u ASN1_UTCTIME_cmp_time_t
-u ASN1_UTCTIME_free
-u ASN1_UTCTIME_new
-u ASN1_VISIBLESTRING_free
-u ASN1_VISIBLESTRING_new
-u ASN1_check_infinite_end
-u ASN1_const_check_infinite_end
-u ASN1_template_d2i
-u BASIC_CONSTRAINTS_new
-u BIO_dump
-u BIO_dump_fp
-u BIO_number_written
-u BN_options
-u CERTIFICATEPOLICIES_free
-u CERTIFICATEPOLICIES_new
-u CMAC_resume
-u CMS_signed_delete_attr
-u CMS_signed_get_attr_by_OBJ
-u CMS_unsigned_delete_attr
-u CMS_unsigned_get_attr_by_OBJ
-u CRL_DIST_POINTS_new
-u CRYPTO_THREADID_get_callback
-u CRYPTO_get_dynlock_value
-u CRYPTO_set_add_lock_callback
-u DH_set_default_method
-u DIRECTORYSTRING_free
-u DIRECTORYSTRING_new
-u DISPLAYTEXT_free
-u DISPLAYTEXT_new
-u DIST_POINT_NAME_new
-u DIST_POINT_new
-u DSA_dup_DH
-u DSA_set_default_method
-u DSO_global_lookup
-u DSO_set_default_method
-u ECDH_set_default_method
-u ECDSA_set_default_method
-u ECPARAMETERS_free
-u ECPARAMETERS_new
-u ECPKPARAMETERS_free
-u ECPKPARAMETERS_new
-u EC_GFp_simple_method
-u EC_POINT_hex2point
-u EC_PRIVATEKEY_free
-u EC_PRIVATEKEY_new
-u EC_get_builtin_curves
-u EDIPARTYNAME_free
-u EVP_CIPHER_CTX_test_flags
-u EVP_CIPHER_block_size
-u EVP_CIPHER_do_all
-u EVP_CIPHER_do_all_sorted
-u EVP_CIPHER_flags
-u EVP_MD_do_all
-u EVP_MD_do_all_sorted
-u EVP_MD_flags
-u EVP_PKEY_CTX_get0_peerkey
-u EVP_PKEY_CTX_get_operation
-u EVP_PKEY_add1_attr_by_txt
-u EVP_PKEY_delete_attr
-u EVP_PKEY_get_attr_by_OBJ
-u EVP_aes_128_cbc
-u EVP_aes_128_ccm
-u EVP_aes_128_cfb1
-u EVP_aes_128_cfb128
-u EVP_aes_128_cfb8
-u EVP_aes_128_ctr
-u EVP_aes_128_ecb
-u EVP_aes_128_ofb
-u EVP_aes_128_xts
-u EVP_aes_192_cbc
-u EVP_aes_192_ccm
-u EVP_aes_192_cfb1
-u EVP_aes_192_cfb128
-u EVP_aes_192_cfb8
-u EVP_aes_192_ctr
-u EVP_aes_192_ecb
-u EVP_aes_192_gcm
-u EVP_aes_192_ofb
-u EVP_aes_256_cbc
-u EVP_aes_256_ccm
-u EVP_aes_256_cfb1
-u EVP_aes_256_cfb128
-u EVP_aes_256_cfb8
-u EVP_aes_256_ctr
-u EVP_aes_256_ecb
-u EVP_aes_256_gcm
-u EVP_aes_256_ofb
-u EVP_aes_256_xts
-u EVP_sha224
-u EVP_sha384
-u EVP_sha512
-u EXTENDED_KEY_USAGE_new
-u GENERAL_NAME_get0_otherName
-u GENERAL_SUBTREE_free
-u GENERAL_SUBTREE_new
-u ISSUING_DIST_POINT_new
-u NAME_CONSTRAINTS_new
-u NETSCAPE_SPKI_verify
-u NOTICEREF_free
-u NOTICEREF_new
-u OTHERNAME_free
-u PBE2PARAM_new
-u PBKDF2PARAM_new
-u PKCS12_PBE_add
-u PKCS12_SAFEBAG_free
-u PKCS12_certbag2x509crl
-u PKCS12_unpack_authsafes
-u PKCS7_DIGEST_free
-u PKCS7_ENCRYPT_free
-u PKCS7_ENC_CONTENT_free
-u PKCS7_ENC_CONTENT_new
-u PKCS7_ENVELOPE_free
-u PKCS7_ISSUER_AND_SERIAL_digest
-u PKCS7_ISSUER_AND_SERIAL_free
-u PKCS7_ISSUER_AND_SERIAL_new
-u PKCS7_SIGNER_INFO_free
-u PKCS7_SIGNER_INFO_new
-u PKCS7_SIGN_ENVELOPE_free
-u PKCS7_add_attribute
-u PKEY_USAGE_PERIOD_free
-u PKEY_USAGE_PERIOD_new
-u POLICYINFO_new
-u POLICYQUALINFO_new
-u POLICY_CONSTRAINTS_new
-u POLICY_MAPPING_new
-u PROXY_POLICY_free
-u PROXY_POLICY_new
-u RSAPrivateKey_dup
-u RSAPublicKey_dup
-u RSA_blinding_on
-u RSA_memory_lock
-u RSA_padding_add_PKCS1_PSS
-u SMIME_read_CMS
-u SXNETID_free
-u SXNETID_new
-u SXNET_free
-u SXNET_new
-u USERNOTICE_free
-u USERNOTICE_new
-u X509_CERT_PAIR_free
-u X509_CERT_PAIR_new
-u X509_CINF_free
-u X509_CINF_new
-u X509_CRL_INFO_free
-u X509_CRL_INFO_new
-u X509_CRL_delete_ext
-u X509_CRL_get_ext_by_OBJ
-u X509_CRL_new
-u X509_NAME_digest
-u X509_PUBKEY_free
-u X509_PUBKEY_new
-u X509_REQ_INFO_free
-u X509_REQ_INFO_new
-u X509_REQ_add1_attr_by_txt
-u X509_REQ_delete_attr
-u X509_REQ_digest
-u X509_REQ_get_attr_by_OBJ
-u X509_REQ_verify
-u X509_REVOKED_delete_ext
-u X509_REVOKED_free
-u X509_REVOKED_get_ext_by_OBJ
-u X509_REVOKED_new
-u X509_delete_ext
-u X509_email_free
-u X509_get_ext_by_OBJ
-u X509_new
-u X9_62_CHARACTERISTIC_TWO_free
-u X9_62_CHARACTERISTIC_TWO_new
-u X9_62_PENTANOMIAL_free
-u X9_62_PENTANOMIAL_new
-u _ZN2GK6takion5proto10BigPayload16default_instanceEv
-u _ZN2GK6takion5proto10BigPayload21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto10BigPayloadC1ERKS2_
-u _ZN2GK6takion5proto10BigPayloadC2ERKS2_
-u _ZN2GK6takion5proto10LogMessage21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto10LogMessageC1ERKS2_
-u _ZN2GK6takion5proto10LogMessageC2ERKS2_
-u _ZN2GK6takion5proto10LogPayload16default_instanceEv
-u _ZN2GK6takion5proto10LogPayload21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto10LogPayloadC1ERKS2_
-u _ZN2GK6takion5proto10LogPayloadC2ERKS2_
-u _ZN2GK6takion5proto11BangPayload16default_instanceEv
-u _ZN2GK6takion5proto11BangPayloadC1ERKS2_
-u _ZN2GK6takion5proto11BangPayloadC2ERKS2_
-u _ZN2GK6takion5proto11DebugOption16default_instanceEv
-u _ZN2GK6takion5proto11DebugOptionC1ERKS2_
-u _ZN2GK6takion5proto11DebugOptionC2ERKS2_
-u _ZN2GK6takion5proto11InfoPayload16default_instanceEv
-u _ZN2GK6takion5proto11InfoPayload21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto11InfoPayloadC1ERKS2_
-u _ZN2GK6takion5proto11InfoPayloadC2ERKS2_
-u _ZN2GK6takion5proto12ClientMetric21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto12ClientMetricC1ERKS2_
-u _ZN2GK6takion5proto12ClientMetricC2ERKS2_
-u _ZN2GK6takion5proto12TimerPayload16default_instanceEv
-u _ZN2GK6takion5proto12TimerPayload21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto13CursorPayload16default_instanceEv
-u _ZN2GK6takion5proto13CursorPayload21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto13CursorPayloadC1ERKS2_
-u _ZN2GK6takion5proto13CursorPayloadC2ERKS2_
-u _ZN2GK6takion5proto14BitratePayload16default_instanceEv
-u _ZN2GK6takion5proto14BitratePayload21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto14OverlayPayload16default_instanceEv
-u _ZN2GK6takion5proto14OverlayPayload21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto14OverlayPayloadC1ERKS2_
-u _ZN2GK6takion5proto14OverlayPayloadC2ERKS2_
-u _ZN2GK6takion5proto16FpsChangePayload16default_instanceEv
-u _ZN2GK6takion5proto16FpsChangePayload21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto16FpsChangePayloadC1ERKS2_
-u _ZN2GK6takion5proto16FpsChangePayloadC2ERKS2_
-u _ZN2GK6takion5proto17ClientInfoPayload16default_instanceEv
-u _ZN2GK6takion5proto17ClientInfoPayload21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto17ClientInfoPayloadC1ERKS2_
-u _ZN2GK6takion5proto17ClientInfoPayloadC2ERKS2_
-u _ZN2GK6takion5proto17DisconnectPayload16default_instanceEv
-u _ZN2GK6takion5proto17DisconnectPayloadC1ERKS2_
-u _ZN2GK6takion5proto17DisconnectPayloadC2ERKS2_
-u _ZN2GK6takion5proto17PacketLossPayload16default_instanceEv
-u _ZN2GK6takion5proto17PacketLossPayload21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto17ResolutionPayload21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto17ResolutionPayloadC1ERKS2_
-u _ZN2GK6takion5proto17ResolutionPayloadC2ERKS2_
-u _ZN2GK6takion5proto17StreamInfoPayload16default_instanceEv
-u _ZN2GK6takion5proto17StreamInfoPayload21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto17StreamInfoPayloadC1ERKS2_
-u _ZN2GK6takion5proto17StreamInfoPayloadC2ERKS2_
-u _ZN2GK6takion5proto17XmbCommandPayload16default_instanceEv
-u _ZN2GK6takion5proto17XmbCommandPayload21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto17XmbCommandPayloadC1ERKS2_
-u _ZN2GK6takion5proto17XmbCommandPayloadC2ERKS2_
-u _ZN2GK6takion5proto19AudioCapturePayload16default_instanceEv
-u _ZN2GK6takion5proto19AudioCapturePayload21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto19AudioCapturePayloadC1ERKS2_
-u _ZN2GK6takion5proto19AudioCapturePayloadC2ERKS2_
-u _ZN2GK6takion5proto19ClientMetricPayload16default_instanceEv
-u _ZN2GK6takion5proto19ClientMetricPayload21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto19ClientMetricPayloadC1ERKS2_
-u _ZN2GK6takion5proto19ClientMetricPayloadC2ERKS2_
-u _ZN2GK6takion5proto19CorruptFramePayload16default_instanceEv
-u _ZN2GK6takion5proto19CorruptFramePayload21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto19PlayTimeLeftPayload16default_instanceEv
-u _ZN2GK6takion5proto19PlayTimeLeftPayload21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto19PlayTimeLeftPayloadC1ERKS2_
-u _ZN2GK6takion5proto19PlayTimeLeftPayloadC2ERKS2_
-u _ZN2GK6takion5proto19VideoCapturePayload16default_instanceEv
-u _ZN2GK6takion5proto19VideoCapturePayload21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto20HeaderRequestPayload16default_instanceEv
-u _ZN2GK6takion5proto20HeaderRequestPayload21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto20HeaderRequestPayloadC1ERKS2_
-u _ZN2GK6takion5proto20HeaderRequestPayloadC2ERKS2_
-u _ZN2GK6takion5proto20ServerMessagePayload16default_instanceEv
-u _ZN2GK6takion5proto20ServerMessagePayload21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto20ServerMessagePayloadC1ERKS2_
-u _ZN2GK6takion5proto20ServerMessagePayloadC2ERKS2_
-u _ZN2GK6takion5proto24ConnectionQualityPayload16default_instanceEv
-u _ZN2GK6takion5proto24ConnectionQualityPayload21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto24ConnectionQualityPayloadC1ERKS2_
-u _ZN2GK6takion5proto24ConnectionQualityPayloadC2ERKS2_
-u _ZN2GK6takion5proto27ControllerConnectionPayload16default_instanceEv
-u _ZN2GK6takion5proto27ControllerConnectionPayload21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto27ControllerConnectionPayloadC1ERKS2_
-u _ZN2GK6takion5proto27ControllerConnectionPayloadC2ERKS2_
-u _ZN2GK6takion5proto27DebugOption_Type_descriptorEv
-u _ZN2GK6takion5proto30LogMessage_LogLevel_descriptorEv
-u _ZN2GK6takion5proto32ClientMetric_Category_descriptorEv
-u _ZN2GK6takion5proto36TakionMessage_PayloadType_descriptorEv
-u _ZN2GK6takion5proto37OverlayPayload_LogLocation_descriptorEv
-u _ZN2GK6takion5proto39XmbCommandPayload_XmbCommand_descriptorEv
-u _ZN2GK6takion5proto42HeaderRequestPayload_HeaderType_descriptorEv
-u _ZN2GK6takion5proto53ControllerConnectionPayload_ControllerType_descriptorEv
-u _ZN2GK6takion5proto8senkusha10MtuCommand16default_instanceEv
-u _ZN2GK6takion5proto8senkusha10MtuCommand21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto8senkusha10MtuCommandC1ERKS3_
-u _ZN2GK6takion5proto8senkusha10MtuCommandC2ERKS3_
-u _ZN2GK6takion5proto8senkusha11EchoCommand16default_instanceEv
-u _ZN2GK6takion5proto8senkusha11EchoCommand21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto8senkusha11EchoCommandC1ERKS3_
-u _ZN2GK6takion5proto8senkusha11EchoCommandC2ERKS3_
-u _ZN2GK6takion5proto8senkusha15SenkushaPayload10descriptorEv
-u _ZN2GK6takion5proto8senkusha15SenkushaPayloadC1ERKS3_
-u _ZN2GK6takion5proto8senkusha15SenkushaPayloadC2ERKS3_
-u _ZN2GK6takion5proto8senkusha16BandwidthCommand16default_instanceEv
-u _ZN2GK6takion5proto8senkusha16BandwidthCommand21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto8senkusha16BandwidthCommandC1ERKS3_
-u _ZN2GK6takion5proto8senkusha16BandwidthCommandC2ERKS3_
-u _ZN2GK6takion5proto8senkusha16ClientMtuCommand16default_instanceEv
-u _ZN2GK6takion5proto8senkusha16ClientMtuCommand21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto8senkusha16ClientMtuCommandC1ERKS3_
-u _ZN2GK6takion5proto8senkusha16ClientMtuCommandC2ERKS3_
-u _ZN2GK6takion5proto9EventCode21InitAsDefaultInstanceEv
-u _ZN2GK6takion5proto9EventCodeC1ERKS2_
-u _ZN2GK6takion5proto9EventCodeC2ERKS2_
-u _ZN6google8protobuf10TextFormat6ParserD2Ev
-u _ZN6google8protobuf11EnumOptions10SharedCtorEv
-u _ZN6google8protobuf11EnumOptions10SharedDtorEv
-u _ZN6google8protobuf11EnumOptions10descriptorEv
-u _ZN6google8protobuf11EnumOptions21InitAsDefaultInstanceEv
-u _ZN6google8protobuf11EnumOptions4SwapEPS1_
-u _ZN6google8protobuf11EnumOptionsC1ERKS1_
-u _ZN6google8protobuf11EnumOptionsC2ERKS1_
-u _ZN6google8protobuf11EnumOptionsC2Ev
-u _ZN6google8protobuf11EnumOptionsD2Ev
-u _ZN6google8protobuf11FileOptions10descriptorEv
-u _ZN6google8protobuf11FileOptions21InitAsDefaultInstanceEv
-u _ZN6google8protobuf11FileOptionsC1ERKS1_
-u _ZN6google8protobuf11FileOptionsC2ERKS1_
-u _ZN6google8protobuf12FieldOptions10descriptorEv
-u _ZN6google8protobuf12FieldOptions21InitAsDefaultInstanceEv
-u _ZN6google8protobuf12FieldOptionsC1ERKS1_
-u _ZN6google8protobuf12FieldOptionsC2ERKS1_
-u _ZN6google8protobuf13MethodOptions10SharedCtorEv
-u _ZN6google8protobuf13MethodOptions10SharedDtorEv
-u _ZN6google8protobuf13MethodOptions10descriptorEv
-u _ZN6google8protobuf13MethodOptions21InitAsDefaultInstanceEv
-u _ZN6google8protobuf13MethodOptions4SwapEPS1_
-u _ZN6google8protobuf13MethodOptionsC1ERKS1_
-u _ZN6google8protobuf13MethodOptionsC2ERKS1_
-u _ZN6google8protobuf13MethodOptionsC2Ev
-u _ZN6google8protobuf13MethodOptionsD2Ev
-u _ZN6google8protobuf14DescriptorPool14ErrorCollectorD1Ev
-u _ZN6google8protobuf14DescriptorPool14ErrorCollectorD2Ev
-u _ZN6google8protobuf14DescriptorPoolC1EPKS1_
-u _ZN6google8protobuf14DescriptorPoolC1EPNS0_18DescriptorDatabaseEPNS1_14ErrorCollectorE
-u _ZN6google8protobuf14DescriptorPoolC1Ev
-u _ZN6google8protobuf14DescriptorPoolC2EPKS1_
-u _ZN6google8protobuf14DescriptorPoolC2EPNS0_18DescriptorDatabaseEPNS1_14ErrorCollectorE
-u _ZN6google8protobuf14DescriptorPoolC2Ev
-u _ZN6google8protobuf14DescriptorPoolD1Ev
-u _ZN6google8protobuf14DescriptorPoolD2Ev
-u _ZN6google8protobuf14MessageOptions10SharedDtorEv
-u _ZN6google8protobuf14MessageOptions10descriptorEv
-u _ZN6google8protobuf14MessageOptions21InitAsDefaultInstanceEv
-u _ZN6google8protobuf14MessageOptionsC1ERKS1_
-u _ZN6google8protobuf14MessageOptionsC2ERKS1_
-u _ZN6google8protobuf14MessageOptionsD2Ev
-u _ZN6google8protobuf14ServiceOptions10SharedCtorEv
-u _ZN6google8protobuf14ServiceOptions10SharedDtorEv
-u _ZN6google8protobuf14ServiceOptions10descriptorEv
-u _ZN6google8protobuf14ServiceOptions21InitAsDefaultInstanceEv
-u _ZN6google8protobuf14ServiceOptions4SwapEPS1_
-u _ZN6google8protobuf14ServiceOptionsC1ERKS1_
-u _ZN6google8protobuf14ServiceOptionsC2ERKS1_
-u _ZN6google8protobuf14ServiceOptionsC2Ev
-u _ZN6google8protobuf14ServiceOptionsD2Ev
-u _ZN6google8protobuf14SourceCodeInfo10SharedCtorEv
-u _ZN6google8protobuf14SourceCodeInfo10SharedDtorEv
-u _ZN6google8protobuf14SourceCodeInfo10descriptorEv
-u _ZN6google8protobuf14SourceCodeInfo16default_instanceEv
-u _ZN6google8protobuf14SourceCodeInfo21InitAsDefaultInstanceEv
-u _ZN6google8protobuf14SourceCodeInfo4SwapEPS1_
-u _ZN6google8protobuf14SourceCodeInfoC1ERKS1_
-u _ZN6google8protobuf14SourceCodeInfoC1Ev
-u _ZN6google8protobuf14SourceCodeInfoC2ERKS1_
-u _ZN6google8protobuf14SourceCodeInfoC2Ev
-u _ZN6google8protobuf14SourceCodeInfoD2Ev
-u _ZN6google8protobuf15DescriptorProto10descriptorEv
-u _ZN6google8protobuf15DescriptorProto16default_instanceEv
-u _ZN6google8protobuf16EnumValueOptions10SharedCtorEv
-u _ZN6google8protobuf16EnumValueOptions10SharedDtorEv
-u _ZN6google8protobuf16EnumValueOptions10descriptorEv
-u _ZN6google8protobuf16EnumValueOptions21InitAsDefaultInstanceEv
-u _ZN6google8protobuf16EnumValueOptions4SwapEPS1_
-u _ZN6google8protobuf16EnumValueOptionsC1ERKS1_
-u _ZN6google8protobuf16EnumValueOptionsC2ERKS1_
-u _ZN6google8protobuf16EnumValueOptionsC2Ev
-u _ZN6google8protobuf16EnumValueOptionsD2Ev
-u _ZN6google8protobuf17DescriptorBuilder17OptionInterpreterC1EPS1_
-u _ZN6google8protobuf17DescriptorBuilder17OptionInterpreterC2EPS1_
-u _ZN6google8protobuf17DescriptorBuilder17OptionInterpreterD1Ev
-u _ZN6google8protobuf17DescriptorBuilder17OptionInterpreterD2Ev
-u _ZN6google8protobuf17DescriptorBuilder19ValidateEnumOptionsEPNS0_14EnumDescriptorERKNS0_19EnumDescriptorProtoE
-u _ZN6google8protobuf17DescriptorBuilder21ValidateMethodOptionsEPNS0_16MethodDescriptorERKNS0_21MethodDescriptorProtoE
-u _ZN6google8protobuf17DescriptorBuilder24ValidateEnumValueOptionsEPNS0_19EnumValueDescriptorERKNS0_24EnumValueDescriptorProtoE
-u _ZN6google8protobuf17DescriptorBuilderC1EPKNS0_14DescriptorPoolEPNS2_6TablesEPNS2_14ErrorCollectorE
-u _ZN6google8protobuf17DescriptorBuilderC2EPKNS0_14DescriptorPoolEPNS2_6TablesEPNS2_14ErrorCollectorE
-u _ZN6google8protobuf17FileDescriptorSet10SharedCtorEv
-u _ZN6google8protobuf17FileDescriptorSet10SharedDtorEv
-u _ZN6google8protobuf17FileDescriptorSet10descriptorEv
-u _ZN6google8protobuf17FileDescriptorSet16default_instanceEv
-u _ZN6google8protobuf17FileDescriptorSet21InitAsDefaultInstanceEv
-u _ZN6google8protobuf17FileDescriptorSet4SwapEPS1_
-u _ZN6google8protobuf17FileDescriptorSetC1ERKS1_
-u _ZN6google8protobuf17FileDescriptorSetC1Ev
-u _ZN6google8protobuf17FileDescriptorSetC2ERKS1_
-u _ZN6google8protobuf17FileDescriptorSetC2Ev
-u _ZN6google8protobuf17FileDescriptorSetD2Ev
-u _ZN6google8protobuf18DescriptorDatabaseD2Ev
-u _ZN6google8protobuf19EnumDescriptorProto10SharedCtorEv
-u _ZN6google8protobuf19EnumDescriptorProto10SharedDtorEv
-u _ZN6google8protobuf19EnumDescriptorProto10descriptorEv
-u _ZN6google8protobuf19EnumDescriptorProto16default_instanceEv
-u _ZN6google8protobuf19EnumDescriptorProto21InitAsDefaultInstanceEv
-u _ZN6google8protobuf19EnumDescriptorProto4SwapEPS1_
-u _ZN6google8protobuf19EnumDescriptorProtoC1ERKS1_
-u _ZN6google8protobuf19EnumDescriptorProtoC2ERKS1_
-u _ZN6google8protobuf19EnumDescriptorProtoC2Ev
-u _ZN6google8protobuf19FileDescriptorProto10descriptorEv
-u _ZN6google8protobuf19FileDescriptorProto16default_instanceEv
-u _ZN6google8protobuf19UninterpretedOption10descriptorEv
-u _ZN6google8protobuf19UninterpretedOption16default_instanceEv
-u _ZN6google8protobuf19UninterpretedOption21InitAsDefaultInstanceEv
-u _ZN6google8protobuf19UninterpretedOptionC1ERKS1_
-u _ZN6google8protobuf19UninterpretedOptionC1Ev
-u _ZN6google8protobuf19UninterpretedOptionC2ERKS1_
-u _ZN6google8protobuf19UninterpretedOptionC2Ev
-u _ZN6google8protobuf20FieldDescriptorProto10descriptorEv
-u _ZN6google8protobuf20FieldDescriptorProto16default_instanceEv
-u _ZN6google8protobuf20FieldDescriptorProtoC1ERKS1_
-u _ZN6google8protobuf20FieldDescriptorProtoC2ERKS1_
-u _ZN6google8protobuf21MethodDescriptorProto10descriptorEv
-u _ZN6google8protobuf21MethodDescriptorProto16default_instanceEv
-u _ZN6google8protobuf21MethodDescriptorProtoC1ERKS1_
-u _ZN6google8protobuf21MethodDescriptorProtoC2ERKS1_
-u _ZN6google8protobuf22DescriptorPoolDatabaseC1ERKNS0_14DescriptorPoolE
-u _ZN6google8protobuf22DescriptorPoolDatabaseC2ERKNS0_14DescriptorPoolE
-u _ZN6google8protobuf22DescriptorPoolDatabaseD2Ev
-u _ZN6google8protobuf22ServiceDescriptorProto10SharedCtorEv
-u _ZN6google8protobuf22ServiceDescriptorProto10SharedDtorEv
-u _ZN6google8protobuf22ServiceDescriptorProto10descriptorEv
-u _ZN6google8protobuf22ServiceDescriptorProto16default_instanceEv
-u _ZN6google8protobuf22ServiceDescriptorProto21InitAsDefaultInstanceEv
-u _ZN6google8protobuf22ServiceDescriptorProto4SwapEPS1_
-u _ZN6google8protobuf22ServiceDescriptorProtoC1ERKS1_
-u _ZN6google8protobuf22ServiceDescriptorProtoC2ERKS1_
-u _ZN6google8protobuf22ServiceDescriptorProtoC2Ev
-u _ZN6google8protobuf23SourceCodeInfo_Location10SharedDtorEv
-u _ZN6google8protobuf23SourceCodeInfo_Location10descriptorEv
-u _ZN6google8protobuf23SourceCodeInfo_Location16default_instanceEv
-u _ZN6google8protobuf23SourceCodeInfo_Location21InitAsDefaultInstanceEv
-u _ZN6google8protobuf23SourceCodeInfo_LocationC1ERKS1_
-u _ZN6google8protobuf23SourceCodeInfo_LocationC1Ev
-u _ZN6google8protobuf23SourceCodeInfo_LocationC2ERKS1_
-u _ZN6google8protobuf23SourceCodeInfo_LocationC2Ev
-u _ZN6google8protobuf24EnumValueDescriptorProto10descriptorEv
-u _ZN6google8protobuf24EnumValueDescriptorProto16default_instanceEv
-u _ZN6google8protobuf24EnumValueDescriptorProtoC1ERKS1_
-u _ZN6google8protobuf24EnumValueDescriptorProtoC2ERKS1_
-u _ZN6google8protobuf24MergedDescriptorDatabaseC1EPNS0_18DescriptorDatabaseES3_
-u _ZN6google8protobuf24MergedDescriptorDatabaseC2EPNS0_18DescriptorDatabaseES3_
-u _ZN6google8protobuf28UninterpretedOption_NamePart10descriptorEv
-u _ZN6google8protobuf28UninterpretedOption_NamePart16default_instanceEv
-u _ZN6google8protobuf28UninterpretedOption_NamePart21InitAsDefaultInstanceEv
-u _ZN6google8protobuf28UninterpretedOption_NamePartC1ERKS1_
-u _ZN6google8protobuf28UninterpretedOption_NamePartC1Ev
-u _ZN6google8protobuf28UninterpretedOption_NamePartC2ERKS1_
-u _ZN6google8protobuf28UninterpretedOption_NamePartC2Ev
-u _ZN6google8protobuf29FieldOptions_CType_descriptorEv
-u _ZN6google8protobuf2io16ArrayInputStreamC2EPKvii
-u _ZN6google8protobuf2io17ArrayOutputStreamC2EPvii
-u _ZN6google8protobuf2io17ArrayOutputStreamD2Ev
-u _ZN6google8protobuf2io18IstreamInputStream25CopyingIstreamInputStreamC1EPSi
-u _ZN6google8protobuf2io18IstreamInputStream25CopyingIstreamInputStreamC2EPSi
-u _ZN6google8protobuf2io18IstreamInputStreamC2EPSii
-u _ZN6google8protobuf2io18StringOutputStreamD2Ev
-u _ZN6google8protobuf2io19LimitingInputStreamC1EPNS1_19ZeroCopyInputStreamEx
-u _ZN6google8protobuf2io19LimitingInputStreamC2EPNS1_19ZeroCopyInputStreamEx
-u _ZN6google8protobuf2io19OstreamOutputStream26CopyingOstreamOutputStreamC1EPSo
-u _ZN6google8protobuf2io19OstreamOutputStream26CopyingOstreamOutputStreamC2EPSo
-u _ZN6google8protobuf2io24ConcatenatingInputStreamC1EPKPNS1_19ZeroCopyInputStreamEi
-u _ZN6google8protobuf2io24ConcatenatingInputStreamC2EPKPNS1_19ZeroCopyInputStreamEi
-u _ZN6google8protobuf30DescriptorProto_ExtensionRange10SharedDtorEv
-u _ZN6google8protobuf30DescriptorProto_ExtensionRange10descriptorEv
-u _ZN6google8protobuf30DescriptorProto_ExtensionRange16default_instanceEv
-u _ZN6google8protobuf30DescriptorProto_ExtensionRange21InitAsDefaultInstanceEv
-u _ZN6google8protobuf32FileOptions_OptimizeMode_IsValidEi
-u _ZN6google8protobuf34FieldDescriptorProto_Label_IsValidEi
-u _ZN6google8protobuf34_GLOBAL__N__10_message_cc_f62f815c23GeneratedMessageFactory12RegisterFileEPKcPFvRKSsE
-u _ZN6google8protobuf34_GLOBAL__N__10_message_cc_f62f815c23GeneratedMessageFactory12RegisterTypeEPKNS0_10DescriptorEPKNS0_7MessageE
-u _ZN6google8protobuf35FileOptions_OptimizeMode_descriptorEv
-u _ZN6google8protobuf36FieldDescriptorProto_Type_descriptorEv
-u _ZN6google8protobuf37FieldDescriptorProto_Label_descriptorEv
-u _ZN6google8protobuf8internal10LogMessagelsEj
-u _ZN6google8protobuf8internal10LogMessagelsEl
-u _ZN6google8protobuf8internal10LogMessagelsEm
-u _ZN6google8protobuf8internal16FunctionClosure0D0Ev
-u _ZN6google8protobuf8internal16FunctionClosure0D1Ev
-u _ZN6google8protobuf8internal16FunctionClosure0D2Ev
-u _ZNK6google8protobuf7Message16CheckInitializedEv
-u asn1_Finish
-u asn1_const_Finish
-u d2i_ASN1_BIT_STRING
-u d2i_ASN1_BMPSTRING
-u d2i_ASN1_GENERALIZEDTIME
-u d2i_ASN1_GENERALSTRING
-u d2i_ASN1_IA5STRING
-u d2i_ASN1_NULL
-u d2i_ASN1_PRINTABLE
-u d2i_ASN1_PRINTABLESTRING
-u d2i_ASN1_SET_ANY
-u d2i_ASN1_T61STRING
-u d2i_ASN1_TIME
-u d2i_ASN1_UNIVERSALSTRING
-u d2i_ASN1_UTCTIME
-u d2i_ASN1_UTF8STRING
-u d2i_ASN1_VISIBLESTRING
-u d2i_ASN1_bytes
-u d2i_AUTHORITY_KEYID
-u d2i_BASIC_CONSTRAINTS
-u d2i_CERTIFICATEPOLICIES
-u d2i_CMS_ContentInfo
-u d2i_CRL_DIST_POINTS
-u d2i_DIRECTORYSTRING
-u d2i_DISPLAYTEXT
-u d2i_DIST_POINT
-u d2i_DIST_POINT_NAME
-u d2i_DSAPrivateKey_bio
-u d2i_DSAPrivateKey_fp
-u d2i_DSA_PUBKEY_bio
-u d2i_DSA_PUBKEY_fp
-u d2i_ECPKPARAMETERS
-u d2i_ECPrivateKey_bio
-u d2i_ECPrivateKey_fp
-u d2i_EC_PRIVATEKEY
-u d2i_EC_PUBKEY_bio
-u d2i_EC_PUBKEY_fp
-u d2i_EDIPARTYNAME
-u d2i_EXTENDED_KEY_USAGE
-u d2i_GENERAL_NAMES
-u d2i_ISSUING_DIST_POINT
-u d2i_NOTICEREF
-u d2i_OTHERNAME
-u d2i_PKCS12_fp
-u d2i_PKCS7
-u d2i_PKCS7_DIGEST
-u d2i_PKCS7_ENCRYPT
-u d2i_PKCS7_ENC_CONTENT
-u d2i_PKCS7_ENVELOPE
-u d2i_PKCS7_ISSUER_AND_SERIAL
-u d2i_PKCS7_RECIP_INFO
-u d2i_PKCS7_SIGNED
-u d2i_PKCS7_SIGNER_INFO
-u d2i_PKCS7_SIGN_ENVELOPE
-u d2i_PKCS7_bio
-u d2i_PKCS7_fp
-u d2i_PKCS8_PRIV_KEY_INFO_bio
-u d2i_PKCS8_PRIV_KEY_INFO_fp
-u d2i_PKCS8_bio
-u d2i_PKCS8_fp
-u d2i_PKEY_USAGE_PERIOD
-u d2i_POLICYINFO
-u d2i_POLICYQUALINFO
-u d2i_PROXY_CERT_INFO_EXTENSION
-u d2i_PROXY_POLICY
-u d2i_PUBKEY_bio
-u d2i_PUBKEY_fp
-u d2i_PrivateKey_bio
-u d2i_PrivateKey_fp
-u d2i_RSAPrivateKey_bio
-u d2i_RSAPrivateKey_fp
-u d2i_RSAPublicKey_bio
-u d2i_RSAPublicKey_fp
-u d2i_RSA_PUBKEY_bio
-u d2i_RSA_PUBKEY_fp
-u d2i_SXNET
-u d2i_SXNETID
-u d2i_USERNOTICE
-u d2i_X509
-u d2i_X509_ATTRIBUTE
-u d2i_X509_CERT_PAIR
-u d2i_X509_CINF
-u d2i_X509_CRL
-u d2i_X509_CRL_INFO
-u d2i_X509_CRL_bio
-u d2i_X509_CRL_fp
-u d2i_X509_PUBKEY
-u d2i_X509_REQ
-u d2i_X509_REQ_INFO
-u d2i_X509_REQ_bio
-u d2i_X509_REQ_fp
-u d2i_X509_REVOKED
-u d2i_X509_bio
-u d2i_X509_fp
-u i2d_ASN1_BMPSTRING
-u i2d_ASN1_ENUMERATED
-u i2d_ASN1_GENERALIZEDTIME
-u i2d_ASN1_GENERALSTRING
-u i2d_ASN1_IA5STRING
-u i2d_ASN1_NULL
-u i2d_ASN1_PRINTABLE
-u i2d_ASN1_PRINTABLESTRING
-u i2d_ASN1_T61STRING
-u i2d_ASN1_TIME
-u i2d_ASN1_UNIVERSALSTRING
-u i2d_ASN1_UTCTIME
-u i2d_ASN1_UTF8STRING
-u i2d_ASN1_VISIBLESTRING
-u i2d_AUTHORITY_KEYID
-u i2d_BASIC_CONSTRAINTS
-u i2d_CERTIFICATEPOLICIES
-u i2d_CMS_ContentInfo
-u i2d_CRL_DIST_POINTS
-u i2d_DIRECTORYSTRING
-u i2d_DISPLAYTEXT
-u i2d_DIST_POINT
-u i2d_DIST_POINT_NAME
-u i2d_DSAPrivateKey_bio
-u i2d_DSAPrivateKey_fp
-u i2d_DSA_PUBKEY_bio
-u i2d_DSA_PUBKEY_fp
-u i2d_ECPKPARAMETERS
-u i2d_ECPrivateKey_bio
-u i2d_ECPrivateKey_fp
-u i2d_EC_PRIVATEKEY
-u i2d_EC_PUBKEY_bio
-u i2d_EC_PUBKEY_fp
-u i2d_EDIPARTYNAME
-u i2d_EXTENDED_KEY_USAGE
-u i2d_GENERAL_NAMES
-u i2d_ISSUING_DIST_POINT
-u i2d_NOTICEREF
-u i2d_OTHERNAME
-u i2d_PBE2PARAM
-u i2d_PBKDF2PARAM
-u i2d_PKCS12_fp
-u i2d_PKCS7
-u i2d_PKCS7_DIGEST
-u i2d_PKCS7_ENCRYPT
-u i2d_PKCS7_ENC_CONTENT
-u i2d_PKCS7_ENVELOPE
-u i2d_PKCS7_ISSUER_AND_SERIAL
-u i2d_PKCS7_RECIP_INFO
-u i2d_PKCS7_SIGNED
-u i2d_PKCS7_SIGNER_INFO
-u i2d_PKCS7_SIGN_ENVELOPE
-u i2d_PKCS7_bio
-u i2d_PKCS7_fp
-u i2d_PKCS8PrivateKeyInfo_bio
-u i2d_PKCS8_PRIV_KEY_INFO_bio
-u i2d_PKCS8_PRIV_KEY_INFO_fp
-u i2d_PKCS8_bio
-u i2d_PKCS8_fp
-u i2d_PKEY_USAGE_PERIOD
-u i2d_POLICYINFO
-u i2d_POLICYQUALINFO
-u i2d_PROXY_CERT_INFO_EXTENSION
-u i2d_PROXY_POLICY
-u i2d_PUBKEY_bio
-u i2d_PUBKEY_fp
-u i2d_PrivateKey_bio
-u i2d_PrivateKey_fp
-u i2d_RSAPrivateKey_bio
-u i2d_RSAPrivateKey_fp
-u i2d_RSAPublicKey_bio
-u i2d_RSAPublicKey_fp
-u i2d_RSA_PUBKEY_bio
-u i2d_RSA_PUBKEY_fp
-u i2d_SXNET
-u i2d_SXNETID
-u i2d_USERNOTICE
-u i2d_X509
-u i2d_X509_ALGOR
-u i2d_X509_ALGORS
-u i2d_X509_ATTRIBUTE
-u i2d_X509_CERT_PAIR
-u i2d_X509_CINF
-u i2d_X509_CRL
-u i2d_X509_CRL_INFO
-u i2d_X509_CRL_bio
-u i2d_X509_CRL_fp
-u i2d_X509_PUBKEY
-u i2d_X509_REQ
-u i2d_X509_REQ_INFO
-u i2d_X509_REQ_bio
-u i2d_X509_REQ_fp
-u i2d_X509_REVOKED
-u i2d_X509_bio
-u i2d_X509_fp
-u sctp_mark_ifa_addr_up
")
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,@${GAIKAI_KEEP_RSP}
	${GAIKAI_OPENSSL_KEEP_OPTS}
	${GAIKAI_PROTOBUF_KEEP_OPTS}
	${GAIKAI_USRSCTP_KEEP_OPTS}
)
