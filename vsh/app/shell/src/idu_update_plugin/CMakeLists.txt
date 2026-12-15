enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/app/common/src/bXCe/exports.yml
	sys/internal/kernel/src/vshbridge/exports.yml
)

# updater_core 3.65 extra methods (same 3.65 revision as safemode)
set(idu_updater_patch_dir "${CMAKE_CURRENT_BINARY_DIR}/updater_core_365")
file(MAKE_DIRECTORY "${idu_updater_patch_dir}")
foreach(f update_utility.h update_utility.cpp updater_core.cpp pup_controller.h pup_controller.cpp spkg_group_diff.h spkg_group_diff.cpp)
	configure_file("${PSP2_SRC}/sys/internal/usermode/src/updater_core/${f}" "${idu_updater_patch_dir}/${f}" COPYONLY)
endforeach()
execute_process(COMMAND patch -s -p1 -d "${idu_updater_patch_dir}" -i "${PSP2_SRC}/vsh/app/safemode/updater_core_safemode.patch"
	RESULT_VARIABLE idu_upd_rc ERROR_VARIABLE idu_upd_err)
if(NOT idu_upd_rc EQUAL 0)
	message(FATAL_ERROR "idu_update updater_core patch failed: ${idu_upd_err}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
	"${PSP2_SRC}/vsh/app/safemode/updater_core_safemode.patch")

set(idu_sysupd "${PSP2_SRC}/vsh/app/common/src/system_update")
set(idu_mtpr2 "${PSP2_SRC}/vsh/app/common/src/mtp/mtpr2")
set(idu_mtpcli "${PSP2_SRC}/vsh/app/common/src/mtp_client")
set(idu_updater "${PSP2_SRC}/sys/internal/usermode/src/updater_core")
set(idu_cdlg "${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog")

set(idu_updater_SOURCES
	${idu_updater_patch_dir}/updater_core.cpp
	${idu_updater}/parallel_copy_file.cpp
	${idu_updater}/parallel_operation_base.cpp
	${idu_updater}/partition_manager.cpp
	${idu_updater}/producer_consumer_channel.cpp
	${idu_updater_patch_dir}/pup_controller.cpp
	${idu_updater}/segment_analysis.cpp
	${idu_updater}/spkg_group_manager.cpp
	${idu_updater_patch_dir}/update_utility.cpp
	${idu_updater}/updater_array.cpp
	${idu_updater}/spkg_group.cpp
	${idu_updater_patch_dir}/spkg_group_diff.cpp
	${idu_updater}/spkg_group_full.cpp
	${idu_updater}/tar_archive.cpp
	${idu_updater}/memory_fat_fs.cpp
)

set(idu_mtpr2_SOURCES
	${idu_mtpr2}/mtpr2.cc
	${idu_mtpr2}/CCondvar.cc
	${idu_mtpr2}/Daemon.cc
	${idu_mtpr2}/FileBuf.cc
	${idu_mtpr2}/FileHandleTable.cc
	${idu_mtpr2}/MtpResponderHostFs.cc
	${idu_mtpr2}/MtpResponderProto2.cc
	${idu_mtpr2}/RingBuf.cc
)

psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	idu_update_plugin.cpp
	system_update_local_check.cpp
	system_update_download_pup.cpp
	${idu_sysupd}/system_update_download_updatelist.cpp
	${idu_sysupd}/system_update_file.cpp
	system_update_extract.cpp
	${idu_sysupd}/system_update_job.cpp
	${idu_sysupd}/system_update_registry.cpp
	${idu_sysupd}/system_update_updatelistprocessor.cpp
	${PSP2_SRC}/vsh/app/safemode/system_update_wordprocessor.cpp
	system_update_pup_check.cpp
	${idu_sysupd}/system_update_updatelistparser.cpp
	${idu_sysupd}/system_update_version.cpp
	${idu_cdlg}/layouts.cpp
	${idu_cdlg}/common_gui_dialog.cpp
	${idu_cdlg}/dialog.cpp
	${idu_sysupd}/system_update_mtphttpfile.cpp
	${idu_mtpr2_SOURCES}
	${idu_mtpcli}/mtp_client_lib.cpp
	${idu_mtpcli}/mtp_client_context.cpp
	${PSP2_SRC}/vsh/app/shell/shell_text_util.cpp
	${PSP2_SRC}/vsh/app/systemupdater/index_dat.cpp
	${idu_updater_SOURCES}
	${PSP2_SRC}/vsh/app/shell/src/shell_svc/src/shell_svc_telephony_client.cpp
	${PSP2_SRC}/sys/internal/usermode/src/fsutil/fs_util.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceSblSsUpdateMgr_stub/update_mgr_stub.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_io_stub.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_nvs_stub.c
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_sbl_stub.c
	${PSP2_SRC}/sys/sdk/target/src/sha256/libsha256.c
	${PSP2_SRC}/sys/sdk/target/src/sha256/sha256.S
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
)

set_source_files_properties(${idu_updater_SOURCES} PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=24
	INCLUDE_DIRECTORIES "${idu_updater_patch_dir};${idu_updater}"
	COMPILE_DEFINITIONS "PSP2_STRIP_UNUSED;UPDATER_CORE_2014;UPDATER_CORE_VSH;UPDATER_CORE_EXPAND_ERROR_TABLES;sceClibMemcpy=sceClibMemcpy_safe;sceKernelExitThread=SceThreadmgrCoredumpTime_sceKernelExitThread;SceLibKernel_A7819967=sceKernelLockLwMutex;SceLibKernel_499EA781=sceKernelUnlockLwMutex")

set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/shell_svc/src/shell_svc_telephony_client.cpp
	PROPERTIES COMPILE_DEFINITIONS TEL_CLIENT_NOINLINE_GET_DOWNLOAD_LIMIT)
set_source_files_properties(
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	PROPERTIES COMPILE_OPTIONS -Xssp=all)

set_source_files_properties(
	${PSP2_SRC}/vsh/app/safemode/system_update_wordprocessor.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=40
	COMPILE_DEFINITIONS WORDPROCESSOR_USE_CSTR_ENCODED_STRING)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/lib/libSceSblSsUpdateMgr_stub/update_mgr_stub.c
	PROPERTIES COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;UPDATE_MGR_STUB_ALL_CALLS;sceClibMemcpy=sceClibMemcpy_safe"
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections")
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_io_stub.c
	PROPERTIES COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;VSH_IO_MOUNT_NO_PATH_SIZE"
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections")
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/lib/libSceVshBridge_stub/vshbridge_nvs_stub.c
	PROPERTIES COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;UPDATER_CORE_2014"
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections")
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sha256/libsha256.c
	${PSP2_SRC}/sys/sdk/target/src/sha256/sha256.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)

set_source_files_properties(${idu_mtpr2_SOURCES} PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=40)

set_source_files_properties(
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections;-O3;-fprefetch-loop-arrays;-fno-tree-loop-distribute-patterns")
set_source_files_properties(
	${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)

target_include_directories(${PSP2_TARGET} BEFORE PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/app/common/include"
	"${PSP2_SRC}/vsh/app/common/include/common_gui_dialog"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog"
	"${PSP2_SRC}/vsh/cdlg/src/msg_dialog"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/vsh/app/common/src/system_update"
	"${PSP2_SRC}/vsh/app/common/src/mtp/mtpr2"
	"${PSP2_SRC}/vsh/app/common/src/mtp_client"
	"${PSP2_SRC}/vsh/app/shell"
	"${PSP2_SRC}/vsh/app/shell/src/shell_svc/src"
	"${PSP2_SRC}/vsh/app/safemode"
	"${PSP2_SRC}/vsh/app/systemupdater"
	"${PSP2_SRC}/sys/internal/include/updater_core"
	"${PSP2_SRC}/sys/internal/usermode/src/updater_core"
	"${PSP2_SRC}/sys/internal/usermode/src/libaes"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
)

target_compile_definitions(${PSP2_TARGET} PRIVATE
	PSP2_STRIP_UNUSED
	SYSTEM_UPDATE_IDU_EXTENSIONS
	SYSTEM_UPDATE_OVERRIDE_SAX_STUBS
	SYSTEM_UPDATE_JOB_OUTLINE_DTOR
	sceClibMemcpy=sceClibMemcpy_safe
)

target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=sceSblUsVerifyPup
	-Wl,--undefined=sceSblUsVerifyPupSegment
	-Wl,--undefined=sceSblUsVerifyPupWatermark
	-Wl,--undefined=sceSblUsVerifyPupAdditionalSign
	-Wl,--undefined=sceSblUsInspectSpackage
	-Wl,--undefined=sceSblUsGetUpdateMode
	-Wl,--undefined=sceSblUsCheckSystemIntegrity
	-Wl,--undefined=sceSblUsGetApplicableVersion
	-Wl,--undefined=sceSblUsInformUpdateStarted
	-Wl,--undefined=sceSblUsInformUpdateOngoing
	-Wl,--undefined=sceSblUsInformUpdateFinished
	-Wl,--undefined=sceSblUsSetSwInfoInt
	-Wl,--undefined=sceSblUsSetSwInfoStr
	-Wl,--undefined=sceSblUsSetSwInfoBin
)
