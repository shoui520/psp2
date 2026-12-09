# SceGameCardInstallerPlugin was built with SNC. PARTIAL: the plugin's own pages and jobs are
# not written yet; the file copy library (vsh/app/common/src/filecopy) is.
enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
)
set(gci_filecopy ../../common/src/filecopy)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	gamecard_installer_plugin.cpp
	gamecard_app_installer.cpp
	gamecard_ac_installer.cpp
	appdata_dirname_cell_source.cpp
	appdata_dirname_item_visualizer.cpp
	gamecard_installer_sfo.cpp
	gamecard_installer_util.cpp
	gamecard_installer_devinfo.cpp
	job_app_inst_finalize.cpp
	job_app_inst_initialize.cpp
	job_calc_size.cpp
	job_install_from_game_card.cpp
	job_ac_inst_exec_install.cpp
	job_ac_inst_check_exist.cpp
	job_ac_inst_initialize.cpp
	job_ac_init_prepare_initialize.cpp
	job_ac_inst_term_process.cpp
	${gci_filecopy}/filecopy.cpp
	${gci_filecopy}/filecopy_mempool.cpp
	${gci_filecopy}/filecopy_replicator.cpp
	${PSP2_SRC}/vsh/app/shell/shell_text_util.cpp
	${PSP2_SRC}/vsh/app/shell/sfo.cpp
	${PSP2_SRC}/vsh/app/shell/src/npdrm_package/npdrm_syscalls.cpp
	${PSP2_SRC}/vsh/app/shell/vshbridge_wrappers.c
	${PSP2_SRC}/vsh/app/shell/src/filelist/basic_segment_source.cpp
	${PSP2_SRC}/vsh/app/shell/src/filelist/basic_visualizer.cpp
	${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog/layouts.cpp
	${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog/error_dialog.cpp
	${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog/common_gui_dialog.cpp
	${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog/dialog.cpp
	${PSP2_SRC}/vsh/app/common/src/console_info/console_info_file.cpp
	${PSP2_SRC}/vsh/app/common/src/console_info/console_info_int.cpp
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr1.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
)
target_include_directories(${PSP2_TARGET} BEFORE PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/src"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/vsh/app/shell"
	"${PSP2_SRC}/vsh/app/shell/src"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/vsh/cdlg/src/msg_dialog"
	"${PSP2_SRC}/sys/internal/usermode/src"
	"${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog"
)
target_compile_definitions(${PSP2_TARGET} PRIVATE PSP2_STRIP_UNUSED CONSOLE_INFO_ENABLE_READ)
# the syscall wrappers come from stub libraries built without stack guards
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/vshbridge_wrappers.c
	PROPERTIES COMPILE_DEFINITIONS "VSHBRIDGE_WRAPPERS_NO_DIV0;PSP2_COMPILER_GCC48"
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections")
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/src/npdrm_package/npdrm_syscalls.cpp
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections")
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	PROPERTIES COMPILE_DEFINITIONS LIBSNC_OMIT_MODULO)
# this libsnc's 64-bit helpers carry stack guards
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	PROPERTIES COMPILE_OPTIONS -Xssp=all)
# statically linked helper sources whose internal functions Sony kept out of line (as in SceShell)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/sfo.cpp
	PROPERTIES COMPILE_DEFINITIONS SFO_SORT_ENTRIES_INLINE
	COMPILE_OPTIONS "-Xautoinlinesize=0;-Xrelaxalias=1")
# the plugin's own sources count shared pointers without barriers (the libraries linked in do not)
set_source_files_properties(gamecard_installer_plugin.cpp gamecard_app_installer.cpp
	gamecard_installer_util.cpp appdata_dirname_cell_source.cpp gamecard_installer_sfo.cpp
	appdata_dirname_item_visualizer.cpp gamecard_installer_devinfo.cpp job_app_inst_finalize.cpp
	job_calc_size.cpp job_app_inst_initialize.cpp job_install_from_game_card.cpp
	job_ac_inst_exec_install.cpp job_ac_inst_check_exist.cpp
	job_ac_init_prepare_initialize.cpp job_ac_inst_term_process.cpp
	job_ac_inst_initialize.cpp
	PROPERTIES COMPILE_DEFINITIONS PAF_SHARED_PTR_RELAXED)
# Sony's link dropped what nothing reaches (psp2ld --strip-unused); the dialog library's text
# formatter is the shell's here (one function under two names)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=_Z15MsgDialogFormatPKwS0_S0_S0_S0_S0_S0_S0_S0_S0_S0_S0_=_Z15shellFormatTextPKwS0_S0_S0_S0_S0_S0_S0_S0_S0_S0_S0_
	-Wl,--undefined=__aeabi_unwind_cpp_pr0
	-Wl,--undefined=__aeabi_unwind_cpp_pr1
	# the NpDrm wrappers Sony's link kept without a caller
	-Wl,--undefined=sceNpDrmCheckActData
	-Wl,--undefined=sceNpDrmRemoveActData
	-Wl,--undefined=sceNpDrmGetRifInfo
	-Wl,--undefined=sceNpDrmGetRifName
	-Wl,--undefined=sceNpDrmGetRifNameForInstall
	-Wl,--undefined=sceNpDrmCheckDrmReset
	-Wl,--undefined=sceNpDrmPresetRifProvisionalFlag
)
