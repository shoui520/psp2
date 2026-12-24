enable_language(CXX)
# SceRemotePlay (vs0:app/NPXS10012/eboot.bin): PS3 Remote Play. Sony built it with SNC 3.57: the
# plugin on PAF in C++, the "premo" client in C, the NP uploader client and the SDK's start code.
set(MODULE_IMPORT_NAMES
	vsh/paf/exports.yml
)
set(remoteplay_crt ${PSP2_SRC}/sys/internal/usermode/src/crt)
set(remoteplay_sdk ${PSP2_SRC}/sys/sdk/target)
set(remoteplay_wizard ${PSP2_SRC}/vsh/app/common/src/page_wizard)
set(remoteplay_premo remoteplay_plugin/precli)
set(remoteplay_uploader remoteplay_plugin/np_uploader)

psp2_module(vs0_app_NPXS10012_eboot KIND user COMPILER snc SOURCES
	remoteplay_main.cpp
	remoteplay_plugin/remoteplay_plugin.cpp
	remoteplay_plugin/ui/remoteplay_app.cpp
	remoteplay_plugin/ui/remoteplay_ui_config.cpp
	remoteplay_plugin/ui/remoteplay_ui.cpp
	remoteplay_plugin/ui/remoteplay_ui_devreg.cpp
	remoteplay_plugin/ui/remoteplay_shader.cpp
	remoteplay_plugin/remoteplay_settings.cpp
	${remoteplay_premo}/precli.c
	${remoteplay_premo}/precliAudio.c
	${remoteplay_premo}/precliAuth.c
	${remoteplay_premo}/precliCtrl.c
	${remoteplay_premo}/precliSearch.c
	${remoteplay_premo}/precliSession.c
	${remoteplay_premo}/precliRegist.c
	${remoteplay_premo}/precliPad.c
	${remoteplay_premo}/precliInfo.c
	${remoteplay_premo}/precliReader.c
	${remoteplay_premo}/precliStream.c
	${remoteplay_premo}/precliClock.c
	${remoteplay_premo}/precliVideo.c
	${remoteplay_premo}/precliM4a.c
	${remoteplay_premo}/precliAtrac.c
	${remoteplay_premo}/precliAvc.c
	${remoteplay_premo}/precliAvCommon.c
	${remoteplay_premo}/precliBase64.c
	${remoteplay_premo}/precliCipher.c
	${remoteplay_premo}/precliM4v.c
	${remoteplay_premo}/SaMemory_NGP.c
	${remoteplay_premo}/SaNetwork_NGP.cpp
	${remoteplay_premo}/SaNp_NGP.c
	${remoteplay_premo}/SaAudio_NGP.c
	${remoteplay_premo}/SaThread_NGP.c
	${remoteplay_premo}/SaPad_NGP.c
	${remoteplay_premo}/SaWindow_NGP.cpp
	${remoteplay_wizard}/page_wizard.cpp
	${remoteplay_wizard}/page_base.cpp
	${remoteplay_uploader}/np_uploader.cpp
	${remoteplay_uploader}/np_uploader_document.cpp
	${remoteplay_uploader}/np_uploader_client.cpp
	${remoteplay_uploader}/np_uploader_http.cpp
	${remoteplay_uploader}/np_uploader_core.cpp
	${remoteplay_uploader}/np_uploader_memory.cpp
	${remoteplay_uploader}/np_uploader_response.cpp
	${remoteplay_uploader}/np_uploader_transaction.cpp
	${remoteplay_uploader}/np_uploader_read.cpp
	${remoteplay_uploader}/np_uploader_jid.cpp
	${remoteplay_uploader}/np_uploader_string.cpp
	${remoteplay_uploader}/np_uploader_heap.cpp
	${PSP2_SRC}/vsh/app/shell/popup_list.cpp
	cg/programs.S
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/i64mod.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
	${remoteplay_sdk}/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	${remoteplay_crt}/crt0_main.c
	${remoteplay_crt}/crt0_start.S
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
)

target_include_directories(vs0_app_NPXS10012_eboot PRIVATE
	"${CMAKE_CURRENT_SOURCE_DIR}"
	"${CMAKE_CURRENT_BINARY_DIR}"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/app/common/include"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/app/shell"
	"${PSP2_SRC}/vsh/app/shell/src"
	"${remoteplay_wizard}"
	"${remoteplay_sdk}/lib/libSceSysmodule_stub"
)
target_compile_definitions(vs0_app_NPXS10012_eboot PRIVATE
	PSP2_STRIP_UNUSED PAGE_WIZARD_ACCESSORS POPUP_LIST_NO_CALLBACK_BASE)
target_link_options(vs0_app_NPXS10012_eboot PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--undefined=_stop
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv
	-Wl,--undefined=sceSysmoduleUnloadModuleInternalWithArgUser
)
set_source_files_properties(${remoteplay_crt}/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit"
)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x300000;PAF_PRX_LOADER_STUB_SYSMODULE"
)
set_source_files_properties(${PSP2_SRC}/vsh/app/shell/popup_list.cpp PROPERTIES
	COMPILE_OPTIONS "-Xautoinlinesize=0;-Xinline=_ZN18ShellPopupListItemD1Ev;-Xnoinline=_ZN3paf7IDParamD1Ev"
	COMPILE_DEFINITIONS "POPUP_LIST_CDLG_HASHES;POPUP_LIST_USE_PAF_SHOW_HELD;POPUP_LIST_INLINE_COL_DTOR;PAF_HANDLER_NOINLINE_CB;PAF_HANDLER_NOINLINE_INTERVAL;PAF_WIDGET_NOINLINE_HIDE;PAF_IDPARAM_NOINLINE_DEFAULT"
)
set_source_files_properties(${remoteplay_wizard}/page_wizard.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN10PageWizard13CloseAllPagesEv+_ZN10PageWizard15CloseFramePagesEv;-Xinline=_ZN10PageWizard14GetCurrentPageEv"
	COMPILE_DEFINITIONS "PAF_V3_ALWAYS_INLINE"
)
set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i64ops.c PROPERTIES
	COMPILE_OPTIONS -Xssp=all
)
# functions Sony kept out of line in the files that use them
set_source_files_properties(remoteplay_plugin/ui/remoteplay_ui_devreg.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z17ShowRegisterErrori"
)
# built without a version of the SDK: the common dialog's parameter has -1
set_source_files_properties(remoteplay_plugin/ui/remoteplay_app.cpp PROPERTIES
	COMPILE_DEFINITIONS "SCE_PSP2_SDK_VERSION=0xFFFFFFFFu"
)
set_source_files_properties(remoteplay_plugin/ui/remoteplay_shader.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_ZN13ScreenProgramI16ResizeFragShaderE4InitEPN3paf5graph3arl11ArlInstanceENS2_6common9SharedPtrINS4_15VertexArraySpecEEE+_ZN13ScreenProgramI16LinearFragShaderE4InitEPN3paf5graph3arl11ArlInstanceENS2_6common9SharedPtrINS4_15VertexArraySpecEEE+_ZN3paf6vectorIfNS_9allocatorIfEEEC1ERKS3_"
)
set_source_files_properties(${remoteplay_premo}/precliCtrl.c PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=Request"
)
set_source_files_properties(${remoteplay_uploader}/np_uploader.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=npHttpSend+_Z13ParseDataListPK12BxceDocumentPP18NpUploaderDataInfo+_Z17CreateListRequestPPcPKvjPK7SceNpIdijj+_Z21CreateDownloadRequestPPcPKvjPK7SceNpIdPKc"
)
set_source_files_properties(${remoteplay_uploader}/np_uploader_response.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z15ReceiveDocumentP13NpTransactionPP12BxceDocumentiPy"
)
set_source_files_properties(${remoteplay_premo}/SaNetwork_NGP.cpp PROPERTIES
	COMPILE_OPTIONS "-Xnoinline=_Z18ConnectAccessPointiPKcS0_PKh"
)
# the thread's end the core dumps know about
set_source_files_properties(${remoteplay_premo}/SaThread_NGP.c PROPERTIES
	COMPILE_DEFINITIONS "sceKernelExitThread=SceThreadmgrCoredumpTime_sceKernelExitThread"
)
# the SDK's stub library, built without stack guards
set_source_files_properties(
	${remoteplay_sdk}/lib/libSceSysmodule_stub/sysmodule_internal_arg.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections"
)

include("${PSP2_SRC}/vsh/paf/cg/cg.cmake")
psp2_paf_cg(vs0_app_NPXS10012_eboot cg)
