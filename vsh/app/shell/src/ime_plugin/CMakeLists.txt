enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
)

psp2_module(vs0_vsh_shell_ime_plugin KIND user COMPILER snc SOURCES
	ime_plugin.cpp
	framework/ime_resource.cpp
	framework/ime_symbols.cpp
	framework/ime_candidate_list.cpp
	framework/ime_string.cpp
	framework/ime_framework.cpp
	framework/ime_key_listener.cpp
	framework/ime_unit.cpp
	framework/ime_unit_pool.cpp
	framework/ime_ui.cpp
	framework/ime_texture.cpp
	framework/ime_touch.cpp
	framework/ime_iwnn_file.cpp
	framework/ime_hid.cpp
	framework/ime_hid_keyboard.cpp
	framework/ime_prediction_job.cpp
	unit/osk_key_tables.cpp
	unit/ime_backend_factory.cpp
	unit/ime_backend_european.cpp
	unit/ime_backend_japanese.cpp
	unit/ime_backend_korean.cpp
	unit/ime_backend_chinese.cpp
	unit/ime_backend_basic_latin.cpp
	unit/ime_backend_common.cpp
	unit/osk_number_overlay.cpp
	unit/osk_symbol_ui.cpp
	unit/osk_latin_ui.cpp
	unit/osk_korean_ui.cpp
	unit/osk_japanese_mobile_ui.cpp
	unit/osk_japanese_qwerty_ui.cpp
	unit/osk_chinese_ui.cpp
	unit/osk_hid_ui.cpp
	arzl_decode.c
	framework/ime_dictionary.cpp
	framework/ime_candidate_widget.cpp
	framework/ime_hid_keymap.cpp
	framework/ime_hid_keymap_zh.cpp
	framework/ime_hid_keymap_ja.cpp
	framework/ime_hid_keymap_ko.cpp
	framework/ime_hid_keymap_ru.cpp
	iwnn/iwnn_str.c
	iwnn/iwnn_fio.c
	iwnn/iwnn_ram_dic.c
	iwnn/iwnn_dic.c
	iwnn/iwnn_search_rom.c
	iwnn/iwnn_search_learn.c
	iwnn/iwnn_search_ext.c
	iwnn/iwnn_conv.c
	iwnn/iwnn_api.c
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
)

set_source_files_properties(arzl_decode.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-O3;-fno-stack-protector;-marm;-ffunction-sections"
)

target_include_directories(vs0_vsh_shell_ime_plugin PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${CMAKE_CURRENT_SOURCE_DIR}/include"
	"${CMAKE_CURRENT_SOURCE_DIR}/framework"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/app/shell"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/sys/sdk/target/include"
)

target_compile_definitions(vs0_vsh_shell_ime_plugin PRIVATE
	PSP2_STRIP_UNUSED
	PAF_DRAWOBJ_BYTE_FLAGS
)

target_link_options(vs0_vsh_shell_ime_plugin PRIVATE
	-Wl,--gc-sections
)

# this module's libsnc was built with every function guarded
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i64ops.c
	PROPERTIES COMPILE_OPTIONS -Xssp=all)

set_source_files_properties(
	iwnn/iwnn_fio.c
	iwnn/iwnn_conv.c
	PROPERTIES COMPILE_OPTIONS -O3)

set_source_files_properties(
	framework/ime_iwnn_file.cpp
	framework/ime_hid_keymap_zh.cpp
	unit/ime_backend_european.cpp
	PROPERTIES COMPILE_OPTIONS -Xrelaxalias=0)
set_property(SOURCE ime_plugin.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z10imeRunFiniv+_Z15ImeGetFrameworkv+_Z15imeRunInitArrayv+_Z17imeRegisterModulePN3paf6ModuleE")
set_property(SOURCE unit/ime_backend_common.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_ZN19ImeLatinFuzzyFilter10ClearPairsEv+_ZN19ImeLatinFuzzyFilter7AddPairEtt")
set_property(SOURCE iwnn/iwnn_fio.c APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=IwnnExtDicReadRaw")
set_property(SOURCE iwnn/iwnn_api.c APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=FetchSubInfoInternal+IwnnGetResultPool")
