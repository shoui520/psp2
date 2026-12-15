enable_language(CXX)
set(MODULE_IMPORT_NAMES vsh/paf/fw/3.650.011-CEX.exports.yml vsh/app/common/src/dbutil/exports.yml)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	libSceSecondScreen.c
	second_screen.cpp
	plugin.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_g.cpp
	${PSP2_SRC}/vsh/app/shell/src/livespace_db/appinfo_sclient_impl_g.cpp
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
	-Wl,--undefined=sceZlibAdler32
	-Wl,--undefined=sceDeflateDecompress
	-Wl,--undefined=sceDeflateDecompressPartial
	-Wl,--undefined=_Z15MsgDialogFormatPKwS0_S0_S0_S0_S0_S0_S0_S0_S0_S0_S0_
	-Wl,--undefined=SceCommonGuiDialog_3EA370C9
	-Wl,--undefined=SceCommonGuiDialog_BC311DC0
	-Wl,--undefined=SceCommonGuiDialog_D3F78BA5
	-Wl,--undefined=SceCommonGuiDialog_CCFCD9A6
)
target_compile_definitions(${PSP2_TARGET} PRIVATE
	PSP2_STRIP_UNUSED
	PAF_V3_ALWAYS_INLINE
)
target_compile_options(${PSP2_TARGET} PRIVATE
	$<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti>
)
target_link_options(${PSP2_TARGET} PRIVATE
	# Keep the client entry points while their Second Screen callers are being recovered.
	-Wl,--undefined=_ZN15AppInfoSClientGC1Ev
	-Wl,--undefined=_ZN15AppInfoSClientG9TerminateEv
	-Wl,--undefined=_ZN15AppInfoSClientGD1Ev
	-Wl,--undefined=_ZN15AppInfoSClientG10InitializeEv
	-Wl,--undefined=_ZN15AppInfoSClientG10GetAppInfoEPKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEPNS0_6common9SharedPtrINS0_3mapIj9LsdbValueNS0_4lessIjEENS4_ISC_EEEEEE
	-Wl,--undefined=_ZN15AppInfoSClientG13FindTitleIconEPKN3paf12basic_stringIcNS0_11char_traitsIcEENS0_9allocatorIcEEEEPNS0_6common9SharedPtrI8LsdbIconEEb
)
# Entry points used by the plugin and companion dialog callbacks.
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--undefined=_ZN23SecondScreenSurfacePoolC1Ev
	-Wl,--undefined=_ZN23SecondScreenSurfacePoolD1Ev
	-Wl,--undefined=_ZN23SecondScreenSurfacePool10InitializeEv
	-Wl,--undefined=_ZN23SecondScreenSurfacePool9TerminateEv
	-Wl,--undefined=_ZN12SecondScreen10SetAddressEPKht
	-Wl,--undefined=_ZNK12SecondScreen14GetSurfacePoolEv
	-Wl,--undefined=_ZNK12SecondScreen16IsAbortRequestedEv
	-Wl,--undefined=_ZN12SecondScreen13OnWebUIUnloadEPv
	-Wl,--undefined=_ZN12SecondScreen8OnUnloadEPv
	-Wl,--undefined=_ZN12SecondScreen6OnStopEPN3paf6PluginE
	-Wl,--undefined=_ZN12SecondScreen6OnExitEPN3paf6PluginE
)
