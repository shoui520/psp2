enable_language(CXX)
# SceBgCopyResultBrowser (vs0:app/NPXS10101/eboot.bin), built by Sony with SNC 3.57 in C++ on PAF
# at -O0 for its two application translation units, linked with -O2 PAF PRX loader and 3.65 crt0.
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	bgcopy_result_browser_plugin.cpp
	bgcopy_result_browser.cpp
	${PSP2_SRC}/vsh/paf/src/prx_loader.cpp
	${PSP2_SRC}/sys/sdk/target/src/crt0/crt0_main.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/weak_calls.c
)
target_include_directories(${PSP2_TARGET} PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/sys/internal/include")
target_compile_definitions(${PSP2_TARGET} PRIVATE PSP2_STRIP_UNUSED)
target_link_options(${PSP2_TARGET} PRIVATE -Wl,--gc-sections -Wl,--defsym=sceProcessParam=__sce_process_param)
set_source_files_properties(bgcopy_result_browser_plugin.cpp bgcopy_result_browser.cpp PROPERTIES
	COMPILE_OPTIONS -O0)
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/crt0/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit")
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x100000;PAF_PRX_LOADER_KEEP_UNLOAD")
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/libsnc/weak_calls.c PROPERTIES
	COMPILE_DEFINITIONS SNC_WEAK_CALLS_ON)
