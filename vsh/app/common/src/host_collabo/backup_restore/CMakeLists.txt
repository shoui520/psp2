# SceBackupRestore was built with SNC: the backup engine, the MTP client library, the FAT formatter and zlib's inflate
enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	sys/internal/usermode/src/bXCe/exports.yml
	sys/internal/usermode/src/ini_file_processor/exports.yml
	vsh/app/common/src/dbutil/exports.yml
	sys/internal/kernel/src/ss_mgr/exports.yml
)
set(br_zlib ${PSP2_SRC}/contrib/zlib-1.2.5)
set(br_auth_reset ${PSP2_SRC}/vsh/app/shell/src/auth_reset_plugin)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	backup_restore.cpp
	backup_restore_path.cpp
	backup_restore_system.cpp
	backup_restore_pipe.cpp
	backup_restore_ring_buffer.cpp
	backup_restore_host_fs.cpp
	backup_restore_codec.cpp
	backup_restore_mtp.cpp
	backup_restore_tar.cpp
	backup_restore_util.cpp
	backup_restore_callback.cpp
	backup_restore_tar_header.cpp
	../../mtp_client/mtp_client_api.cpp
	../../mtp_client/mtp_client_rpc.cpp
	../../mtp_client/mtp_client_context.cpp
	../../mtp_client/mtp_client_util.cpp
	${PSP2_SRC}/vsh/app/common/src/format_util/format_partition.c
	${PSP2_SRC}/sys/internal/kernel/src/appmgr/fat_format.c
	${PSP2_SRC}/sys/internal/usermode/src/fsutil/partition.c
	${PSP2_SRC}/sys/internal/usermode/src/fsutil/fs_util.c
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_io_stub.c
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_format_stub.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/ces_ucs_context.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/Str_UTF8_Copy.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/Str_UTF8_UCS2.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF32_UTF8.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF8.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/ces_context.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/ces_ucs_callback.c
	${PSP2_SRC}/vsh/app/shell/src/dbsetup/id_dat_manager.cpp
	${PSP2_SRC}/vsh/app/shell/src/dbsetup/id_dat.cpp
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/sfmt19937/sfmt19937.c
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/sdk/target/src/sha256/libsha256.c
	${PSP2_SRC}/sys/sdk/target/src/sha256/sha256.S
	${br_zlib}/inflate.c ${br_zlib}/inffast.c ${br_zlib}/inftrees.c ${PSP2_SRC}/sys/internal/usermode/src/libhttp/zlib/checksum.c ${PSP2_SRC}/sys/internal/usermode/src/libhttp/zlib/checksum_neon.S ${br_zlib}/zutil.c ${br_zlib}/deflate.c ${br_zlib}/trees.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr1.c
)
set_source_files_properties(
	${PSP2_SRC}/sys/internal/kernel/src/appmgr/fat_format.c
	${PSP2_SRC}/sys/internal/usermode/src/fsutil/partition.c
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_io_stub.c
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_format_stub.c
	PROPERTIES
	COMPILE_DEFINITIONS "memset=sceClibMemset;memcpy=sceClibMemcpy_safe"
	COMPILE_OPTIONS "-UFW_DEBUG;-DFW_DEBUG=1;-DFAT_FORMAT_USER_KEEP_INLINE;-include;${br_auth_reset}/auth_reset_fat_compat.h;-Xautoinlinesize=0;-Xrelaxalias=0")
target_include_directories(${PSP2_TARGET} BEFORE PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/src"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/app/common/src/format_util"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/vsh/app/shell"
	"${PSP2_SRC}/vsh/app/shell/src"
	"${PSP2_SRC}/sys/internal/usermode/src"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/sys/internal/kernel/src/appmgr"
	"${PSP2_SRC}/sys/internal/usermode/src/fsutil"
	${br_zlib}
	"${PSP2_SRC}/cmake/compat/zlib"
)
target_compile_definitions(${PSP2_TARGET} PRIVATE sceClibMemcpy=sceClibMemcpy_safe)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_io_stub.c
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_format_stub.c
	PROPERTIES COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;VSH_IO_MOUNT_NO_PATH_SIZE;VSHBRIDGE_STUB_PFS_ATTR"
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections")
# the SDK's SHA-1, HMAC and SFMT libraries (built with GCC 4.8 and GNU AS)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sfmt19937/sfmt19937.c
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder")
set_source_files_properties(${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)
# the SDK's SHA-256 (built with GCC 4.8 and GNU AS)
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/sha256/libsha256.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector")
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/sha256/sha256.S PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)
# the shell's tbl_config helpers: this module has no user of the home screen keys
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/src/dbsetup/id_dat_manager.cpp PROPERTIES
	COMPILE_DEFINITIONS SHELL_SKIP_LSDB_KEYS_INIT
	COMPILE_OPTIONS -Xautoinlinesize=28)
set_source_files_properties(${br_zlib}/zutil.c PROPERTIES
	COMPILE_OPTIONS "-include;${CMAKE_CURRENT_SOURCE_DIR}/zlib_weak_alloc.h")
target_compile_definitions(${PSP2_TARGET} PRIVATE PSP2_STRIP_UNUSED)
# its copy of the MTP client library has RecvData2 and SendData2
target_compile_definitions(${PSP2_TARGET} PRIVATE MTP_CLIENT_DATA2)
target_link_options(${PSP2_TARGET} PRIVATE -Wl,--gc-sections)
