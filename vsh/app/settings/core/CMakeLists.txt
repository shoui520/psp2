enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/cdlg/src/common_gui_dialog/exports.yml
	vsh/app/common/src/ini_file_processor/exports.yml
	vsh/app/common/src/bXCe/exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
)
set(settings_plugin ${PSP2_SRC}/vsh/app/settings/app_settings_plugin)
psp2_module(vs0_app_NPXS10015_system_settings_core KIND user COMPILER snc SOURCES
	system_settings_core.cpp
	generic_page/settings_dialog_page.cpp
	data_accessor/registry_data_accessor.cpp
	data_accessor/inifile_accessor.cpp
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog/msg_dialog_util.cpp
	${PSP2_SRC}/vsh/app/common/src/auth_plugin/module.cpp
	${PSP2_SRC}/vsh/app/common/src/auth_plugin/auth_plugin.cpp
	${PSP2_SRC}/vsh/app/common/src/auth_plugin/auth_controller.cpp
	${PSP2_SRC}/vsh/app/common/src/auth_plugin/change_passcode_controller.cpp
	${PSP2_SRC}/vsh/app/common/src/auth_plugin/verify_passcode_controller.cpp
	${PSP2_SRC}/vsh/app/common/src/auth_plugin/set_passcode_controller.cpp
	${PSP2_SRC}/vsh/app/common/src/auth_plugin/parental_passcode_model.cpp
	${PSP2_SRC}/vsh/app/common/src/auth_plugin/screen_lock_passcode_model.cpp
	${PSP2_SRC}/vsh/app/common/src/auth_plugin/auth_view.cpp
	${PSP2_SRC}/vsh/app/common/src/auth_plugin/dialog_auth_view.cpp
	${PSP2_SRC}/vsh/app/common/src/auth_plugin/page_auth_view.cpp
	${PSP2_SRC}/vsh/app/common/src/auth_plugin/passcode_model.cpp
	${PSP2_SRC}/vsh/app/shell/shell_regmgr_error.cpp
	ui_manager/page_stack.cpp
	ui_manager/ui_manager.cpp
	${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp
	${PSP2_SRC}/vsh/cdlg/src/companion_dialog/src/furl_stack.cpp
	generic_page/list_item_widget_factory.cpp
	generic_page/generic_page.cpp
	generic_page/page_frame.cpp
	generic_page/widget_factory.cpp
	generic_page/xml_parser.cpp
	generic_page/xml_handler.cpp
	generic_page/settings_xml_parser.cpp
	generic_page/settings_xml_handler.cpp
	generic_page/element_factory.cpp
	generic_page/setting_list_element.cpp
	generic_page/element.cpp
	generic_page/element_schema.cpp
	generic_page/button_element.cpp
	generic_page/label_element.cpp
	generic_page/link_button_element.cpp
	generic_page/list_element.cpp
	generic_page/list_item_element.cpp
	generic_page/spacer_element.cpp
	generic_page/text_field_element.cpp
	generic_page/toggle_switch_element.cpp
	generic_page/user_custom_element.cpp
	${PSP2_SRC}/toolchains/libsnc/weak_calls.c
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${settings_plugin}/app_settings_init_array.cpp
)
target_include_directories(vs0_app_NPXS10015_system_settings_core BEFORE PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
	${CMAKE_CURRENT_SOURCE_DIR}/data_accessor
	${CMAKE_CURRENT_SOURCE_DIR}/ui_manager
	${CMAKE_CURRENT_SOURCE_DIR}/generic_page
	${settings_plugin}
	${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin
	${PSP2_SRC}/vsh/cdlg/src/companion_dialog/src
	${PSP2_SRC}/vsh/lowlayer/src
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog
	${PSP2_SRC}/vsh/paf/include
	${PSP2_SRC}/vsh/paf
	${PSP2_SRC}/sys/internal/usermode/src
	${PSP2_SRC}/sys/internal/include
)
set_source_files_properties(${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp
	PROPERTIES COMPILE_DEFINITIONS "POPUP_LIST_VIEW_INLINE_DTOR;POPUP_LIST_VIEW_INLINE_VECTOR_DTORS;POPUP_LIST_VIEW_THEME_POINTER;POPUP_LIST_VIEW_USE_PAF_SHOW_HELD"
	COMPILE_OPTIONS "-Xautoinlinesize=0;-Xinlinemaxsize=1600")
set_source_files_properties(${PSP2_SRC}/vsh/cdlg/src/companion_dialog/src/furl_stack.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=28" COMPILE_DEFINITIONS FURL_STACK_REMOVE)
set_source_files_properties(generic_page/settings_xml_handler.cpp PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0")
set_source_files_properties(data_accessor/inifile_accessor.cpp PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0")
target_compile_definitions(vs0_app_NPXS10015_system_settings_core PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_app_NPXS10015_system_settings_core PRIVATE -Wl,--gc-sections)
set_source_files_properties(${PSP2_SRC}/vsh/app/common/src/auth_plugin/auth_plugin.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0)
set_source_files_properties(${PSP2_SRC}/vsh/app/common/src/auth_plugin/module.cpp
	PROPERTIES COMPILE_DEFINITIONS AUTH_PLUGIN_LINKED_IN)
set_source_files_properties(generic_page/element.cpp PROPERTIES COMPILE_DEFINITIONS PAF_MAP_NOINLINE_INDEX)
set_source_files_properties(generic_page/element_schema.cpp PROPERTIES COMPILE_DEFINITIONS "PAF_SET_ALLOCATOR_CTOR;PAF_TREE_ERASE_KEY_UNCHECKED")
set_source_files_properties(generic_page/list_element.cpp generic_page/settings_xml_parser.cpp PROPERTIES COMPILE_DEFINITIONS PAF_VECTOR_EXACT_ITERATOR)
# the original carries both forwarding functions of SNC's weak-call object
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/weak_calls.c PROPERTIES
	COMPILE_DEFINITIONS SNC_WEAK_CALLS_ON)
target_link_options(vs0_app_NPXS10015_system_settings_core PRIVATE
	-Wl,--undefined=screenShotForwardOff
	-Wl,--undefined=screenShotForwardOn)
# This build's copies of the 64-bit helpers carry a stack guard around their 64-bit locals.
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i64ops.c PROPERTIES COMPILE_OPTIONS "-Xssp=all")
set_source_files_properties(ui_manager/ui_manager.cpp
	PROPERTIES COMPILE_DEFINITIONS "AUTH_PLUGIN_LINKED_IN;POPUP_LIST_VIEW_INLINE_DTOR;POPUP_LIST_VIEW_INLINE_VECTOR_DTORS;PAF_STRING_ASSIGN_CSTR_ALWAYS_INLINE;PAF_STRING_ALWAYS_INLINE_CTOR_CSTR;PAF_WIDGET_NOINLINE_SETCLIPCHILDREN;PAF_WSTRING_NOINLINE_DTOR")
target_compile_definitions(vs0_app_NPXS10015_system_settings_core PRIVATE PAF_V4_OP_ALWAYS_INLINE)
target_compile_definitions(vs0_app_NPXS10015_system_settings_core PRIVATE SYSTEM_SETTINGS_CORE)
