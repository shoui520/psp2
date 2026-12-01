# SceLibJson (vs0:sys/external/libSceJson.suprx): sce::Json, C++ built by Sony
# with SNC 3.57.  The library is linked statically into other modules too,
# which build these sources from here.
# Sony linked SceLibJson with psp2ld Identical Code Folding (--icf), collapsing
# identical C++ methods, iterators, and destructors to one address.
enable_language(CXX)
find_program(PSP2_LLD ld.lld)
if(PSP2_LLD)
	set(CMAKE_CXX_LINK_EXECUTABLE
		"${PSP2_LLD} -q -T ${CMAKE_SOURCE_DIR}/cmake/prx.ld --gc-sections --icf=all --ignore-data-address-equality <OBJECTS> -o <TARGET>")
endif()
psp2_module(vs0_sys_external_libSceJson KIND user COMPILER snc SOURCES
	json_libc.cpp
	json_runtime.cpp
	json_value.cpp
	json_container.cpp
	../../../../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../../../../sys/sdk/target/src/libsnc/unwind_pr1.c
)
target_compile_definitions(vs0_sys_external_libSceJson PRIVATE PSP2_STRIP_UNUSED)
