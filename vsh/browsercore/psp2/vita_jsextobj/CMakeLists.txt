enable_language(CXX)

set(LIBSNC_DIR ${PSP2_SRC}/toolchains/libsnc)

psp2_module(vs0_data_external_webcore_vita_jsextobj KIND user COMPILER snc SOURCES
	module_entry.cpp
	privilege_ext_com.cpp
	privilege_ext_entry.cpp
	privilege_ext_impl.cpp
	js_ext_object.cpp
	factory_registry.cpp
	js_ext_factory.cpp
	plugin_manager.cpp
	utf_conv.cpp
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_prx.c
	web_plugin_loader.c
	${LIBSNC_DIR}/pure_virt.c
	${LIBSNC_DIR}/unwind_pr0.c
	${LIBSNC_DIR}/unwind_pr1.c
	${LIBSNC_DIR}/error.c
)

target_compile_definitions(vs0_data_external_webcore_vita_jsextobj PRIVATE
	PSP2_STRIP_UNUSED
	SCE_CRT0_LIBC_TLS
)

target_include_directories(vs0_data_external_webcore_vita_jsextobj BEFORE PRIVATE
	$ENV{PSP2_SDK}/target/include
	$ENV{PSP2_SDK}/target/include_common
)

target_include_directories(vs0_data_external_webcore_vita_jsextobj PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
	${PSP2_SRC}/sys/internal/usermode/src
)

set(VITA_JSEXTOBJ_CXX_SRCS
	module_entry.cpp
	privilege_ext_com.cpp
	privilege_ext_entry.cpp
	privilege_ext_impl.cpp
	js_ext_object.cpp
	factory_registry.cpp
	js_ext_factory.cpp
	plugin_manager.cpp
	utf_conv.cpp
)

set_source_files_properties(${VITA_JSEXTOBJ_CXX_SRCS} PROPERTIES
	COMPILE_OPTIONS "-fno-rtti;-fno-exceptions"
)

set_source_files_properties(
	${LIBSNC_DIR}/pure_virt.c
	${LIBSNC_DIR}/unwind_pr0.c
	${LIBSNC_DIR}/unwind_pr1.c PROPERTIES
	COMPILE_OPTIONS "-Xblxcall=1"
)

set_source_files_properties(${LIBSNC_DIR}/error.c PROPERTIES
	LANGUAGE CXX
	COMPILE_OPTIONS "-Tp;-fno-rtti;-fno-exceptions;-Xblxcall=1"
)

target_link_options(vs0_data_external_webcore_vita_jsextobj PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=atexit
	-Wl,--undefined=at_quick_exit
	-Wl,--undefined=__aeabi_unwind_cpp_pr0
	-Wl,--undefined=__aeabi_unwind_cpp_pr1
)
