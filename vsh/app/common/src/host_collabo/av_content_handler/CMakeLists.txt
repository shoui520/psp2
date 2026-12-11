# SceAvContentHandler was built with SNC. In progress: the host AV content handler's own sources are
# being written; the statically linked libraries (console info store, id.dat reader, SHA-1/HMAC,
# SFMT, libsnc helpers, the shell's filelist visualizer) are wired in.
enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
	sys/internal/usermode/src/ini_file_processor/exports.yml
	vsh/app/common/src/dbutil/exports.yml
	vsh/app/common/src/meta_gen/MDGenerator/exports.yml
	sys/internal/usermode/src/bXCe/exports.yml
)
psp2_module(${PSP2_TARGET} KIND user COMPILER snc SOURCES
	src/av_content_handler.cpp
	src/av_content_handler_base.cpp
	src/avch_register_file.cpp
	src/avch_content_cache.cpp
	src/avch_usage.cpp
	avch_stubs.c
	src/avch_content_db.cpp
	src/avch_metadata_dumper.cpp
	src/avch_item.cpp
	src/avch_metagen_session.cpp
	src/avch_metadata_parser.cpp
	src/avch_mtp_client_manager.cpp
	src/avch_host_info.cpp
	src/avch_music_handler.cpp
	src/avch_photo_handler.cpp
	src/avch_status_mgr_derived.cpp
	src/avch_status_mgr.cpp
	src/avch_error.cpp
	src/avch_property.cpp
	src/avch_video_handler.cpp
	src/avch_host_file.cpp
	src/avch_cleanup.cpp
	src/avch_host_connection.cpp
	src/avch_media_handler.cpp
	src/avch_video_base_handler.cpp
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/ces_ucs_context.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/Str_UTF8_Copy.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/UTF8.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/ces_context.c
	${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src/UCS/ces_ucs_callback.c
	${PSP2_SRC}/vsh/app/shell/src/filelist/basic_visualizer.cpp
	${PSP2_SRC}/vsh/app/shell/console_info/console_info_store.cpp
	${PSP2_SRC}/vsh/app/shell/console_info/console_info_file.cpp
	src/avch_module.cpp
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr1.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
	${PSP2_SRC}/vsh/app/shell/src/dbsetup/id_dat.cpp
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_rtc_stub.c
	${PSP2_SRC}/sys/sdk/target/src/sfmt19937/sfmt19937.S
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_format_stub.c
)
# the SDK's SHA-1 and HMAC libraries (built with GCC 4.8 and GNU AS)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/sha1.c
	${PSP2_SRC}/sys/sdk/target/src/hmac/libhmac.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder")
# the SDK's SceVshBridge stub wrappers (GCC 4.8, no stack guard); the library's objects hold one
# wrapper each, so only the NVS read of the format wrappers is linked
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_rtc_stub.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder")
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_format_stub.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections")
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sfmt19937/sfmt19937.S
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)
# this libsnc's 64-bit helpers carry stack guards
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	PROPERTIES COMPILE_OPTIONS -Xssp=all)
target_include_directories(${PSP2_TARGET} BEFORE PRIVATE
	"${PSP2_SRC}/vsh/paf/include"
	"${PSP2_SRC}/vsh/paf"
	"${PSP2_SRC}/vsh/paf/src"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/contrib/sqlite-3.7.6.3"
	"${PSP2_SRC}/vsh/app/shell"
	"${PSP2_SRC}/vsh/app/shell/src"
	"${PSP2_SRC}/vsh/lowlayer/src"
	"${PSP2_SRC}/sys/internal/usermode/src"
)
target_compile_definitions(${PSP2_TARGET} PRIVATE PSP2_STRIP_UNUSED CONSOLE_INFO_ENABLE_READ
	PAF_VECTOR_NOINLINE_RESERVE DBUTIL_IMPORT_ADDREF PAF_TREE_INLINE_FIND)
target_link_options(${PSP2_TARGET} PRIVATE
	-Wl,--gc-sections
	-Wl,--undefined=__aeabi_unwind_cpp_pr0
	-Wl,--undefined=__aeabi_unwind_cpp_pr1
	# linked whole although nothing of the module calls them: the SFMT generator and the NVS read
	-Wl,--undefined=sceSfmt19937GenRand32
	-Wl,--undefined=vshSblSsGetNvsData
	# SceMtpClient exports this constructor by NID only
	-Wl,--defsym=_ZN17MtpStatusObserverC1Ev=SceMtpClient_514EA2F6
	# TEMPORARY: keep MtpClientManager linked until its callers (status manager,
	# content handler base) are written; remove each line once a caller exists
	-Wl,--undefined=_ZN16MtpClientManager8FinalizeEv
	-Wl,--undefined=_ZN16MtpClientManagerD1Ev
	-Wl,--undefined=_ZN16MtpClientManager12DeleteObjectEi
	-Wl,--undefined=_ZN16MtpClientManager20CheckSameObjectExistEyPi
	-Wl,--undefined=_ZN16MtpClientManager12ExportObjectEyii
	-Wl,--undefined=_ZN16MtpClientManager12ImportObjectEiPKciPyS1_
	-Wl,--undefined=_ZN16MtpClientManager17PauseExportObjectEv
	-Wl,--undefined=_ZN16MtpClientManager18ResumeExportObjectEv
	-Wl,--undefined=_ZN16MtpClientManager18ResumeImportObjectEiyyPKcPy
	-Wl,--undefined=_ZN16MtpClientManager25BeginGetSpecifiedMetadataEiPKvj
	-Wl,--undefined=_ZN16MtpClientManager23BeginGetTotalObjectSizeEPKvj
	-Wl,--undefined=_ZN16MtpClientManager15BeginReadObjectEiyy
	-Wl,--undefined=_ZN16MtpClientManager23BeginGetObjectThumbnailEii
	-Wl,--undefined=_ZN16MtpClientManager22BeginGetObjectMetadataEiiii
	-Wl,--undefined=_ZN16MtpClientManager23EndGetSpecifiedMetadataEv
	-Wl,--undefined=_ZN16MtpClientManager21EndGetTotalObjectSizeEPiPv
	-Wl,--undefined=_ZN16MtpClientManager13EndReadObjectEv
	-Wl,--undefined=_ZN16MtpClientManager21EndGetObjectThumbnailEv
	-Wl,--undefined=_ZN16MtpClientManager20EndGetObjectMetadataEv
	-Wl,--undefined=_ZN16MtpClientManager8RecvDataEPvjPjPy
	-Wl,--undefined=_ZN16MtpClientManager18SetDataPhaseResultEi
	-Wl,--undefined=_ZN16MtpClientManager13GetObjectDataEyPv
	-Wl,--undefined=_ZN16MtpClientManager16FindObjectByPathEPKcPv
	-Wl,--undefined=_ZN16MtpClientManager13AddObjectDataEPKvPv
	-Wl,--undefined=_ZN16MtpClientManager16UpdateObjectDataEyPKv
	-Wl,--undefined=_ZN16MtpClientManager18GetContextProgressEPv
	-Wl,--undefined=_ZN16MtpClientManager14CheckHostResetEPi
	-Wl,--undefined=_ZN16MtpClientManager14GetHostVersionEP20MtpClientHostVersion
	-Wl,--undefined=_ZN16MtpClientManager14StartInterfaceEv
	-Wl,--undefined=_ZN16MtpClientManager13StopInterfaceEv
	-Wl,--undefined=_ZN16MtpClientManager8HandoverEPKv
	-Wl,--undefined=_ZN16MtpClientManager11GetDeviceIdEPv
	-Wl,--undefined=_ZN16MtpClientManager14MarlinActivateEiPiS0_
	-Wl,--undefined=_ZN16MtpClientManager16MarlinDeactivateEiPiS0_
	-Wl,--undefined=_ZN16MtpClientManager17MarlinLicenseMoveEPKciiPi
	-Wl,--undefined=_ZN16MtpClientManager17MarlinLicenseCopyEPKciiPi
	-Wl,--undefined=_ZN16MtpClientManager18MarlinLicenseCheckEPKciiPi
	-Wl,--undefined=_ZN16MtpClientManager19MarlinSharedInfoAcqEPKciPi
	-Wl,--undefined=_ZN16MtpClientManager12SearchObjectEiPKciPiS2_
	-Wl,--undefined=_ZN16MtpClientManager13RequestCancelEv
	-Wl,--undefined=_ZN16MtpClientManager16BeginLargeBufferEv
	-Wl,--undefined=_ZN16MtpClientManager14EndLargeBufferEv
	-Wl,--undefined=_ZN16MtpClientManager17BgCopyRequestTaskEPK16MtpBgCopyTaskReqPN3paf12basic_stringIcNS3_11char_traitsIcEENS3_9allocatorIcEEEE
	-Wl,--undefined=_ZN16MtpClientManager13BgCopyEndTaskEv
	-Wl,--undefined=_ZN16MtpClientManager15BgCopyWriteDataEPKvji
	-Wl,--undefined=_ZN16MtpClientManager14BgCopyReadDataEPvijiPj
	-Wl,--undefined=_ZN16MtpClientManager16BgCopyNotifyTaskEiPK16MtpBgCopyTaskReq
	-Wl,--undefined=_ZN16MtpClientManager17BgCopyGetTaskInfoEP17MtpBgCopyTaskInfo
	# TEMPORARY: keep the content database linked until its caller (the export path of the
	# content handler base, 0x81008818/0x81008B82) is written; remove once it exists
	-Wl,--undefined=_ZN17HostAvchContentDbC1EPN6dbutil10ConnectionERKN3paf12basic_stringIcNS3_11char_traitsIcEENS3_9allocatorIcEEEE
	-Wl,--undefined=_ZN17HostAvchContentDbD1Ev
	-Wl,--undefined=_ZN17HostAvchContentDb11getMetadataEyPK23HostAvchMetadataRequestP20HostAvchPropertyList
	# TEMPORARY: keep the metagen session's flag setters and the invalid-value warning linked
	# until their callers (the video and media handlers' receive and finish steps, the status
	# manager's state checks) are written
	-Wl,--undefined=_ZN14MetagenSession16setReceivingItemEb
	-Wl,--undefined=_ZN14MetagenSession16setFinishingCopyEb
	-Wl,--undefined=_Z20avchWarnInvalidValuev
)
