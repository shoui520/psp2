enable_language(CXX)
# SceWebUIPlugin (vs0:sys/external/web_ui_plugin.suprx), built by Sony with SNC 3.57 in C++:
# web browser UI plugin for downloads, uploads, auth dialogs, and select popups.
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/lowlayer/src/shell_svc/exports.yml
	vsh/lowlayer/src/ipmi_nongame/exports.yml
	vsh/cdlg/src/common_gui_dialog/exports.yml
)
psp2_module(vs0_sys_external_web_ui_plugin KIND user COMPILER snc SOURCES
	web_ui_plugin.cpp
	download_manager.cpp
	bgdl_manager.cpp
	select_manager.cpp
	ext_ui_manager.cpp
	job/dl_job.cpp
	web_ui_locale.cpp
	web_ui_dialog.cpp
	web_ui_utils.cpp
	popup_list_view.cpp
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
)
target_include_directories(vs0_sys_external_web_ui_plugin PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/sys/internal/include"
)
target_compile_definitions(vs0_sys_external_web_ui_plugin PRIVATE PSP2_STRIP_UNUSED
	POPUP_LIST_VIEW_EMPTY_ITEM_HOOKS POPUP_LIST_VIEW_INLINE_DTOR LSDB_NEW_EVENT_KEY_OUTLINE_CTOR PAF_MAP_INLINE_INDEX PAF_V4_OP_ALWAYS_INLINE PAF_V4_INLINE_SETTERS PAF_EVENTCB_INLINE_CTOR PAF_WIDGET_NOINLINE_UNPACK_COLOR
	PAF_SHARED_PTR_COMMON_COUNTER POPUP_LIST_VIEW_THEME_POINTER)
target_compile_options(vs0_sys_external_web_ui_plugin PRIVATE
	$<$<COMPILE_LANGUAGE:CXX>:-Os>
	$<$<COMPILE_LANGUAGE:CXX>:-Xnoinline=_ZN3paf13LocalFileStatD1Ev+_ZN3paf2ui6Widget4ShowEPNS_5TimerEPFvS3_PNS0_12AnimListenerEPvS6_S6_Ef+_ZNK3paf2ui6Widget14GetAdjustParamEv>
)
target_link_options(vs0_sys_external_web_ui_plugin PRIVATE -Wl,--gc-sections)
# Sony built the manager sources -Os (their deleting destructors are 16-byte calls of the complete
# destructor, and inline helpers are emitted out of line) and these three -O2 (their deleting
# destructors hold a full copy of the complete destructor's body). web_ui_dialog.cpp inlines the
# list helpers of its event dispatcher; the other two keep them out of line.
set_source_files_properties(job/dl_job.cpp popup_list_view.cpp PROPERTIES
	COMPILE_OPTIONS "-O2;-Xautoinlinesize=0")
set_source_files_properties(web_ui_dialog.cpp web_ui_locale.cpp web_ui_utils.cpp PROPERTIES
	COMPILE_OPTIONS "-O2")
# Sony's managers keep even the small non-inline functions out of line (thunks such as
# WebDownloadAnimPage::StartAnim, the dialog event handlers OnEvent dispatches to).
set_source_files_properties(bgdl_manager.cpp ext_ui_manager.cpp select_manager.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=0")
# In the -Os sources every allocation goes through paf::allocator's allocate(count, hint), out of
# line, which reports a failure itself.
set_source_files_properties(web_ui_plugin.cpp download_manager.cpp bgdl_manager.cpp select_manager.cpp
	ext_ui_manager.cpp PROPERTIES COMPILE_DEFINITIONS "PAF_ALLOCATE_OUTLINE_HINT;PAF_VECTOR_ALLOCATOR_CTOR_OUTLINE")
# The extension rules are pushed through paf::allocator's construct, which copies them in place.
set_property(SOURCE download_manager.cpp ext_ui_manager.cpp APPEND PROPERTY COMPILE_DEFINITIONS
	PAF_VECTOR_PUSH_BACK_CONSTRUCT)
# These two free their strings in place everywhere, even inside the destructors the compiler
# writes for the classes holding one (ext_ui_manager.cpp does it function by function); the
# download progress dialog destroys its parts list through the list's own destructor.
set_property(SOURCE download_manager.cpp select_manager.cpp APPEND PROPERTY
	COMPILE_DEFINITIONS PAF_STRING_DTOR_ALWAYS_INLINE)
set_property(SOURCE ext_ui_manager.cpp APPEND PROPERTY COMPILE_DEFINITIONS PAF_DIALOG_PARTS_LIST_DTOR
	PAF_WSTRING_NOINLINE_DTOR)
# StartDirectDownload is built without inlining, yet builds its job pointer in place.
set_property(SOURCE download_manager.cpp APPEND PROPERTY COMPILE_DEFINITIONS PAF_SHARED_PTR_INLINE_CTOR)
# The selection loop compares against the selection map's end() out of line.
set_property(SOURCE select_manager.cpp APPEND PROPERTY COMPILE_DEFINITIONS WEB_SELECT_TREE_NOINLINE_END)
# Strings built from a C string go through the out-of-line constructor, even where the id holding
# one is built in place.
set_property(SOURCE select_manager.cpp APPEND PROPERTY COMPILE_DEFINITIONS PAF_STRING_NOINLINE_CTOR_CSTR)
# The popup list's interval timer goes through Handler::SetIntervalEvent out of line; its item data
# dtor is out of line, and its column and placement-rule vectors are freed inline.
set_property(SOURCE popup_list_view.cpp APPEND PROPERTY COMPILE_DEFINITIONS PAF_HANDLER_NOINLINE_INTERVAL
	POPUP_LIST_VIEW_NOINLINE_ITEM_DTOR POPUP_LIST_VIEW_INLINE_VECTOR_DTORS)
# The multi-select rows put their callbacks first through one out-of-line copy, build the
# button's focus shape with its constructor and destructor out of line, and the list box sets
# its parts' vertical adjust through one out-of-line helper.
set_property(SOURCE ext_ui_manager.cpp APPEND PROPERTY COMPILE_DEFINITIONS
	PAF_FOCUS_NOINLINE_SHAPE)
# The progress dialog keeps its parameters by assignment, the base part member by member.
set_property(SOURCE select_manager.cpp APPEND PROPERTY COMPILE_DEFINITIONS COMMON_GUI_DIALOG_PARAM_ASSIGN)
# The download animation sizes its target from the texture through out-of-line getters.
set_property(SOURCE ext_ui_manager.cpp APPEND PROPERTY COMPILE_OPTIONS
	"-Xnoinline+=_ZNK3paf5graph7Surface8GetWidthEv+_ZNK3paf5graph7Surface9GetHeightEv+_ZNK3paf5graph7Surface9GetMarginEPjS2_S2_S2_+_ZN3paf2ui7Handler16SetEventCallbackEiPFviPS1_PNS0_5EventEPvES5_+_ZN3paf2ui6Widget10SetAdjustYEj")
# The download manager calls the wide string's default constructor out of line (its constructor,
# ResolveDestAppName); Sony's build still inlines it into the parameter constructors.
set_property(SOURCE download_manager.cpp APPEND PROPERTY COMPILE_DEFINITIONS PAF_WSTRING_NOINLINE_DEFAULT)
