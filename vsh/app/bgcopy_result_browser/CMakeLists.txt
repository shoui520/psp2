enable_language(CXX)
# SceBgCopyResultBrowser (vs0:app/NPXS10101/eboot.bin), built by Sony with SNC 3.57 in C++ on PAF
# at -O0 for its two application translation units, linked with -O2 PAF PRX loader and 3.65 crt0.
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	bgcopy_result_browser_plugin.cpp
	bgcopy_result_browser.cpp
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_start.S
	${PSP2_SRC}/toolchains/libsnc/weak_calls.c
)
target_include_directories(${PSP2_TARGET} PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub")
target_compile_definitions(${PSP2_TARGET} PRIVATE PSP2_STRIP_UNUSED)
target_link_options(${PSP2_TARGET} PRIVATE -Wl,--gc-sections -Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--undefined=sceSysmoduleUnloadModuleInternalWithArgUser -Wl,--undefined=_stop -Wl,--undefined=getargc
	-Wl,--undefined=getargv -Wl,--undefined=screenShotForwardOff -Wl,--undefined=screenShotForwardOn)
set_source_files_properties(bgcopy_result_browser_plugin.cpp bgcopy_result_browser.cpp PROPERTIES
	COMPILE_OPTIONS -O0
	COMPILE_DEFINITIONS "PAF_SHARED_PTR_EXACT_O0;PAF_VECTOR_EXACT_ITERATOR;PAF_TREE_EXACT_O0;PAF_STRING_INLINE_CHAR_COPY;PAF_INTRUSIVE_PTR_RELEASE_FN;PAF_WIDGET_SHOW_START_TRANSITION;_SCE_ATOMIC_DEFAULT_ACQREL;PAF_ALLOCATE_OUTLINE_HINT;PAF_STRING_ASSIGN_STORE_FIRST;PAF_VECTOR_RESERVE_SINGLE_EXIT")
set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit")
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x100000;PAF_PRX_LOADER_STUB_SYSMODULE")
# the sysmodule wrappers come from libSceSysmodule_stub, built without stack guards
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections")
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/weak_calls.c PROPERTIES
	COMPILE_DEFINITIONS SNC_WEAK_CALLS_ON)
