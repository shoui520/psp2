# Welcome Park bundled 0.996.070 SceUlt (pd0:app/NPXS10007/sce_module/libult.suprx)
# Self-contained reimplementation for Welcome Park.
enable_language(CXX)
set(PSP2_SELF_NAME "libult.suprx")
psp2_module(wp_sce_module_libult KIND user COMPILER snc SOURCES
	src/prx_start_stop.c
	src/ult_core.cpp
)
if(TARGET wp_sce_module_libult)
	target_include_directories(wp_sce_module_libult BEFORE PRIVATE
		$<$<COMPILE_LANGUAGE:CXX>:$ENV{PSP2_SDK}/target/include>)
	target_compile_definitions(wp_sce_module_libult PRIVATE PSP2_STRIP_UNUSED)
	target_link_options(wp_sce_module_libult PRIVATE -Wl,--gc-sections)
endif()
