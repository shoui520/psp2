enable_language(CXX)

set(LIBSNC_DIR "${PSP2_SRC}/toolchains/libsnc")
set(COMPAT_POSIX_INC "${PSP2_SRC}/sys/internal/include/webcore/psp2-compat")
set(MODULE_IMPORT_NAMES vsh/lowlayer/src/web_filtering/prx/exports.yml)

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/cairo.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/openssl.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/curl.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/freetype.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/libjpeg.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/pixman.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/libpng.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/icu.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/sqlite.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/libxml2.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/zlib.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/aliases.cmake")

set(COMPAT_MANX_SOURCES
	src/module_entry.c
	src/manx/Atomic.cpp
	src/manx/Backtrace.cpp
	src/manx/NetworkProfileImplBase.cpp
	src/manx/Bundle.cpp
	src/manx/Cookie.cpp
	src/manx/CookieJar.cpp
	src/manx/Date.cpp
	src/manx/DNSPrefetch.cpp
	src/manx/FontFamily.cpp
	src/manx/FontStream.cpp
	src/manx/FontData.cpp
	src/manx/Gamepads.cpp
	src/manx/GlobalStorage.cpp
	src/manx/KeyboardEvent.cpp
	src/manx/JitSecurity.cpp
	src/manx/Locale.cpp
	src/manx/MediaPlayer.cpp
	src/manx/Memblock.cpp
	src/manx/Motion.cpp
	src/manx/MotionMonitor.cpp
	src/manx/Mutex.cpp
	src/manx/NetworkMemory.cpp
	src/manx/NetworkProfile.cpp
	src/manx/NetworkProfileImpl.cpp
	src/manx/NetworkUtility.cpp
	src/manx/Pipe.cpp
	src/manx/ProcessLauncher.cpp
	src/manx/ResourceRequestLogger.cpp
	src/manx/RunLoop.cpp
	src/manx/Screen.cpp
	src/manx/Sfmt.cpp
	src/manx/SharedMemory.cpp
	src/manx/Ssl.cpp
	src/manx/StoragePath.cpp
	src/manx/System.cpp
	src/manx/TimerManager.cpp
	src/manx/Util.cpp
	src/manx/WebSecurity.cpp
	src/manx/WorkQueue.cpp
	src/manx/X509.cpp
)

set(COMPAT_POSIX_SOURCES
	src/posix/dirent.c
	src/posix/pthread.c
	src/posix/string_ext.c
	src/posix/unistd.c
	src/posix/socket.c
)

set(COMPAT_SFMT_SOURCES
	"${PSP2_SRC}/sys/sdk/target/src/sfmt19937/sfmt19937.S"
)

set(COMPAT_LIBSNC_SOURCES
	"${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_prx.c"
	"${LIBSNC_DIR}/error.c"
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

psp2_module(vs0_data_external_webcore_ScePsp2Compat KIND user COMPILER snc SOURCES
	${COMPAT_MANX_SOURCES}
	${COMPAT_CAIRO_SOURCES}
	${COMPAT_OSSL_CRYPTO_SOURCES}
	${COMPAT_CURL_SOURCES}
	${COMPAT_FT2_SOURCES}
	${COMPAT_JPEG_SOURCES}
	${COMPAT_PIXMAN_SOURCES}
	${COMPAT_PNG_SOURCES}
	${COMPAT_POSIX_SOURCES}
	${COMPAT_ICU_SOURCES}
	${COMPAT_OSSL_SSL_SOURCES}
	${COMPAT_SQLITE_SOURCES}
	${COMPAT_XML2_SOURCES}
	${COMPAT_ZLIB_SOURCES}
	${COMPAT_OSSL_GOST_SOURCES}
	${COMPAT_LIBSNC_SOURCES}
	${COMPAT_SFMT_SOURCES}
)

target_compile_definitions(vs0_data_external_webcore_ScePsp2Compat PRIVATE
	PSP2_STRIP_UNUSED
	SCE_CRT0_LIBC_TLS
)

target_include_directories(vs0_data_external_webcore_ScePsp2Compat BEFORE PRIVATE
	$ENV{PSP2_SDK}/target/include
	$ENV{PSP2_SDK}/target/include_common
)

target_include_directories(vs0_data_external_webcore_ScePsp2Compat PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
	${COMPAT_POSIX_INC}
	${PSP2_SRC}/sys/internal/usermode/src
)

set(COMPAT_MANX_CXX_SOURCES
	src/manx/Atomic.cpp
	src/manx/Backtrace.cpp
	src/manx/NetworkProfileImplBase.cpp
	src/manx/Bundle.cpp
	src/manx/Cookie.cpp
	src/manx/CookieJar.cpp
	src/manx/Date.cpp
	src/manx/DNSPrefetch.cpp
	src/manx/FontFamily.cpp
	src/manx/FontStream.cpp
	src/manx/FontData.cpp
	src/manx/Gamepads.cpp
	src/manx/GlobalStorage.cpp
	src/manx/KeyboardEvent.cpp
	src/manx/JitSecurity.cpp
	src/manx/Locale.cpp
	src/manx/MediaPlayer.cpp
	src/manx/Memblock.cpp
	src/manx/Motion.cpp
	src/manx/MotionMonitor.cpp
	src/manx/Mutex.cpp
	src/manx/NetworkMemory.cpp
	src/manx/NetworkProfile.cpp
	src/manx/NetworkProfileImpl.cpp
	src/manx/NetworkUtility.cpp
	src/manx/Pipe.cpp
	src/manx/ProcessLauncher.cpp
	src/manx/ResourceRequestLogger.cpp
	src/manx/RunLoop.cpp
	src/manx/Screen.cpp
	src/manx/Sfmt.cpp
	src/manx/SharedMemory.cpp
	src/manx/Ssl.cpp
	src/manx/StoragePath.cpp
	src/manx/System.cpp
	src/manx/TimerManager.cpp
	src/manx/Util.cpp
	src/manx/WebSecurity.cpp
	src/manx/WorkQueue.cpp
	src/manx/X509.cpp
)

set_source_files_properties(${COMPAT_MANX_CXX_SOURCES} PROPERTIES
	INCLUDE_DIRECTORIES "${PSP2_SRC}/sys/internal/include/webcore"
	COMPILE_OPTIONS "-fno-rtti;-fno-exceptions"
)

set_source_files_properties(src/manx/X509.cpp src/manx/Ssl.cpp PROPERTIES
	INCLUDE_DIRECTORIES "${PSP2_SRC}/sys/internal/include/webcore;${COMPAT_OSSL_CFG};${COMPAT_OSSL_DIR}/include;${COMPAT_OSSL_DIR}"
)

set_source_files_properties("${LIBSNC_DIR}/error.c" PROPERTIES
	LANGUAGE CXX
	COMPILE_OPTIONS "-Tp;-fno-rtti;-fno-exceptions;-Xblxcall=1"
)

set_source_files_properties("${LIBSNC_DIR}/i64ops.c" "${LIBSNC_DIR}/i64mod.c" PROPERTIES
	COMPILE_OPTIONS "-O2;-Xssp=all"
)

target_link_options(vs0_data_external_webcore_ScePsp2Compat PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=atexit
	-Wl,--undefined=at_quick_exit
	-Wl,--undefined=namePush
	${COMPAT_ALIAS_LINK_OPTIONS}
)
