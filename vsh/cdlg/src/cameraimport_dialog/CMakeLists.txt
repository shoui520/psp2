enable_language(CXX)
# SceCamImportDialogPlugin (vs0:sys/external/libcdlg_cameraimport.suprx), built by Sony with SNC
# 3.57 in C++: the camera import dialog's plugin. Its paf imports take libpaf's link names.
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml)
psp2_module(vs0_sys_external_libcdlg_cameraimport KIND user COMPILER snc SOURCES
	src/cameraimport_dialog_plugin.cpp
	src/cameraimport_dialog_view.cpp
	src/camera_view_widget.cpp
	src/motion_listener.cpp
	src/xui_shell_util.cpp
	src/camera_core.cpp
	src/picture_file_creator.cpp
	../../../app/shell/src/picture_file_creator/picture_stream.cpp
	../../../app/shell/src/picture_file_creator/picture_exif_writer.cpp
	../../../app/shell/src/picture_file_creator/picture_encoder.cpp
	../photoreview_dialog/src/event_dispatcher.cpp
	../photoreview_dialog/src/input_listener.cpp
	../photoreview_dialog/src/dialog_page.cpp
	../photoreview_dialog/src/plugin_app.cpp
	../photoreview_dialog/src/gui_dialog.cpp
	../../../../sys/sdk/target/src/sfmt19937/sfmt19937.c
	../../../../sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	../../../../toolchains/libsnc/aeabi_div0.c
	../../../../toolchains/libsnc/i32ops.c
	../../../../toolchains/libsnc/unwind_pr0.c
	../../../../toolchains/libsnc/unwind_pr1.c
)
target_include_directories(vs0_sys_external_libcdlg_cameraimport PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/vsh/app/shell"
	"${PSP2_SRC}/vsh/app/shell/src/picture_file_creator"
)
# Sony linked with psp2ld --strip-unused: a section per SNC function, and --gc-sections
target_compile_definitions(vs0_sys_external_libcdlg_cameraimport PRIVATE
	PSP2_STRIP_UNUSED
	CDLG_NO_DIALOG_PAGE_SLIDEOUT
	CDLG_NO_DIALOG_PAGE_BUTTON
	CDLG_DIALOG_PAGE_CAMERAIMPORT
	CDLG_INPUT_LISTENER_LOCK
	CAMERAIMPORT_PICTURE_CREATOR
)
set_source_files_properties(
	src/cameraimport_dialog_plugin.cpp
	src/cameraimport_dialog_view.cpp
	PROPERTIES COMPILE_DEFINITIONS GUI_DIALOG_NOINLINE_SUBDTOR
)
set_source_files_properties(
	../../../../sys/sdk/target/src/sfmt19937/sfmt19937.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-Os;-fno-stack-protector"
)
set_source_files_properties(
	../../../../sys/sdk/target/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector"
)
set_source_files_properties(
	../../../app/shell/src/picture_file_creator/picture_stream.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=20
)
set_source_files_properties(
	../../../app/shell/src/picture_file_creator/picture_encoder.cpp
	../../../app/shell/src/picture_file_creator/picture_exif_writer.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0
)
target_link_options(vs0_sys_external_libcdlg_cameraimport PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=sceSfmt19937GenRand64
	-Wl,--undefined=sceSfmt19937FillArray32
	-Wl,--undefined=sceSfmt19937FillArray64
	-Wl,--undefined=_sceSfmt19937FillArrayCore
	-Wl,--undefined=sceSfmt19937InitByArray
)
set_property(SOURCE src/cameraimport_dialog_plugin.cpp APPEND PROPERTY COMPILE_OPTIONS "-Xnoinline=_Z22cameraImportDialogInitjPKv+_Z22cameraImportDialogTermv")
