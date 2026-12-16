enable_language(CXX)

set(LIBSNC_DIR ${PSP2_SRC}/toolchains/libsnc)
set(MODULE_IMPORT_NAMES vsh/browsercore/psp2/vita_jsextobj/exports.yml)

psp2_module(vs0_data_external_webcore_jx_web_filtering KIND user COMPILER snc SOURCES
	web_filtering_jsextobj.cpp
	web_filtering_factory.cpp
	module_entry.cpp
	web_filtering_jsext_plugin.cpp
	web_filtering_plugin.cpp
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_prx.c
	web_plugin_base.cpp
	web_filtering_api.cpp
	wrs_client.c
	wrs_manager.c
	reg_settings.c
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/sdk/target/src/mt19937/libmt19937.c
	${LIBSNC_DIR}/pure_virt.c
	${LIBSNC_DIR}/i32ops.c
	${LIBSNC_DIR}/unwind_pr0.c
	${LIBSNC_DIR}/unwind_pr1.c
	${LIBSNC_DIR}/aeabi_div0.c
	${LIBSNC_DIR}/error.c
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/sdk/target/src/mt19937/mtrand.S
)

target_compile_definitions(vs0_data_external_webcore_jx_web_filtering PRIVATE
	PSP2_STRIP_UNUSED
	SCE_CRT0_LIBC_TLS
)

target_include_directories(vs0_data_external_webcore_jx_web_filtering BEFORE PRIVATE
	$ENV{PSP2_SDK}/target/include
	$ENV{PSP2_SDK}/target/include_common
)

target_include_directories(vs0_data_external_webcore_jx_web_filtering PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
	${PSP2_SRC}/sys/internal/usermode/src
)

set(JX_WEB_FILTERING_CXX_SRCS
	web_filtering_jsextobj.cpp
	web_filtering_factory.cpp
	module_entry.cpp
	web_filtering_jsext_plugin.cpp
	web_filtering_plugin.cpp
	web_plugin_base.cpp
	web_filtering_api.cpp
)

set_source_files_properties(${JX_WEB_FILTERING_CXX_SRCS} PROPERTIES
	COMPILE_OPTIONS "-fno-rtti;-fno-exceptions"
)

set_source_files_properties(wrs_client.c PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=0"
)

set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/sdk/target/src/mt19937/libmt19937.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)

set_source_files_properties(
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/sdk/target/src/mt19937/mtrand.S PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
)

set_source_files_properties(
	${LIBSNC_DIR}/pure_virt.c
	${LIBSNC_DIR}/i32ops.c
	${LIBSNC_DIR}/unwind_pr0.c
	${LIBSNC_DIR}/unwind_pr1.c
	${LIBSNC_DIR}/aeabi_div0.c PROPERTIES
	COMPILE_OPTIONS "-Xblxcall=1"
)

set_source_files_properties(${LIBSNC_DIR}/error.c PROPERTIES
	LANGUAGE CXX
	COMPILE_OPTIONS "-Tp;-fno-rtti;-fno-exceptions;-Xblxcall=1"
)

target_link_options(vs0_data_external_webcore_jx_web_filtering PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=atexit
	-Wl,--undefined=at_quick_exit
	-Wl,--undefined=__aeabi_unwind_cpp_pr0
	-Wl,--undefined=__aeabi_unwind_cpp_pr1
	-Wl,--undefined=sceSha1BlockInit
)
