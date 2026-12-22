enable_language(CXX)
# ScePocsDialogPlugin (vs0:sys/external/libcdlg_pocketstation.suprx), built by Sony with SNC 3.57 in C++.
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml)
psp2_module(vs0_sys_external_libcdlg_pocketstation KIND user COMPILER snc SOURCES
	pocketstation_dialog_plugin.cpp
	pocketstation_menu.cpp
	pocketstation_offscreen.cpp
	furl_page_stack.cpp
	../../../app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp
	../companion_dialog/src/furl_stack.cpp
	../../../../toolchains/libsnc/aeabi_div0.c
	../../../../toolchains/libsnc/i32ops.c
	../../../../toolchains/libsnc/unwind_pr0.c
	../../../../toolchains/libsnc/unwind_pr1.c
)
target_include_directories(vs0_sys_external_libcdlg_pocketstation PRIVATE
	"${PSP2_SRC}/vsh/cdlg/src/pocketstation_dialog"
	"${PSP2_SRC}/vsh/app/common/src/webbrowser/xcommon/web_ui_plugin"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
)
target_compile_definitions(vs0_sys_external_libcdlg_pocketstation PRIVATE
	PSP2_STRIP_UNUSED
	POPUP_LIST_VIEW_INLINE_DTOR
	POPUP_LIST_VIEW_INLINE_VECTOR_DTORS
	POPUP_LIST_VIEW_THEME_POINTER
	POPUP_LIST_VIEW_USE_PAF_SHOW_HELD
)
set_source_files_properties(pocketstation_menu.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_STRING_NOINLINE_FIND;PAF_STRING_NOINLINE_DEFAULT;PAF_WIDGET_NOINLINE_SETNAME;PAF_WSTRING_NOINLINE_DTOR"
)
set_source_files_properties(../companion_dialog/src/furl_stack.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=28"
)
set_source_files_properties(../../../app/common/src/webbrowser/xcommon/web_ui_plugin/popup_list_view.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=0;-Xinlinemaxsize=1600"
)
target_link_options(vs0_sys_external_libcdlg_pocketstation PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=_ZN3paf6vectorI23CommonGuiListDialogItemNS_9allocatorIS1_EEED1Ev
)
set_property(SOURCE pocketstation_menu.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z11GetMenuRootv+_Z12GetMenuStateb+_Z12GetPageStackv+_Z13InitMenuStatev+_Z13OpenMenuEntryPK24PocketStationDialogParamPFviE+_Z13TermMenuStatev+_Z15GetPluginStringRKN3paf7IDParamE+_Z15InitMenuGlobalsv+_Z15OpenMode5Dialogv+_Z15ShowMode5PromptPFviE+_Z16ClampFocusToRectRN3paf4math2v2ERKNS0_4rectES5_+_Z16CloseMode5Promptv+_Z16InitRootMenuPageP16PageHistoryEntry+_Z17CloseMenuInternalb+_Z17PopPageAndDestroyP22PocketStationMenuStatei+_Z18ResumeMenuInternalv+_Z19ShowErrorCodeDialogP22PocketStationMenuStatei+_Z20GetCurrentScreenModev+_Z20OnMenuCancelOrResumev+_Z20OpenMode3ErrorDialogi+_Z22CopyResultDataInternalPv+_Z22HoldActiveDialogWidgetv+_Z22ResetManualMinViewSizePN3paf2ui6WidgetE+_Z23ConfigureTopMenuItemIdsP22PocketStationMenuState+_Z24MapErrorCodeToStringHashiPi+_Z25ShowScreenshotErrorDialogP22PocketStationMenuStatei+_Z26ShowScreenshotSavingDialogv+_Z29PopulateCorrespondentListViewP22PocketStationMenuStateP16PageHistoryEntry+_Z31DispatchRightStickToCurrentPageRKN3paf4math2v2E+_ZN21PocketStationMenuRoot13PushFurlChildEPN3paf2ui6WidgetERKNS0_7IDParamE+_ZN21PocketStationMenuRoot15DestroyPageByIdEN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEE+_ZN3paf2ui6Widget9FindChildEPKci+_ZN3paf2ui6Widget9SetHitBoxEhRKNS_4math2v4ES5_+_ZN3paf2ui6Widget9SetAdjustEj")
