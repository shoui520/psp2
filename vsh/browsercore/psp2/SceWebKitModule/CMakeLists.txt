enable_language(CXX)

set(LIBSNC_DIR "${PSP2_SRC}/toolchains/libsnc")
set(MODULE_IMPORT_NAMES vsh/browsercore/psp2/ScePsp2Compat/exports.yml)

include(cmake/common.cmake)
include(cmake/wtf.cmake)
include(cmake/jsc.cmake)
include(cmake/webcore.cmake)
include(cmake/webcore_derived.cmake)
include(cmake/webcore_dom.cmake)
include(cmake/webcore_html.cmake)
include(cmake/webcore_svg.cmake)
include(cmake/webkit.cmake)
include(cmake/aliases.cmake)
include(cmake/link_order.cmake)

set(WK_LIBSNC_SOURCES
	src/module_entry.c
	"${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_prx.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/src/libsnc_error.c"
	"${LIBSNC_DIR}/pure_virt.c"
	"${LIBSNC_DIR}/i32ops.c"
	"${LIBSNC_DIR}/i64ops.c"
	"${LIBSNC_DIR}/i64mod.c"
	"${LIBSNC_DIR}/i64shr.c"
	"${LIBSNC_DIR}/aeabi_ldivmod.S"
	"${LIBSNC_DIR}/unwind_pr0.c"
	"${LIBSNC_DIR}/unwind_pr1.c"
	"${LIBSNC_DIR}/aeabi_div0.c"
)

psp2_module(vs0_data_external_webcore_SceWebKitModule KIND user COMPILER snc SOURCES
	src/module_entry.c
	${WK_ORDERED_SOURCES}
)

target_compile_definitions(vs0_data_external_webcore_SceWebKitModule PRIVATE
	PSP2_STRIP_UNUSED
	SCE_CRT0_LIBC_TLS
)

target_include_directories(vs0_data_external_webcore_SceWebKitModule BEFORE PRIVATE
	${WK_MOD_CFG}
	$ENV{PSP2_SDK}/target
	$ENV{PSP2_SDK}/target/include
	$ENV{PSP2_SDK}/target/include_common
)

set_source_files_properties(${WK_WTF_SOURCES} PROPERTIES
	COMPILE_DEFINITIONS "${WK_COMMON_DEFINES};BUILDING_WTF"
	INCLUDE_DIRECTORIES "${WK_WTF_INCLUDES}"
	COMPILE_OPTIONS "${WK_COMMON_FLAGS};-O2"
)

set_source_files_properties(${WK_JSC_SOURCES} PROPERTIES
	COMPILE_DEFINITIONS "${WK_COMMON_DEFINES};BUILDING_JavaScriptCore"
	INCLUDE_DIRECTORIES "${WK_JSC_INCLUDES}"
	COMPILE_OPTIONS "${WK_COMMON_FLAGS};-O2"
)

set_source_files_properties(
	${WK_WEBCORE_SOURCES}
	${WK_WEBCORE_DERIVED_SOURCES}
	${WK_WEBCORE_DOM_SOURCES}
	${WK_WEBCORE_HTML_SOURCES}
	${WK_WEBCORE_SVG_SOURCES}
	PROPERTIES
	COMPILE_DEFINITIONS "${WK_COMMON_DEFINES};BUILDING_WebCore"
	INCLUDE_DIRECTORIES "${WK_WEBCORE_INCLUDES}"
	COMPILE_OPTIONS "${WK_COMMON_FLAGS};-Os"
)

set_source_files_properties(${WK_WEBKIT_SOURCES} PROPERTIES
	COMPILE_DEFINITIONS "${WK_COMMON_DEFINES};BUILDING_WEBKIT"
	INCLUDE_DIRECTORIES "${WK_WEBKIT_INCLUDES}"
	COMPILE_OPTIONS "${WK_COMMON_FLAGS};-O2"
)

set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/src/libsnc_error.c" PROPERTIES
	LANGUAGE CXX
	COMPILE_OPTIONS "-Tp;-fno-rtti;-fno-exceptions;-Xblxcall=1"
)

set_source_files_properties("${LIBSNC_DIR}/i64ops.c" "${LIBSNC_DIR}/i64mod.c" PROPERTIES
	COMPILE_OPTIONS "-O2;-Xssp=all"
)

set_property(SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/src/MediaPlayerPrivateManx.cpp"
	APPEND PROPERTY COMPILE_DEFINITIONS "MovieLoadTypeUnspecified=Unknown"
)

set_property(SOURCE
	"${WK_SRC}/WebCore/platform/text/TextCodecUTF8.cpp"
	"${WK_SRC}/WebCore/platform/text/TextEncodingRegistry.cpp"
	PROPERTY INCLUDE_DIRECTORIES "${PSP2_SRC}/contrib/icu-4.0.1/source/common;${WK_WEBCORE_INCLUDES}"
)

set_property(SOURCE
	"${CMAKE_CURRENT_SOURCE_DIR}/src/RenderSVGResourceLinearGradient.cpp"
	"${CMAKE_CURRENT_SOURCE_DIR}/src/RenderSVGResourceRadialGradient.cpp"
	PROPERTY INCLUDE_DIRECTORIES "${WK_MOD_CFG}/svg_grad;${WK_WEBCORE_INCLUDES}"
)

target_link_options(vs0_data_external_webcore_SceWebKitModule PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=atexit
	-Wl,--undefined=at_quick_exit
	${WK_ALIAS_LINK_OPTIONS}
)
