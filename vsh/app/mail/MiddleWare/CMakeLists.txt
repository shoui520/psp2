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
	main.cpp
	process_undertaker.cpp
	user_session_power_manager.cpp
	app.cpp
	directory_iterator.cpp
	received_attachment.cpp
	user_session.cpp
	tlv.cpp
	command_request.cpp
	command_server.cpp
	command_session.cpp
	directory_util.cpp
	config.cpp
	messages_db.cpp
	event_manager.cpp
	live_area.cpp
	user_storage.cpp
	power_tick.cpp
	process_manager.cpp
	message_text.cpp
	temp_folder.cpp
	server.cpp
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
target_compile_definitions(${PSP2_TARGET} PRIVATE PSP2_STRIP_UNUSED PAF_TREE_INLINE_FIND)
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
	$<$<COMPILE_LANGUAGE:CXX>:-Xautoinlinesize=28>
)
# the library was built with a lower limit
set_source_files_properties(
	json_value.cpp
	json_sax_parser.cpp
	mw_buffer.cpp
	mw_memory.cpp
	mw_sqlite_stmt.cpp
	mw_sqlite_db.cpp
	mw_sqlite_result.cpp
	mw_sqlite_transaction.cpp
	mw_util.cpp
	mw_file_stream.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=15)
# Sony kept the destructors of the synchronization objects out of line in the deleting ones
set_source_files_properties(event_manager.cpp PROPERTIES COMPILE_OPTIONS
	"-Xnoinline=_ZN3paf4listIN5msgmw12IntrusivePtrINS1_13EventListenerEEENS_9allocatorIS4_EEE5clearEv+_ZN3paf4listIN5msgmw12IntrusivePtrINS1_5EventEEENS_9allocatorIS4_EEE9pop_frontEv")
set_source_files_properties(user_session_power_manager.cpp PROPERTIES COMPILE_OPTIONS
	"-Xnoinline=_ZN3paf4listIN5msgmw23UserSessionPowerManager4ItemENS_9allocatorIS3_EEE5clearEv")
set_source_files_properties(messages_db.cpp PROPERTIES COMPILE_OPTIONS
	"-Xnoinline=_ZN5msgmw10MessagesDb5CloseEv")
set_source_files_properties(user_session.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=32)
# Sony inlined the erase by key into its callers
set_source_files_properties(command_server.cpp PROPERTIES COMPILE_OPTIONS
	"-Xinline=_ZN3paf5_TreeINS_12_Tmap_traitsIPN4IPMI7SessionEN5msgmw12IntrusivePtrINS5_14CommandSessionEEENS_4lessIS4_EEEEE5eraseERKS4_+_ZN3paf5_TreeINS_12_Tmap_traitsIhN5msgmw13CommandServer6ResultENS_4lessIhEEEEE5eraseERKh")
set_source_files_properties(process_manager.cpp PROPERTIES COMPILE_OPTIONS
	"-Xinline=_ZN3paf5_TreeINS_12_Tmap_traitsIiN5msgmw14ProcessManager5StateENS_4lessIiEEEEE5eraseERKi+_ZN3paf5_TreeINS_12_Tmap_traitsIiNS_3setIyNS_4lessIyEENS_9allocatorIyEEEENS3_IiEEEEE5eraseERKi+_ZN3paf5_TreeINS_12_Tset_traitsIyNS_4lessIyEEEEE5eraseERKy")
set_source_files_properties(mw_sync.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=10)
