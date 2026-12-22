enable_language(CXX)

set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml)
set(signup_crt ${PSP2_SRC}/sys/internal/usermode/src/crt)
set(signup_sysmodule ${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub)
set(signup_webview ${PSP2_SRC}/vsh/app/common/src/webview)
set(signup_widgets ${PSP2_SRC}/vsh/app/common/src/signin_ext)
set(signup_widget_sources
	${signup_widgets}/signin_ext_app.cpp
	${signup_widgets}/list_edge.cpp
	${signup_widgets}/plane_shadow.cpp
	${signup_widgets}/list_edge_obj.cpp
)

psp2_module(vs0_app_NPXS10030_eboot KIND user COMPILER snc SOURCES
	quick_signup_main.cpp
	quick_signup_plugin.cpp
	${signup_widget_sources}
	${signup_widgets}/list_edge_shader.cpp
	${signup_widgets}/cg/programs.S
	${signup_crt}/crt0_main.c
	${signup_crt}/crt0_start.S
	${signup_sysmodule}/sysmodule_internal_arg.c
	${signup_webview}/app_common_net.cpp
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
)
target_include_directories(vs0_app_NPXS10030_eboot PRIVATE
	${signup_widgets}
	${PSP2_SRC}/sys/internal/include
	${PSP2_SRC}/vsh/paf/include
	${PSP2_SRC}/vsh/paf
	${signup_sysmodule}
	${signup_webview}
)
target_compile_definitions(vs0_app_NPXS10030_eboot PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_app_NPXS10030_eboot PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--undefined=_stop
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv
	-Wl,--undefined=sceSysmoduleUnloadModuleInternalWithArgUser
)
set_source_files_properties(quick_signup_main.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0)
set_source_files_properties(${signup_crt}/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit"
)
set_source_files_properties(${signup_sysmodule}/sysmodule_internal_arg.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections"
)
set_source_files_properties(${signup_webview}/app_common_net.cpp PROPERTIES
	COMPILE_DEFINITIONS APP_COMMON_NET_NP
)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x480000;PAF_PRX_LOADER_STUB_SYSMODULE"
)
set_source_files_properties(${signup_widget_sources} PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0)
set_source_files_properties(${signup_widgets}/list_edge_shader.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=40)

include("${PSP2_SRC}/vsh/paf/cg/cg.cmake")
psp2_paf_cg(vs0_app_NPXS10030_eboot "${signup_widgets}/cg")
