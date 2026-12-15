# SceOnlineStoragePlugin (vs0:vsh/online_storage/online_storage_plugin.suprx), built with SNC.
enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/cdlg/src/npeula_dialog/state_check.imports.yml
	vsh/app/common/src/bXCe/exports.yml
)
set(os_zlib ${PSP2_SRC}/contrib/zlib-1.2.5)
set(os_br ${PSP2_SRC}/vsh/app/common/src/host_collabo/backup_restore)

psp2_module(vs0_vsh_online_storage_online_storage_plugin KIND user COMPILER snc SOURCES
	online_storage_plugin.cpp
	src/online_storage_util.cpp
	src/online_storage_controller.cpp
	src/online_storage_main_dialog.cpp
	src/online_storage_join_dialog.cpp
	src/job_auto_upload_setting.cpp
	src/job_download_exec.cpp
	src/job_init_prepare.cpp
	src/job_plus_member_check.cpp
	src/job_restore_local_backup.cpp
	src/job_signin_check.cpp
	src/job_signup_check.cpp
	src/job_sync_net_connect.cpp
	src/job_term_process.cpp
	src/job_upload_exec.cpp
	src/online_storage_confirm_dialog.cpp
	src/plus_savedata_exec.cpp
	src/plus_auto_upload_app.cpp
	src/plus_auto_upload_sd.cpp
	src/plus_local_backup.cpp
	src/directory_archive.cpp
	src/directory_archive_create_buf.cpp
	src/directory_archive_extract_buf.cpp
	src/plus_file_copy.cpp
	${os_br}/backup_restore_ring_buffer.cpp
	${os_br}/backup_restore_tar_header.cpp
	${os_zlib}/inflate.c
	${os_zlib}/inffast.c
	${os_zlib}/inftrees.c
	${PSP2_SRC}/sys/internal/usermode/src/libhttp/zlib/checksum.c
	${PSP2_SRC}/sys/internal/usermode/src/libhttp/zlib/checksum_neon.S
	${os_zlib}/zutil.c
	${os_zlib}/deflate.c
	${os_zlib}/trees.c
	${PSP2_SRC}/vsh/app/shell/sfo.cpp
	src/plus_vshbridge.c
	${PSP2_SRC}/sys/internal/usermode/src/driver_us/fios.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/ces_context.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/ces_ucs_context.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/ces_ucs_callback.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF32_UTF8.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF8.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/Str_UTF8_UCS2.c
	${PSP2_SRC}/vsh/app/shell/shell_text_util.cpp
	${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/furl_stack.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/layouts.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/error_dialog.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/list_dialog_param.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/common_gui_dialog.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/dialog.cpp
	${PSP2_SRC}/vsh/app/common/src/console_info/console_info_file.cpp
	${PSP2_SRC}/vsh/app/common/src/console_info/console_info_int.cpp
	src/np_ubs.cpp
	src/np_ubs_client.cpp
	${PSP2_SRC}/vsh/app/shell/src/np/community/np_community_xml.cpp
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/sdk/target/src/md5/libmd5.c
	${PSP2_SRC}/sys/sdk/target/src/md5/md5.S
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i64mod.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
)

target_include_directories(vs0_vsh_online_storage_online_storage_plugin BEFORE PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/src"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/vsh/app/shell"
	"${PSP2_SRC}/vsh/app/shell/src"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/vsh/cdlg/src/msg_dialog"
	"${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog"
	"${PSP2_SRC}/sys/internal/usermode/src"
	${os_zlib}
	"${PSP2_SRC}/cmake/compat/zlib"
)

target_compile_definitions(vs0_vsh_online_storage_online_storage_plugin PRIVATE
	PSP2_STRIP_UNUSED
	CONSOLE_INFO_ENABLE_READ
	sceClibMemcpy=sceClibMemcpy_safe
)

set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/sdk/target/src/md5/libmd5.c
	${PSP2_SRC}/sys/internal/usermode/src/driver_us/fios.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)
set_source_files_properties(
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/sdk/target/src/md5/md5.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
)
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i32ops.c
	PROPERTIES COMPILE_DEFINITIONS LIBSNC_OMIT_MODULO
)
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i64mod.c
	PROPERTIES COMPILE_OPTIONS -Xssp=all
)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/sfo.cpp
	PROPERTIES COMPILE_DEFINITIONS SFO_SORT_ENTRIES_INLINE
	COMPILE_OPTIONS "-Xautoinlinesize=0;-Xrelaxalias=1"
)
set_source_files_properties(${os_zlib}/zutil.c PROPERTIES
	COMPILE_OPTIONS "-include;${os_br}/zlib_weak_alloc.h"
)
set_source_files_properties(${os_br}/backup_restore_tar_header.cpp PROPERTIES
	COMPILE_DEFINITIONS DIRECTORY_ARCHIVE_QUIET_DUMP
)
set_source_files_properties(${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/furl_stack.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=28"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/src/np/community/np_community_xml.cpp PROPERTIES
	COMPILE_DEFINITIONS NP_COMMUNITY_INLINE_BASE64_ENCODE
	COMPILE_OPTIONS "-Xautoinlinesize=0"
)
set_source_files_properties(
	online_storage_plugin.cpp
	src/np_ubs.cpp src/np_ubs_client.cpp src/directory_archive.cpp src/plus_local_backup.cpp src/plus_auto_upload_app.cpp src/plus_auto_upload_sd.cpp src/plus_savedata_exec.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=0"
)

target_link_options(vs0_vsh_online_storage_online_storage_plugin PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=_Z15MsgDialogFormatPKwS0_S0_S0_S0_S0_S0_S0_S0_S0_S0_S0_=_Z15shellFormatTextPKwS0_S0_S0_S0_S0_S0_S0_S0_S0_S0_S0_
	-Wl,--defsym=sce_paf_printf_dummy=sceClibPrintf
	-Wl,--undefined=__aeabi_unwind_cpp_pr0
	-Wl,--undefined=__aeabi_unwind_cpp_pr1
	-Wl,--undefined=__moddi3
	-Wl,--undefined=sceMd5Digest
	-Wl,--undefined=sceFiosOverlayAddForProcess02
	-Wl,--undefined=sceFiosOverlayRemoveForProcess02
	-Wl,--undefined=sceFiosOverlayGetInfoForProcess02
	-Wl,--undefined=sceFiosOverlayModifyForProcess02
	-Wl,--undefined=sceFiosOverlayGetList02
	-Wl,--undefined=sceFiosOverlayResolveSync02
	-Wl,--undefined=sceFiosOverlayResolveWithRangeSync02
	-Wl,--undefined=sceFiosOverlayThreadSetDisabled02
	-Wl,--undefined=sceFiosOverlayThreadIsDisabled02
	-Wl,--undefined=sceFiosOverlayGetRecommendedScheduler02
	-Wl,--undefined=_ZN3paf6vectorI28OnlineStorageTermProcessItemNS_9allocatorIS1_EEED1Ev
)
