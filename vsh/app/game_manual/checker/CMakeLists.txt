enable_language(CXX)
# SceGameManual (vs0:app/NPXS10068/eboot.bin): the package checker. Sony built it with SNC 3.57 in
# C++: the checker's plugin on PAF, the publishing tools' content checks, zlib 1.2.5's inflate and
# the SDK's start code.
set(MODULE_IMPORT_NAMES
	vsh/paf/exports.yml
)
set(checker_crt ${PSP2_SRC}/sys/internal/usermode/src/crt)
set(checker_sdk ${PSP2_SRC}/sys/sdk/target)
set(checker_dialog ${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog)
set(checker_shell ${PSP2_SRC}/vsh/app/shell/src)
set(checker_dbutil ${PSP2_SRC}/vsh/app/common/src/dbutil)
set(checker_ucdn ${PSP2_SRC}/contrib/ucdn-9812c5f)
set(checker_zlib ${PSP2_SRC}/contrib/zlib-1.2.5)

psp2_module(vs0_app_NPXS10068_eboot KIND user COMPILER snc SOURCES
	checker_main.cpp
	checker_plugin.cpp
	checker_app.cpp
	checker_error_dialog.cpp
	checker_viewer.cpp
	checker_engine.cpp
	pub_param_loader.cpp
	pub_content_checker.cpp
	pub_content_directory.cpp
	pub_content_capacity.cpp
	pub_param_check.cpp
	pub_check_log.cpp
	pub_check_context.cpp
	pub_temp_storage.cpp
	pub_stream.cpp
	pub_self.cpp
	pub_param.cpp
	pub_sha1.cpp
	pub_trophy_archive.cpp
	pub_trophy_conf.cpp
	pub_text.cpp
	pub_xml_reader.cpp
	pub_crt.cpp
	pub_fs_entry.cpp
	pub_fs_walker.cpp
	pub_native_fs.cpp
	pub_file_log.cpp
	pub_log_message.cpp
	pub_log.cpp
	pub_messages.cpp
	pub_check_info.cpp
	pub_tool_info.cpp
	${checker_ucdn}/ucdn.c
	pub_theme_xml.cpp
	pub_file_xml_reader.cpp
	pub_file_checker.cpp
	pub_live_area.cpp
	pub_stream_native.cpp
	pub_program.cpp
	pub_input.cpp
	pub_file_check.cpp
	pub_program_check.cpp
	pub_system_file_check.cpp
	pub_trophy_check.cpp
	pub_live_area_template.cpp
	pub_file_info.cpp
	pub_native_file_system.cpp
	pub_sub_file_system.cpp
	pub_version.cpp
	pub_theme_check.cpp
	pub_language.cpp
	pub_hmac.cpp
	pub_file_input.cpp
	pub_change_info.cpp
	pub_name.cpp
	pub_file_system.cpp
	${checker_dialog}/layouts.cpp
	${checker_dialog}/common_gui_dialog.cpp
	${checker_dialog}/dialog.cpp
	${checker_shell}/livespace_db/appinfo_sclient_g.cpp
	${checker_shell}/livespace_db/appinfo_sclient_impl_g.cpp
	${checker_shell}/livespace_db/appdb.cpp
	${checker_shell}/livespace_db/appinfo_listener.cpp
	${checker_dbutil}/dcn_client.cpp
	${checker_zlib}/adler32.c
	${checker_zlib}/crc32.c
	${checker_zlib}/inffast.c
	${checker_zlib}/inflate.c
	${checker_zlib}/inftrees.c
	${checker_zlib}/zutil.c
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/i64mod.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${checker_sdk}/lib/libSceVshBridge_stub/vshbridge_rtc_stub.c
	${checker_sdk}/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	${checker_crt}/crt0_main.c
	${checker_crt}/crt0_start.S
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
)

target_include_directories(vs0_app_NPXS10068_eboot PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${CMAKE_CURRENT_BINARY_DIR}"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/app/common/include"
	"${PSP2_SRC}/vsh/app/shell"
	"${PSP2_SRC}/vsh/app/shell/src"
	"${checker_shell}/livespace_db"
	"${PSP2_SRC}/vsh/app/common/src"
	"${checker_dbutil}"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${checker_dialog}"
	"${PSP2_SRC}/vsh/cdlg/src/msg_dialog"
	"${PSP2_SRC}/cmake/compat/zlib"
	"${checker_zlib}"
	"${checker_ucdn}"
	"${checker_sdk}/lib/libSceSysmodule_stub"
)
target_compile_definitions(vs0_app_NPXS10068_eboot PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_app_NPXS10068_eboot PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--undefined=_stop
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv
	-Wl,--undefined=sceSysmoduleUnloadModuleInternalWithArgUser
)
set_source_files_properties(${checker_crt}/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit"
)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x1400000;PAF_PRX_LOADER_STUB_SYSMODULE"
)
# functions Sony kept out of line in the files that use them
set_source_files_properties(checker_main.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN3paf3mapINS_12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEENS_6Plugin8ArgumentENS_4lessIS6_EENS4_IS8_EEEixERKS6_"
)
set_source_files_properties(pub_self.cpp pub_program_check.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN3paf6vectorI11ProgramStubNS_9allocatorIS1_EEEC1ERKS4_+_ZN3paf6vectorI10SpuVersionNS_9allocatorIS1_EEEC1ERKS4_"
)
set_source_files_properties(pub_content_directory.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z15ParseManualNamePKcPiPb+_ZN15CContentChecker9checkFileEP8CFsEntryiiPi"
)
set_source_files_properties(pub_check_log.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN9CCheckLogD1Ev"
)
set_source_files_properties(pub_temp_storage.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN12CTempStorageD1Ev"
)
set_source_files_properties(pub_fs_entry.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN8CFsEntryC2EP11CFileSystem+_ZN8CFsEntryD2Ev"
)
set_source_files_properties(pub_theme_xml.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z12FindLanguagePKcPi+_Z8FindIconPKcPi+_ZN14CFileXmlReader7getNameEv+_ZN14CFileXmlReader7readTagEPi"
)
set_source_files_properties(pub_program.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z15LoadSpuVersionsP7CStreamPN3paf6vectorI10SpuVersionNS1_9allocatorIS3_EEEExy"
)
set_source_files_properties(checker_app.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN10CheckerApp12InitArgumentEv"
)
set_source_files_properties(pub_content_checker.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN15CContentChecker14removePropertyEPKc+_ZN15CContentChecker11printSystemEv"
)
# zlib with PAF's C library
set_source_files_properties(
	${checker_zlib}/adler32.c
	${checker_zlib}/crc32.c
	${checker_zlib}/inffast.c
	${checker_zlib}/inflate.c
	${checker_zlib}/inftrees.c
	${checker_zlib}/zutil.c
	PROPERTIES
	COMPILE_DEFINITIONS "malloc=sce_paf_malloc;free=sce_paf_free;memcpy=sce_paf_memcpy"
)
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i64ops.c PROPERTIES
	COMPILE_OPTIONS -Xssp=all
)
# the SDK's stub libraries, built without stack guards
set_source_files_properties(
	${checker_sdk}/lib/libSceVshBridge_stub/vshbridge_rtc_stub.c
	${checker_sdk}/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)
