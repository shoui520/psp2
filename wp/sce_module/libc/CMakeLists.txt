# Welcome Park bundled SceLibc (pd0:app/NPXS10007/sce_module/libc.suprx)
wp_module(wp_libc KIND user COMPILER snc SELF_NAME libc.suprx SOURCES
	src/prx_start.c
	src/setjmp.S
	src/heap.c
	src/string_ctype.c
	src/stdio_time.c
	src/libm.c
	src/libstdcxx.cpp
	../../sdk/runtime.c
	../../sdk/cxxabi_rtti.cpp
)
target_compile_options(wp_libc PRIVATE
	$<$<COMPILE_LANGUAGE:CXX>:-Xc+=exceptions>)
target_compile_definitions(wp_libc PRIVATE PSP2_STRIP_UNUSED)
target_link_options(wp_libc PRIVATE -Wl,--gc-sections)
