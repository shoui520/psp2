enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
	sys/internal/usermode/src/common_gui_dialog/exports.yml
)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	grief_report_exports.cpp
	grief_report_ui.cpp
	grief_report_data.cpp
	grief_report_common_dialog.cpp
	grief_report_jobs.cpp
	store_checkout_helper.cpp
	${PSP2_SRC}/vsh/app/common/src/np/np_common/jid.c
	${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp
	${PSP2_SRC}/vsh/app/common/src/locale_format/locale_format.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/np_imps_utility_api.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/operation.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/ipc_client.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/callbacks.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility/result_getters.cpp
	${PSP2_SRC}/vsh/app/common/src/np/impsutility_ipc/np_imps_utility_ipc_message_client.cpp
	bg/grief_report_net.cpp
	${PSP2_SRC}/vsh/app/common/src/np/np_community/np_community.c
	${PSP2_SRC}/vsh/app/common/src/np/np_community/np_community_profile.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr1.c
)
target_include_directories(${PSP2_TARGET} PRIVATE
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin"
	"${PSP2_SRC}/vsh/app/common/src/np"
	"${PSP2_SRC}/vsh/lowlayer/src"
)
target_compile_definitions(${PSP2_TARGET} PRIVATE
	PSP2_STRIP_UNUSED
	POPUP_LIST_VIEW_INLINE_DTOR
	POPUP_LIST_VIEW_INLINE_VECTOR_DTORS
	POPUP_LIST_VIEW_THEME_POINTER
)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=SceIpmi_9EE9496B=_ZN11IpmiWrapper6Client9getClientEv
	-Wl,--undefined=_ZN17PopupListItemDataD1Ev
)
set_source_files_properties(${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0;-Xinlinemaxsize=1600")
