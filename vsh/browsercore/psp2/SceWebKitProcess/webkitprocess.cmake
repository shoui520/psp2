# SceWebKitProcess and SceWebKitProcessMini are one program built twice: the settings both
# targets share, applied to ${WEBKITPROCESS_TARGET}.

# The tile backend's GPU programs, compiled from their Cg source.
include(${PSP2_SRC}/vsh/paf/cg/cg.cmake)
psp2_paf_cg(${WEBKITPROCESS_TARGET} ${WEBVIEW_CG_DIR})

target_compile_definitions(${WEBKITPROCESS_TARGET} PRIVATE
	PSP2_STRIP_UNUSED
	sceClibMemcpy=sceClibMemcpy_safe
)

target_include_directories(${WEBKITPROCESS_TARGET} BEFORE PRIVATE
	$ENV{PSP2_SDK}/target/include
	$ENV{PSP2_SDK}/target/include_common
)

target_include_directories(${WEBKITPROCESS_TARGET} PRIVATE
	${WEBKITPROCESS_DIR}
	${PSP2_SRC}/sys/internal/usermode/src
	${PSP2_SRC}/sys/internal/include/webcore
	${PSP2_SRC}/sys/internal/include/webcore/psp2-compat
	${PSP2_SRC}/contrib/sce-webkit-361/Source/WebKit/manx
	${PSP2_SRC}/contrib/dlmalloc-2.8.6
)

set_source_files_properties(${WEBKITPROCESS_CXX_SRCS} PROPERTIES
	COMPILE_OPTIONS "-fno-rtti;-fno-exceptions"
)

# Helpers Sony's build keeps out of line.
set_property(SOURCE ${WEBKITPROCESS_DIR}/web_ipc_message.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN2BG16WebIpcCreatePageC2EiiPKvib
)
set_property(SOURCE ${WEBKITPROCESS_DIR}/web_page.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN2BG7WebPage11SendMessageEPNS_13WebIpcMessageEi
)
set_property(SOURCE ${WEBKITPROCESS_DIR}/web_view_callback.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN2BG15WebViewCallback17FindPageByWebViewEPN6MXGlue7WebViewE+_ZN2BG15WebViewCallback7HasPageEPNS_7WebPageE+_ZN2BG15WebViewCallback10ClearPagesEv+_ZN2BG15WebViewCallback12FindPageByIdEi
)
set_property(SOURCE ${WEBKITPROCESS_DIR}/main.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_Z20SetLaunchEnvironmentv
)
set_property(SOURCE ${WEBKITPROCESS_DIR}/web_filtering.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_Z12SetSubStatusP31WebViewJavaScriptObjectDelegate+_Z11GetDeviceIdPc
)

set_source_files_properties(
	${LIBC_CRT_DIR}/crt0_main.c
	${LIBC_CRT_DIR}/crt0_start.S PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;SCE_CRT0_LIBC_TLS;sce_paf_private_atexit=__cxa_set_dso_handle_main"
)

set_source_files_properties(
	${LIBSNC_DIR}/pure_virt.c PROPERTIES
	COMPILE_OPTIONS "-Xblxcall=1"
)

set_source_files_properties(${LIBSNC_DIR}/error.c PROPERTIES
	LANGUAGE CXX
	COMPILE_OPTIONS "-Tp;-fno-rtti;-fno-exceptions;-Xblxcall=1"
)

set_source_files_properties(${LIBSNC_DIR}/weak_calls.c PROPERTIES
	COMPILE_DEFINITIONS SNC_WEAK_CALLS_ON
)

target_link_options(${WEBKITPROCESS_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv
	-Wl,--undefined=_stop
	-Wl,--undefined=screenShotForwardOff
	-Wl,--undefined=screenShotForwardOn
	-Wl,--undefined=atexit
	-Wl,--undefined=at_quick_exit
	-Wl,--undefined=g_tilebackend_color_f_gxp
	-Wl,--undefined=g_tilebackend_texture_f_gxp
	-Wl,--undefined=g_tilebackend_v_gxp
)
