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
	heap.cpp
	network.cpp
	gaikai-utils/src/GaikaiError.cpp
	gaikai-utils/src/GaikaiLog.cpp
	gaikai-utils/src/GaikaiTimer.cpp
	gaikai-utils/src/Crypt.cpp
	gaikai-utils/src/CryptWorker.cpp
	gaikai-utils/src/thread/CriticalSectionVita.cpp
	gaikai-utils/src/thread/GaikaiConditionVita.cpp
	gaikai-utils/src/thread/GaikaiEvent.cpp
	gaikai-utils/src/thread/ThreadVita.cpp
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
set_source_files_properties(player.cpp PROPERTIES COMPILE_OPTIONS "-O0;-fno-rtti;-fno-exceptions")
set_property(SOURCE player.cpp heap.cpp APPEND PROPERTY INCLUDE_DIRECTORIES "$ENV{PSP2_SDK}/target/include")
set_source_files_properties(heap.cpp PROPERTIES COMPILE_OPTIONS "-fno-rtti;-fno-exceptions")
set_source_files_properties(
	gaikai-utils/src/GaikaiError.cpp
	gaikai-utils/src/GaikaiLog.cpp
	gaikai-utils/src/GaikaiTimer.cpp
	gaikai-utils/src/Crypt.cpp
	gaikai-utils/src/CryptWorker.cpp
	gaikai-utils/src/thread/CriticalSectionVita.cpp
	gaikai-utils/src/thread/GaikaiConditionVita.cpp
	gaikai-utils/src/thread/GaikaiEvent.cpp
	gaikai-utils/src/thread/ThreadVita.cpp
	PROPERTIES
	COMPILE_OPTIONS "-O2;-fno-rtti;-fno-exceptions"
	INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR};${CMAKE_CURRENT_SOURCE_DIR}/gaikai-utils/include;${GAIKAI_OPENSSL_CONFIG_DIR};${GAIKAI_OPENSSL_DIR}/include;$ENV{PSP2_SDK}/target/include"
)
set_source_files_properties(${gaikai_cjson_source} PROPERTIES
	COMPILE_DEFINITIONS "malloc=gk_malloc;free=gk_free"
	INCLUDE_DIRECTORIES "${PSP2_SRC}/contrib/cjson-70984d4;$ENV{PSP2_SDK}/target/include"
)
# Keep the heap and Opus/cJSON entry points until the remaining player clients are linked.
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--undefined=gk_create_heap
	-Wl,--undefined=gk_destroy_heap
	-Wl,--undefined=gk_calloc
	-Wl,--undefined=_Znwj
	-Wl,--undefined=_ZdlPv
	-Wl,--undefined=_ZN9GaikaiLog5errorEPKcz
	-Wl,--undefined=_ZN9GaikaiLog4warnEPKcz
	-Wl,--undefined=_ZN9GaikaiLog4infoEPKcz
	-Wl,--undefined=_ZN9GaikaiLog5debugEPKcz
	-Wl,--undefined=_ZN9GaikaiLog5traceEPKcz
	-Wl,--undefined=_ZN9GaikaiLog8setLevelEi
	-Wl,--undefined=_ZN9GaikaiLog5flushEv
	-Wl,--undefined=_ZN9GaikaiLog7hexDumpEPKhj
	-Wl,--undefined=_ZN9GaikaiLog12hexDumpRangeEPKhS1_
	-Wl,--undefined=_ZN9GaikaiLog14setLogCallbackEPFvPKciS1_PvES2_
	-Wl,--undefined=_ZN9GaikaiLog18defaultLogCallbackEPKciS1_PSt14basic_ofstreamIcSt11char_traitsIcEE
	-Wl,--undefined=_ZN9GaikaiLog16getCategoryCountEv
	-Wl,--undefined=_ZN9GaikaiLog9getLoggerEPKc
	-Wl,--undefined=_ZN9GaikaiLog9getLoggerEi
	-Wl,--undefined=_ZN9GaikaiLog14setLevelByNameEPKci
	-Wl,--undefined=_ZN9GaikaiLog15setLevelByIndexEii
	-Wl,--undefined=_ZN11GaikaiEventC1EbPKc
	-Wl,--undefined=_ZN11GaikaiEventC2EbPKc
	-Wl,--undefined=_ZN11GaikaiEventD1Ev
	-Wl,--undefined=_ZN11GaikaiEventD2Ev
	-Wl,--undefined=_ZNK11GaikaiEvent7getNameEv
	-Wl,--undefined=_ZN11GaikaiEvent3setEv
	-Wl,--undefined=_ZN11GaikaiEvent5resetEv
	-Wl,--undefined=_ZN11GaikaiEvent4waitEv
	-Wl,--undefined=_ZN11GaikaiEvent9timedWaitEi
	-Wl,--undefined=_ZN11GaikaiEvent8isNotSetEv
	-Wl,--undefined=_ZN11GaikaiEvent5isSetEv
	-Wl,--undefined=_ZN11GaikaiEventaSEb
	-Wl,--undefined=_ZN11GaikaiEventcvbEv
	-Wl,--undefined=_ZN11GaikaiEvent6signalEv
	-Wl,--undefined=_ZN5CryptC1EjjjPFvPhjPKhES2_S2_
	-Wl,--undefined=_ZN5CryptC2EjjjPFvPhjPKhES2_S2_
	-Wl,--undefined=_ZN5CryptD1Ev
	-Wl,--undefined=_ZN5CryptD2Ev
	-Wl,--undefined=_ZN5Crypt8xorBytesEPhPKhj
	-Wl,--undefined=_ZN5Crypt11xorFromRingEPhjj
	-Wl,--undefined=_ZN5Crypt15ensureKeystreamEy
	-Wl,--undefined=_ZN5Crypt11alignKeyPosEv
	-Wl,--undefined=_ZN5Crypt7encryptEPhjPy
	-Wl,--undefined=_ZN5Crypt7decryptEPhjy
	-Wl,--undefined=_ZN5Crypt15calculateSha256EPKvjPh
	-Wl,--undefined=_ZN5Crypt4initEv
	-Wl,--undefined=_ZN5Crypt10deriveKeysEPhS0_hPKhPKvPFbS0_S2_iS4_iE
	-Wl,--undefined=_ZN5Crypt9getKeyPosEPy
	-Wl,--undefined=_ZN5Crypt9getKeyPosEjPy
	-Wl,--undefined=_ZN5Crypt15advanceKeyPos32Ej
	-Wl,--undefined=_ZN5Crypt13getGmacKeyPosEj
	-Wl,--undefined=_ZN5Crypt21advanceAndAlignKeyPosEj
	-Wl,--undefined=_ZN5Crypt16setupGmacContextEj
	-Wl,--undefined=_ZN5Crypt11calculateIvEyPh
	-Wl,--undefined=_ZN5Crypt21calculateIvFromKeyPosEyPh
	-Wl,--undefined=_ZN5Crypt14generateNewKeyEyPh
	-Wl,--undefined=_ZN5Crypt13calculateGmacEPKvjyPhPKhPi
	-Wl,--undefined=_ZN11CryptWorkerC2EPhjjPFvS0_jPKhES2_S2_
	-Wl,--undefined=_ZN11CryptWorker16incrementCounterEv
	-Wl,--undefined=_ZN11CryptWorkerD2Ev
	-Wl,--undefined=_ZN9GaikaiLogC2EPKcib
	-Wl,--undefined=_ZN9GaikaiLogD2Ev
	-Wl,--undefined=opus_decoder_create
	-Wl,--undefined=opus_decode
	-Wl,--undefined=opus_decoder_destroy
	-Wl,--undefined=opus_strerror
	-Wl,--undefined=opus_get_version_string
	-Wl,--undefined=compute_band_energies
	-Wl,--undefined=ec_enc_icdf
	-Wl,--undefined=ec_enc_init
	-Wl,--undefined=ec_enc_patch_initial_bits
	-Wl,--undefined=ec_enc_shrink
	-Wl,--undefined=ec_encode_bin
	-Wl,--undefined=ec_laplace_encode
	-Wl,--undefined=encode_size
	-Wl,--undefined=haar1
	-Wl,--undefined=hysteresis_decision
	-Wl,--undefined=kf_bfly5
	-Wl,--undefined=normalise_bands
	-Wl,--undefined=opus_decode_float
	-Wl,--undefined=opus_decoder_get_nb_samples
	-Wl,--undefined=opus_fft
	-Wl,--undefined=opus_packet_get_bandwidth
	-Wl,--undefined=opus_packet_get_nb_channels
	-Wl,--undefined=opus_packet_get_nb_frames
	-Wl,--undefined=opus_packet_get_nb_samples
	-Wl,--undefined=opus_packet_parse
	-Wl,--undefined=quant_energy_finalise
	-Wl,--undefined=quant_fine_energy
	-Wl,--undefined=silk_gains_ID
	-Wl,--undefined=silk_gains_quant
	-Wl,--undefined=silk_insertion_sort_increasing
	-Wl,--undefined=silk_lin2log
	-Wl,--undefined=spreading_decision
	-Wl,--undefined=cJSON_GetErrorPtr
	-Wl,--undefined=cJSON_InitHooks
	-Wl,--undefined=cJSON_Parse
	-Wl,--undefined=cJSON_Print
	-Wl,--undefined=cJSON_PrintUnformatted
	-Wl,--undefined=cJSON_Delete
	-Wl,--undefined=cJSON_CreateObject
	-Wl,--undefined=cJSON_CreateArray
	-Wl,--undefined=cJSON_CreateIntArray
	-Wl,--undefined=cJSON_CreateString
	-Wl,--undefined=cJSON_CreateNumber
	-Wl,--undefined=cJSON_CreateBool
	-Wl,--undefined=cJSON_CreateTrue
	-Wl,--undefined=cJSON_CreateFalse
	-Wl,--undefined=cJSON_CreateNull
	-Wl,--undefined=cJSON_AddItemToObject
	-Wl,--undefined=cJSON_AddItemToArray
	-Wl,--undefined=cJSON_AddItemReferenceToArray
	-Wl,--undefined=cJSON_AddItemReferenceToObject
	-Wl,--undefined=cJSON_DetachItemFromArray
	-Wl,--undefined=cJSON_DeleteItemFromArray
	-Wl,--undefined=cJSON_DetachItemFromObject
	-Wl,--undefined=cJSON_DeleteItemFromObject
	-Wl,--undefined=cJSON_ReplaceItemInArray
	-Wl,--undefined=cJSON_ReplaceItemInObject
	-Wl,--undefined=cJSON_GetObjectItem
	-Wl,--undefined=cJSON_GetArraySize
	-Wl,--undefined=cJSON_GetArrayItem
	${GAIKAI_OPENSSL_KEEP_OPTS}
	${GAIKAI_PROTOBUF_KEEP_OPTS}
	${GAIKAI_USRSCTP_KEEP_OPTS}
)
