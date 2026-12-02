# SceSqliteVsh (vs0:sys/external/sqlite.suprx): SQLite 3.7.6.3, configured and patched as Sony
# built it (its amalgamation in sqlite3.c with Sony's options), Sony's OS layer (os_psp2.c) and
# the SNC runtime's helpers it links. Its paf imports take libpaf's link names.
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml)
set(sqlite_upstream "${PSP2_SRC}/contrib/sqlite-3.7.6.3/upstream/sqlite-src-3070603")
set(sqlite_generated "${CMAKE_CURRENT_BINARY_DIR}/sqlite-config")
file(MAKE_DIRECTORY "${sqlite_generated}")
find_program(sqlite_native_make NAMES gmake make REQUIRED)
find_program(sqlite_native_cc NAMES cc clang REQUIRED)
find_program(sqlite_native_patch NAMES patch REQUIRED)

set(sqlite_keyword_options "-DSQLITE_OMIT_ANALYZE -DSQLITE_OMIT_REINDEX -DSQLITE_OMIT_VACUUM -DSQLITE_OMIT_AUTOVACUUM -DSQLITE_OMIT_WAL -DSQLITE_OMIT_VIRTUALTABLE -DSQLITE_OMIT_EXPLAIN")
set(sqlite_parser_options "${sqlite_keyword_options} -DSQLITE_ENABLE_UPDATE_DELETE_LIMIT")
add_custom_command(OUTPUT "${sqlite_generated}/sqlite3.c"
	COMMAND "${CMAKE_COMMAND}" -E env "CC=${sqlite_native_cc}"
		"${sqlite_upstream}/configure" --disable-shared --disable-readline
	COMMAND "${CMAKE_COMMAND}" -E rm -f keywordhash.h parse.c parse.h
		opcodes.c opcodes.h sqlite3.c
	COMMAND "${sqlite_native_make}" keywordhash.h "OPTS=${sqlite_keyword_options}"
	COMMAND "${sqlite_native_make}" sqlite3.c "OPTS=${sqlite_parser_options}"
	COMMAND "${sqlite_native_patch}" sqlite3.c
		"${CMAKE_CURRENT_SOURCE_DIR}/mutex-appdef.patch"
	COMMAND "${sqlite_native_patch}" sqlite3.c
		"${CMAKE_CURRENT_SOURCE_DIR}/journal-alignment.patch"
	COMMAND "${sqlite_native_patch}" sqlite3.c
		"${CMAKE_CURRENT_SOURCE_DIR}/lookaside-default.patch"
	COMMAND "${sqlite_native_patch}" sqlite3.c
		"${CMAKE_CURRENT_SOURCE_DIR}/open-flags-mask.patch"
	COMMAND "${sqlite_native_patch}" sqlite3.c
		"${CMAKE_CURRENT_SOURCE_DIR}/line-offsets.patch"
	WORKING_DIRECTORY "${sqlite_generated}"
	DEPENDS "${sqlite_upstream}/src/parse.y" "${sqlite_upstream}/tool/mkkeywordhash.c"
		"${CMAKE_CURRENT_SOURCE_DIR}/CMakeLists.txt"
		"${CMAKE_CURRENT_SOURCE_DIR}/mutex-appdef.patch"
		"${CMAKE_CURRENT_SOURCE_DIR}/journal-alignment.patch"
		"${CMAKE_CURRENT_SOURCE_DIR}/lookaside-default.patch"
		"${CMAKE_CURRENT_SOURCE_DIR}/open-flags-mask.patch"
		"${CMAKE_CURRENT_SOURCE_DIR}/line-offsets.patch"
	VERBATIM)
psp2_module(vs0_sys_external_sqlite KIND user COMPILER snc SOURCES
	module.c
	sqlite3.c
	os_psp2.c
	../../../../../sys/sdk/target/src/libsnc/i32ops.c
	../../../../../sys/sdk/target/src/libsnc/aeabi_div0.c
	../../../../../sys/sdk/target/src/libsnc/i64ops.c
	../../../../../sys/sdk/target/src/libsnc/i64mod.c
	../../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
)
add_custom_target(vs0_sys_external_sqlite_core
	DEPENDS "${sqlite_generated}/sqlite3.c")
add_dependencies(vs0_sys_external_sqlite vs0_sys_external_sqlite_core)
# sqlite3.h by name, as Sony's os_psp2.c includes it
target_include_directories(vs0_sys_external_sqlite PRIVATE "${CMAKE_CURRENT_BINARY_DIR}"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3" "${PSP2_SRC}/vsh/paf/include")
# Sony linked with psp2ld --strip-unused, which drops the functions nothing references
# (sqlite3_vsnprintf, sqlite3_blob_reopen, sqlite3_stmt_readonly, the sqlite3_wal_* entry
# points, libsnc's __modsi3 and __aeabi_idiv0): a section per SNC function, and --gc-sections
target_compile_definitions(vs0_sys_external_sqlite PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_sys_external_sqlite PRIVATE -Wl,--gc-sections)
