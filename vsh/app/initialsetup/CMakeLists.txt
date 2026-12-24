enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	initialsetup_main/initialsetup_main.cpp
	initialsetup_main/initialsetup_message_dialog_listener.cpp
	initialsetup_main/particles_renderer.cpp
	initialsetup_main/earth_draw_hook.cpp
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_start.S
	firstboot_plugin/firstboot_plugin.cpp
	firstboot_plugin/firstboot_background.cpp
	firstboot_plugin/firstboot_systemlanguage.cpp
	firstboot_plugin/firstboot_wave.cpp
	firstboot_plugin/firstboot_bgm.cpp
	firstboot_plugin/bgm_player_client.cpp
	firstboot_plugin/firstboot_controller.cpp
	firstboot_plugin/firstboot_pagetransition.cpp
	firstboot_plugin/firstboot_displayarea.cpp
	firstboot_plugin/display_area_setting.cpp
	avplayer_plugin/avplayer_plugin.cpp
	bindlib/bindlib.cpp
	initialsetup_plugin/initialsetup_plugin.cpp
	initialsetup_plugin/initialsetup_data.cpp
	initialsetup_plugin/http_loader.cpp
	initialsetup_plugin/image_manager.cpp
	initialsetup_plugin/system_language_model.cpp
	initialsetup_plugin/system_language_view.cpp
	initialsetup_plugin/initialsetup_util.cpp
	initialsetup_plugin/initialsetup_app.cpp
	initialsetup_plugin/initialsetup_page_base.cpp
	initialsetup_plugin/page_location_notice.cpp
	initialsetup_plugin/page_datetime.cpp
	initialsetup_plugin/page_tel_reg.cpp
	initialsetup_plugin/page_complete.cpp
	initialsetup_plugin/page_network_guide.cpp
	initialsetup_plugin/page_signin_input.cpp
	initialsetup_plugin/page_signin_execute.cpp
	initialsetup_plugin/page_credit_card.cpp
	initialsetup_plugin/page_account_complete.cpp
	initialsetup_plugin/page_account_select.cpp
	initialsetup_plugin/page_birth_date.cpp
	initialsetup_plugin/page_psn_country.cpp
	initialsetup_plugin/page_psn_lang.cpp
	initialsetup_plugin/page_account_check.cpp
	initialsetup_plugin/page_sub_account_complete.cpp
	initialsetup_plugin/page_account_link_check.cpp
	initialsetup_plugin/page_language.cpp
	initialsetup_plugin/page_timezone.cpp
	initialsetup_plugin/initialsetup_footer.cpp
	initialsetup_plugin/image_loader.cpp
	initialsetup_plugin/initialsetup_job_queue.cpp
	initialsetup_plugin/psn_country_table.cpp
	initialsetup_plugin/initialsetup_background.cpp
	initialsetup_plugin/legal_notice_popup.cpp
	initialsetup_plugin/footer_guide.cpp
	initialsetup_plugin/rich_text_viewer.cpp
	initialsetup_plugin/system_error.cpp
	initialsetup_plugin/telephony_client.cpp
	initialsetup_plugin/datetime_setting_model.cpp
	initialsetup_plugin/datetime_setting_view.cpp
	initialsetup_plugin/datetime_setting_layouts.cpp
	initialsetup_plugin/spin_bg_decorator.cpp
	${PSP2_SRC}/vsh/app/common/src/webview/app_common_net.cpp
	${PSP2_SRC}/vsh/app/common/src/webview/app_common_webview_listener.cpp
	${PSP2_SRC}/vsh/app/common/src/webview/app_common_message_dialog_listener.cpp
	# libsnc and the runtime objects SNC links into the C++ module
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/weak_calls.c
	# the static AvPlayer objects
	${PSP2_SRC}/sys/internal/usermode/src/libsceavplayer/avplayer_api.cpp
	${PSP2_SRC}/sys/internal/usermode/src/libsceavplayer/avplayer_demux.cpp
	${PSP2_SRC}/sys/internal/usermode/src/libsceavplayer/avplayer_controller.cpp
	${PSP2_SRC}/sys/internal/usermode/src/libsceavplayer/avplayer_statemachine.cpp
	${PSP2_SRC}/sys/internal/usermode/src/libsceavplayer/avplayer_mp4_source.cpp
	${PSP2_SRC}/sys/internal/usermode/src/libsceavplayer/avplayer_codec.cpp
	${PSP2_SRC}/sys/internal/usermode/src/libsceavplayer/avplayer_fifo.cpp
	${PSP2_SRC}/sys/internal/usermode/src/libsceavplayer/avplayer_decoder.cpp
	# the static PAF effects renderer objects
	${PSP2_SRC}/vsh/paf/src/graphics/drawobj/param.cpp
	${PSP2_SRC}/vsh/paf/src/graphics/drawobj/particles.cpp
	${PSP2_SRC}/vsh/paf/src/graphics/drawobj/particles_pattern1.cpp
	${PSP2_SRC}/vsh/paf/src/graphics/drawobj/particles_pattern2.cpp
	${PSP2_SRC}/vsh/paf/src/graphics/drawobj/particles_param.cpp
	${PSP2_SRC}/vsh/paf/src/graphics/drawobj/particles_emitter.cpp
	${PSP2_SRC}/vsh/paf/src/graphics/drawobj/earth_obj.cpp
	${PSP2_SRC}/vsh/paf/src/graphics/drawobj/earth_renderer.cpp
	${PSP2_SRC}/vsh/paf/src/math/ngp/math.cpp
	${PSP2_SRC}/vsh/paf/cg/programs_initialsetup.S
	# shared helpers statically linked into the module
	${PSP2_SRC}/vsh/app/shell/src/rtc_util/rtc_util.cpp
	${PSP2_SRC}/vsh/app/shell/vshbridge_wrappers.c
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog/msg_dialog_util.cpp
)
target_include_directories(${PSP2_TARGET} PRIVATE
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf/src"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/vsh/app/common/src/webview"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/app/shell"
	"${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog"
	"${PSP2_SRC}/vsh/cdlg/src/msg_dialog"
	"${PSP2_SRC}/sys/internal/usermode/src/libsceavplayer"
	"${CMAKE_CURRENT_SOURCE_DIR}"
)
target_compile_definitions(${PSP2_TARGET} PRIVATE PSP2_STRIP_UNUSED)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--no-warn-mismatch
	-Wl,--defsym=module_start=_start
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,-u,_stop
	-Wl,-u,getargc
	-Wl,-u,getargv
	-Wl,--undefined=screenShotForwardOn
	-Wl,--undefined=_Z24pafPrxLoaderUnloadModulejjPvjPi
	-Wl,--defsym=_ZN3paf2ui15WebViewListenerC2Ev=_ZN3paf2ui16IWebViewListenerC2Ev
	-Wl,--defsym=_ZN3paf2ui15WebViewListenerD2Ev=_ZN3paf2ui16IWebViewListenerD2Ev
	-Wl,--defsym=_ZN3paf2ui19WebViewDataListenerC2Ev=ScePafWebMapView_7B01B9F2
	-Wl,--defsym=_ZN3paf2ui19WebViewDataListenerD2Ev=ScePafWebMapView_3BCB03B2
	-Wl,--defsym=_ZN3paf2ui7WebView16OnWebCoreStartedEv=ScePafWebMapView_3C88A96E
	-Wl,--defsym=_ZN3paf2ui7WebView13SetChosenFileERKNS_6common6StringES5_=ScePafWebMapView_B8CFECAE
)
set_source_files_properties(firstboot_plugin/firstboot_plugin.cpp firstboot_plugin/bgm_player_client.cpp initialsetup_plugin/telephony_client.cpp initialsetup_plugin/datetime_setting_view.cpp initialsetup_plugin/datetime_setting_layouts.cpp initialsetup_plugin/spin_bg_decorator.cpp avplayer_plugin/avplayer_plugin.cpp bindlib/bindlib.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=0"
)
set_source_files_properties(initialsetup_plugin/footer_guide.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=8"
)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x2000000;PAF_PRX_LOADER_KEEP_UNLOAD"
)
set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit"
)
# initialsetup's copy of the shared network helper also brings NP up and down with it
set_source_files_properties(${PSP2_SRC}/vsh/app/common/src/webview/app_common_net.cpp PROPERTIES
	COMPILE_DEFINITIONS "APP_COMMON_NET_NP"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/src/rtc_util/rtc_util.cpp PROPERTIES
	COMPILE_DEFINITIONS "RTC_UTIL_WITH_SETTERS"
)
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i64ops.c PROPERTIES
	COMPILE_OPTIONS "-Xssp=all"
)
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/weak_calls.c PROPERTIES
	COMPILE_DEFINITIONS "SNC_WEAK_CALLS_ON"
)
set_source_files_properties(${PSP2_SRC}/sys/internal/usermode/src/libsceavplayer/avplayer_api.cpp PROPERTIES
	COMPILE_DEFINITIONS "AVPLAYER_STATIC"
)
# PAF's static effects objects are built with libpaf's own 3.65 headers and inline budget
set_source_files_properties(
	${PSP2_SRC}/vsh/paf/src/graphics/drawobj/param.cpp
	${PSP2_SRC}/vsh/paf/src/math/ngp/math.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_LIBRARY_BUILD" COMPILE_OPTIONS "-Xautoinlinesize=8"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/paf/src/graphics/drawobj/earth_obj.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_LIBRARY_BUILD;PAF_EARTH_NO_PATCHER" COMPILE_OPTIONS "-Xautoinlinesize=8"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/paf/src/graphics/drawobj/particles.cpp
	${PSP2_SRC}/vsh/paf/src/graphics/drawobj/particles_pattern1.cpp
	${PSP2_SRC}/vsh/paf/src/graphics/drawobj/particles_param.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_LIBRARY_BUILD;PAF_PARTICLES_PURE_VIRTUAL" COMPILE_OPTIONS "-Xautoinlinesize=8"
)
set_source_files_properties(
	${PSP2_SRC}/vsh/paf/src/graphics/drawobj/particles_emitter.cpp
	PROPERTIES COMPILE_DEFINITIONS "PAF_LIBRARY_BUILD;PAF_PARTICLES_PURE_VIRTUAL;PAF_VECTOR_INLINE_DTOR" COMPILE_OPTIONS "-Xautoinlinesize=8"
)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/graphics/drawobj/particles_pattern2.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_LIBRARY_BUILD;PAF_PARTICLES_PURE_VIRTUAL;PAF_NO_DEBUG_INPUT"
	COMPILE_OPTIONS "-Xautoinlinesize=8"
)
set_source_files_properties(initialsetup_main/particles_renderer.cpp initialsetup_main/earth_draw_hook.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PARTICLES_PURE_VIRTUAL;PAF_EARTH_NO_PATCHER"
)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/graphics/drawobj/earth_renderer.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_LIBRARY_BUILD;PAF_EARTH_NO_PATCHER"
	COMPILE_OPTIONS "-Xautoinlinesize=8"
)
include(${PSP2_SRC}/vsh/paf/cg/cg.cmake)
psp2_paf_cg(${PSP2_TARGET} "${PSP2_SRC}/vsh/paf/cg" programs_initialsetup.S)
