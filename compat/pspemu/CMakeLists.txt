# vs0:app/NPXS10028/eboot.bin (ScePspemu): Vita-side PSP & PocketStation emulator
# Built by Sony with GCC 4.8.3 (Thumb-2 + NEON).
include("${PSP2_SRC}/sys/internal/kernel/src/post_ss_mgr/zlib/zlib.cmake")
psp2_zlib_sce(pspemu_zlib)
include("${PSP2_SRC}/toolchains/libgcc/lib1funcs.cmake")

set(pspemu_ces "${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src")
set(pspemu_ces_SOURCES
	${pspemu_ces}/ces_context.c
	${pspemu_ces}/UCS/UTF8.c
	${pspemu_ces}/MBCS/ces_mbcs_context.c
	${pspemu_ces}/MBCS/ces_mbcs_callback.c
	${pspemu_ces}/MBCS/MbcsCtx_Ucs.c
	${pspemu_ces}/MBCS/MbcsStr_ToUTF8.c
	${pspemu_ces}/MBCS/Mbcs_ToUTF8.c
	${pspemu_ces}/MBCS/Mbcs_ToUCS4.c
	${pspemu_ces}/MBCS/Mbcs_FromUCS4.c
	${pspemu_ces}/MBCS/Mbcs_FromUTF32.c
	${pspemu_ces}/SBCS/ces_sbcs_profile.c
	${pspemu_ces}/SBCS/Sbc_UCS.c
	${pspemu_ces}/SBCS/ISO_646/ASCII.c
	${pspemu_ces}/JIS/JisProfile_SJis1997_CP932.c
	${pspemu_ces}/JIS/SJis_ToUCS.c
	${pspemu_ces}/JIS/SJis_FromUCS.c
	${pspemu_ces}/JIS/ShiftJIS.c
	${pspemu_ces}/JIS/JisMenKuTen.c
	${pspemu_ces}/JIS/Jis_FromUCS.c
	${pspemu_ces}/JIS/JIS_X_0201_Katakana.c
	${pspemu_ces}/JIS/jis1990_Ext_FromUcs.c
	${pspemu_ces}/JIS/jis1990_Ext_row85_94.c
	${pspemu_ces}/JIS/jis2004_FromUcs.c
	${pspemu_ces}/JIS/jis2004_UcsCJKExB.c
	${pspemu_ces}/JIS/jis2004_row01_08.c
	${pspemu_ces}/JIS/jis2004_row13.c
	${pspemu_ces}/JIS/jis2004_row16_84.c
)

psp2_module(vs0_app_NPXS10028_eboot KIND user COMPILER gcc48 SOURCES
	crt0.c
	lzrc.c
	main.c
	remotefs.c
	remote_msfs.c
	remote_flashfs.c
	remote_audioout.c
	remote_audioin.c
	remote_me.c
	remote_me_avcdec.c
	remote_me_jpegdec.c
	me_edram.c
	remote_dmacplus.c
	remote_sas2.c
	remote_net.c
	remote_usb.c
	remote_peripheral.c
	remote_osk.c
	menu_dlg.c
	sas2_core.c
	compat_list.c
	settings.c
	pocs_dlg.c
	pocs_periph.c
	pocs_cpu.c
	remote_pocs.c
	pocs_gxm.c
	pocs_hw_regs.c
	pocs_rtc_audio.c
	pocs_assets.S
	pops_spu.c
	pops_host.c
	pops_png_enc.c
	sfo_parser.c
	vmc_manager.c
	vmp_crypto.c
	me_wrapper_api.c
	remote_usbpspcm.c
	scejpeg_decmain.c
	scejpeg_csc.c
	zlib_glue.c
	scejpeg_work.c
	remote_low_priority.c
	iocache.c
	osk_filter.c
	net_config.c
	net_wlan.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/mp4rec_png.c
	${pspemu_ces_SOURCES}
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${pspemu_zlib_INCLUDE}/deflate.c
	${pspemu_zlib_INCLUDE}/trees.c
	${pspemu_zlib_INCLUDE}/zutil.c
	${PSP2_SRC}/sys/sdk/target/src/md5/libmd5.c
	${PSP2_SRC}/sys/sdk/target/src/md5/md5.S
	${PSP2_SRC}/sys/sdk/target/src/deflt/crc.S
	${PSP2_SRC}/sys/sdk/target/src/deflt/vadler.S
	${PSP2_SRC}/sys/sdk/target/src/deflt/zlibhdr.c
	${PSP2_SRC}/sys/sdk/target/src/deflt/deflate.S
	${PSP2_SRC}/sys/sdk/target/src/deflt/deflate2.S
	${PSP2_SRC}/sys/sdk/target/src/deflt/deflate_common.c
	update_mgr_stub.c
	${PSP2_SRC}/sys/sdk/target/src/sha256/libsha256.c
	${PSP2_SRC}/sys/sdk/target/src/sha256/sha256.S
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/aes.S
	${PSP2_SRC}/toolchains/libgcc/udiv_weak.S
	${PSP2_SRC}/toolchains/libgcc/idiv_weak.S
	${PSP2_SRC}/toolchains/libgcc/uldivmod.S
	${PSP2_SRC}/toolchains/libgcc/uldivmod64.c
	${PSP2_SRC}/toolchains/libgcc/udiv64.c
)

if(TARGET vs0_app_NPXS10028_eboot)
	gcc48_use_lib1funcs(vs0_app_NPXS10028_eboot)
	target_include_directories(vs0_app_NPXS10028_eboot PRIVATE
		"${CMAKE_CURRENT_SOURCE_DIR}"
		"${PSP2_SRC}/vsh/app/shell/src/netctl"
		"${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec"
		"${pspemu_ces}"
		"${pspemu_ces}/UCS"
		"${pspemu_ces}/MBCS"
		"${pspemu_ces}/SBCS"
		"${pspemu_ces}/DBCS"
		"${pspemu_ces}/JIS"
		"${PSP2_SRC}/sys/sdk/target/src/deflt"
		"${PSP2_SRC}/toolchains/libgcc/target"
		${pspemu_zlib_INCLUDE})
	target_link_options(vs0_app_NPXS10028_eboot PRIVATE
		-Wl,--gc-sections
		-Wl,-u,sceNetWlanGetChannelConfig
		-Wl,-u,sceNetWlanSetChannelConfig
		-Wl,-u,sceNetWlanConnect
		-Wl,-u,sceNetWlanDisconnect
		-Wl,-u,sceNetWlanGetRssi
		-Wl,-u,sceNetWlanAdhocScanAndJoin
		-Wl,-u,sceNetWlanSetManagementIe
		-Wl,-u,sceNetWlanSetWakeNetwork
		-Wl,-u,sceNetWlanClearWakeNetwork
		-Wl,-u,sceNetWlanGetWakePeers
		-Wl,-u,sceNetWlanSetTransmitRate
		-Wl,-u,sceNetWlanWriteSettings
		-Wl,-u,sceNetWlanReadSettings
		-Wl,-u,sceNetWlanSetWakeScan
		-Wl,-u,sceNetWlanGetWakeStatus
		-Wl,-u,sceNetWlanGetCardInfo
		-Wl,-u,sceNetWlanSetSecurityPreference
		-Wl,-u,sceNetWlanGetSecurityPreference
		-Wl,-u,sceNetWlanSetGpioOutput
		-Wl,-u,sceNetWlanGetGpioInput
		-Wl,-u,sceNetWlanSetEnergyDetectionOffset
		-Wl,-u,sceNetWlanDisableEnergyDetection)
endif()

set_source_files_properties(
	main.c
	remotefs.c
	remote_msfs.c
	remote_flashfs.c
	remote_audioout.c
	remote_audioin.c
	remote_me.c
	remote_me_avcdec.c
	remote_me_jpegdec.c
	me_edram.c
	remote_dmacplus.c
	remote_sas2.c
	remote_net.c
	remote_usb.c
	remote_peripheral.c
	remote_osk.c
	menu_dlg.c
	sas2_core.c
	compat_list.c
	settings.c
	pocs_dlg.c
	pocs_periph.c
	pocs_cpu.c
	remote_pocs.c
	pocs_gxm.c
	pocs_hw_regs.c
	pocs_rtc_audio.c
	pops_spu.c
	pops_host.c
	pops_png_enc.c
	sfo_parser.c
	vmc_manager.c
	vmp_crypto.c
	me_wrapper_api.c
	remote_usbpspcm.c
	scejpeg_decmain.c
	scejpeg_csc.c
	zlib_glue.c
	scejpeg_work.c
	remote_low_priority.c
	iocache.c
	osk_filter.c
	PROPERTIES COMPILE_OPTIONS "-fno-toplevel-reorder;-fno-section-anchors;-fno-partial-inlining")

set_source_files_properties(
	${pspemu_ces_SOURCES}
	PROPERTIES COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections;-Wno-error=implicit-function-declaration")

set_source_files_properties(
	${pspemu_ces}/UCS/UTF8.c
	PROPERTIES COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections;-finline-functions;-Wno-error=implicit-function-declaration")

set_source_files_properties(
	crt0.c
	lzrc.c
	net_config.c
	${PSP2_SRC}/sys/internal/usermode/src/libSceMp4Rec/mp4rec_png.c
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/sdk/target/src/sha256/libsha256.c
	${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c
	PROPERTIES COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder")
# libSceAes as Sony built it: GCC -O3 with loop prefetching and no memcpy loop distribution.
set_property(SOURCE ${PSP2_SRC}/sys/internal/usermode/src/libaes/libaes.c APPEND PROPERTY COMPILE_OPTIONS
	-O3 -fprefetch-loop-arrays -fno-tree-loop-distribute-patterns)

set_source_files_properties(
	net_wlan.c
	${PSP2_SRC}/sys/sdk/target/src/md5/libmd5.c
	update_mgr_stub.c
	PROPERTIES COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections")

set_source_files_properties(
	${pspemu_zlib_INCLUDE}/deflate.c
	${pspemu_zlib_INCLUDE}/trees.c
	PROPERTIES COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections")

set_source_files_properties(
	${pspemu_zlib_INCLUDE}/zutil.c
	PROPERTIES
	COMPILE_DEFINITIONS "MY_ZCALLOC"
	COMPILE_OPTIONS "-fno-stack-protector;-ffunction-sections")

set_source_files_properties(
	${PSP2_SRC}/toolchains/libgcc/uldivmod64.c
	${PSP2_SRC}/toolchains/libgcc/udiv64.c
	PROPERTIES
	COMPILE_DEFINITIONS "IN_LIBGCC2"
	COMPILE_OPTIONS "-fno-stack-protector;-fbuilding-libgcc"
	INCLUDE_DIRECTORIES "${PSP2_SRC}/toolchains/libgcc;${PSP2_SRC}/toolchains/libgcc/target;${PSP2_SRC}/contrib/gcc-4.8-2014.05/gcc;${PSP2_SRC}/contrib/gcc-4.8-2014.05/gcc/ginclude;${PSP2_SRC}/contrib/gcc-4.8-2014.05/libgcc;${PSP2_SRC}/contrib/gcc-4.8-2014.05/include")

set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/deflt/zlibhdr.c
	${PSP2_SRC}/sys/sdk/target/src/deflt/deflate_common.c
	PROPERTIES COMPILE_OPTIONS "-Os;-fno-stack-protector;-foptimize-sibling-calls;-fdelete-null-pointer-checks;-fsection-anchors;-fshrink-wrap;-funwind-tables;-ffunction-sections;-fdata-sections")

set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/deflt/deflate.S
	${PSP2_SRC}/sys/sdk/target/src/deflt/deflate2.S
	PROPERTIES COMPILE_DEFINITIONS DEFLATE_MEMCPY=sceClibMemcpy_safe)
