# SceHostCollaboService (vs0:app/NPXS10100/eboot.bin)
# Background AV content copy service bridging SceMtpClient and SceHostAvch,
# built by Sony with SNC 3.57 (-O0 for application TUs, -O2 for linked collator/CES/runtime libs).
enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	vsh/app/common/src/dbutil/exports.yml
	vsh/app/common/src/content_operation/exports.yml
	vsh/app/common/src/mtp_client/exports.yml
	vsh/app/common/src/host_collabo/av_content_handler/exports.yml
	vsh/app/common/src/dbrecovery/utility/exports.yml
)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	av_copy_task.cpp
	service_task_thread.cpp
	music_copy_handler.cpp
	photo_copy_handler.cpp
	service_main.cpp
	service_manager.cpp
	video_copy_handler.cpp
	av_content_db.cpp
	${PSP2_SRC}/sys/sdk/target/src/crt0/crt0_main.c
	${PSP2_SRC}/sys/sdk/target/src/crt0/crt0_start.S
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr1.c
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_danish.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_dutch.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_english.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_finnish.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_french.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_german.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_halfwidth.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_italian.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_japanese.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_katakana.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_korean.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_latin.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_norwegian.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_polish.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_portuguese.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_russian.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_simplified_chinese.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_spanish.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_swedish.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_traditional_chinese.cpp
	${PSP2_SRC}/vsh/app/common/src/dbutil/collator_turkish.cpp
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/JIS/JisProfile_SJis1997_CP932.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/JIS/SJis_FromUCS.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/JIS/SJis_ToUCS.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/MBCS/Mbcs_FromUTF32.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/SBCS/Sbc_UCS.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/SBCS/ISO_646/ASCII.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/JIS/jis1990_Ext_FromUcs.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/JIS/jis1990_Ext_row85_94.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/JIS/jis2004_row01_08.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/JIS/jis2004_row13.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/JIS/jis2004_row16_84.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/JIS/jis2004_UcsCJKExB.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/JIS/Jis_FromUCS.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/JIS/JIS_X_0201_Katakana.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/JIS/JisMenKuTen.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/JIS/ShiftJIS.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/MBCS/Mbcs_FromUCS4.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/SBCS/ces_sbcs_profile.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/JIS/jis2004_FromUcs.c
	${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp
	${PSP2_SRC}/sys/sdk/target/src/libSceSysmodule_stub/sysmodule_internal_arg.c
)
target_include_directories(${PSP2_TARGET} PRIVATE
	"${PSP2_SRC}"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf/src"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/sys/sdk/target/include"
	"${PSP2_SRC}/sys/internal/include"
	"${PSP2_SRC}/sys/internal/usermode/src"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/sys/sdk/target/src/libSceSysmodule_stub"
)
target_compile_definitions(${PSP2_TARGET} PRIVATE
	PSP2_STRIP_UNUSED
)
target_compile_options(${PSP2_TARGET} PRIVATE
	$<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti>
)
# Sony compiled the application's own TUs at -O0 while linking prebuilt -O2 static libraries.
set_source_files_properties(
	av_copy_task.cpp
	service_task_thread.cpp
	music_copy_handler.cpp
	photo_copy_handler.cpp
	service_main.cpp
	service_manager.cpp
	video_copy_handler.cpp
	av_content_db.cpp
	PROPERTIES COMPILE_OPTIONS "-O0"
	COMPILE_DEFINITIONS "PAF_SHARED_PTR_EXACT_O0;PAF_VECTOR_EXACT_ITERATOR;PAF_TREE_EXACT_O0;PAF_INTRUSIVE_PTR_RELEASE_FN;PAF_LOCALFILESTAT_BASE;_SCE_ATOMIC_DEFAULT_ACQREL;DBUTIL_REFPTR_CHECK_NULL;CONTENT_OPERATION_QUERY_CTOR;DBUTIL_ERROR_HANDLER_CTOR;PAF_STRING_PLUS_ADD_ASSIGN;PAF_TREE_ALLOCATE_HINT;DBUTIL_ALLOCATOR_DTOR;PAF_VECTOR_COPY_ALLOCATE_HINT;PAF_STRING_INLINE_CHAR_COPY"
)
set_source_files_properties(
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/JIS/jis2004_row16_84.c
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=400
)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/toplevel/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x200000;PAF_PRX_LOADER_STUB_SYSMODULE"
)
# the sysmodule wrappers come from libSceSysmodule_stub, built without stack guards
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/libSceSysmodule_stub/sysmodule_internal_arg.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections")
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/crt0/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit"
)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--defsym=_ZN21HostAvchFolderHandler12OnCountItemsEPK23HostAvchFolderCountInfoPi=_ZN21HostAvchFolderHandler24getNumOfOverallCopyItemsEPK23HostAvchFolderCountInfoPi
	-Wl,--defsym=_ZN21HostAvchFolderHandler16OnCheckDuplicateEPKyP21ContentOperationEntry=_ZN21HostAvchFolderHandler22onContentConflictCheckEPK25HostAvchContentLookupInfoP23HostAvchContentConflict
	-Wl,--defsym=_ZN9MtpClientD1Ev=SceMtpClient_90A60690
	# SceHostAvch exports by name; this module calls its imports by NID
	-Wl,--defsym=SceHostAvch_08734B08=_ZN21HostAvchPropertyValueC1ERKS_
	-Wl,--defsym=SceHostAvch_164C49FE=_ZN16HostAvchCallbackC1EPvS0_
	-Wl,--defsym=SceHostAvch_2B38AEB4=_Z13avchSetFilteriRK16HostAvchCallback
	-Wl,--defsym=SceHostAvch_303CF92B=_Z16avchHasOhfiGroupy
	-Wl,--defsym=SceHostAvch_333341C0=_ZNK20HostAvchPropertyList3GetEiP21HostAvchPropertyValue
	-Wl,--defsym=SceHostAvch_34940511=_Z12avchFinalizev
	-Wl,--defsym=SceHostAvch_371FDBBF=_Z17avchExportObjectsRN3paf6vectorIyNS_9allocatorIyEEEE21HostAvchCallbackParam
	-Wl,--defsym=SceHostAvch_3786DEE5=_Z10avchCancelv
	-Wl,--defsym=SceHostAvch_56AF04B6=_ZN12HostAvchFile7OpenArgC1Ev
	-Wl,--defsym=SceHostAvch_5A669157=_ZNK20HostAvchProgressInfo11GetPropertyEiP21HostAvchPropertyValue
	-Wl,--defsym=SceHostAvch_5D28DC20=_Z19avchGetBgCopyResumeP20HostAvchBgCopyResume
	-Wl,--defsym=SceHostAvch_602684B6=_Z19avchGetNumOfObjectsy
	-Wl,--defsym=SceHostAvch_6A9AF66A=_Z11avchSetModei
	-Wl,--defsym=SceHostAvch_770334A5=_Z14avchInitializePK17HostAvchInitParam
	-Wl,--defsym=SceHostAvch_88597E68=_Z14avchStopBgCopyv
	-Wl,--defsym=SceHostAvch_8B39FF4E=_Z20avchGetPropertyValuePKiyP21HostAvchPropertyValue
	-Wl,--defsym=SceHostAvch_8D82A702=_ZN21HostAvchPropertyValueC1Ev
	-Wl,--defsym=SceHostAvch_99879AA8=_ZN17HostAvchInitParamC1Ev
	-Wl,--defsym=SceHostAvch_CCCBF05D=_Z20avchSetFolderHandlerP21HostAvchFolderHandler
	-Wl,--defsym=SceHostAvch_DEC95982=_Z20avchRegisterContentsPKv21HostAvchCallbackParam
	-Wl,--defsym=SceHostAvch_F9B44AA1=_ZN12HostAvchFileC1Ev
	-Wl,--undefined=sceSysmoduleUnloadModuleInternalWithArgUser
	-Wl,--undefined=_stop
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv
	-Wl,--undefined=__aeabi_unwind_cpp_pr0
	-Wl,--undefined=__aeabi_unwind_cpp_pr1
)
# this module's libsnc was built with every function guarded
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	PROPERTIES COMPILE_OPTIONS -Xssp=all)
