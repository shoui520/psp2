enable_language(CXX)
# fake_package_installer (vs0:app/NPXS10031/eboot.bin): package & savedata
# installer built by Sony with SNC 3.57 in C++ on PAF, statically linking
# SQLite 3.7.6.3, dbutil, bXCe, npdrm_package, mtp_client, common_gui_dialog,
# filelist base classes, livespace_db (TOOL), and SDK crt0/libsnc.
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/lowlayer/src/ipmi_nongame/exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
	vsh/app/common/src/host_collabo/backup_restore/exports.yml
)

set(fpkg_crt ${PSP2_SRC}/sys/internal/usermode/src/crt)
set(fpkg_common ${PSP2_SRC}/vsh/app/common/src)
set(fpkg_shell ${PSP2_SRC}/vsh/app/shell/src)
set(fpkg_dialog ${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog)
set(fpkg_bxce ${fpkg_common}/bXCe)
set(fpkg_mtp ${fpkg_common}/mtp_client)

# SQLite 3.7.6.3 amalgamation, matching game_manual / Sony's build options
set(fpkg_sqlite_upstream "${PSP2_SRC}/contrib/sqlite-3.7.6.3/upstream/sqlite-src-3070603")
set(fpkg_sqlite "${fpkg_common}/sqlite")
set(fpkg_sqlite_generated "${CMAKE_CURRENT_BINARY_DIR}/sqlite-config")
file(MAKE_DIRECTORY "${fpkg_sqlite_generated}")
find_program(fpkg_native_make NAMES gmake make REQUIRED)
find_program(fpkg_native_cc NAMES cc clang REQUIRED)
find_program(fpkg_native_patch NAMES patch REQUIRED)
set(fpkg_sqlite_keyword_options "-DSQLITE_OMIT_ANALYZE -DSQLITE_OMIT_REINDEX -DSQLITE_OMIT_VACUUM -DSQLITE_OMIT_AUTOVACUUM -DSQLITE_OMIT_WAL -DSQLITE_OMIT_VIRTUALTABLE -DSQLITE_OMIT_EXPLAIN")
set(fpkg_sqlite_parser_options "${fpkg_sqlite_keyword_options} -DSQLITE_ENABLE_UPDATE_DELETE_LIMIT")
set(fpkg_sqlite_patches
	"${fpkg_sqlite}/mutex-appdef.patch"
	"${fpkg_sqlite}/journal-alignment.patch"
	"${fpkg_sqlite}/lookaside-default.patch"
	"${fpkg_sqlite}/open-flags-mask.patch"
	"${fpkg_sqlite}/line-offsets.patch")
set(fpkg_sqlite_patch_commands)
foreach(fpkg_patch IN LISTS fpkg_sqlite_patches)
	list(APPEND fpkg_sqlite_patch_commands
		COMMAND "${fpkg_native_patch}" sqlite3.c "${fpkg_patch}")
endforeach()
add_custom_command(OUTPUT "${fpkg_sqlite_generated}/sqlite3.c"
	COMMAND "${CMAKE_COMMAND}" -E env "CC=${fpkg_native_cc}"
		"${fpkg_sqlite_upstream}/configure" --disable-shared --disable-readline
	COMMAND "${CMAKE_COMMAND}" -E rm -f keywordhash.h parse.c parse.h
		opcodes.c opcodes.h sqlite3.c
	COMMAND "${fpkg_native_make}" keywordhash.h "OPTS=${fpkg_sqlite_keyword_options}"
	COMMAND "${fpkg_native_make}" sqlite3.c "OPTS=${fpkg_sqlite_parser_options}"
	${fpkg_sqlite_patch_commands}
	WORKING_DIRECTORY "${fpkg_sqlite_generated}"
	DEPENDS "${fpkg_sqlite_upstream}/src/parse.y"
		"${fpkg_sqlite_upstream}/tool/mkkeywordhash.c"
		${fpkg_sqlite_patches}
	VERBATIM)

set(FPKG_SOURCES
	fpkg_main.cpp
	sample_plugin.cpp
	batch_util.cpp
	delete_util.cpp
	dialog_util.cpp
	fpkg_util.cpp
	fpkg_view_stack.cpp
	fs_view.cpp
	import_savedata_job.cpp
	mtp_browse.cpp
	mtp_host_view.cpp
	mtp_object.cpp
	page_footer.cpp
	progress_control.cpp
	promote_job.cpp
	remove_savedata_job.cpp
	restore_savedata_job.cpp
	rif_data.cpp
	tool_savedata.cpp
	# Common GUI dialogs & FurlStack
	${fpkg_dialog}/layouts.cpp
	${fpkg_dialog}/common_gui_dialog.cpp
	${fpkg_dialog}/dialog.cpp
	${fpkg_dialog}/error_dialog.cpp
	${fpkg_dialog}/list_dialog_param.cpp
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog/msg_dialog_util.cpp
	${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/furl_stack.cpp
	# FileList base classes (from savedata_dialog family)
	${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/basic_segment_source.cpp
	${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/basic_visualizer.cpp
	${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/null_cell_source.cpp
	# dbutil & SQLite
	${fpkg_common}/dbutil/connection.cpp
	${fpkg_common}/dbutil/statement.cpp
	${fpkg_common}/dbutil/dcn_server.cpp
	${fpkg_common}/dbutil/dcn_server_stub.cpp
	${fpkg_common}/dbutil/dcn_client.cpp
	${fpkg_sqlite}/sqlite3.c
	${fpkg_sqlite}/os_psp2.c
	# bXCe SAX parser
	${fpkg_bxce}/allocator.cpp
	${fpkg_bxce}/attr.cpp
	${fpkg_bxce}/attr_impl.cpp
	${fpkg_bxce}/attr_list.cpp
	${fpkg_bxce}/attr_list_impl.cpp
	${fpkg_bxce}/attribute.cpp
	${fpkg_bxce}/attribute_list.cpp
	${fpkg_bxce}/clib.cpp
	${fpkg_bxce}/document.cpp
	${fpkg_bxce}/mem_allocator.cpp
	${fpkg_bxce}/name_table.cpp
	${fpkg_bxce}/node_list.cpp
	${fpkg_bxce}/parser.cpp
	${fpkg_bxce}/result.cpp
	${fpkg_bxce}/sax_parser.cpp
	${fpkg_bxce}/sax_parser_impl.cpp
	${fpkg_bxce}/serializer.cpp
	${fpkg_bxce}/stack.cpp
	${fpkg_bxce}/tokenizer.cpp
	# NPDRM package installer & crypto
	${fpkg_shell}/npdrm_package/npdrm_install_api.cpp
	${fpkg_shell}/npdrm_package/npdrm_pkg_meta.cpp
	${fpkg_shell}/npdrm_package/npdrm_pkg_unpack.cpp
	${fpkg_shell}/npdrm_package/npdrm_syscalls.cpp
	${PSP2_SRC}/vsh/app/settings/common/patch_chk_ipc_client.cpp
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/sdk/target/src/sha256/libsha256.c
	${PSP2_SRC}/sys/sdk/target/src/sha256/sha256.S
	# MTP client
	${fpkg_mtp}/mtp_client_api.cpp
	${fpkg_mtp}/mtp_client_rpc.cpp
	${fpkg_mtp}/mtp_client_context.cpp
	# TOOL-only AppInfo DB & SFO
	${fpkg_shell}/livespace_db/appinfo_sclient_g.cpp
	${fpkg_shell}/livespace_db/appinfo_sclient_impl_g.cpp
	${fpkg_shell}/livespace_db/appdb.cpp
	${fpkg_shell}/livespace_db/appinfo_listener.cpp
	${PSP2_SRC}/vsh/app/shell/sfo.cpp
	# SNC runtime, GCC 4.8 libgcc & crt0
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	${PSP2_SRC}/toolchains/libgcc/udiv.S
	${PSP2_SRC}/toolchains/libgcc/idiv.S
	${PSP2_SRC}/toolchains/libgcc/umod.S
	${PSP2_SRC}/toolchains/libgcc/dvmd_tls.S
	${PSP2_SRC}/toolchains/libgcc/lshrdi3.S
	${PSP2_SRC}/toolchains/libgcc/ashldi3.S
	${PSP2_SRC}/toolchains/libgcc/div64.c
	${PSP2_SRC}/toolchains/libgcc/mod64.c
	${PSP2_SRC}/toolchains/libgcc/udiv64.c
	${PSP2_SRC}/vsh/app/shell/shell_i64ops.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${fpkg_crt}/crt0_main.c
	${fpkg_crt}/crt0_start.S
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
)

psp2_module(vs0_app_NPXS10031_eboot KIND user COMPILER snc SOURCES ${FPKG_SOURCES})
add_custom_target(vs0_app_NPXS10031_eboot_sqlite_core DEPENDS "${fpkg_sqlite_generated}/sqlite3.c")
add_dependencies(vs0_app_NPXS10031_eboot vs0_app_NPXS10031_eboot_sqlite_core)

target_include_directories(vs0_app_NPXS10031_eboot PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${CMAKE_CURRENT_BINARY_DIR}"
	"${PSP2_SRC}"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/app/common/include"
	"${fpkg_common}"
	"${fpkg_common}/dbutil"
	"${fpkg_bxce}"
	"${fpkg_mtp}"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/vsh/app/shell"
	"${fpkg_shell}"
	"${fpkg_shell}/livespace_db"
	"${fpkg_dialog}"
	"${PSP2_SRC}/vsh/cdlg/src/msg_dialog"
	"${PSP2_SRC}/vsh/cdlg/src/savedata_dialog"
	"${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub"
	"${PSP2_SRC}/vsh/lowlayer/src"
)

target_compile_definitions(vs0_app_NPXS10031_eboot PRIVATE PSP2_STRIP_UNUSED PAF_WIDGET_NOINLINE_HIDE_FLOAT LSDB_SETTINGS_EXTRA)
target_link_options(vs0_app_NPXS10031_eboot PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--undefined=_stop
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv
	-Wl,--undefined=vshSblAuthMgrVerifySpsfo
)

set_source_files_properties(import_savedata_job.cpp PROPERTIES
	COMPILE_DEFINITIONS PAF_LOCALFILESTAT_BASE
)
set_source_files_properties(${fpkg_crt}/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit"
)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x400000;PAF_PRX_LOADER_STUB_SYSMODULE"
)
set_source_files_properties(${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/null_cell_source.cpp PROPERTIES
	COMPILE_DEFINITIONS PHOTOIMPORT_NOINLINE_CHECKBOX_PARAM
)
set_source_files_properties(${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/basic_visualizer.cpp PROPERTIES
	COMPILE_DEFINITIONS PHOTOIMPORT_NOINLINE_CHECKBOX_PARAM
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/fake_package_installer/fpkg_main.cpp
	PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN3paf3mapINS_12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEENS_6Plugin8ArgumentENS_4lessIS6_EENS4_IS8_EEEixERKS6_"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/fake_package_installer/fs_view.cpp
	PROPERTIES COMPILE_OPTIONS "-Xinlinesize=800;-Xnoinline=_ZN3paf6vectorINS_6common9SharedPtrINS_6DirEntEEENS_9allocatorIS4_EEE5clearEv+_ZN3paf6vectorINS_6common9SharedPtrINS_6DirEntEEENS_9allocatorIS4_EEE9push_backERKS4_+_ZN3paf6vectorINS_6common9SharedPtrINS_6DirEntEEENS_9allocatorIS4_EEEC1ERKS7_+_ZN3paf6vectorI13FpkgListEntryNS_9allocatorIS1_EEE9push_backERKS1_+_ZN3paf4listI12FsQueueEntryNS_9allocatorIS1_EEE9push_backERKS1_+_ZN3paf4listI12FsQueueEntryNS_9allocatorIS1_EEEC1Ev+_ZN3paf4listI12FsQueueEntryNS_9allocatorIS1_EEED1Ev"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/fake_package_installer/mtp_host_view.cpp
	PROPERTIES COMPILE_OPTIONS "-Xinlinesize=2000;-Xnoinline=_Z19FpkgOpenMtpRootViewv+_ZN13MtpCellSourceD1Ev+_ZN3paf6vectorINS_6common9SharedPtrI14MtpObjectEntryEENS_9allocatorIS4_EEE5clearEv+_ZN3paf6vectorINS_6common9SharedPtrI14MtpObjectEntryEENS_9allocatorIS4_EEE9push_backERKS4_"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/fake_package_installer/mtp_object.cpp
	PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN38_GLOBAL__N__14_mtp_object_cpp_eaaa888624MtpObjectMetadataHandlerD1Ev+_ZN38_GLOBAL__N__14_mtp_object_cpp_eaaa888624MtpObjectMetadataHandler14ParseGameAttrsEPKN4bXCe13AttributeListE+_ZN38_GLOBAL__N__14_mtp_object_cpp_eaaa888624MtpObjectMetadataHandler15ParseMusicAttrsEPKN4bXCe13AttributeListE+_ZN38_GLOBAL__N__14_mtp_object_cpp_eaaa888624MtpObjectMetadataHandler15ParsePhotoAttrsEPKN4bXCe13AttributeListE"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/fake_package_installer/promote_job.cpp
	PROPERTIES COMPILE_OPTIONS "-Xnoinline=_Z30sceGameUpdateRecordCacheStatusPKci"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/fake_package_installer/remove_savedata_job.cpp
	${PSP2_SRC}/vsh/app/fake_package_installer/restore_savedata_job.cpp
	PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN15Psp2SavedataJobC1EPKcS1_S1_iiPFviS1_S1_PiE+_ZN15Psp2SavedataJobC2EPKcS1_S1_iiPFviS1_S1_PiE+_ZN15Psp2SavedataJob8SetStateERKi+_ZN15Psp2SavedataJobD2Ev+_ZN22Job_RemovePsp2Savedata14CallRemoveUnitEPKci+_ZN23Job_RestorePsp2Savedata17CheckStorageSpaceEPKc+_ZN23Job_RestorePsp2Savedata23InitializeBackupRestoreEv+_ZN3paf6vectorI9LsdbValueNS_9allocatorIS1_EEE9push_backERKS1_"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/sfo.cpp PROPERTIES
	COMPILE_DEFINITIONS SFO_SORT_ENTRIES_INLINE
	COMPILE_OPTIONS "-Xautoinlinesize=0;-Xrelaxalias=1"
)
set_source_files_properties(
	${PSP2_SRC}/toolchains/libgcc/udiv.S
	${PSP2_SRC}/toolchains/libgcc/idiv.S
	${PSP2_SRC}/toolchains/libgcc/umod.S
	${PSP2_SRC}/toolchains/libgcc/dvmd_tls.S
	${PSP2_SRC}/toolchains/libgcc/lshrdi3.S
	${PSP2_SRC}/toolchains/libgcc/ashldi3.S
	PROPERTIES
		COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48"
		COMPILE_OPTIONS "-mthumb"
		INCLUDE_DIRECTORIES "${PSP2_SRC}/contrib/gcc-4.8-2014.05/libgcc/config/arm"
)
set_source_files_properties(
	${PSP2_SRC}/toolchains/libgcc/div64.c
	${PSP2_SRC}/toolchains/libgcc/mod64.c
	${PSP2_SRC}/toolchains/libgcc/udiv64.c
	${PSP2_SRC}/vsh/app/shell/shell_i64ops.c
	PROPERTIES
		COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;IN_LIBGCC2"
		COMPILE_OPTIONS "-O2;-mthumb;-fno-stack-protector;-fbuilding-libgcc"
		INCLUDE_DIRECTORIES "${PSP2_SRC}/toolchains/libgcc;${PSP2_SRC}/toolchains/libgcc/target;${PSP2_SRC}/contrib/gcc-4.8-2014.05/gcc;${PSP2_SRC}/contrib/gcc-4.8-2014.05/gcc/ginclude;${PSP2_SRC}/contrib/gcc-4.8-2014.05/libgcc;${PSP2_SRC}/contrib/gcc-4.8-2014.05/include"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder"
)
set_source_files_properties(
	${fpkg_common}/dbutil/connection.cpp
	${fpkg_common}/dbutil/statement.cpp
	${fpkg_common}/dbutil/dcn_server.cpp
	${fpkg_common}/dbutil/dcn_server_stub.cpp
	${fpkg_common}/dbutil/dcn_client.cpp
	${PSP2_SRC}/vsh/cdlg/src/savedata_dialog/furl_stack.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=28"
)
set_source_files_properties(
	${fpkg_shell}/npdrm_package/npdrm_install_api.cpp
	PROPERTIES
		COMPILE_DEFINITIONS NPDRM_INSTALL_GAMEDATA_EXTRA
		COMPILE_OPTIONS "-Xautoinlinesize=0"
)
set_source_files_properties(
	${fpkg_shell}/npdrm_package/npdrm_pkg_meta.cpp
	${fpkg_shell}/npdrm_package/npdrm_pkg_unpack.cpp
	PROPERTIES COMPILE_DEFINITIONS NPDRM_INSTALL_GAMEDATA_EXTRA
)
set_source_files_properties(
	${fpkg_shell}/npdrm_package/npdrm_syscalls.cpp
	PROPERTIES
		COMPILE_DEFINITIONS "NPDRM_INSTALL_GAMEDATA_EXTRA;PSP2_COMPILER_GCC48"
		COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder"
)
set_source_files_properties(
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections;-O3;-fprefetch-loop-arrays;-fno-tree-loop-distribute-patterns"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder"
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sha256/libsha256.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)
set_source_files_properties(
	${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/sdk/target/src/sha256/sha256.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
)
set_source_files_properties(
	${fpkg_mtp}/mtp_client_api.cpp
	PROPERTIES COMPILE_DEFINITIONS MTP_CLIENT_DATA2
)
set_source_files_properties(
	${fpkg_bxce}/allocator.cpp
	${fpkg_bxce}/attr.cpp
	${fpkg_bxce}/attr_impl.cpp
	${fpkg_bxce}/attr_list.cpp
	${fpkg_bxce}/attr_list_impl.cpp
	${fpkg_bxce}/attribute.cpp
	${fpkg_bxce}/attribute_list.cpp
	${fpkg_bxce}/clib.cpp
	${fpkg_bxce}/document.cpp
	${fpkg_bxce}/mem_allocator.cpp
	${fpkg_bxce}/name_table.cpp
	${fpkg_bxce}/node_list.cpp
	${fpkg_bxce}/parser.cpp
	${fpkg_bxce}/result.cpp
	${fpkg_bxce}/sax_parser.cpp
	${fpkg_bxce}/sax_parser_impl.cpp
	${fpkg_bxce}/serializer.cpp
	${fpkg_bxce}/stack.cpp
	${fpkg_bxce}/tokenizer.cpp
	PROPERTIES
		COMPILE_DEFINITIONS "PAF_LIBRARY_BUILD;PAF_STATIC_BUILD;PAF_STATIC_STDIO_INIT"
		COMPILE_OPTIONS "-Xautoinlinesize=8"
)

set_source_files_properties(${PSP2_SRC}/vsh/app/fake_package_installer/fpkg_view_stack.cpp
	PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZNK9FurlStack9GetWidgetEj"
)
