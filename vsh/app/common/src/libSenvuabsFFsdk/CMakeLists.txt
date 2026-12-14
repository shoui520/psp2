psp2_module(vs0_vsh_common_libSenvuabsFFsdk KIND user COMPILER snc SOURCES
	vump4_api.c
	vump4_util.c
	vump4_mem.c
	vump4_sgpd.c
	vump4_free.c
	vump4_list.c
	vump4_parse_top.c
	vump4_seg.c
	vump4_free_box.c
	vump4_parse_media.c
	vump4_parse_sample.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
)
target_compile_definitions(vs0_vsh_common_libSenvuabsFFsdk PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_vsh_common_libSenvuabsFFsdk PRIVATE -Wl,--gc-sections
	# psp2ld kept these, which nothing in the module calls
	-Wl,--undefined=__aeabi_unwind_cpp_pr0)
set_source_files_properties(
	vump4_api.c
	vump4_util.c
	vump4_mem.c
	vump4_sgpd.c
	vump4_list.c
	vump4_parse_top.c
	vump4_parse_media.c
	vump4_parse_sample.c
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0
)
# The destructor files inline their own small list destructors (and only those)
set_source_files_properties(
	vump4_free.c
	vump4_seg.c
	vump4_free_box.c
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=16
)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	PROPERTIES COMPILE_DEFINITIONS LIBSNC_OMIT_SIGNED_DIVISION
	# Sony built the 64-bit helpers with stack guards on every function
	COMPILE_OPTIONS -Xssp=all
)
