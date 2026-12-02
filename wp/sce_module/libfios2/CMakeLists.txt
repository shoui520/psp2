# Welcome Park bundled 0.996.070 SceLibFios2 (pd0:app/NPXS10007/sce_module/libfios2.suprx)
# Self-contained reimplementation for Welcome Park.
enable_language(CXX)
set(PSP2_SELF_NAME "libfios2.suprx")
psp2_module(wp_sce_module_libfios2 KIND user COMPILER snc SOURCES
	src/fios2_core.cpp
)
if(TARGET wp_sce_module_libfios2)
	target_include_directories(wp_sce_module_libfios2 BEFORE PRIVATE
		$<$<COMPILE_LANGUAGE:CXX>:$ENV{PSP2_SDK}/target/include>)
	target_compile_definitions(wp_sce_module_libfios2 PRIVATE PSP2_STRIP_UNUSED)
	target_link_options(wp_sce_module_libfios2 PRIVATE -Wl,--gc-sections)
endif()
