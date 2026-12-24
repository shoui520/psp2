enable_language(CXX)
# SceKidsApp (vs0:app/NPXS10094/eboot.bin), Parental Controls: what the system's features, games
# and play time are restricted to. Sony built it with SNC 3.57 in C++ on PAF, and linked in the
# passcode plugin, the common dialogs, the file list's base classes, the application database's
# client, the photo dialogs' event and dialog classes and the background of the setup's time spinners.
set(MODULE_IMPORT_NAMES
	vsh/app/common/src/dbutil/exports.yml
	vsh/paf/fw/3.650.011-CEX.exports.yml
)
set(kids_common ${PSP2_SRC}/vsh/app/common/src)
set(kids_shell ${PSP2_SRC}/vsh/app/shell/src)
set(kids_cdlg ${PSP2_SRC}/vsh/cdlg/src)
set(kids_setup ${PSP2_SRC}/vsh/app/initialsetup/initialsetup_plugin)
set(kids_crt ${PSP2_SRC}/sys/internal/usermode/src/crt)

psp2_module(vs0_app_NPXS10094_eboot KIND user COMPILER snc SOURCES
	kids_app_main.cpp
	kids_app_plugin.cpp
	kids_app.cpp
	kids_app_job_queue.cpp
	parental_control.cpp
	kids_app_controller.cpp
	main_page.cpp
	features_page.cpp
	games_page.cpp
	app_page.cpp
	psn_page.cpp
	duration_page.cpp
	change_page.cpp
	menu_page.cpp
	features_view.cpp
	games_view.cpp
	psn_view.cpp
	duration_view.cpp
	change_view.cpp
	time_view.cpp
	menu_view.cpp
	app_view.cpp
	title_icon_loader.cpp
	kids_app_util.cpp
	time_setting_view.cpp
	${kids_setup}/spin_bg_decorator.cpp
	quarter_time_setting.cpp
	application_visualizer.cpp
	function_visualizer.cpp
	icon_job.cpp
	allow_switch.cpp
	${kids_common}/console_info/console_info_int.cpp
	${kids_common}/console_info/console_info_file.cpp
	${kids_setup}/telephony_client.cpp
	web_browser.cpp
	${kids_cdlg}/msg_dialog/msg_dialog_util.cpp
	${kids_shell}/filelist/basic_segment_source.cpp
	${kids_shell}/filelist/basic_visualizer.cpp
	${kids_shell}/filelist/null_cell_source.cpp
	${kids_cdlg}/common_gui_dialog/layouts.cpp
	${kids_cdlg}/common_gui_dialog/list_dialog_param.cpp
	${kids_cdlg}/common_gui_dialog/common_gui_dialog.cpp
	${kids_cdlg}/common_gui_dialog/dialog.cpp
	${kids_shell}/livespace_db/appinfo_sclient_g.cpp
	${kids_shell}/livespace_db/appinfo_sclient_impl_g.cpp
	${kids_shell}/livespace_db/appdb.cpp
	${kids_shell}/livespace_db/appinfo_listener.cpp
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${kids_common}/auth_plugin/module.cpp
	${kids_common}/auth_plugin/auth_plugin.cpp
	${kids_common}/auth_plugin/auth_controller.cpp
	${kids_common}/auth_plugin/change_passcode_controller.cpp
	${kids_common}/auth_plugin/verify_passcode_controller.cpp
	${kids_common}/auth_plugin/set_passcode_controller.cpp
	${kids_common}/auth_plugin/parental_passcode_model.cpp
	${kids_common}/auth_plugin/screen_lock_passcode_model.cpp
	${kids_common}/auth_plugin/auth_view.cpp
	${kids_common}/auth_plugin/dialog_auth_view.cpp
	${kids_common}/auth_plugin/page_auth_view.cpp
	${kids_common}/auth_plugin/passcode_model.cpp
	${PSP2_SRC}/vsh/app/shell/shell_regmgr_error.cpp
	${kids_cdlg}/photoreview_dialog/src/gui_dialog.cpp
	${kids_cdlg}/photoreview_dialog/src/event_dispatcher.cpp
	${kids_common}/page_wizard/page_base.cpp
	${kids_cdlg}/photoreview_dialog/src/plugin_app.cpp
	safe_mem_settings.cpp
	shell_util.cpp
	view_base.cpp
	setting_value.cpp
	power_lock.cpp
	${kids_cdlg}/common_gui_dialog/error_dialog.cpp
	${kids_cdlg}/common_gui_dialog/input_dialog.cpp
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
	${kids_crt}/crt0_main.c
	${kids_crt}/crt0_start.S
)
target_compile_definitions(vs0_app_NPXS10094_eboot PRIVATE PSP2_STRIP_UNUSED CONSOLE_INFO_ENABLE_READ)
target_link_options(vs0_app_NPXS10094_eboot PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=module_start=_start
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,-u,_stop
	-Wl,-u,sceSysmoduleUnloadModuleInternalWithArgUser
	-Wl,-u,getargc
	-Wl,-u,getargv
)
target_include_directories(vs0_app_NPXS10094_eboot PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
	${PSP2_SRC}
	${PSP2_SRC}/sys/internal/include
	${PSP2_SRC}/vsh/paf/include
	${PSP2_SRC}/vsh/paf
	${PSP2_SRC}/vsh/app/common/include
	${kids_common}
	${kids_common}/dbutil
	${kids_common}/apputil
	${PSP2_SRC}/contrib/sqlite-3.7.6.3
	${PSP2_SRC}/vsh/app/initialsetup
	${PSP2_SRC}/vsh/app/shell
	${kids_shell}
	${kids_shell}/livespace_db
	${kids_shell}/filelist
	${kids_cdlg}/common_gui_dialog
	${kids_cdlg}/msg_dialog
	${PSP2_SRC}/vsh/lowlayer/src
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub
)
set_source_files_properties(${kids_crt}/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit")
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x4C0000;PAF_PRX_LOADER_STUB_SYSMODULE")
# the dialogs with an image, and the file list's texts and pages' events this application uses
set_source_files_properties(kids_app.cpp ${kids_cdlg}/photoreview_dialog/src/gui_dialog.cpp
	PROPERTIES COMPILE_DEFINITIONS GUI_DIALOG_IMAGE)
set_source_files_properties(kids_app_plugin.cpp main_page.cpp app_page.cpp features_page.cpp
	games_page.cpp psn_page.cpp duration_page.cpp change_page.cpp menu_page.cpp
	kids_app_controller.cpp ${kids_common}/page_wizard/page_base.cpp
	PROPERTIES COMPILE_DEFINITIONS PAGE_BASE_INPUT_EVENTS)
set_property(SOURCE kids_app.cpp kids_app_plugin.cpp APPEND PROPERTY COMPILE_DEFINITIONS
	PAGE_BASE_INPUT_EVENTS GUI_DIALOG_IMAGE)
set_property(SOURCE menu_page.cpp ${kids_common}/auth_plugin/module.cpp
	APPEND PROPERTY COMPILE_DEFINITIONS AUTH_PLUGIN_LINKED_IN)
set_source_files_properties(application_visualizer.cpp function_visualizer.cpp features_view.cpp
	${kids_shell}/filelist/basic_visualizer.cpp
	PROPERTIES COMPILE_DEFINITIONS FILELIST_BASIC_VISUALIZER_SET_TEXT)
set_source_files_properties(${kids_shell}/filelist/null_cell_source.cpp PROPERTIES
	COMPILE_DEFINITIONS FILELIST_NULL_CELL_GET_VISUAL_SIZE)
set_source_files_properties(${kids_common}/auth_plugin/auth_plugin.cpp PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=0)
set_source_files_properties(${kids_setup}/spin_bg_decorator.cpp PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=0)
set_source_files_properties(${kids_cdlg}/common_gui_dialog/dialog.cpp
	${kids_cdlg}/common_gui_dialog/common_gui_dialog.cpp
	PROPERTIES COMPILE_DEFINITIONS PAF_EVENTCB_INLINE_CTOR)
set_source_files_properties(${kids_cdlg}/common_gui_dialog/error_dialog.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_EVENTCB_INLINE_CTOR;PAF_VECTOR_INLINE_WSTRING_DTOR"
	COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i64ops.c PROPERTIES
	COMPILE_OPTIONS -Xssp=all)
# the SDK's stub library, built without stack guards
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections")
# calls Sony's compiler kept out of line, where ours expands them
set_property(SOURCE features_view.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN3paf6vectorI15KidsAppFunctionNS_9allocatorIS1_EEE9push_backERKS1_+_ZN3paf6vectorI18KidsAppApplicationNS_9allocatorIS1_EEE9push_backERKS1_+_ZN3paf6vectorI15KidsAppFunctionNS_9allocatorIS1_EEE5clearEv+_ZN3paf6vectorI18KidsAppApplicationNS_9allocatorIS1_EEE5clearEv)
set_property(SOURCE games_view.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_ZN3paf6vectorIN9GamesView4MarkENS_9allocatorIS2_EEE9push_backERKS2_+_ZN3paf2ui10FocusShapeD1Ev+_ZN3paf12basic_stringIwNS_11char_traitsIwEENS_9allocatorIwEEED1Ev)
set_property(SOURCE time_setting_view.cpp ${kids_setup}/telephony_client.cpp APPEND PROPERTY
	COMPILE_OPTIONS -Xautoinlinesize=0)
set_property(SOURCE kids_app.cpp APPEND PROPERTY COMPILE_OPTIONS -Xnoinline=_ZN7KidsApp10InitializeEPN3paf6PluginE)
set_property(SOURCE main_page.cpp APPEND PROPERTY COMPILE_OPTIONS -Xnoinline=_ZN8MainPage13CloseAllPagesEv)
set_property(SOURCE web_browser.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=_Z20WebBrowserAdvanceUriPPcPjj+_Z20WebBrowserGetAppNamePcjPKc)
set_property(SOURCE ${kids_common}/console_info/console_info_int.cpp APPEND PROPERTY COMPILE_OPTIONS
	-Xnoinline=consoleInfoAddInt)
set_property(SOURCE time_setting_view.cpp APPEND PROPERTY COMPILE_DEFINITIONS PAF_VECTOR_INLINE_DTOR)
