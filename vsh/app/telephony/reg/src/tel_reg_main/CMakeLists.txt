enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	main.cpp
	tel_reg_main_plugin.cpp
	tel_reg_plugin_loader_sm.cpp
	${PSP2_SRC}/vsh/paf/src/prx_loader.cpp
	${PSP2_SRC}/sys/sdk/target/src/libSceSysmodule_stub/sysmodule_internal_arg.c
	${PSP2_SRC}/sys/sdk/target/src/crt0/crt0_main.c
	${PSP2_SRC}/sys/sdk/target/src/crt0/crt0_start.S
	${PSP2_SRC}/vsh/lowlayer/src/shell_svc/weak_call.cpp
	${PSP2_SRC}/vsh/app/common/src/webview/app_common_net.cpp
	${PSP2_SRC}/vsh/app/common/src/webview/app_common_message_dialog_listener.cpp
	${PSP2_SRC}/vsh/app/common/src/webview/app_common_webview_listener.cpp
	${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog/layouts.cpp
	${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog/common_gui_dialog.cpp
	${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog/dialog.cpp
	tel_client_ipc.cpp
)
target_include_directories(${PSP2_TARGET} PRIVATE
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/vsh/app/common/src/webview"
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${PSP2_SRC}/sys/internal/usermode/src/common_gui_dialog"
	"${PSP2_SRC}/vsh/cdlg/src/msg_dialog"
	"${PSP2_SRC}/sys/sdk/target/src/libSceSysmodule_stub"
)
target_compile_definitions(${PSP2_TARGET} PRIVATE PSP2_STRIP_UNUSED)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--undefined=sceSysmoduleUnloadModuleInternalWithArgUser
	-Wl,--undefined=_Z17shellSvcWeakCall0iii
	-Wl,--undefined=_Z17shellSvcWeakCall1iii
	-Wl,--undefined=_Z24pafPrxLoaderUnloadModulejjPvjPi
	-Wl,--undefined=_stop
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv
	-Wl,--defsym=_ZN3paf2ui15WebViewListenerC2Ev=ScePafWebMapView_794A8DD2
	-Wl,--defsym=_ZN3paf2ui15WebViewListenerD2Ev=ScePafWebMapView_36FCBE5F
	-Wl,--defsym=_ZN3paf2ui19WebViewDataListenerC2Ev=ScePafWebMapView_7B01B9F2
	-Wl,--defsym=_ZN3paf2ui19WebViewDataListenerD2Ev=ScePafWebMapView_3BCB03B2
	-Wl,--defsym=_ZN3paf2ui7WebView16OnWebCoreStartedEv=ScePafWebMapView_3C88A96E
	-Wl,--defsym=_ZN3paf2ui7WebView13SetChosenFileERKNS_6common6StringES5_=ScePafWebMapView_B8CFECAE
)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x400000;PAF_PRX_LOADER_STUB_SYSMODULE"
)
# the syscall wrappers come from the stub library, built without stack guards
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/libSceSysmodule_stub/sysmodule_internal_arg.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections"
)
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/crt0/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit"
)
