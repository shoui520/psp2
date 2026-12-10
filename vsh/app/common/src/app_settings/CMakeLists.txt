enable_language(CXX)
# SceAppSettings (vs0:vsh/common/app_settings.suprx), built by Sony with SNC 3.57 in C++: the
# settings pages an application shows from its own XML, and the INI file (or safe memory area)
# that keeps the values. Its exports are the PAF plugin callbacks and the settings store calls.
# The settings core's IniFileAccessor is the one system_settings_core.suprx carries.
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	sys/internal/usermode/src/common_gui_dialog/exports.yml
	sys/internal/usermode/src/ini_file_processor/exports.yml
	sys/internal/usermode/src/bXCe/exports.yml
)
psp2_module(vs0_vsh_common_app_settings KIND user COMPILER snc SOURCES
	app_settings.c
	app_settings_plugin.cpp
	app_settings_xml_parser.cpp
	xml_parser.cpp
	element.cpp
	element_schema.cpp
	list_item_element.cpp
	inifile_accessor.cpp
	app_settings_xml_handler.cpp
	xml_handler.cpp
	app_settings_init_array.cpp
)
target_include_directories(vs0_vsh_common_app_settings BEFORE PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/sys/internal/usermode/src"
)
# Sony's calls to same-file helpers stay out of line there (IniFileAccessor::parseBool,
# AppSettings::initialize): only what is declared inline is inlined
set_source_files_properties(app_settings_plugin.cpp inifile_accessor.cpp
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0")
# Sony's element code calls map::operator[] out of line
set_source_files_properties(element.cpp PROPERTIES COMPILE_DEFINITIONS "PAF_MAP_NOINLINE_INDEX")
set_source_files_properties(element_schema.cpp PROPERTIES COMPILE_DEFINITIONS "PAF_SET_ALLOCATOR_CTOR;PAF_TREE_ERASE_KEY_UNCHECKED")
# Sony linked with psp2ld --strip-unused: a section per SNC function, and --gc-sections
target_compile_definitions(vs0_vsh_common_app_settings PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_vsh_common_app_settings PRIVATE -Wl,--gc-sections)
