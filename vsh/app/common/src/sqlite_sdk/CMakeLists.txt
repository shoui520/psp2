# SceSqlite (vs0:sys/external/libSceSqlite.suprx): SQLite 3.6.23.1 from the
# vendored amalgamation (sqlite3.c sets Sony's options), Sony's OS
# layer (os_psp2.c) and the C library pieces it runs on (libc_psp2.c), plus the
# parts of the SNC runtime (libsnc) the original links in.
psp2_module(vs0_sys_external_libSceSqlite KIND user COMPILER snc SOURCES
	os_psp2.c
	libc_psp2.c
	sqlite3.c
	localtime.c
	vfs_time.c
	../../../../../sys/sdk/target/src/libsnc/i32ops.c
	../../../../../sys/sdk/target/src/libsnc/aeabi_div0.c
	../../../../../sys/sdk/target/src/libsnc/i64ops.c
	../../../../../sys/sdk/target/src/libsnc/i64mod.c
	../../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
)

if(TARGET vs0_sys_external_libSceSqlite)
	# sqlite3.h by name, as Sony's os_psp2.c includes it
	target_include_directories(vs0_sys_external_libSceSqlite PRIVATE "${PSP2_SRC}/contrib/sqlite-3.6.23.1")
	target_compile_definitions(vs0_sys_external_libSceSqlite PRIVATE PSP2_STRIP_UNUSED)
	target_link_options(vs0_sys_external_libSceSqlite PRIVATE -Wl,--gc-sections)
endif()
