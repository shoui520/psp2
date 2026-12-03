enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
	sys/internal/usermode/src/common_gui_dialog/exports.yml
)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	impose_net_plugin.cpp
	impose_net_util.cpp
	impose_net_controller.cpp
	impose_net_ap_data.cpp
	impose_net_job_queue.cpp
	impose_net_network.cpp
	impose_net_ui.cpp
	impose_net_sys.cpp
	impose_net_app_launch.cpp
	impose_net_tel_client.cpp
	${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp
	${PSP2_SRC}/vsh/app/common/src/locale_format/locale_format.cpp
	${PSP2_SRC}/vsh/app/shell/src/netctl/net_wlan.cpp
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr1.c
)
target_include_directories(${PSP2_TARGET} PRIVATE
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/app/shell/src"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin"
	"${PSP2_SRC}/vsh/lowlayer/src"
)
target_compile_definitions(${PSP2_TARGET} PRIVATE
	PSP2_STRIP_UNUSED
	POPUP_LIST_VIEW_INLINE_DTOR
)
set_source_files_properties(
	${PSP2_SRC}/vsh/app/shell/src/netctl/net_wlan.cpp
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections"
)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=sceNetEthSetLinkMode
	-Wl,--undefined=sceNetEthGetPromiscuous
	-Wl,--undefined=sceNetEthSetPromiscuous
	-Wl,--undefined=sceNetNotifyLinkState
)
