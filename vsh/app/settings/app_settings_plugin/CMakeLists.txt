enable_language(CXX)
# SceAppSettings (vs0:vsh/common/app_settings.suprx), built by Sony with SNC 3.57 in C++: the
# settings pages an application shows from its own XML, and the INI file (or safe memory area)
# that keeps the values. Its exports are the PAF plugin callbacks and the settings store calls.
# The settings core's IniFileAccessor is the one system_settings_core.suprx carries.
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/cdlg/src/common_gui_dialog/exports.yml
	vsh/app/common/src/ini_file_processor/exports.yml
	vsh/app/common/src/bXCe/exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
)
set(settings_core ${PSP2_SRC}/vsh/app/settings/core)
psp2_module(vs0_vsh_common_app_settings KIND user COMPILER snc SOURCES
	app_settings_plugin.cpp
	app_settings_xml_parser.cpp
	${settings_core}/generic_page/xml_parser.cpp
	${settings_core}/generic_page/element.cpp
	${settings_core}/generic_page/element_schema.cpp
	${settings_core}/generic_page/list_item_element.cpp
	${settings_core}/data_accessor/inifile_accessor.cpp
	${settings_core}/ui_manager/ui_manager.cpp
	${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog/msg_dialog_util.cpp
	${PSP2_SRC}/vsh/app/common/src/auth_plugin/module.cpp
	${PSP2_SRC}/vsh/cdlg/src/companion_dialog/src/furl_stack.cpp
	app_settings_data_accessor.cpp
	app_settings_xml_handler.cpp
	${settings_core}/generic_page/xml_handler.cpp
	${settings_core}/generic_page/settings_xml_parser.cpp
	${settings_core}/generic_page/setting_list_element.cpp
	${settings_core}/ui_manager/page_stack.cpp
	${settings_core}/generic_page/list_item_widget_factory.cpp
	${settings_core}/generic_page/generic_page.cpp
	${settings_core}/generic_page/page_frame.cpp
	${settings_core}/generic_page/widget_factory.cpp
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
	${settings_core}/generic_page/settings_xml_handler.cpp
	${PSP2_SRC}/vsh/app/common/src/auth_plugin/passcode_model.cpp
	${PSP2_SRC}/vsh/app/shell/shell_regmgr_error.cpp
	${settings_core}/generic_page/element_factory.cpp
	${settings_core}/generic_page/button_element.cpp
	${settings_core}/generic_page/label_element.cpp
	${settings_core}/generic_page/list_element.cpp
	${settings_core}/generic_page/spacer_element.cpp
	${settings_core}/generic_page/text_field_element.cpp
	${settings_core}/generic_page/toggle_switch_element.cpp
	${settings_core}/generic_page/user_custom_element.cpp
	${PSP2_SRC}/toolchains/libsnc/weak_calls.c
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	app_settings_init_array.cpp
)
target_include_directories(vs0_vsh_common_app_settings BEFORE PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${settings_core}"
	"${settings_core}/data_accessor"
	"${settings_core}/ui_manager"
	"${settings_core}/generic_page"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/sys/internal/usermode/src"
	"${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin"
	"${PSP2_SRC}/vsh/cdlg/src/msg_dialog"
	"${PSP2_SRC}/vsh/cdlg/src/companion_dialog/src"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/vsh/lowlayer/src"
)
# the settings UI's popup lists, message formats and page frame: the common dialogs' sources,
# as libcdlg_compat builds them
set_source_files_properties(${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp
	PROPERTIES COMPILE_DEFINITIONS "POPUP_LIST_VIEW_INLINE_DTOR;POPUP_LIST_VIEW_INLINE_VECTOR_DTORS;POPUP_LIST_VIEW_THEME_POINTER;POPUP_LIST_VIEW_USE_PAF_SHOW_HELD"
	COMPILE_OPTIONS "-Xautoinlinesize=0;-Xinlinemaxsize=1600")
set_source_files_properties(${PSP2_SRC}/vsh/cdlg/src/companion_dialog/src/furl_stack.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=28" COMPILE_DEFINITIONS FURL_STACK_REMOVE)
# Sony's calls to same-file helpers stay out of line there (IniFileAccessor::parseBool,
# AppSettings::initialize): only what is declared inline is inlined
set_source_files_properties(app_settings_plugin.cpp ${settings_core}/data_accessor/inifile_accessor.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0")
# Sony's element code calls map::operator[] out of line
set_source_files_properties(${settings_core}/generic_page/element.cpp PROPERTIES COMPILE_DEFINITIONS "PAF_MAP_NOINLINE_INDEX")
set_source_files_properties(${settings_core}/generic_page/element_schema.cpp PROPERTIES COMPILE_DEFINITIONS "PAF_SET_ALLOCATOR_CTOR;PAF_TREE_ERASE_KEY_UNCHECKED")
# the settings XML handler calls placement new out of line
set_source_files_properties(${settings_core}/generic_page/settings_xml_handler.cpp PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0")
# the list's loops copy their vector iterators; the parser compares with string::compare
set_source_files_properties(${settings_core}/generic_page/list_element.cpp ${settings_core}/generic_page/settings_xml_parser.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_VECTOR_EXACT_ITERATOR")
# the parental control and screen lock passcode pages: auth_plugin.suprx's sources, as it builds them
set_source_files_properties(${PSP2_SRC}/vsh/app/common/src/auth_plugin/auth_plugin.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0)
set_source_files_properties(${PSP2_SRC}/vsh/app/common/src/auth_plugin/module.cpp
	PROPERTIES COMPILE_DEFINITIONS AUTH_PLUGIN_LINKED_IN)
# the UI loads the passcode plugin with its callbacks, and opens the popup lists as they are built
set_source_files_properties(${settings_core}/ui_manager/ui_manager.cpp
	PROPERTIES COMPILE_DEFINITIONS "AUTH_PLUGIN_LINKED_IN;POPUP_LIST_VIEW_INLINE_DTOR;POPUP_LIST_VIEW_INLINE_VECTOR_DTORS;PAF_STRING_ASSIGN_CSTR_ALWAYS_INLINE;PAF_STRING_ALWAYS_INLINE_CTOR_CSTR;PAF_WIDGET_NOINLINE_SETCLIPCHILDREN")
# Sony linked with psp2ld --strip-unused: a section per SNC function, and --gc-sections
target_compile_definitions(vs0_vsh_common_app_settings PRIVATE PSP2_STRIP_UNUSED)
# no v4 operator of PAF's is out of line in the original, buildPage's included
target_compile_definitions(vs0_vsh_common_app_settings PRIVATE PAF_V4_OP_ALWAYS_INLINE)
target_link_options(vs0_vsh_common_app_settings PRIVATE -Wl,--gc-sections)
# ElementFactory's C2/D2 have no caller in Sony's build either; the settings XML parser's
# entry points are kept until the settings pages that call them are written (callers at
# 0x81003338, 0x8100483e, 0x81006b0a, 0x8101cdde)
target_link_options(vs0_vsh_common_app_settings PRIVATE
	-Wl,--undefined=_ZN14ElementFactoryC2Ev
	-Wl,--undefined=_ZN14ElementFactoryD2Ev
	-Wl,--undefined=_ZN17SettingsXmlParserC1Ev
	-Wl,--undefined=_ZN17SettingsXmlParser5parseEN3paf6common9SharedPtrINS0_4FileEEEPKcPNS0_6vectorIP7ElementNS0_9allocatorIS9_EEEE
	-Wl,--undefined=_ZN17SettingsXmlParser15getSettingsTypeEv
	-Wl,--undefined=_ZN17SettingsXmlParser9getPluginEv
	-Wl,--undefined=_ZN17SettingsXmlParser10getBgColorEv
	-Wl,--undefined=_ZN17SettingsXmlParser12getBgTextureEv
	-Wl,--undefined=_ZN17SettingsXmlParser24getHeaderFooterTextColorEv
	-Wl,--undefined=_ZN17SettingsXmlParser17getTitleTextColorEv
	-Wl,--undefined=_ZN17SettingsXmlParser17getValueTextColorEv)
# the data accessor, Element::isDynamic and the UI helpers: their callers in the UI are not written yet
target_link_options(vs0_vsh_common_app_settings PRIVATE
	-Wl,--undefined=_ZTV23AppSettingsDataAccessor
	-Wl,--undefined=_ZN7Element9isDynamicEv
	-Wl,--undefined=_ZN9UIManager20setBackButtonVisibleEPN3paf2ui6WidgetEbbS3_
	-Wl,--undefined=_ZN9UIManager16setFooterVisibleEPN3paf2ui6WidgetEbb
	-Wl,--undefined=_ZN9UIManager14fitPageContentEb)
# the page stack, input lock and page context: their callers in UIManager and the pages are not written yet
target_link_options(vs0_vsh_common_app_settings PRIVATE
	-Wl,--undefined=_Z9lockInputPi
	-Wl,--undefined=_Z11unlockInputPi
	-Wl,--undefined=_ZN9PageStack7getPageEi
	-Wl,--undefined=_Z14pageSetContextP9PageStackP18UIManagerCallbacksP17SettingsXmlParserPN3paf6PluginE)
# the original carries both forwarding functions of SNC's weak-call object
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/weak_calls.c PROPERTIES
	COMPILE_DEFINITIONS SNC_WEAK_CALLS_ON)
target_link_options(vs0_vsh_common_app_settings PRIVATE
	-Wl,--undefined=screenShotForwardOff
	-Wl,--undefined=screenShotForwardOn)
# This build's copies of the 64-bit helpers carry a stack guard around their 64-bit locals.
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i64ops.c PROPERTIES COMPILE_OPTIONS "-Xssp=all")
