# Welcome Park bundled SceLibFios2 (pd0:app/NPXS10007/sce_module/libfios2.suprx)
wp_module(wp_libfios2 KIND user COMPILER snc SELF_NAME libfios2.suprx SOURCES
	src/fios2_core.cpp
	../../sdk/runtime.c
)
target_include_directories(wp_libfios2 BEFORE PRIVATE
	$<$<COMPILE_LANGUAGE:CXX>:$ENV{PSP2_SDK}/target/include>)
target_compile_definitions(wp_libfios2 PRIVATE PSP2_STRIP_UNUSED)
target_link_options(wp_libfios2 PRIVATE -Wl,--gc-sections)
