enable_language(CXX)
# one Sony build, shipped as vs0:app/NPXS10013 and vs0:app/NPXS10098: the target is named from the rel
string(REPLACE "/" "_" PSP2_TARGET "${m}")
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	gaikai-player.c
	player.cpp
	heap.cpp
	network.cpp
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_prx.c
)
target_compile_definitions(${PSP2_TARGET} PRIVATE PSP2_STRIP_UNUSED SCE_CRT0_LIBC_TLS)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=atexit
	-Wl,--undefined=at_quick_exit
)
target_include_directories(${PSP2_TARGET} PRIVATE "${PSP2_SRC}/sys/internal/usermode/src")
set_source_files_properties(player.cpp PROPERTIES COMPILE_OPTIONS "-O0;-fno-rtti;-fno-exceptions")
set_property(SOURCE player.cpp heap.cpp APPEND PROPERTY INCLUDE_DIRECTORIES "$ENV{PSP2_SDK}/target/include")
set_source_files_properties(heap.cpp PROPERTIES COMPILE_OPTIONS "-fno-rtti;-fno-exceptions")
# Keep the heap entry points until the remaining player clients are linked.
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--undefined=gk_create_heap
	-Wl,--undefined=gk_destroy_heap
	-Wl,--undefined=gk_calloc
	-Wl,--undefined=_Znwj
	-Wl,--undefined=_ZdlPv
)
