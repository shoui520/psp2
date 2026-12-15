set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	libSceSecondScreen.c
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
)
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i64ops.c
	PROPERTIES COMPILE_OPTIONS -Xssp=all)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=__udivdi3
	-Wl,--undefined=__udivsi3
	-Wl,--undefined=__aeabi_unwind_cpp_pr0
	-Wl,--undefined=__aeabi_unwind_cpp_pr1
)
target_include_directories(${PSP2_TARGET} PRIVATE "${PSP2_SRC}/vsh/paf")
target_compile_definitions(${PSP2_TARGET} PRIVATE PSP2_STRIP_UNUSED)
