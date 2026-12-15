enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/app/common/src/dbutil/exports.yml
	vsh/app/shell/src/trigger_util/exports.yml
	vsh/app/shell/src/liblocation/src/location_internal/exports.yml
)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	location_recorder.cpp
	main.cpp
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_start.S
	trigger_util.cpp
	../near_common/near_common_util.cpp
	../near_common/near_common_ext.cpp
	../near_common/preservation_inifile.cpp
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/memory.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/scanner.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/string.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/file.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/temp_file.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/buffered_file.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/processor.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/exports.cpp
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
)
target_include_directories(${PSP2_TARGET} PRIVATE
	"${PSP2_SRC}"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/vsh/app/common/src/dbutil"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/sys/sdk/target/include"
	"${PSP2_SRC}/sys/internal/include"
)
target_compile_definitions(${PSP2_TARGET} PRIVATE
	PSP2_STRIP_UNUSED
	INI_FILE_PROCESSOR_STATIC
)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--defsym,ScePafStdc__Znwj=_Znwj
	-Wl,--defsym,ScePafStdc__ZdlPv=_ZdlPv
	-Wl,--undefined=_Z24pafPrxLoaderUnloadModulejjPvjPi
	-Wl,--undefined=_stop
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv
	-Wl,--undefined=_ZN11near_common12AppDataMount15ReleaseInstanceEv
)
# Keep near_common::existsFile out-of-line in isFormatting() like Sony
set_source_files_properties(../near_common/near_common_ext.cpp PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=16)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x100000;PAF_PRX_LOADER_KEEP_UNLOAD"
)
set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit"
)
