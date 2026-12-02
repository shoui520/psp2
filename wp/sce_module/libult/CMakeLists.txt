# Welcome Park bundled SceUlt (pd0:app/NPXS10007/sce_module/libult.suprx)
wp_module(wp_libult KIND user COMPILER snc SELF_NAME libult.suprx SOURCES
	src/prx_start_stop.c
	src/ult_core.cpp
	../../sdk/runtime.c
)
target_include_directories(wp_libult BEFORE PRIVATE
	$<$<COMPILE_LANGUAGE:CXX>:$ENV{PSP2_SDK}/target/include>)
target_compile_definitions(wp_libult PRIVATE PSP2_STRIP_UNUSED)
target_link_options(wp_libult PRIVATE -Wl,--gc-sections)
