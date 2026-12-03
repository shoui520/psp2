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
	sys/internal/usermode/src/dbrecovery_utility/exports.yml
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
	${PSP2_SRC}/vsh/paf/src/prx_loader.cpp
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
)
set_source_files_properties(
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/JIS/jis2004_row16_84.c
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=400
)
set_source_files_properties(${PSP2_SRC}/vsh/paf/src/prx_loader.cpp PROPERTIES
	COMPILE_DEFINITIONS "PAF_PRX_LOADER_HEAP_SIZE=0x200000;PAF_PRX_LOADER_KEEP_UNLOAD"
)
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/crt0/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=0x03650011;exit=sce_paf_private_exit"
)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--defsym=_ZTV21HostAvchFolderHandler=SceHostAvch_4C3A3F7E
	-Wl,--defsym=_ZN21HostAvchFolderHandler12OnCountItemsEPK23HostAvchFolderCountInfoPi=SceHostAvch_2D3F29F3
	-Wl,--defsym=_ZN21HostAvchFolderHandler16OnCheckDuplicateEPKyP21ContentOperationEntry=SceHostAvch_60ADA24E
	-Wl,--defsym=_ZN9MtpClientD1Ev=SceMtpClient_90A60690
	-Wl,--undefined=_Z24pafPrxLoaderUnloadModulejjPvjPi
	-Wl,--undefined=_stop
	-Wl,--undefined=getargc
	-Wl,--undefined=getargv
	-Wl,--undefined=__aeabi_unwind_cpp_pr0
	-Wl,--undefined=__aeabi_unwind_cpp_pr1
)
