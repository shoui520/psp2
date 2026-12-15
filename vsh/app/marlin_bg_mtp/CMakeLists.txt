enable_language(CXX)
# SceMarlinBgMtp (vs0:app/NPXS10029/eboot.bin), built by Sony with SNC 3.57 in C++:
# background MTP/Marlin DRM bridge, linked with Sony's static PAF CRT/heap (dlmalloc 2.8.4
# with Sony's patch) and the 3.65 SDK's start code.
set(marlin_dlmalloc_source "${CMAKE_CURRENT_BINARY_DIR}/dlmalloc.c")
configure_file("${PSP2_SRC}/contrib/dlmalloc-2.8.4/malloc.c" "${marlin_dlmalloc_source}" COPYONLY)
execute_process(COMMAND patch -s "${marlin_dlmalloc_source}"
	"${PSP2_SRC}/vsh/paf/src/misc/allocator/dlmalloc/dlmalloc_sce.patch"
	RESULT_VARIABLE marlin_patch_result ERROR_VARIABLE marlin_patch_error)
if(NOT marlin_patch_result EQUAL 0)
	message(FATAL_ERROR "marlin_bg_mtp dlmalloc patch failed: ${marlin_patch_error}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
	"${PSP2_SRC}/contrib/dlmalloc-2.8.4/malloc.c"
	"${PSP2_SRC}/vsh/paf/src/misc/allocator/dlmalloc/dlmalloc_sce.patch")

psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	marlin_bg_mtp.cpp
	mtp_marlin_client.cpp
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_start.S
	${PSP2_SRC}/vsh/paf/src/std/stdc/static_runtime.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/global_heap.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/stdlib.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/stdio.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/memory.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/string.c
	${PSP2_SRC}/vsh/paf/src/std/stdc++/new.c
	${PSP2_SRC}/vsh/paf/src/std/stdc/mem_neon.S
	${PSP2_SRC}/vsh/paf/src/std/stdc++/atexit.c
	${PSP2_SRC}/vsh/paf/src/std/stdc++/paf_crt_mgr.c
	${PSP2_SRC}/vsh/paf/src/common/halt_assert.c
	${PSP2_SRC}/vsh/paf/src/thread/mutex.cpp
	${PSP2_SRC}/vsh/paf/src/misc/allocator/heap_allocator.cpp
	${marlin_dlmalloc_source}
	${PSP2_SRC}/toolchains/libsnc/weak_calls.c
)
target_include_directories(${PSP2_TARGET} PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/src"
	"${PSP2_SRC}/sys/internal/include")
target_compile_definitions(${PSP2_TARGET} PRIVATE
	PAF_STATIC_STDIO_INIT
	PSP2_STRIP_UNUSED)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--undefined=_stop
	-Wl,--undefined=at_quick_exit
	-Wl,--undefined=atexit
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv
	-Wl,--undefined=sce_paf_memfill32
	-Wl,--undefined=screenShotForwardOff)
target_compile_options(${PSP2_TARGET} PRIVATE
	$<$<COMPILE_LANGUAGE:C,CXX>:-Xautoinlinesize=8>)
set_source_files_properties(marlin_bg_mtp.cpp mtp_marlin_client.cpp PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=0)
set_source_files_properties(
	${PSP2_SRC}/vsh/paf/src/misc/allocator/heap_allocator.cpp
	${PSP2_SRC}/vsh/paf/src/thread/mutex.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;SCE_CRT0_LIBC_TLS")
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/std/stdc/mem_neon.S PROPERTIES
	COMPILE_DEFINITIONS PAF_MEM_NEON_SPLIT_SECTIONS)
set_source_files_properties(${marlin_dlmalloc_source} PROPERTIES
	INCLUDE_DIRECTORIES "${PSP2_SRC}/vsh/paf/src/misc/allocator/dlmalloc"
	COMPILE_OPTIONS -Xautoinlinesize=21)
