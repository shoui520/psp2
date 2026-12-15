enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/paf/web_map_view/exports.yml
	vsh/app/common/src/dbutil/exports.yml
)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	libSceSecondScreen.c
	second_screen.cpp
	plugin.cpp
	page_manager.cpp
	top_menu_page.cpp
	web_view_controller.cpp
	dialog_manager.cpp
	web_bridge.cpp
	web_bridge_task.cpp
	web_bridge_dialog.cpp
	web_exporter.cpp
	image_exporter.cpp
	png_enc.c
	${PSP2_SRC}/sys/sdk/target/src/base64/base64.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/mp4rec_png.c
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_g.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_impl_g.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_accessor.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appdb.cpp
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog/msg_dialog_util.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/layouts.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/common_gui_dialog.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/dialog.cpp
	${PSP2_SRC}/sys/sdk/target/src/deflt/crc.S
	${PSP2_SRC}/sys/sdk/target/src/deflt/zlibhdr.c
	${PSP2_SRC}/sys/sdk/target/src/deflt/vadler.S
	${PSP2_SRC}/sys/sdk/target/src/deflt/deflate.S
	${PSP2_SRC}/sys/sdk/target/src/deflt/deflate_common.c
	${PSP2_SRC}/sys/sdk/target/src/deflt/deflate2.S
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
)
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i64ops.c
	PROPERTIES COMPILE_OPTIONS -Xssp=all)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=__udivdi3
	-Wl,--undefined=__udivsi3
	-Wl,--undefined=__aeabi_unwind_cpp_pr0
	-Wl,--undefined=__aeabi_unwind_cpp_pr1
)
target_include_directories(${PSP2_TARGET} BEFORE PRIVATE
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf/src"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/app/shell"
	"${PSP2_SRC}/vsh/app/shell/src"
	"${PSP2_SRC}/vsh/cdlg/src/msg_dialog"
	"${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog"
	"${PSP2_SRC}/sys/sdk/target/include"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
)
set_source_files_properties(${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/layouts.cpp
	PROPERTIES COMPILE_DEFINITIONS PAF_IDPARAM_NOINLINE_DEFAULT)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/deflt/zlibhdr.c
	${PSP2_SRC}/sys/sdk/target/src/deflt/deflate_common.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-Os;-funwind-tables;-ffunction-sections;-fdata-sections")
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/deflt/crc.S
	${PSP2_SRC}/sys/sdk/target/src/deflt/vadler.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/deflt/deflate.S
	${PSP2_SRC}/sys/sdk/target/src/deflt/deflate2.S
	PROPERTIES COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;DEFLATE_MEMCPY=sceClibMemcpy_safe")
# Keep donor entry points until Second Screen callers are recovered.
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--undefined=sceGzipCrc32
	-Wl,--undefined=sceZlibIsValid
	-Wl,--undefined=sceZlibDecompress
	-Wl,--undefined=sceZlibGetInfo
	-Wl,--undefined=sceZlibGetCompressedData
	-Wl,--undefined=sceZlibAdler32
	-Wl,--undefined=sceDeflateDecompress
	-Wl,--undefined=sceDeflateDecompressPartial
	-Wl,--undefined=_scePngConvert24to32
	-Wl,--undefined=_Z15MsgDialogFormatPKwS0_S0_S0_S0_S0_S0_S0_S0_S0_S0_S0_
)
target_compile_definitions(${PSP2_TARGET} PRIVATE
	PSP2_STRIP_UNUSED
	PAF_V3_ALWAYS_INLINE
	PAF_SHARED_PTR_RELAXED
)
target_compile_options(${PSP2_TARGET} PRIVATE
	$<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti>
)
# Entry points kept from static archives/SDK utilities.
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--undefined=sceBase64Decoder
	-Wl,--undefined=scePngEncGetOutputSize
	-Wl,--undefined=scePngGetOutputInfo
)
