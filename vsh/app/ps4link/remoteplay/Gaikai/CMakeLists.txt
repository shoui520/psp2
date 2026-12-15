enable_language(CXX)
# one Sony build, shipped as vs0:app/NPXS10013 and vs0:app/NPXS10098: the target is named from the rel
string(REPLACE "/" "_" PSP2_TARGET "${m}")
include("${CMAKE_CURRENT_SOURCE_DIR}/opus.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/openssl.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/protobuf.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/usrsctp.cmake")
set(gaikai_cjson_source "${CMAKE_CURRENT_BINARY_DIR}/cJSON.c")
configure_file("${PSP2_SRC}/contrib/cjson-70984d4/cJSON.c" "${gaikai_cjson_source}" COPYONLY)
execute_process(COMMAND patch -s "${gaikai_cjson_source}"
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
	gaikai-utils/src/GaikaiTimer.cpp
	gaikai-utils/src/thread/CriticalSectionVita.cpp
	gaikai-utils/src/thread/GaikaiConditionVita.cpp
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
	gaikai-utils/src/GaikaiTimer.cpp
	gaikai-utils/src/thread/CriticalSectionVita.cpp
	gaikai-utils/src/thread/GaikaiConditionVita.cpp
	gaikai-utils/src/thread/ThreadVita.cpp
	PROPERTIES
	COMPILE_OPTIONS "-O2;-fno-rtti;-fno-exceptions"
	INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR};${CMAKE_CURRENT_SOURCE_DIR}/gaikai-utils/include;$ENV{PSP2_SDK}/target/include"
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
	-Wl,--undefined=opus_decoder_create
	-Wl,--undefined=opus_decode
	-Wl,--undefined=opus_decoder_destroy
	-Wl,--undefined=opus_strerror
	-Wl,--undefined=opus_get_version_string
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
