enable_language(CXX)

set(MODULE_IMPORT_NAMES
	vsh/browsercore/psp2/ScePsp2Compat/exports.yml
	vsh/browsercore/psp2/SceWebKitModule/exports.yml
	vsh/lowlayer/src/web_filtering/prx/exports.yml
)

set(LIBSNC_DIR ${PSP2_SRC}/toolchains/libsnc)
set(LIBC_CRT_DIR ${PSP2_SRC}/sys/internal/usermode/src/crt)
set(WEBVIEW_CG_DIR ${PSP2_SRC}/vsh/app/common/src/webview/cg)

set(WEBKITPROCESS_DIR ${PSP2_SRC}/vsh/browsercore/psp2/SceWebKitProcess)
set(WEBKITPROCESS_TARGET vs0_app_NPXS10084_eboot)

set(WEBKITPROCESS_CXX_SRCS
	${WEBKITPROCESS_DIR}/web_ipc_channel.cpp
	${WEBKITPROCESS_DIR}/web_ipc_message.cpp
	${WEBKITPROCESS_DIR}/web_page.cpp
	${WEBKITPROCESS_DIR}/web_view_callback.cpp
	${WEBKITPROCESS_DIR}/main.cpp
	${WEBKITPROCESS_DIR}/web_filtering.cpp
	${WEBKITPROCESS_DIR}/web_tilebackend_painter.cpp
	${WEBKITPROCESS_DIR}/web_tilebackend_pool.cpp
	${WEBKITPROCESS_DIR}/web_tilebackend_bitmap_pool.cpp
)

psp2_module(vs0_app_NPXS10084_eboot KIND user COMPILER snc SOURCES
	${WEBKITPROCESS_CXX_SRCS}
	${WEBKITPROCESS_DIR}/user_malloc.c
	${LIBC_CRT_DIR}/crt0_main.c
	${LIBC_CRT_DIR}/crt0_start.S
	${WEBVIEW_CG_DIR}/programs.S
	${LIBSNC_DIR}/i32ops.c
	${LIBSNC_DIR}/aeabi_div0.c
	${LIBSNC_DIR}/pure_virt.c
	${LIBSNC_DIR}/error.c
	${LIBSNC_DIR}/weak_calls.c
)

# the process and thread names
target_compile_definitions(vs0_app_NPXS10084_eboot PRIVATE WEBKITPROCESS_MINI=1)

include(${WEBKITPROCESS_DIR}/webkitprocess.cmake)
