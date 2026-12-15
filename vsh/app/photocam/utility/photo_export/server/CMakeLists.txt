enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	photo_export_main.cpp
	convert_dxt1_job.cpp
	photo_export_perf_timer.cpp
	photo_export_server.cpp
	photo_export_manager.cpp
	mpo_parser.c
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_start.S
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
)
target_include_directories(${PSP2_TARGET} PRIVATE
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/lowlayer/src/ipmi"
)
target_compile_definitions(${PSP2_TARGET} PRIVATE PSP2_STRIP_UNUSED)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--undefined=_Z24pafPrxLoaderUnloadModulejjPvjPi
	-Wl,--undefined=_stop
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv)
# Keep ConvertDxt1Job::getMpoImageOffset out-of-line in Run() like Sony
set_source_files_properties(convert_dxt1_job.cpp PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0xA80000;PAF_PRX_LOADER_KEEP_UNLOAD"
)
set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit"
)
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i32ops.c PROPERTIES
	COMPILE_DEFINITIONS "LIBSNC_OMIT_UMOD"
)
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c PROPERTIES
	COMPILE_DEFINITIONS "LIBSNC_OMIT_LDIV0"
)
