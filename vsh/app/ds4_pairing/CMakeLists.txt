enable_language(CXX)
# SceDs4Pairing (vs0:app/NPXS10103/ds4_pairing.self), built by Sony with SNC 3.57 in C++ on PAF
# (TOOL firmware only): DualShock 4 Bluetooth pairing utility with the PAF PRX loader and the
# 3.65 SDK's start code linked in. No debug record names its source files; named by role.
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	bt_pairing.cpp
	ds4_pairing.cpp
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_start.S
	${PSP2_SRC}/toolchains/libsnc/weak_calls.c
)
target_include_directories(${PSP2_TARGET} PRIVATE "${PSP2_SRC}/vsh/paf/include" "${PSP2_SRC}/vsh/paf")
target_compile_definitions(${PSP2_TARGET} PRIVATE PSP2_STRIP_UNUSED)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--undefined=_Z24pafPrxLoaderUnloadModulejjPvjPi
	-Wl,--undefined=_stop
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv
	-Wl,--undefined=screenShotForwardOff
	-Wl,--undefined=screenShotForwardOn)
set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit")
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x400000;PAF_PRX_LOADER_KEEP_UNLOAD")
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/weak_calls.c PROPERTIES
	COMPILE_DEFINITIONS SNC_WEAK_CALLS_ON)
