enable_language(CXX)
# SceNpMessage (vs0:sys/external/np_message.suprx):
# Public NP Message library, built by Sony with SNC in C++:
# psm_message_lib.cpp + shared msg_api backend + static PAF subset +
# NP community helper + SQLite 3.7.6.3 (configured identically to sqlite.suprx).

set(npmsg_dlmalloc_source "${CMAKE_CURRENT_BINARY_DIR}/dlmalloc.c")
configure_file("${PSP2_SRC}/contrib/dlmalloc-2.8.4/malloc.c" "${npmsg_dlmalloc_source}" COPYONLY)
execute_process(COMMAND patch -s "${npmsg_dlmalloc_source}"
	"${PSP2_SRC}/vsh/paf/src/misc/allocator/dlmalloc/dlmalloc_sce.patch"
	RESULT_VARIABLE npmsg_patch_result ERROR_VARIABLE npmsg_patch_error)
if(NOT npmsg_patch_result EQUAL 0)
	message(FATAL_ERROR "np_message dlmalloc patch failed: ${npmsg_patch_error}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
	"${PSP2_SRC}/contrib/dlmalloc-2.8.4/malloc.c"
	"${PSP2_SRC}/vsh/paf/src/misc/allocator/dlmalloc/dlmalloc_sce.patch")

set(npmsg_sqlite_upstream "${PSP2_SRC}/contrib/sqlite-3.7.6.3/upstream/sqlite-src-3070603")
set(npmsg_sqlite_dir "${PSP2_SRC}/vsh/app/common/src/sqlite")
set(npmsg_sqlite_generated "${CMAKE_CURRENT_BINARY_DIR}/sqlite-config")
file(MAKE_DIRECTORY "${npmsg_sqlite_generated}")
find_program(npmsg_native_make NAMES gmake make REQUIRED)
find_program(npmsg_native_cc NAMES cc clang REQUIRED)
find_program(npmsg_native_patch NAMES patch REQUIRED)

set(npmsg_sqlite_keyword_options "-DSQLITE_OMIT_ANALYZE -DSQLITE_OMIT_REINDEX -DSQLITE_OMIT_VACUUM -DSQLITE_OMIT_AUTOVACUUM -DSQLITE_OMIT_WAL -DSQLITE_OMIT_VIRTUALTABLE -DSQLITE_OMIT_EXPLAIN")
set(npmsg_sqlite_parser_options "${npmsg_sqlite_keyword_options} -DSQLITE_ENABLE_UPDATE_DELETE_LIMIT")
add_custom_command(OUTPUT "${npmsg_sqlite_generated}/sqlite3.c"
	COMMAND "${CMAKE_COMMAND}" -E env "CC=${npmsg_native_cc}"
		"${npmsg_sqlite_upstream}/configure" --disable-shared --disable-readline
	COMMAND "${CMAKE_COMMAND}" -E rm -f keywordhash.h parse.c parse.h
		opcodes.c opcodes.h sqlite3.c
	COMMAND "${npmsg_native_make}" keywordhash.h "OPTS=${npmsg_sqlite_keyword_options}"
	COMMAND "${npmsg_native_make}" sqlite3.c "OPTS=${npmsg_sqlite_parser_options}"
	COMMAND "${npmsg_native_patch}" sqlite3.c "${npmsg_sqlite_dir}/mutex-appdef.patch"
	COMMAND "${npmsg_native_patch}" sqlite3.c "${npmsg_sqlite_dir}/journal-alignment.patch"
	COMMAND "${npmsg_native_patch}" sqlite3.c "${npmsg_sqlite_dir}/lookaside-default.patch"
	COMMAND "${npmsg_native_patch}" sqlite3.c "${npmsg_sqlite_dir}/open-flags-mask.patch"
	COMMAND "${npmsg_native_patch}" sqlite3.c "${npmsg_sqlite_dir}/line-offsets.patch"
	WORKING_DIRECTORY "${npmsg_sqlite_generated}"
	DEPENDS "${npmsg_sqlite_upstream}/src/parse.y"
		"${npmsg_sqlite_upstream}/tool/mkkeywordhash.c"
		"${npmsg_sqlite_dir}/mutex-appdef.patch"
		"${npmsg_sqlite_dir}/journal-alignment.patch"
		"${npmsg_sqlite_dir}/lookaside-default.patch"
		"${npmsg_sqlite_dir}/open-flags-mask.patch"
		"${npmsg_sqlite_dir}/line-offsets.patch"
	VERBATIM)

set(MODULE_IMPORT_NAMES vsh/lowlayer/src/ipmi_nongame/exports.yml)
psp2_module(vs0_sys_external_np_message KIND user COMPILER snc SOURCES
	psm_message_lib.cpp
	../msg_api/msg_api_session.cpp
	../msg_api/msg_api_sync.cpp
	../msg_api/msg_api_db.cpp
	../msg_api/msg_api_core.cpp
	../msg_api/msg_api_ipmi.cpp
	../msg_api/msg_api_workers.cpp
	../msg_api/msg_api_worker_base.cpp
	../msg_api/msg_api_util.cpp
	../msg_api/np_community_ext.c
	module_crt.c
	${PSP2_SRC}/vsh/app/common/src/np/np_community/np_community.c
	${PSP2_SRC}/vsh/app/common/src/np/np_community/np_community_profile.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/static_runtime.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/global_heap.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/stdlib.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/stdio.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/printf.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/format.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/ctype.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/memory.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/string.c
	${PSP2_SRC}/vsh/paf/src/std/stdc++/basic_string.cpp
	${PSP2_SRC}/vsh/paf/src/std/stdc++/new.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/mem_neon.S
	${PSP2_SRC}/vsh/paf/src/std/stdc++/atexit.c
	${PSP2_SRC}/vsh/paf/src/std/stdc++/paf_crt_mgr.c
	${PSP2_SRC}/vsh/paf/src/common/halt_assert.c
	${PSP2_SRC}/vsh/paf/src/common/char_encoding.cpp
	${PSP2_SRC}/vsh/paf/src/common/string_util.cpp
	${PSP2_SRC}/vsh/paf/src/thread/mutex.cpp
	${PSP2_SRC}/vsh/paf/src/thread/rmutex.cpp
	${PSP2_SRC}/vsh/paf/src/thread/semaphore.cpp
	${PSP2_SRC}/vsh/paf/src/thread/thread.cpp
	${PSP2_SRC}/vsh/paf/src/thread/thread_id_cache.cpp
	${PSP2_SRC}/vsh/paf/src/misc/allocator/heap_allocator.cpp
	${npmsg_dlmalloc_source}
	${PSP2_SRC}/vsh/paf/src/misc/file/error.c
	${PSP2_SRC}/vsh/paf/src/misc/file/localfile.cpp
	${PSP2_SRC}/vsh/paf/src/misc/file/localfile_platform.cpp
	${PSP2_SRC}/vsh/paf/src/misc/file/memfile.cpp
	${PSP2_SRC}/vsh/paf/src/misc/file/bufferedfile.cpp
	${PSP2_SRC}/vsh/paf/src/misc/datetime/datetime.cpp
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/ces_context.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/ces_ucs_context.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/ces_ucs_callback.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/Str_UTF16_UTF8.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/Str_UTF8_UTF16.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF16_UTF8.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF16BE_UTF8.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF8.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF16.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF16BE.c
	${npmsg_sqlite_dir}/sqlite3.c
	${npmsg_sqlite_dir}/os_psp2.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64mod.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr1.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/weak_calls.c
)

add_custom_target(vs0_sys_external_np_message_sqlite_core
	DEPENDS "${npmsg_sqlite_generated}/sqlite3.c")
add_dependencies(vs0_sys_external_np_message vs0_sys_external_np_message_sqlite_core)

target_include_directories(vs0_sys_external_np_message PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}/../msg_api"
	"${CMAKE_CURRENT_BINARY_DIR}"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/src"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/sys/internal/include")

target_compile_definitions(vs0_sys_external_np_message PRIVATE
	PAF_STATIC_STDIO_INIT
	PSP2_STRIP_UNUSED)

target_link_options(vs0_sys_external_np_message PRIVATE -Wl,--gc-sections -Wl,--undefined=sce_paf_memfill32 -Wl,--undefined=_ZN7msg_api17MsgApiSessionImpl19EnqueueCancelNotifyERKNS_12IntrusivePtrINS_10MsgApiTaskEEE)

set_source_files_properties(
	${PSP2_SRC}/vsh/paf/src/std/stdc/global_heap.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/stdlib.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/stdio.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/printf.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/format.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/ctype.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/memory.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/string.c
	${PSP2_SRC}/vsh/paf/src/std/stdc++/new.c
	${PSP2_SRC}/vsh/paf/src/std/stdc++/atexit.c
	${PSP2_SRC}/vsh/paf/src/std/stdc++/paf_crt_mgr.c
	${PSP2_SRC}/vsh/paf/src/common/halt_assert.c
	${PSP2_SRC}/vsh/paf/src/common/char_encoding.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=8)

set_source_files_properties(
	${PSP2_SRC}/vsh/paf/src/common/string_util.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=12)

set_source_files_properties(
	${PSP2_SRC}/vsh/paf/src/misc/allocator/heap_allocator.cpp
	${PSP2_SRC}/vsh/paf/src/thread/mutex.cpp
	${PSP2_SRC}/vsh/paf/src/thread/rmutex.cpp
	${PSP2_SRC}/vsh/paf/src/thread/semaphore.cpp
	${PSP2_SRC}/vsh/paf/src/thread/thread.cpp
	${PSP2_SRC}/vsh/paf/src/thread/thread_id_cache.cpp
	${PSP2_SRC}/vsh/paf/src/misc/file/bufferedfile.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)

set_source_files_properties(${npmsg_dlmalloc_source} PROPERTIES
	INCLUDE_DIRECTORIES "${PSP2_SRC}/vsh/paf/src/misc/allocator/dlmalloc"
	COMPILE_OPTIONS -Xautoinlinesize=21)

set_source_files_properties(${PSP2_SRC}/vsh/paf/src/std/stdc/mem_neon.S PROPERTIES
	COMPILE_DEFINITIONS PAF_MEM_NEON_SPLIT_SECTIONS)

set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c PROPERTIES
	COMPILE_OPTIONS -Xssp=all)
