enable_language(CXX)
# SceLibLocationDolceProvide (vs0_tarpatch:vsh/shell/liblocation_dolce_provider.suprx), built by
# Sony with SNC 3.57 in C++ with exceptions and static SceLibc + libsnc.
set(MODULE_IMPORT_NAMES vsh/paf/exports.yml)
set(LIBC_DIR ${PSP2_SRC}/sys/internal/usermode/src/libc)
set(LIBSNC_DIR ${PSP2_SRC}/toolchains/libsnc)

psp2_module(vs0_tarpatch_vsh_shell_liblocation_dolce_provider KIND user COMPILER snc SOURCES
	../location_service/location_logger.cpp
	../location_service/location_timer.cpp
	../location_service/location_log_writer.cpp
	src/provider_heap.cpp
	src/provider_controller_dolce.cpp
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_prx.c
	${LIBC_DIR}/psp2io_static.c
	${LIBC_DIR}/xfiles.c
	${LIBC_DIR}/xlock.c
	${LIBC_DIR}/xmtx.c
	${LIBC_DIR}/dinkumtls.c
	${LIBC_DIR}/fclose.c
	${LIBC_DIR}/fflush.c
	${LIBC_DIR}/unwind_pr.cpp
	${LIBC_DIR}/unwind_pr_static.c
	${LIBC_DIR}/cppsemantics_static.cpp
	${LIBC_DIR}/unwinder_static.c
	${LIBC_DIR}/unwinder_asm.S
	${LIBC_DIR}/snc_personality.c
	${LIBC_DIR}/cxxabi_typeinfo.cpp
	${LIBSNC_DIR}/rtti.c
	${LIBSNC_DIR}/i64ops.c
	${LIBSNC_DIR}/i32ops.c
	${LIBSNC_DIR}/aeabi_div0.c
	${LIBC_DIR}/bsearch.c
	${LIBC_DIR}/terminate.cpp
	${LIBC_DIR}/exception.cpp
	${LIBC_DIR}/typeinfo.cpp
	${LIBC_DIR}/rtglobals.cpp
)

# Module and location_service sources use PAF headers and shell's internal headers
set(LOC_PROVIDER_SRCS
	../location_service/location_logger.cpp
	../location_service/location_timer.cpp
	../location_service/location_log_writer.cpp
	src/provider_heap.cpp
	src/provider_controller_dolce.cpp
)
set_source_files_properties(${LOC_PROVIDER_SRCS} PROPERTIES
	INCLUDE_DIRECTORIES "${PSP2_SRC}/vsh/paf/include;${PSP2_SRC}/vsh/paf;${PSP2_SRC}/contrib/sqlite-3.7.6.3;${PSP2_SRC}/vsh/app/common/src;${PSP2_SRC}/sys/internal/usermode/src;${PSP2_SRC}/vsh/lowlayer/src;${PSP2_SRC}/vsh/app/shell/src"
)

# Static SceLibc C sources use libc/include; C++ runtime sources use SDK headers + exceptions
set(LIBC_C_SRCS
	${LIBC_DIR}/psp2io_static.c
	${LIBC_DIR}/xfiles.c
	${LIBC_DIR}/xlock.c
	${LIBC_DIR}/xmtx.c
	${LIBC_DIR}/dinkumtls.c
	${LIBC_DIR}/fclose.c
	${LIBC_DIR}/fflush.c
	${LIBC_DIR}/unwind_pr_static.c
	${LIBC_DIR}/unwinder_static.c
	${LIBC_DIR}/snc_personality.c
	${LIBC_DIR}/bsearch.c
)
set_source_files_properties(${LIBC_C_SRCS} PROPERTIES
	INCLUDE_DIRECTORIES "${LIBC_DIR}/include;${LIBC_DIR}"
)

set_source_files_properties(../location_service/location_logger.cpp PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=28
)

set(LIBC_CXX_SRCS
	${LIBC_DIR}/unwind_pr.cpp
	${LIBC_DIR}/cppsemantics_static.cpp
	${LIBC_DIR}/cxxabi_typeinfo.cpp
	${LIBC_DIR}/terminate.cpp
	${LIBC_DIR}/exception.cpp
	${LIBC_DIR}/typeinfo.cpp
	${LIBC_DIR}/rtglobals.cpp
)
set_source_files_properties(${LIBC_CXX_SRCS} PROPERTIES
	INCLUDE_DIRECTORIES "$ENV{PSP2_SDK}/target/include;${LIBC_DIR}"
	COMPILE_OPTIONS "-Xc+=exceptions"
)
set_source_files_properties(
	${LIBC_DIR}/cppsemantics_static.cpp
	${LIBC_DIR}/unwind_pr.cpp
	${LIBC_DIR}/cxxabi_typeinfo.cpp
	${LIBC_DIR}/rtglobals.cpp PROPERTIES
	COMPILE_OPTIONS "-Xc+=exceptions;-Xblxcall=1"
)
set_source_files_properties(
	${LIBC_DIR}/snc_personality.c
	${LIBC_DIR}/unwind_pr_static.c
	${LIBC_DIR}/unwinder_static.c PROPERTIES
	COMPILE_OPTIONS -Xblxcall=1
)
set_source_files_properties(${LIBC_DIR}/typeinfo.cpp PROPERTIES
	COMPILE_DEFINITIONS SCE_LIBC_STATIC_VOID_ONLY
)
set_source_files_properties(${LIBSNC_DIR}/rtti.c PROPERTIES
	LANGUAGE CXX
	INCLUDE_DIRECTORIES "$ENV{PSP2_SDK}/target/include;${LIBC_DIR}"
	COMPILE_OPTIONS "-Tp;-Xc+=exceptions;-Xstd=cpp11;-Xblxcall=1"
)

target_compile_definitions(vs0_tarpatch_vsh_shell_liblocation_dolce_provider PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_tarpatch_vsh_shell_liblocation_dolce_provider PRIVATE
	-Wl,--gc-sections
	# The original PRX retains the CRT wrapper even without callers.
	-Wl,--undefined=atexit
)
