enable_language(CXX)
# SceGameManual (vs0:app/NPXS10027/eboot.bin): the software manual viewer. Sony built it with SNC
# 3.57 in C++ on PAF and linked in SQLite 3.7.6.3 and the clients of the application database,
# the common dialogs, the file list's base classes and the SDK's start code, SHA-1 and DES.
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/lowlayer/src/ipmi_nongame/exports.yml
)
set(manual_crt ${PSP2_SRC}/sys/internal/usermode/src/crt)
set(manual_sdk ${PSP2_SRC}/sys/sdk/target)
set(manual_common ${PSP2_SRC}/vsh/app/common/src)
set(manual_shell ${PSP2_SRC}/vsh/app/shell/src)
set(manual_dialog ${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog)

# SQLite's amalgamation, made with the options Sony left parts out with, and Sony's changes
set(manual_sqlite_upstream "${PSP2_SRC}/contrib/sqlite-3.7.6.3/upstream/sqlite-src-3070603")
set(manual_sqlite "${manual_common}/sqlite")
set(manual_sqlite_generated "${CMAKE_CURRENT_BINARY_DIR}/sqlite-config")
file(MAKE_DIRECTORY "${manual_sqlite_generated}")
find_program(manual_native_make NAMES gmake make REQUIRED)
find_program(manual_native_cc NAMES cc clang REQUIRED)
find_program(manual_native_patch NAMES patch REQUIRED)
set(manual_sqlite_keyword_options "-DSQLITE_OMIT_ANALYZE -DSQLITE_OMIT_REINDEX -DSQLITE_OMIT_VACUUM -DSQLITE_OMIT_AUTOVACUUM -DSQLITE_OMIT_WAL -DSQLITE_OMIT_VIRTUALTABLE -DSQLITE_OMIT_EXPLAIN")
set(manual_sqlite_parser_options "${manual_sqlite_keyword_options} -DSQLITE_ENABLE_UPDATE_DELETE_LIMIT")
set(manual_sqlite_patches
	"${manual_sqlite}/mutex-appdef.patch"
	"${manual_sqlite}/journal-alignment.patch"
	"${manual_sqlite}/lookaside-default.patch"
	"${manual_sqlite}/open-flags-mask.patch"
	"${manual_sqlite}/line-offsets.patch")
set(manual_sqlite_patch_commands)
foreach(manual_patch IN LISTS manual_sqlite_patches)
	list(APPEND manual_sqlite_patch_commands
		COMMAND "${manual_native_patch}" sqlite3.c "${manual_patch}")
endforeach()
add_custom_command(OUTPUT "${manual_sqlite_generated}/sqlite3.c"
	COMMAND "${CMAKE_COMMAND}" -E env "CC=${manual_native_cc}"
		"${manual_sqlite_upstream}/configure" --disable-shared --disable-readline
	COMMAND "${CMAKE_COMMAND}" -E rm -f keywordhash.h parse.c parse.h
		opcodes.c opcodes.h sqlite3.c
	COMMAND "${manual_native_make}" keywordhash.h "OPTS=${manual_sqlite_keyword_options}"
	COMMAND "${manual_native_make}" sqlite3.c "OPTS=${manual_sqlite_parser_options}"
	${manual_sqlite_patch_commands}
	WORKING_DIRECTORY "${manual_sqlite_generated}"
	DEPENDS "${manual_sqlite_upstream}/src/parse.y"
		"${manual_sqlite_upstream}/tool/mkkeywordhash.c"
		${manual_sqlite_patches}
	VERBATIM)

psp2_module(vs0_app_NPXS10027_eboot KIND user COMPILER snc SOURCES
	game_manual_main.cpp
	game_manual_plugin.cpp
	manual_app.cpp
	manual_history.cpp
	manual_content.cpp
	manual_source_game.cpp
	manual_source_psp.cpp
	psone_document_file.cpp
	psp_document_file.cpp
	manual_error_dialog.cpp
	manual_viewer.cpp
	manual_input.cpp
	manual_page_visualizer.cpp
	manual_page_factory.cpp
	psp_license.cpp
	slide_file_list.cpp
	manual_job.cpp
	psp_document_page_file.cpp
	manual_image_job.cpp
	${manual_dialog}/layouts.cpp
	${manual_dialog}/common_gui_dialog.cpp
	${manual_dialog}/dialog.cpp
	${manual_dialog}/error_dialog.cpp
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog/msg_dialog_util.cpp
	psp_document_cipher.cpp
	${manual_shell}/livespace_db/appinfo_sclient_g.cpp
	${manual_shell}/livespace_db/appinfo_sclient_impl_g.cpp
	${manual_shell}/livespace_db/appdb.cpp
	${manual_shell}/livespace_db/appinfo_listener.cpp
	${manual_common}/dbutil/connection.cpp
	${manual_common}/dbutil/statement.cpp
	${manual_common}/dbutil/dcn_client.cpp
	${manual_sqlite}/sqlite3.c
	${manual_sqlite}/os_psp2.c
	${manual_sdk}/src/sha1/libsha1.c
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/i64mod.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	media_detect_mgr.cpp
	${manual_shell}/filelist/basic_segment_source.cpp
	${manual_shell}/filelist/basic_visualizer.cpp
	${manual_shell}/filelist/null_cell_source.cpp
	${manual_sdk}/src/des/des.S
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	legacy_doc_key.c
	${manual_sdk}/lib/libSceVshBridge_stub/vshbridge_rtc_stub.c
	${manual_sdk}/lib/libSceVshBridge_stub/vshbridge_format_stub.c
	${manual_sdk}/lib/libSceVshBridge_stub/vshbridge_nvs_stub.c
	${manual_sdk}/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	${manual_sdk}/lib/libSceNpDrm_stub/npdrm_act_stub.c
	${manual_crt}/crt0_main.c
	${manual_crt}/crt0_start.S
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
)
add_custom_target(vs0_app_NPXS10027_eboot_sqlite_core DEPENDS "${manual_sqlite_generated}/sqlite3.c")
add_dependencies(vs0_app_NPXS10027_eboot vs0_app_NPXS10027_eboot_sqlite_core)

target_include_directories(vs0_app_NPXS10027_eboot PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${CMAKE_CURRENT_BINARY_DIR}"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/app/common/include"
	"${manual_common}"
	"${manual_common}/dbutil"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/vsh/app/shell"
	"${manual_shell}"
	"${manual_shell}/livespace_db"
	"${manual_dialog}"
	"${PSP2_SRC}/vsh/cdlg/src/msg_dialog"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${manual_sdk}/lib/libSceSysmodule_stub"
)
target_compile_definitions(vs0_app_NPXS10027_eboot PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_app_NPXS10027_eboot PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--undefined=_stop
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv
	-Wl,--undefined=sceSysmoduleUnloadModuleInternalWithArgUser
	-Wl,--undefined=sceDesVersion
)
set_source_files_properties(${manual_crt}/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit"
)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x400000;PAF_PRX_LOADER_STUB_SYSMODULE"
)
set_source_files_properties(${manual_shell}/filelist/null_cell_source.cpp PROPERTIES
	COMPILE_DEFINITIONS FILELIST_NULL_CELL_GET_VISUAL_SIZE
)
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i64ops.c PROPERTIES
	COMPILE_OPTIONS -Xssp=all
)
# the SDK's stub libraries, built without stack guards
set_source_files_properties(
	legacy_doc_key.c
	${manual_sdk}/src/sha1/libsha1.c
	${manual_sdk}/lib/libSceVshBridge_stub/vshbridge_rtc_stub.c
	${manual_sdk}/lib/libSceVshBridge_stub/vshbridge_format_stub.c
	${manual_sdk}/lib/libSceVshBridge_stub/vshbridge_nvs_stub.c
	${manual_sdk}/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)
set_source_files_properties(${manual_sdk}/lib/libSceNpDrm_stub/npdrm_act_stub.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder"
)
set_source_files_properties(
	${manual_sdk}/src/des/des.S
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
)
# functions Sony kept out of line in the files that use them once
set_source_files_properties(game_manual_main.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN3paf3mapINS_12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEENS_6Plugin8ArgumentENS_4lessIS6_EENS4_IS8_EEEixERKS6_"
)
set_source_files_properties(manual_app.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN9ManualApp8InitPathEv"
)
set_source_files_properties(manual_content.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z10GetWarningRKN3paf6common9SharedPtrINS_3mapIj9LsdbValueNS_4lessIjEENS_9allocatorIS3_EEEEEERKiPb+_Z16ParseLongVersionPKcjPj+_Z17ParseShortVersionPKcjPj+_Z10GetAppInfoRKN3paf12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEEPNS_6common9SharedPtrINS_3mapIj9LsdbValueNS_4lessIjEENS3_ISB_EEEEEE"
)
set_source_files_properties(psone_document_file.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN17PsoneDocumentFile10ReadHeaderERKN3paf6common9SharedPtrINS0_4FileEEEP19PsoneDocumentHeader"
)
set_source_files_properties(manual_page_visualizer.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN20ManualPageVisualizer11GetDistanceERKN3paf4math2v4ES4_"
)
# Sony's object has no stack guards: tc75 is the compiler's switch for that
set_source_files_properties(psp_document_cipher.cpp PROPERTIES
	COMPILE_OPTIONS "-Wf,-tc75"
)
