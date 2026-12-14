# SceDbRecoveryPlugin was built with SNC. SceCommonGuiDialog is imported, not linked.
enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/app/common/src/meta_gen/MDGenerator/exports.yml
	vsh/app/common/src/dbutil/exports.yml
	vsh/app/common/src/sqlite/exports.yml
	sys/internal/usermode/src/bXCe/exports.yml
	sys/internal/usermode/src/ini_file_processor/exports.yml
	sys/internal/usermode/src/common_gui_dialog/exports.yml
)
set(dbr_auth_reset ${PSP2_SRC}/vsh/app/shell/src/auth_reset_plugin)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	dbrecovery_module.cpp
	dbrecovery_plugin.cpp
	dbrecovery_context.cpp
	dbrecovery_sequence.cpp
	dbrecovery_dialog.cpp
	dbrecovery_database.cpp
	dbrecovery.cpp
	dbrecovery_factory.cpp
	dbrecovery_recoverer.cpp
	dbrecovery_recoverer_media.cpp
	dbrecovery_recoverer_contacts.cpp
	dbrecovery_recoverer_messages.cpp
	dbrecovery_recoverer_music.cpp
	dbrecovery_recoverer_photo.cpp
	dbrecovery_recoverer_video.cpp
	dbrecovery_recoverer_calendar.cpp
	dbrecovery_promoter_app.cpp
	dbrecovery_config.cpp
	dbrecovery_folder_icon.cpp
	dbrecovery_livearea.cpp
	dbrecovery_setup.cpp
	dbrecovery_setup_refresh.cpp
	dbrecovery_template.cpp
	mg_video_promoter.cpp
	mg_video_promoter_impl.cpp
	dbrecovery_init_array.cpp
	../filecopy/filecopy.cpp
	../filecopy/filecopy_mempool.cpp
	../filecopy/filecopy_replicator.cpp
	${PSP2_SRC}/vsh/app/shell/src/dbsetup/dbsetup_lib.cpp
	${PSP2_SRC}/vsh/app/shell/src/dbsetup/dbsetup_common.cpp
	${PSP2_SRC}/vsh/app/shell/src/dbsetup/dbrecovery_lib.cpp
	${PSP2_SRC}/vsh/app/shell/src/dbsetup/dbrecovery_state.cpp
	value_cipher.cpp
	aes_cipher.cpp
	block_cipher.cpp
	${PSP2_SRC}/vsh/app/shell/src/dbsetup/id_dat_manager.cpp
	${PSP2_SRC}/vsh/app/shell/src/dbsetup/id_dat.cpp
	${PSP2_SRC}/vsh/app/shell/src/sysupchk_plugin/sysupchk_plugin.cpp
	${PSP2_SRC}/vsh/app/shell/src/applauncher_plugin/src/icon_capture_manager.cpp
	${PSP2_SRC}/vsh/app/shell/shell_text_util.cpp
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_file.cpp
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_registry.cpp
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_version.cpp
	${PSP2_SRC}/sys/internal/usermode/src/updater_core/updater_core.cpp
	${PSP2_SRC}/sys/internal/usermode/src/updater_core/update_utility.cpp
	${PSP2_SRC}/sys/internal/usermode/src/updater_core/pup_controller.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/theme_param.cpp
	${PSP2_SRC}/vsh/app/common/src/format_util/format_partition.c
	${PSP2_SRC}/sys/internal/kernel/src/appmgr/fat_format.c
	${PSP2_SRC}/sys/internal/usermode/src/fsutil/partition.c
	${PSP2_SRC}/vsh/app/common/src/console_info/console_info_file.cpp
	${PSP2_SRC}/vsh/app/common/src/console_info/console_info_int.cpp
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/libSceSblSsUpdateMgr_stub/update_mgr_stub.c
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_io_stub.c
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_format_stub.c
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_sbl_stub.c
	${PSP2_SRC}/sys/sdk/target/src/sfmt19937/sfmt19937.S
	${PSP2_SRC}/sys/sdk/target/src/aes/libaes.c
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/sdk/target/src/aes/aes.S
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr1.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
)
set_source_files_properties(
	${PSP2_SRC}/sys/internal/kernel/src/appmgr/fat_format.c
	PROPERTIES
	COMPILE_DEFINITIONS "memset=sceClibMemset;memcpy=sceClibMemcpy_safe"
	COMPILE_OPTIONS "-UFW_DEBUG;-DFW_DEBUG=1;-DFAT_FORMAT_USER_KEEP_INLINE;-include;${dbr_auth_reset}/auth_reset_fat_compat.h;-Xautoinlinesize=0;-Xrelaxalias=0")
set_source_files_properties(
	${PSP2_SRC}/sys/internal/usermode/src/fsutil/partition.c
	PROPERTIES
	COMPILE_DEFINITIONS "memset=sceClibMemset;memcpy=sceClibMemcpy_safe"
	COMPILE_OPTIONS "-UFW_DEBUG;-DFW_DEBUG=1;-DFAT_FORMAT_USER_KEEP_INLINE;-include;${dbr_auth_reset}/auth_reset_fat_compat.h;-Xautoinlinesize=0;-Xrelaxalias=0")
# the SDK's stub and AES libraries (built with GCC 4.8 and GNU AS, linked whole)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/libSceSblSsUpdateMgr_stub/update_mgr_stub.c
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_io_stub.c
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_format_stub.c
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_sbl_stub.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder")
# this plugin's devkit build has no debug network tick wrapper
set_property(SOURCE
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_format_stub.c
	APPEND PROPERTY COMPILE_DEFINITIONS VSHBRIDGE_STUB_NO_DEBUG_TICK)
# the VSH's update manager library: packed chunks, and the checked copy
set_property(SOURCE
	${PSP2_SRC}/sys/sdk/target/src/libSceSblSsUpdateMgr_stub/update_mgr_stub.c
	APPEND PROPERTY COMPILE_DEFINITIONS "UPDATE_MGR_STUB_VSH;sceClibMemcpy=sceClibMemcpy_safe")
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/aes/libaes.c
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder")
# libSceAes as Sony built it: GCC -O3 with loop prefetching and no memcpy loop distribution.
set_property(SOURCE ${PSP2_SRC}/sys/sdk/target/src/aes/libaes.c APPEND PROPERTY COMPILE_OPTIONS
	-O3 -fprefetch-loop-arrays -fno-tree-loop-distribute-patterns)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sfmt19937/sfmt19937.S
	${PSP2_SRC}/sys/sdk/target/src/aes/aes.S
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)
# this libsnc's 64-bit helpers carry stack guards
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	PROPERTIES COMPILE_OPTIONS -Xssp=all)
# updater_core sources, as in the shell
set_source_files_properties(
	${PSP2_SRC}/sys/internal/usermode/src/updater_core/updater_core.cpp
	${PSP2_SRC}/sys/internal/usermode/src/updater_core/update_utility.cpp
	${PSP2_SRC}/sys/internal/usermode/src/updater_core/pup_controller.cpp
	PROPERTIES COMPILE_DEFINITIONS "PSP2_STRIP_UNUSED;UPDATER_CORE_2014;UPDATER_CORE_VSH;sceClibMemcpy=sceClibMemcpy_safe;SceLibKernel_A7819967=sceKernelLockLwMutex;SceLibKernel_499EA781=sceKernelUnlockLwMutex")
# as in the shell: Sony's callers of these files' functions are in other files
set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/dbsetup/dbrecovery_lib.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0)
# SNC's inlining budget: IsMemoryCardChanged goes into CheckAndSyncMemoryCard, the larger members stay out of line
set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/dbsetup/id_dat_manager.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=28)
target_include_directories(${PSP2_TARGET} BEFORE PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/src"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/app/common/src/format_util"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/vsh/app/shell"
	"${PSP2_SRC}/vsh/app/shell/src"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/vsh/cdlg/src/msg_dialog"
	"${PSP2_SRC}/sys/internal/kernel/src/appmgr"
	"${PSP2_SRC}/sys/internal/usermode/src"
	"${PSP2_SRC}/sys/internal/usermode/src/fsutil"
	"${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog"
)
target_compile_definitions(${PSP2_TARGET} PRIVATE PSP2_STRIP_UNUSED UPDATE_MGR_STUB_ALL_CALLS VSH_IO_MOUNT_NO_PATH_SIZE CONSOLE_INFO_ENABLE_READ DBRECOVERY_LOCAL= SYSUPCHK_LOCAL=)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=__aeabi_unwind_cpp_pr0
	-Wl,--undefined=__aeabi_unwind_cpp_pr1
	# the updater's empty constructors and destructors, which Sony's link kept without a caller
	-Wl,--undefined=_ZN13UpdateUtilityC2Ev
	-Wl,--undefined=_ZN13UpdateUtilityD2Ev
	-Wl,--undefined=_ZN13PupControllerC2Ev
)
