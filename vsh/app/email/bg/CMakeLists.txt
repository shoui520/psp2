# SceEmailBg (vs0:app/NPXS10073/eboot.bin)
# Background mail sync/send/clean daemon for Email (NPXS10072), built with SNC 3.57.
enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/app/common/src/sqlite/exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
	vsh/app/email/engine/exports.yml
)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	email_bg.cpp
	../common/email_engine_client.cpp
	../common/email_livearea.cpp
	../common/email_id_util.cpp
	${PSP2_SRC}/vsh/app/common/src/lsdb_new_event/lsdb_new_event.cpp
	${PSP2_SRC}/vsh/app/common/src/locale_format/locale_format.cpp
	${PSP2_SRC}/vsh/app/common/src/console_info/console_info_int.cpp
	${PSP2_SRC}/vsh/app/common/src/console_info/console_info_file.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/memory.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/scanner.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/string.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/file.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/temp_file.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/buffered_file.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/processor.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/exports.cpp
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_start.S
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
)
target_include_directories(${PSP2_TARGET} PRIVATE
	"${PSP2_SRC}"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf/src"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/sys/sdk/target/include"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub"
)
target_compile_definitions(${PSP2_TARGET} PRIVATE
	PSP2_STRIP_UNUSED
	CONSOLE_INFO_ENABLE_READ
	INI_FILE_PROCESSOR_STATIC
)
target_compile_options(${PSP2_TARGET} PRIVATE
	$<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti>
)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--defsym,ScePafStdc__Znwj=_Znwj
	-Wl,--defsym,ScePafStdc__ZdlPv=_ZdlPv
	-Wl,--undefined=sceSysmoduleUnloadModuleInternalWithArgUser
	-Wl,--undefined=sceSha1BlockInit
	-Wl,--undefined=_stop
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv
)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x20000;PAF_PRX_LOADER_STUB_SYSMODULE"
)
# the sysmodule wrappers come from libSceSysmodule_stub, built without stack guards
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections")
set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;SCE_CRT0_NO_PRELOAD;exit=sce_paf_private_exit"
)
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections;-fno-unwind-tables"
)
set_source_files_properties(${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
)
# this libsnc's 64-bit helpers carry stack guards
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i64ops.c
	PROPERTIES COMPILE_OPTIONS -Xssp=all)
# the ini library's file and export sources: IniFile's base-object constructor and the
# processor's deleting destructor call the complete ones instead of copying them
set_source_files_properties(
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/file.cpp
	${PSP2_SRC}/vsh/app/common/src/ini_file_processor/exports.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=15)
# Sony called the notification out of line
set_source_files_properties(email_bg.cpp PROPERTIES COMPILE_OPTIONS
	-Xnoinline=_Z30emailBgSendNewMailNotificationv)
