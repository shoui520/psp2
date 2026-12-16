# Common Sony Manx WebKit 537.73 configuration for PSP2 (from Tools/manx/common_psp2.gypi & psp2_10/manx.gyp)
set(WK_DIR "${PSP2_SRC}/contrib/sce-webkit-361")
set(WK_SRC "${WK_DIR}/Source")
set(WK_DS  "${WK_DIR}/DerivedSources_psp2")
set(WK_WTF "${WK_SRC}/WTF")
set(WK_JSC "${WK_SRC}/JavaScriptCore")
set(WK_WC  "${WK_SRC}/WebCore")
set(WK_WK  "${WK_SRC}/WebKit")
set(WK_WK2 "${WK_SRC}/WebKit2")

set(WK_MOD_CFG "${CMAKE_CURRENT_SOURCE_DIR}/config")
set(WK_COMPAT_CFG "${PSP2_SRC}/vsh/browsercore/psp2/ScePsp2Compat/config")
set(WK_INC "${PSP2_SRC}/sys/internal/include/webcore")
set(WK_POSIX_INC "${WK_INC}/psp2-compat")

# Generate C-loop LLIntAssembly.h into the build tree via Sony's offlineasm pipeline (cached by mtime)
set(WK_LLINT_DIR "${CMAKE_CURRENT_BINARY_DIR}/llint")
execute_process(
	COMMAND python3 -I "${CMAKE_CURRENT_SOURCE_DIR}/cmake/gen_llint.py"
		"${PSP2_SRC}" "${WK_LLINT_DIR}"
	RESULT_VARIABLE _wk_llint_rc
)
if(NOT _wk_llint_rc EQUAL 0)
	message(FATAL_ERROR "SceWebKitModule: gen_llint.py failed (exit ${_wk_llint_rc})")
endif()

set(WK_COMMON_DEFINES
	NDEBUG
	SN_TARGET_PSP2
	__SNC__
	__PSP2__
	WTF_PLATFORM_MANX=1
	WTF_USE_ICU_UNICODE=1
	WTF_USE_JSVALUE32_64=1
	USE_SYSTEM_MALLOC
	HAVE_INTTYPES_H=1
	HAVE_MEMORY_H=1
	HAVE_PTHREAD_H=1
	HAVE_STDBOOL_H=1
	HAVE_STDINT_H=1
	HAVE_STDLIB_H=1
	HAVE_STRINGS_H=1
	HAVE_STRING_H=1
	HAVE_SYS_STAT_H=1
	HAVE_SYS_TYPES_H=1
	HAVE_UNISTD_H=1
	HAVE_VASPRINTF=0
	HAVE__BOOL=1
	STDC_HEADERS=1
	ENABLE_CSS_BOX_DECORATION_BREAK=1
	ENABLE_CSS_REGIONS=1
	ENABLE_DATALIST_ELEMENT=0
	ENABLE_DEVICE_ORIENTATION=1
	ENABLE_DIRECTORY_UPLOAD=0
	ENABLE_FAST_MOBILE_SCROLLING=1
	ENABLE_FILTERS=1
	ENABLE_FULLSCREEN_API=1
	ENABLE_GEOLOCATION=1
	ENABLE_GESTURE_EVENTS=1
	ENABLE_ICONDATABASE=0
	ENABLE_IMAGE_DECODER_DOWN_SAMPLING=1
	ENABLE_INPUT_SPEECH=0
	ENABLE_INSPECTOR_SERVER=1
	ENABLE_JAVASCRIPT_DEBUGGER=1
	ENABLE_MANX_CURSOR_NAVIGATION=1
	ENABLE_MATHML=0
	ENABLE_MEDIA_STATISTICS=0
	ENABLE_METER_ELEMENT=1
	ENABLE_MHTML=1
	ENABLE_NETSCAPE_PLUGIN_API=0
	ENABLE_PROGRESS_ELEMENT=1
	ENABLE_REQUEST_ANIMATION_FRAME=1
	ENABLE_SHADOW_DOM=0
	ENABLE_SQL_DATABASE=1
	ENABLE_SVG=1
	ENABLE_SVG_FONTS=1
	ENABLE_TOUCH_EVENTS=1
	ENABLE_TOUCH_ICON_LOADING=0
	ENABLE_VIDEO=1
	ENABLE_VIDEO_TRACK=1
	ENABLE_VIEW_MODE_CSS_MEDIA=0
	ENABLE_WEB_SOCKETS=1
	ENABLE_XSLT=0
	ENABLE_ASSEMBLER=0
	ENABLE_ASSEMBLER_WX_EXCLUSIVE=0
	ENABLE_JIT=0
	ENABLE_YARR_JIT=0
	ENABLE_LLINT=1
)

set(WK_COMMON_FLAGS
	-Xssp=strong
	-Xstd=cpp11
	--multibyte_chars
	-fno-exceptions
	-fno-rtti
	--diag_suppress=68,112,129,186,369,613,1614,1773,1778,1786
)

set(WK_OSS_INCLUDES
	"${WK_MOD_CFG}"
	"${WK_INC}"
	"${WK_POSIX_INC}"
	"${WK_COMPAT_CFG}/cairo"
	"${PSP2_SRC}/contrib/sce-cairo-1.12.2/src"
	"${WK_COMPAT_CFG}/curl"
	"${WK_COMPAT_CFG}/curl/curl"
	"${PSP2_SRC}/contrib/curl-7.24.0/include"
	"${WK_COMPAT_CFG}/freetype"
	"${PSP2_SRC}/contrib/freetype-2.4.9/include"
	"${WK_COMPAT_CFG}/icu"
	"${PSP2_SRC}/contrib/icu-4.0.1/source/common"
	"${PSP2_SRC}/contrib/icu-4.0.1/source/i18n"
	"${WK_COMPAT_CFG}/libjpeg"
	"${PSP2_SRC}/contrib/libjpeg-turbo-1.3.1"
	"${WK_COMPAT_CFG}/libpng"
	"${PSP2_SRC}/contrib/libpng-1.5.10"
	"${WK_COMPAT_CFG}/libxml2"
	"${PSP2_SRC}/contrib/libxml2-2.8.0/include"
	"${WK_COMPAT_CFG}/openssl"
	"${PSP2_SRC}/contrib/openssl-1.0.1l/include"
	"${WK_COMPAT_CFG}/pixman"
	"${PSP2_SRC}/contrib/pixman-0.28.2/pixman"
	"${WK_COMPAT_CFG}/sqlite"
	"${PSP2_SRC}/contrib/sqlite-3.7.14"
	"${PSP2_SRC}/contrib/zlib-1.2.6"
	"$ENV{PSP2_SDK}/target"
	"$ENV{PSP2_SDK}/target/include"
	"$ENV{PSP2_SDK}/target/include_common"
)

set(WK_WTF_INCLUDES
	"${WK_WTF}/wtf"
	"${WK_WTF}"
	"${WK_SRC}"
	${WK_OSS_INCLUDES}
)

set(WK_JSC_INCLUDES
	"${WK_LLINT_DIR}"
	"${WK_DS}/JavaScriptCore"
	"${WK_JSC}"
	"${WK_JSC}/API"
	"${WK_JSC}/assembler"
	"${WK_JSC}/bytecode"
	"${WK_JSC}/bytecompiler"
	"${WK_JSC}/debugger"
	"${WK_JSC}/dfg"
	"${WK_JSC}/disassembler"
	"${WK_JSC}/disassembler/udis86"
	"${WK_JSC}/ForwardingHeaders"
	"${WK_JSC}/heap"
	"${WK_JSC}/interpreter"
	"${WK_JSC}/jit"
	"${WK_JSC}/jit_detached"
	"${WK_JSC}/llint"
	"${WK_JSC}/parser"
	"${WK_JSC}/profiler"
	"${WK_JSC}/runtime"
	"${WK_JSC}/tools"
	"${WK_JSC}/yarr"
	${WK_WTF_INCLUDES}
)

set(WK_WEBCORE_INCLUDES
	"${WK_DS}/WebCore"
	"${WK_DS}"
	"${WK_WC}"
	"${WK_WC}/accessibility/manx"
	"${WK_WC}/Modules/asyncimagedecoder"
	"${WK_WC}/Modules/htmltile"
	"${WK_WC}/page/manx"
	"${WK_WC}/platform/graphics/cairo"
	"${WK_WC}/platform/graphics/gpu"
	"${WK_WC}/platform/graphics/opengl"
	"${WK_WC}/platform/graphics/manx"
	"${WK_WC}/platform/network/manx"
	"${WK_WC}/platform/graphics/texmap"
	"${WK_WC}/platform/graphics/surfaces/egl"
	"${WK_WC}/platform/graphics/surfaces/manx"
	"${WK_WC}/platform/manx"
	"${WK_WC}/Modules/battery"
	"${WK_WC}/Modules/filesystem"
	"${WK_WC}/Modules/gamepad"
	"${WK_WC}/Modules/geolocation"
	"${WK_WC}/Modules/indexeddb"
	"${WK_WC}/Modules/mediasource"
	"${WK_WC}/Modules/mediastream"
	"${WK_WC}/Modules/navigatorcontentutils"
	"${WK_WC}/Modules/networkinfo"
	"${WK_WC}/Modules/notifications"
	"${WK_WC}/Modules/proximity"
	"${WK_WC}/Modules/quota"
	"${WK_WC}/Modules/speech"
	"${WK_WC}/Modules/vibration"
	"${WK_WC}/Modules/webaudio"
	"${WK_WC}/Modules/webdatabase"
	"${WK_WC}/Modules/websockets"
	"${WK_WC}/accessibility"
	"${WK_WC}/bindings"
	"${WK_WC}/bindings/generic"
	"${WK_WC}/bindings/js"
	"${WK_WC}/bindings/js/specialization"
	"${WK_WC}/bridge"
	"${WK_WC}/bridge/jsc"
	"${WK_WC}/bridge/c"
	"${WK_WC}/css"
	"${WK_WC}/dom"
	"${WK_WC}/dom/default"
	"${WK_WC}/editing"
	"${WK_WC}/fileapi"
	"${WK_WC}/history"
	"${WK_WC}/html"
	"${WK_WC}/html/canvas"
	"${WK_WC}/html/forms"
	"${WK_WC}/html/parser"
	"${WK_WC}/html/shadow"
	"${WK_WC}/html/track"
	"${WK_WC}/inspector"
	"${WK_WC}/loader"
	"${WK_WC}/loader/appcache"
	"${WK_WC}/loader/archive"
	"${WK_WC}/loader/archive/mhtml"
	"${WK_WC}/loader/cache"
	"${WK_WC}/loader/icon"
	"${WK_WC}/mathml"
	"${WK_WC}/page"
	"${WK_WC}/page/animation"
	"${WK_WC}/page/scrolling"
	"${WK_WC}/page/scrolling/coordinatedgraphics"
	"${WK_WC}/platform"
	"${WK_WC}/platform/animation"
	"${WK_WC}/platform/audio"
	"${WK_WC}/platform/graphics"
	"${WK_WC}/platform/graphics/cpu/arm"
	"${WK_WC}/platform/graphics/cpu/arm/filters"
	"${WK_WC}/platform/graphics/filters"
	"${WK_WC}/platform/graphics/filters/texmap"
	"${WK_WC}/platform/graphics/harfbuzz"
	"${WK_WC}/platform/graphics/harfbuzz/ng"
	"${WK_WC}/platform/graphics/opentype"
	"${WK_WC}/platform/graphics/surfaces"
	"${WK_WC}/platform/graphics/texmap/coordinated"
	"${WK_WC}/platform/graphics/transforms"
	"${WK_WC}/platform/image-decoders"
	"${WK_WC}/platform/image-decoders/bmp"
	"${WK_WC}/platform/image-decoders/gif"
	"${WK_WC}/platform/image-decoders/ico"
	"${WK_WC}/platform/image-decoders/jpeg"
	"${WK_WC}/platform/image-decoders/png"
	"${WK_WC}/platform/image-decoders/webp"
	"${WK_WC}/platform/leveldb"
	"${WK_WC}/platform/mediastream"
	"${WK_WC}/platform/mock"
	"${WK_WC}/platform/network"
	"${WK_WC}/platform/sql"
	"${WK_WC}/platform/text"
	"${WK_WC}/platform/text/transcoder"
	"${WK_WC}/plugins"
	"${WK_WC}/rendering"
	"${WK_WC}/rendering/mathml"
	"${WK_WC}/rendering/shapes"
	"${WK_WC}/rendering/style"
	"${WK_WC}/rendering/svg"
	"${WK_WC}/storage"
	"${WK_WC}/svg"
	"${WK_WC}/svg/animation"
	"${WK_WC}/svg/graphics"
	"${WK_WC}/svg/graphics/filters"
	"${WK_WC}/svg/properties"
	"${WK_WC}/testing"
	"${WK_WC}/testing/js"
	"${WK_WC}/websockets"
	"${WK_WC}/workers"
	"${WK_WC}/xml"
	"${WK_WC}/xml/parser"
	${WK_JSC_INCLUDES}
)

set(WK_WEBKIT_INCLUDES
	"${WK_WK}/manx"
	"${WK_WK}/manx/Acagi"
	"${WK_WK}/manx/Sigre"
	"${WK_WK}/manx/TiledBuffer"
	"${WK_WK}/manx/WebCoreSupport"
	"${WK_WK}/manx/mxglue"
	"${WK_WK}/manx/src"
	"${WK_WK}/manx/webkit"
	"${WK_WK2}/UIProcess/InspectorServer"
	"${WK_DS}/WebKit2/include"
	${WK_WEBCORE_INCLUDES}
)
