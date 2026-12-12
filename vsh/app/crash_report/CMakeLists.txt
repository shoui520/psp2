# SceCrashReport (vs0:app/NPXS10077/eboot.bin)
# Crash report UI and CorefileUploader, built by Sony with SNC 3.57 (-O2 -Xthumb).
enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/cdlg/src/npeula_dialog/state_check.imports.yml
	vsh/app/common/src/dbutil/exports.yml
)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	crash_report_app.cpp
	mode_manager.cpp
	confirmation_mode.cpp
	eula_mode.cpp
	result_mode.cpp
	top_mode.cpp
	upload_mode.cpp
	${PSP2_SRC}/sys/sdk/target/src/crt0/crt0_main.c
	${PSP2_SRC}/sys/sdk/target/src/crt0/crt0_start.S
	${PSP2_SRC}/vsh/paf/src/prx_loader.cpp
	corefile_uploader.cpp
	dev_corefile_uploader.cpp
	retail_corefile_uploader.cpp
	caf_crypto_helper.cpp
	http_connection_manager.cpp
	crepo_config.cpp
	uploader_base.cpp
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr1.c
	${PSP2_SRC}/sys/sdk/target/src/libSceSysmodule_stub/sysmodule_internal_arg.c
	${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog/layouts.cpp
	${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog/common_gui_dialog.cpp
	${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog/dialog.cpp
	${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog/error_dialog.cpp
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog/msg_dialog_util.cpp
	vshbridge_coredump.c
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_g.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_impl_g.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appdb.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_listener.cpp
)
target_include_directories(${PSP2_TARGET} BEFORE PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf/src"
	"${PSP2_SRC}/sys/sdk/target/src/libSceSysmodule_stub"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/app/shell"
	"${PSP2_SRC}/vsh/app/shell/src"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/vsh/cdlg/src/msg_dialog"
	"${PSP2_SRC}/sys/internal/usermode/src"
	"${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog"
	"${PSP2_SRC}/sys/sdk/target/include"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
)
target_compile_definitions(${PSP2_TARGET} PRIVATE
	PSP2_STRIP_UNUSED
	PAF_V3_ALWAYS_INLINE
)
target_compile_options(${PSP2_TARGET} PRIVATE
	$<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti>
)
# Sony kept these files' small helpers, accessors and constructors out of line
set_source_files_properties(http_connection_manager.cpp crepo_config.cpp uploader_base.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=0"
)
# the layout tables' empty IDParam is built by an out-of-line constructor
set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog/layouts.cpp
	PROPERTIES COMPILE_DEFINITIONS PAF_IDPARAM_NOINLINE_DEFAULT)
# this module's libsnc was built with every function guarded
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	PROPERTIES COMPILE_OPTIONS -Xssp=all)
# the syscall wrappers come from stub libraries built without stack guards
set_source_files_properties(vshbridge_coredump.c ${PSP2_SRC}/sys/sdk/target/src/libSceSysmodule_stub/sysmodule_internal_arg.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections"
)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x400000;PAF_PRX_LOADER_STUB_SYSMODULE"
)
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/crt0/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit"
)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--undefined=sceSysmoduleUnloadModuleInternalWithArgUser
	-Wl,--undefined=_stop
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv
	-Wl,--undefined=__aeabi_unwind_cpp_pr0
	-Wl,--undefined=__aeabi_unwind_cpp_pr1
)
