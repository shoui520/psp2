enable_language(CXX)
# fake_package_installer_spa (vs0:app/NPXS10082/spawn.self), built by Sony with SNC 3.57 in C++
# (Dinkumware std::string) with the 3.65 SDK's start code linked in.
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	spawn.cpp
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_start.S
	${PSP2_SRC}/toolchains/libsnc/weak_calls.c
)
target_include_directories(${PSP2_TARGET} BEFORE PRIVATE $ENV{PSP2_SDK}/target/include)
target_compile_definitions(${PSP2_TARGET} PRIVATE PSP2_STRIP_UNUSED)
# The original carries spawnNoop, the crt0 helpers _stop/getargc/getargv and SNC's weak-call
# forwarding function although nothing calls them (only _start is exported); root them at link
# time so --gc-sections keeps them, as in grief_report_dialog/bg and system_settings_core.
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--undefined=_Z9spawnNoopv
	-Wl,--undefined=_stop
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv
	-Wl,--undefined=screenShotForwardOff
)
set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011")
