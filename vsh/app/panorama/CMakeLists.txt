# ScePanorama (vs0:app/NPXS10095/eboot.bin)
# Compiler: snc | Orig: 1501 fns (245952B), 125 vtables
enable_language(CXX)
include(${PSP2_SRC}/vsh/paf/cg/cg.cmake)

set(MODULE_IMPORT_NAMES
	vsh/app/common/src/sqlite/exports.yml
	vsh/app/common/src/dbutil/exports.yml
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/app/panorama/stitch_core/exports.yml
	vsh/app/panorama/stitch/exports.yml
)

set(pan_common ${PSP2_SRC}/vsh/app/common/src)
set(pan_shell ${PSP2_SRC}/vsh/app/shell/src)
set(pan_cdlg ${PSP2_SRC}/vsh/cdlg/src)
set(pan_crt ${PSP2_SRC}/sys/internal/usermode/src/crt)

psp2_module(vs0_app_NPXS10095_eboot KIND user COMPILER snc SOURCES
	panorama_main.cpp
	panorama_plugin.cpp
	panorama_app.cpp
	panorama_bg_page.cpp
	panorama_settings.cpp
	panorama_job_queue.cpp
	panorama_controller.cpp
	panorama_db_manager.cpp
	panorama_location_dialog.cpp
	panorama_screen_orientation.cpp
	panorama_space_sensor.cpp
	panorama_photo_thumb_job.cpp
	panorama_photo_loader.cpp
	panorama_photo_button.cpp
	panorama_shutter_sound.cpp
	panorama_shader.cpp
	panorama_effect_obj.cpp
	panorama_basic_obj.cpp
	panorama_sphere_map_bg_obj.cpp
	panorama_sphere_map_obj.cpp
	panorama_mem_block.cpp
	panorama_camera_page.cpp
	panorama_camera_view.cpp
	panorama_guide_arrow_view.cpp
	panorama_guide_view.cpp
	panorama_indicator_view.cpp
	panorama_sphere_map.cpp
	# Confirmed donor TUs from fnhash:
	${pan_cdlg}/common_gui_dialog/dialog.cpp
	${pan_cdlg}/common_gui_dialog/common_gui_dialog.cpp
	${pan_cdlg}/common_gui_dialog/error_dialog.cpp
	${pan_cdlg}/common_gui_dialog/layouts.cpp
	${pan_cdlg}/photoreview_dialog/src/dialog_page.cpp
	${pan_cdlg}/photoreview_dialog/src/gui_dialog.cpp
	${pan_cdlg}/photoreview_dialog/src/event_dispatcher.cpp
	${pan_cdlg}/photoreview_dialog/src/plugin_app.cpp
	${pan_cdlg}/photoreview_dialog/src/gesture_handler.cpp
	${pan_cdlg}/photoreview_dialog/src/input_listener.cpp
	${pan_cdlg}/cameraimport_dialog/src/camera_core.cpp
	${pan_cdlg}/cameraimport_dialog/src/motion_listener.cpp
	${pan_cdlg}/cameraimport_dialog/src/picture_file_creator.cpp
	${pan_common}/console_info/console_info_int.cpp
	${pan_common}/console_info/console_info_file.cpp
	${pan_common}/dbsetup/dbsetup_recovery.cpp
	${pan_common}/filelist/src/db_iterator.cpp
	${pan_common}/photo_makernote/photo_makernote.cpp
	${pan_shell}/dbsetup/dbsetup_common.cpp
	${pan_shell}/dbsetup/dbsetup_lib.cpp
	${pan_shell}/dbsetup/id_dat_manager.cpp
	${pan_shell}/picture_file_creator/picture_encoder.cpp
	${pan_shell}/picture_file_creator/picture_exif_writer.cpp
	${pan_shell}/picture_file_creator/picture_stream.cpp
	${PSP2_SRC}/vsh/app/kids_app/shell_util.cpp
	${pan_common}/locale_format/locale_format.cpp
	${pan_shell}/filelist/basic_visualizer.cpp
	${PSP2_SRC}/vsh/app/photocam/utility/photo_export/server/mpo_parser.c
	${PSP2_SRC}/sys/sdk/target/src/sfmt19937/sfmt19937.S
	panorama_vshbridge.cpp
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${pan_crt}/crt0_main.c
	${pan_crt}/crt0_start.S
	plugin/panorama_plugin/cg/programs.S
)

psp2_paf_cg(vs0_app_NPXS10095_eboot plugin/panorama_plugin/cg)

target_compile_definitions(vs0_app_NPXS10095_eboot PRIVATE
	PSP2_STRIP_UNUSED
	CONSOLE_INFO_ENABLE_READ
	CDLG_NO_DIALOG_PAGE_SLIDEOUT
	CDLG_DIALOG_PAGE_CAMERAIMPORT
	CDLG_DIALOG_PAGE_PANORAMA
	GUI_DIALOG_PANORAMA
	GESTURE_HANDLER_EXTENDED
	CAMERAIMPORT_MOTION_FULL_ORIENT
	CAMERAIMPORT_MOTION_ROTATION_MATRIX
	CDLG_INPUT_LISTENER_LOCK
	CAMERAIMPORT_PICTURE_CREATOR
	CAMERA_CORE_ENCODE_JOB_NAME="SceCameraCorePanoramaImageEncodeJob"
	DBUTIL_ERROR_HANDLER_CTOR
	XUI_SHELL_UTIL_PS_BTN
	XUI_SHELL_UTIL_PANORAMA
)
target_link_options(vs0_app_NPXS10095_eboot PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=module_start=_start
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,-u,_stop
	-Wl,-u,sceSysmoduleUnloadModuleInternalWithArgUser
	-Wl,-u,getargc
	-Wl,-u,getargv
	-Wl,-u,sceSfmt19937GenRand64
	-Wl,-u,sceSfmt19937InitByArray
	-Wl,-u,sceSfmt19937FillArray32
	-Wl,-u,sceSfmt19937FillArray64
	-Wl,-u,_sceSfmt19937FillArrayCore
)
target_include_directories(vs0_app_NPXS10095_eboot PRIVATE
	${CMAKE_CURRENT_SOURCE_DIR}
	${PSP2_SRC}
	${PSP2_SRC}/sys/internal/include
	${PSP2_SRC}/vsh/paf/include
	${PSP2_SRC}/vsh/paf
	${PSP2_SRC}/vsh/app/common/include
	${pan_common}
	${pan_common}/dbutil
	${pan_common}/apputil
	${pan_cdlg}/msg_dialog
	${pan_shell}/picture_file_creator
	${PSP2_SRC}/vsh/lowlayer/src
	${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub
	${PSP2_SRC}/contrib/sqlite-3.7.6.3
	${PSP2_SRC}/vsh/app/shell
)

set_source_files_properties(${pan_crt}/crt0_main.c PROPERTIES COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit")
set_source_files_properties(${pan_common}/console_info/console_info_int.cpp PROPERTIES COMPILE_DEFINITIONS "CONSOLE_INFO_ENABLE_READ" COMPILE_OPTIONS "-Xnoinline=consoleInfoAddInt")
set_source_files_properties(${pan_shell}/picture_file_creator/picture_encoder.cpp PROPERTIES COMPILE_DEFINITIONS "CAMERAIMPORT_PICTURE_CREATOR" COMPILE_OPTIONS "-Xautoinlinesize=0")
set_source_files_properties(${pan_cdlg}/common_gui_dialog/dialog.cpp PROPERTIES COMPILE_DEFINITIONS "PAF_EVENTCB_INLINE_CTOR")
set_source_files_properties(${pan_shell}/picture_file_creator/picture_exif_writer.cpp PROPERTIES COMPILE_DEFINITIONS "CAMERAIMPORT_PICTURE_CREATOR" COMPILE_OPTIONS "-Xautoinlinesize=0")
set_source_files_properties(panorama_photo_button.cpp PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN3paf4math2v2C1Eff")
set_source_files_properties(${pan_shell}/picture_file_creator/picture_stream.cpp PROPERTIES COMPILE_DEFINITIONS "CAMERAIMPORT_PICTURE_CREATOR" COMPILE_OPTIONS "-Xautoinlinesize=20;-Xnoinline=_Z18pictureWorkHeapGetv")
set_source_files_properties(${pan_cdlg}/common_gui_dialog/common_gui_dialog.cpp PROPERTIES COMPILE_DEFINITIONS "PAF_EVENTCB_INLINE_CTOR")
set_source_files_properties(${pan_cdlg}/common_gui_dialog/error_dialog.cpp PROPERTIES COMPILE_DEFINITIONS "MsgDialogFormat=vshFormatMessage;PAF_EVENTCB_INLINE_CTOR;PAF_VECTOR_INLINE_WSTRING_DTOR" COMPILE_OPTIONS "-Xautoinlinesize=30")
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x700000;PAF_PRX_LOADER_STUB_SYSMODULE")
set_source_files_properties(panorama_vshbridge.cpp PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48 COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections")
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48 COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections")
set_source_files_properties(panorama_photo_loader.cpp PROPERTIES COMPILE_DEFINITIONS "MPO_PARSER_EXIF_EXTRA")
set_source_files_properties(${PSP2_SRC}/vsh/app/photocam/utility/photo_export/server/mpo_parser.c PROPERTIES COMPILE_DEFINITIONS "MPO_PARSER_EXIF_EXTRA;PAF_STRING_EQ_WHOLE;PAF_V4_OP_ALWAYS_INLINE" COMPILE_OPTIONS "-Xnoinline=mpoFindSegmentInternal+mpoSelectSegmentInternal+mpoSelectIfdInternal+mpoSetIfdOffsetInternal")
set_source_files_properties(${pan_cdlg}/photoreview_dialog/src/gui_dialog.cpp PROPERTIES COMPILE_DEFINITIONS "GUI_DIALOG_IMAGE")
set_source_files_properties(panorama_plugin.cpp panorama_controller.cpp PROPERTIES COMPILE_DEFINITIONS "GUI_DIALOG_IMAGE")
set_source_files_properties(panorama_camera_page.cpp PROPERTIES COMPILE_DEFINITIONS "GUI_DIALOG_IMAGE" COMPILE_OPTIONS "-Xnoinline=_ZN18PanoramaCameraPage18CleanupBeforeCloseEv+_ZN18PanoramaCameraPage13CloseModeMenuEv+_ZN18PanoramaCameraPage18HandleOpenAnimDoneEv+_ZN18PanoramaCameraPage19HandleCloseAnimDoneEv+_ZN18PanoramaCameraPage4TickEv+_ZN18PanoramaCameraPage11SetProgressEf+_ZN18PanoramaCameraPage17FlashShutterPlaneEv+_ZN18PanoramaCameraPage12StartSensorsEv+_ZN18PanoramaCameraPage15HideProgressBarEv+_ZN23PanoramaSettingsBinding4SaveEv+_ZN23PanoramaSettingsBinding4LoadEP16PanoramaSettings+_ZN19GuiSimpleWaitDialogD1Ev+_ZN15GuiCancelDialogD1Ev+_ZN11GuiOkDialogD1Ev+_ZN14GuiYesNoDialogD1Ev+_ZN17GuiModeHintDialogD1Ev+_ZN18GuiTitleInfoDialogD1Ev")
set_source_files_properties(panorama_space_sensor.cpp PROPERTIES COMPILE_OPTIONS "-Xnoinline=_Z27SpaceSensorLocationWaitIdlev+_ZN18SpaceSensorManager10GetHeadingEi+_ZN18SpaceSensorManager22TranslateLocationErrorEi+_ZN18SpaceSensorManager17RequestPermissionEv")
set_source_files_properties(panorama_effect_obj.cpp PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN9EffectObjC2ERKN3paf5graph9DrawStyleE+_ZNK9EffectObj9IsInheritEPKc+_ZN9EffectObjD1Ev+_ZN9EffectObjD2Ev")
set_source_files_properties(panorama_photo_thumb_job.cpp PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN25PanoramaPhotoThumbJobBaseC2EPN3paf5graph11SurfacePoolEPKNS1_7Surface10LoadOptionEPNS0_2ui6WidgetEiRKNS0_13intrusive_ptrIS4_EEPKc+_ZN25PanoramaPhotoThumbJobBaseD2Ev")
set_source_files_properties(${pan_cdlg}/photoreview_dialog/src/dialog_page.cpp PROPERTIES COMPILE_OPTIONS "-Xnoinline=_ZN10DialogPage9GetStringERKN3paf7IDParamE")
set_source_files_properties(panorama_app.cpp PROPERTIES COMPILE_DEFINITIONS "GUI_DIALOG_IMAGE" COMPILE_OPTIONS "-Xnoinline=_ZN11PanoramaApp13SetupTempDirsEv+_ZN11PanoramaApp17OnControllerEventEi+_ZN11PanoramaApp13StartInternalEPN3paf6PluginE+_ZN19PanoramaHeapManagerC1EPN3paf6memory13HeapAllocatorE+_ZN19PanoramaHeapManagerD1Ev")
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i64ops.c PROPERTIES COMPILE_OPTIONS -Xssp=all)
set_source_files_properties(${pan_shell}/dbsetup/id_dat_manager.cpp PROPERTIES COMPILE_DEFINITIONS "SHELL_SKIP_LSDB_KEYS_INIT")
set_source_files_properties(${pan_common}/filelist/src/db_iterator.cpp PROPERTIES COMPILE_DEFINITIONS "FILELIST_DB_CELL_SOURCE_FACTORY_CTOR;FILELIST_RESULT_ITERATOR_BASE_DRAG;NP_IMPS_UTILITY_OBSERVER_API;NP_TROPHY_INLINE_HELPERS;PAF_VECTOR_INLINE_WSTRING_DTOR;POPUP_LIST_VIEW_INLINE_DTOR;POPUP_LIST_VIEW_INLINE_VECTOR_DTORS;POPUP_LIST_VIEW_THEME_POINTER;POPUP_LIST_VIEW_USE_PAF_SHOW_HELD")
set_source_files_properties(${pan_cdlg}/photoreview_dialog/src/input_listener.cpp PROPERTIES COMPILE_DEFINITIONS "CDLG_DIALOG_PAGE_CAMERAIMPORT;CDLG_INPUT_LISTENER_LOCK;CDLG_NO_DIALOG_PAGE_SLIDEOUT")
