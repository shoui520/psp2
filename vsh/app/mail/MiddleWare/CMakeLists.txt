# SceMsgMiddleWare (vs0:app/NPXS10063/eboot.bin): the message (group messaging) daemon
enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
	vsh/lowlayer/src/ipmi_nongame/exports.yml
	vsh/app/common/src/sqlite/exports.yml
	vsh/app/common/src/np/np_manager/exports.yml
	vsh/app/common/src/np/np_webapi/exports.yml
	vsh/app/common/src/mail_api_for_local/exports.yml
	vsh/app/shell/src/livearea_util/client/exports.yml
)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc PARTIAL SOURCES
	json_value.cpp
	json_sax_parser.cpp
	mw_buffer.cpp
	mw_memory.cpp
	mw_sqlite_stmt.cpp
	mw_sqlite_db.cpp
	mw_sqlite_result.cpp
	mw_sqlite_transaction.cpp
	mw_sync.cpp
	mw_util.cpp
	mw_file_stream.cpp
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_start.S
)
target_include_directories(${PSP2_TARGET} PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/vsh/lowlayer/src/shell_svc"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
)
target_compile_definitions(${PSP2_TARGET} PRIVATE PSP2_STRIP_UNUSED)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--undefined=_stop
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv
)
set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit"
)

target_compile_options(${PSP2_TARGET} PRIVATE
	$<$<COMPILE_LANGUAGE:CXX>:-Xautoinlinesize=15>
)
# Sony kept the destructors of the synchronization objects out of line in the deleting ones
set_source_files_properties(mw_sync.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=10)
