enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/exports.yml
	vsh/app/common/src/dbutil/exports.yml
	vsh/app/common/src/np/np_manager/exports.yml
)
psp2_module(vs0_sys_external_near_profile KIND user COMPILER snc SOURCES
	near_profile.cpp
	../near_common/near_common_util.cpp
	../near_common/preservation_inifile.cpp
	../../common/src/playlog/playlog_service_ipc_client.cpp
	../../../../sys/internal/usermode/src/ini_file_processor/memory.cpp
	../../../../sys/internal/usermode/src/ini_file_processor/scanner.cpp
	../../../../sys/internal/usermode/src/ini_file_processor/string.cpp
	../../../../sys/internal/usermode/src/ini_file_processor/file.cpp
	../../../../sys/internal/usermode/src/ini_file_processor/temp_file.cpp
	../../../../sys/internal/usermode/src/ini_file_processor/buffered_file.cpp
	../../../../sys/internal/usermode/src/ini_file_processor/processor.cpp
	../../../../sys/internal/usermode/src/ini_file_processor/exports.cpp
	../../../../sys/sdk/target/src/base64/base64.c
	../../../../sys/sdk/target/src/libsnc/i32ops.c
	../../../../sys/sdk/target/src/libsnc/i64ops.c
	../../../../sys/sdk/target/src/libsnc/aeabi_div0.c
	../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
)
target_include_directories(vs0_sys_external_near_profile PRIVATE
	"${PSP2_SRC}"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/app/common/src/dbutil"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/sys/sdk/target/include"
	"${PSP2_SRC}/sys/internal/include"
)
target_compile_definitions(vs0_sys_external_near_profile PRIVATE
	PSP2_STRIP_UNUSED
	INI_FILE_PROCESSOR_STATIC
)
target_link_options(vs0_sys_external_near_profile PRIVATE
	-Wl,--gc-sections
	# psp2ld kept these, which nothing in the module calls
	-Wl,--undefined=_ZN11near_common14IniFileManager15ReleaseInstanceEv
	-Wl,--defsym,ScePafStdc_FC5CD359=_Znwj
	-Wl,--defsym,ScePafStdc_1B77082E=_ZdlPv
	-Wl,-u,sceBase64Encoder
	-Wl,-u,sceBase64Decoder
)
set_source_files_properties(../../../../sys/sdk/target/src/libsnc/i64ops.c PROPERTIES COMPILE_OPTIONS -Xssp=all)
set_source_files_properties(
	../../../../sys/internal/usermode/src/ini_file_processor/file.cpp
	../../../../sys/internal/usermode/src/ini_file_processor/exports.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=16
)
