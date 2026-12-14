enable_language(CXX)
# SceSafeMode (os0:ue/safemode.self), built by Sony with SNC 3.57, statically linking
# current 3.65 PAF, common_gui_dialog, msg_dialog_util, bXCe, system_update, console_info,
# format_partition, fat_format, fsutil, updater_core, sha1, mtpr2, libmtp (safe mode),
# libsas, libpvf, libSceFt2 (FreeType 2.4.9), libces, deflt, libgcc, libsnc, and SDK stubs.
set(PAF "${PSP2_SRC}/vsh/paf")

# PAF's heap: dlmalloc 2.8.4 + Sony's 3.65 SCE patch
set(sm_dlmalloc_source "${CMAKE_CURRENT_BINARY_DIR}/dlmalloc.c")
configure_file("${PSP2_SRC}/contrib/dlmalloc-2.8.4/malloc.c" "${sm_dlmalloc_source}" COPYONLY)
execute_process(COMMAND patch -s "${sm_dlmalloc_source}"
	"${PAF}/src/misc/allocator/dlmalloc/dlmalloc_sce.patch"
	RESULT_VARIABLE sm_patch_result ERROR_VARIABLE sm_patch_error)
if(NOT sm_patch_result EQUAL 0)
	message(FATAL_ERROR "safemode dlmalloc patch failed: ${sm_patch_error}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
	"${PSP2_SRC}/contrib/dlmalloc-2.8.4/malloc.c"
	"${PAF}/src/misc/allocator/dlmalloc/dlmalloc_sce.patch")

# PanelRenderer: strip dead AddSolid3x3Panel/AddBubble member-fn-ptr .rodata roots so GNU ld
# mirrors Sony psp2ld's per-entry .rodata GC and drops unused DrawPanel/DrawBubble helpers.
set(sm_panel_renderer_source "${CMAKE_CURRENT_BINARY_DIR}/panel_renderer.cpp")
configure_file("${PAF}/src/graphics/drawobj/panel_renderer.cpp" "${sm_panel_renderer_source}" COPYONLY)
execute_process(COMMAND patch -s -p1 -d "${CMAKE_CURRENT_BINARY_DIR}" -i "${CMAKE_CURRENT_SOURCE_DIR}/panel_renderer_safemode.patch"
	RESULT_VARIABLE sm_pr_patch_result ERROR_VARIABLE sm_pr_patch_error)
if(NOT sm_pr_patch_result EQUAL 0)
	message(FATAL_ERROR "safemode panel_renderer patch failed: ${sm_pr_patch_error}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
	"${PAF}/src/graphics/drawobj/panel_renderer.cpp"
	"${CMAKE_CURRENT_SOURCE_DIR}/panel_renderer_safemode.patch")
set_source_files_properties("${sm_panel_renderer_source}" PROPERTIES
	INCLUDE_DIRECTORIES "${PAF}/src/graphics/drawobj")

# VisualParam: strip dead VisualParam + <graphics/color.h> static color initializer
# while retaining live VersatileParamManager (matches Sony's os0:ue/safemode.self).
set(sm_visualparam_source "${CMAKE_CURRENT_BINARY_DIR}/visualparam.cpp")
configure_file("${PAF}/src/versatileparam/visualparam.cpp" "${sm_visualparam_source}" COPYONLY)
execute_process(COMMAND patch -s -p1 -d "${CMAKE_CURRENT_BINARY_DIR}" -i "${CMAKE_CURRENT_SOURCE_DIR}/visualparam_safemode.patch"
	RESULT_VARIABLE sm_vp_patch_result ERROR_VARIABLE sm_vp_patch_error)
if(NOT sm_vp_patch_result EQUAL 0)
	message(FATAL_ERROR "safemode visualparam patch failed: ${sm_vp_patch_error}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
	"${PAF}/src/versatileparam/visualparam.cpp"
	"${CMAKE_CURRENT_SOURCE_DIR}/visualparam_safemode.patch")

# GlobalHeap: SafeMode's static PAF emits GlobalHeapConstruct (0x811ddd1c) called by GlobalHeapInitialize.
set(sm_global_heap_source "${CMAKE_CURRENT_BINARY_DIR}/global_heap.c")
configure_file("${PAF}/src/std/stdc/global_heap.c" "${sm_global_heap_source}" COPYONLY)
execute_process(COMMAND patch -s -p1 -d "${CMAKE_CURRENT_BINARY_DIR}" -i "${CMAKE_CURRENT_SOURCE_DIR}/global_heap_safemode.patch"
	RESULT_VARIABLE sm_gh_patch_result ERROR_VARIABLE sm_gh_patch_error)
if(NOT sm_gh_patch_result EQUAL 0)
	message(FATAL_ERROR "safemode global_heap patch failed: ${sm_gh_patch_error}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
	"${PAF}/src/std/stdc/global_heap.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/global_heap_safemode.patch")
set_source_files_properties("${sm_global_heap_source}" PROPERTIES
	INCLUDE_DIRECTORIES "${PAF}/src/std/stdc")

# SafeMode build-dir overrides (keeps all SafeMode-specific deltas strictly inside vsh/app/safemode/)
set(sm_inc_override "${CMAKE_CURRENT_BINARY_DIR}/include_override")
file(MAKE_DIRECTORY "${sm_inc_override}/system_update")

# UpdateListProcessor: SafeMode overrides startDocument/endDocument/skippedText/fatalError out-of-line
set(sm_uplist_dir "${CMAKE_CURRENT_BINARY_DIR}/uplist_sm")
file(MAKE_DIRECTORY "${sm_uplist_dir}")
configure_file("${PSP2_SRC}/vsh/app/common/src/system_update/system_update_updatelistprocessor.h"
	"${sm_uplist_dir}/system_update_updatelistprocessor.h" COPYONLY)
configure_file("${PSP2_SRC}/vsh/app/common/src/system_update/system_update_updatelistprocessor.cpp"
	"${sm_uplist_dir}/system_update_updatelistprocessor.cpp" COPYONLY)
execute_process(COMMAND patch -s -p1 -d "${sm_uplist_dir}" -i "${CMAKE_CURRENT_SOURCE_DIR}/updatelistprocessor_safemode.patch"
	RESULT_VARIABLE sm_uplist_res ERROR_VARIABLE sm_uplist_err)
if(NOT sm_uplist_res EQUAL 0)
	message(FATAL_ERROR "safemode updatelistprocessor patch failed: ${sm_uplist_err}")
endif()
configure_file("${sm_uplist_dir}/system_update_updatelistprocessor.h"
	"${sm_inc_override}/system_update/system_update_updatelistprocessor.h" COPYONLY)
set(sm_uplist_source "${sm_uplist_dir}/system_update_updatelistprocessor.cpp")
set_source_files_properties("${sm_uplist_source}" PROPERTIES
	INCLUDE_DIRECTORIES "${sm_uplist_dir};${PSP2_SRC}/vsh/app/common/src/system_update")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
	"${PSP2_SRC}/vsh/app/common/src/system_update/system_update_updatelistprocessor.h"
	"${PSP2_SRC}/vsh/app/common/src/system_update/system_update_updatelistprocessor.cpp"
	"${CMAKE_CURRENT_SOURCE_DIR}/updatelistprocessor_safemode.patch")

# PAF inline overrides: match 5 helpers Sony inlined (and vector<int16_t> in w_text)
set(sm_paf_inline_dir "${CMAKE_CURRENT_BINARY_DIR}/paf_inline_sm")
file(MAKE_DIRECTORY "${sm_paf_inline_dir}")
configure_file("${PAF}/src/widget/w_text.cpp" "${sm_paf_inline_dir}/w_text.cpp" COPYONLY)
configure_file("${PAF}/src/widget/w_box.cpp" "${sm_paf_inline_dir}/w_box.cpp" COPYONLY)
configure_file("${PAF}/src/misc/timer/timer.cpp" "${sm_paf_inline_dir}/timer.cpp" COPYONLY)
configure_file("${PAF}/src/widget/w_progress_bar.cpp" "${sm_paf_inline_dir}/w_progress_bar.cpp" COPYONLY)
configure_file("${PAF}/src/common/encoded_string.cpp" "${sm_paf_inline_dir}/encoded_string.cpp" COPYONLY)
execute_process(COMMAND patch -s -p1 -d "${sm_paf_inline_dir}" -i "${CMAKE_CURRENT_SOURCE_DIR}/paf_inline_safemode.patch"
	RESULT_VARIABLE sm_paf_in_res ERROR_VARIABLE sm_paf_in_err)
if(NOT sm_paf_in_res EQUAL 0)
	message(FATAL_ERROR "safemode paf_inline patch failed: ${sm_paf_in_err}")
endif()
set(sm_w_text_source "${sm_paf_inline_dir}/w_text.cpp")
set(sm_w_box_source "${sm_paf_inline_dir}/w_box.cpp")
set(sm_timer_source "${sm_paf_inline_dir}/timer.cpp")
set(sm_w_progress_bar_source "${sm_paf_inline_dir}/w_progress_bar.cpp")
set(sm_encoded_string_source "${sm_paf_inline_dir}/encoded_string.cpp")
set_source_files_properties("${sm_w_text_source}" "${sm_w_box_source}" "${sm_w_progress_bar_source}" PROPERTIES
	INCLUDE_DIRECTORIES "${PAF}/src/widget")
set_source_files_properties("${sm_timer_source}" PROPERTIES INCLUDE_DIRECTORIES "${PAF}/src/misc/timer")
set_source_files_properties("${sm_encoded_string_source}" PROPERTIES INCLUDE_DIRECTORIES "${PAF}/src/common")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
	"${PAF}/src/widget/w_text.cpp" "${PAF}/src/widget/w_box.cpp" "${PAF}/src/misc/timer/timer.cpp"
	"${PAF}/src/widget/w_progress_bar.cpp" "${PAF}/src/common/encoded_string.cpp"
	"${CMAKE_CURRENT_SOURCE_DIR}/paf_inline_safemode.patch")

# libmtp inline override: Sony inlines MtpTaskInfo::GetContext()
set(sm_mtp_inline_dir "${CMAKE_CURRENT_BINARY_DIR}/mtp_inline_sm")
file(MAKE_DIRECTORY "${sm_mtp_inline_dir}")
configure_file("${PSP2_SRC}/vsh/app/common/src/mtp/libmtp/mtp_queue.h" "${sm_mtp_inline_dir}/mtp_queue.h" COPYONLY)
configure_file("${PSP2_SRC}/vsh/app/common/src/mtp/libmtp/mtp_queue.cpp" "${sm_mtp_inline_dir}/mtp_queue.cpp" COPYONLY)
configure_file("${PSP2_SRC}/vsh/app/common/src/mtp/libmtp/mtp_task.cpp" "${sm_mtp_inline_dir}/mtp_task.cpp" COPYONLY)
execute_process(COMMAND patch -s -p1 -d "${sm_mtp_inline_dir}" -i "${CMAKE_CURRENT_SOURCE_DIR}/mtp_inline_safemode.patch"
	RESULT_VARIABLE sm_mtp_in_res ERROR_VARIABLE sm_mtp_in_err)
if(NOT sm_mtp_in_res EQUAL 0)
	message(FATAL_ERROR "safemode mtp_inline patch failed: ${sm_mtp_in_err}")
endif()
configure_file("${sm_mtp_inline_dir}/mtp_queue.h" "${sm_inc_override}/mtp_queue.h" COPYONLY)
set(sm_mtp_queue_source "${sm_mtp_inline_dir}/mtp_queue.cpp")
set(sm_mtp_task_source "${sm_mtp_inline_dir}/mtp_task.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
	"${PSP2_SRC}/vsh/app/common/src/mtp/libmtp/mtp_queue.h"
	"${PSP2_SRC}/vsh/app/common/src/mtp/libmtp/mtp_queue.cpp"
	"${PSP2_SRC}/vsh/app/common/src/mtp/libmtp/mtp_task.cpp"
	"${CMAKE_CURRENT_SOURCE_DIR}/mtp_inline_safemode.patch")

# updater_core 3.65 SafeMode extra methods (CheckDeviceNonDevelop, checkPreinstallDataPatch, cached segments, writeDirectFile)
set(sm_updater_patch_dir "${CMAKE_CURRENT_BINARY_DIR}/updater_core_sm")
file(MAKE_DIRECTORY "${sm_updater_patch_dir}")
foreach(f update_utility.h update_utility.cpp updater_core.cpp pup_controller.h pup_controller.cpp spkg_group_diff.h spkg_group_diff.cpp)
	configure_file("${PSP2_SRC}/sys/internal/usermode/src/updater_core/${f}" "${sm_updater_patch_dir}/${f}" COPYONLY)
endforeach()
execute_process(COMMAND patch -s -p1 -d "${sm_updater_patch_dir}" -i "${CMAKE_CURRENT_SOURCE_DIR}/updater_core_safemode.patch"
	RESULT_VARIABLE sm_upd_res ERROR_VARIABLE sm_upd_err)
if(NOT sm_upd_res EQUAL 0)
	message(FATAL_ERROR "safemode updater_core patch failed: ${sm_upd_err}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
	"${CMAKE_CURRENT_SOURCE_DIR}/updater_core_safemode.patch")

# libpvf static archive extra functions retained by Sony's linker in SafeMode
set(sm_pvf_patch_dir "${CMAKE_CURRENT_BINARY_DIR}/libpvf_sm")
file(MAKE_DIRECTORY "${sm_pvf_patch_dir}")
foreach(f libpvf.c pvf_gsub.c pvf_rasterizer.c)
	configure_file("${PSP2_SRC}/sys/internal/usermode/src/libpvf/${f}" "${sm_pvf_patch_dir}/${f}" COPYONLY)
endforeach()
execute_process(COMMAND patch -s -p1 -d "${sm_pvf_patch_dir}" -i "${CMAKE_CURRENT_SOURCE_DIR}/libpvf_safemode.patch"
	RESULT_VARIABLE sm_pvf_res ERROR_VARIABLE sm_pvf_err)
if(NOT sm_pvf_res EQUAL 0)
	message(FATAL_ERROR "safemode libpvf patch failed: ${sm_pvf_err}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
	"${CMAKE_CURRENT_SOURCE_DIR}/libpvf_safemode.patch")

# FreeType 2.4.9 + Sony's 3.65 SCE patches (same as libSceFt2.suprx)
set(FT2 "${PSP2_SRC}/contrib/freetype-2.4.9")
set(FT2_DIR "${PSP2_SRC}/sys/internal/usermode/src/libSceFt2")
set(FT2_SCE "${CMAKE_CURRENT_BINARY_DIR}/freetype-sce")
file(MD5 "${FT2_DIR}/freetype-sce.patch" ft2_patch_md5)
file(MD5 "${FT2_DIR}/freetype-inline.patch" ft2_inline_md5)
file(MD5 "${CMAKE_CURRENT_SOURCE_DIR}/ft2_inline_safemode.patch" ft2_sm_md5)
string(MD5 ft2_patch_md5 "${ft2_patch_md5} ${ft2_inline_md5} ${ft2_sm_md5} ${FT2}")
set(ft2_stamp "")
if(EXISTS "${FT2_SCE}/.patched")
	file(READ "${FT2_SCE}/.patched" ft2_stamp)
endif()
if(NOT ft2_stamp STREQUAL ft2_patch_md5)
	file(REMOVE_RECURSE "${FT2_SCE}")
	foreach(f src/base/ftsystem.c src/base/ftinit.c include/freetype/internal/ftobjs.h src/autofit src/psaux src/truetype)
		get_filename_component(d ${f} DIRECTORY)
		file(COPY "${FT2}/${f}" DESTINATION "${FT2_SCE}/${d}")
	endforeach()
	foreach(patch freetype-sce.patch freetype-inline.patch)
		execute_process(COMMAND patch -s -p1 -d "${FT2_SCE}" -i "${FT2_DIR}/${patch}"
			RESULT_VARIABLE ft2_patch_result ERROR_VARIABLE ft2_patch_error)
		if(NOT ft2_patch_result EQUAL 0)
			message(FATAL_ERROR "safemode FreeType patch ${patch} failed: ${ft2_patch_error}")
		endif()
	endforeach()
	execute_process(COMMAND patch -s -p1 -d "${FT2_SCE}" -i "${CMAKE_CURRENT_SOURCE_DIR}/ft2_inline_safemode.patch"
		RESULT_VARIABLE ft2_sm_res ERROR_VARIABLE ft2_sm_err)
	if(NOT ft2_sm_res EQUAL 0)
		message(FATAL_ERROR "safemode FreeType inline patch failed: ${ft2_sm_err}")
	endif()
	file(WRITE "${FT2_SCE}/.patched" "${ft2_patch_md5}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
	"${FT2_DIR}/freetype-sce.patch"
	"${FT2_DIR}/freetype-inline.patch"
	"${CMAKE_CURRENT_SOURCE_DIR}/ft2_inline_safemode.patch")

set(MODULE_COMPILE_OPTIONS $<$<COMPILE_LANGUAGE:C,CXX>:-Xautoinlinesize=8>)

# Third-party image & compression libraries statically linked into 3.65 PAF
include("${PAF}/src/misc/zlib/zlib.cmake")
psp2_paf_zlib(sm_zlib)
include("${PAF}/src/misc/image/libjpeg/libjpeg.cmake")
psp2_libjpeg_sce(sm_jpeg)
include("${PAF}/src/misc/image/libpng/libpng.cmake")
psp2_libpng_sce(sm_png)
include("${PAF}/src/misc/image/giflib/giflib.cmake")
psp2_giflib_sce(sm_gif)
include("${PAF}/src/misc/image/libtiff/libtiff.cmake")
psp2_libtiff_sce(sm_tiff)
include("${PAF}/src/misc/image/squish/squish.cmake")
psp2_paf_squish(sm_squish)

# libces (Sony's character encoding library)
set(sm_ces "${PSP2_SRC}/sys/internal/usermode/src/ces/libces/src")
set(sm_ces_SOURCES
	${sm_ces}/UCS/ces_ucs_context.c
	${sm_ces}/UCS/Str_UTF16_UTF8.c
	${sm_ces}/UCS/Str_UTF8_Copy.c
	${sm_ces}/UCS/Str_UTF8_UTF16.c
	${sm_ces}/UCS/UTF16_UTF8.c
	${sm_ces}/UCS/UTF16BE_UTF8.c
	${sm_ces}/UCS/UTF8.c
	${sm_ces}/MBCS/MbcsCtx_Ucs.c
	${sm_ces}/JIS/JisProfile_SJis1997_CP932.c
	${sm_ces}/JIS/SJis_FromUCS.c
	${sm_ces}/JIS/SJis_FromUTF16.c
	${sm_ces}/JIS/SJis_ToUCS.c
	${sm_ces}/MBCS/ces_mbcs_context.c
	${sm_ces}/MBCS/Mbcs_FromUTF32.c
	${sm_ces}/MBCS/MbcsStr_FromUTF16.c
	${sm_ces}/MBCS/MbcsStr_ToUTF16.c
	${sm_ces}/GB/ces_gb_profile.c
	${sm_ces}/GB/GB_FromUTF16.c
	${sm_ces}/GB/GBProfile_GB18030_2000.c
	${sm_ces}/ces_context.c
	${sm_ces}/UCS/ces_ucs_callback.c
	${sm_ces}/UCS/UTF16.c
	${sm_ces}/UCS/UTF16BE.c
	${sm_ces}/UCS/UTF16LE.c
	${sm_ces}/SBCS/Sbc_UCS.c
	${sm_ces}/SBCS/ISO_646/ASCII.c
	${sm_ces}/JIS/jis1990_Ext_FromUcs.c
	${sm_ces}/JIS/jis1990_Ext_row85_94.c
	${sm_ces}/JIS/jis2004_row01_08.c
	${sm_ces}/JIS/jis2004_row13.c
	${sm_ces}/JIS/jis2004_row16_84.c
	${sm_ces}/JIS/jis2004_UcsCJKExB.c
	${sm_ces}/JIS/Jis_FromUCS.c
	${sm_ces}/JIS/JIS_X_0201_Katakana.c
	${sm_ces}/JIS/JisMenKuTen.c
	${sm_ces}/JIS/ShiftJIS.c
	${sm_ces}/MBCS/ces_mbcs_callback.c
	${sm_ces}/MBCS/Mbcs_FromUCS4.c
	${sm_ces}/MBCS/Mbcs_ToUTF16.c
	${sm_ces}/GB/gb18030_FromUcs.c
	${sm_ces}/GB/gb2byte1_Ucs.c
	${sm_ces}/GB/gb2byte2_Ucs.c
	${sm_ces}/GB/gb2byte3_Ucs.c
	${sm_ces}/GB/gb2byte4_Ucs.c
	${sm_ces}/GB/gb2byte5_Ucs.c
	${sm_ces}/GB/gb4byte_UcsBMP.c
	${sm_ces}/GB/GB_FromUCS.c
	${sm_ces}/GB/GB_ToUCS.c
	${sm_ces}/GB/gbc_FromUcsPrivate.c
	${sm_ces}/GB/gbk_FromUcs.c
	${sm_ces}/SBCS/ces_sbcs_profile.c
	${sm_ces}/JIS/jis2004_FromUcs.c
	${sm_ces}/MBCS/Mbcs_ToUCS4.c
	${sm_ces}/DBCS/DBCS.c
	${sm_ces}/GB/GB.c
	${sm_ces}/GB/gb2byte1_FromUcs.c
	${sm_ces}/GB/gb2byte2_FromUcs.c
	${sm_ces}/GB/gb2byte5_FromUcs.c
)
set_source_files_properties(${sm_ces_SOURCES} PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=40)

# libsas (GCC 4.8, hard-float, SSP)
set(sm_sas "${PSP2_SRC}/sys/internal/usermode/src/libsas")
set(sm_sas_SOURCES
	${sm_sas}/as/as.c
	${sm_sas}/as/as_buss.c
	${sm_sas}/as/as_core.c
	${sm_sas}/as/as_rack.c
	${sm_sas}/as/as_util.c
	${sm_sas}/as/as_math.c
	${sm_sas}/as/as_task.c
	${sm_sas}/as/as_master.c
	${sm_sas}/as/as_mixer.c
	${sm_sas}/as/as_reverb.c
	${sm_sas}/as/as_synth.c
	${sm_sas}/as/as_synth_voice.c
	${sm_sas}/sas.c
	${sm_sas}/sas_internal.c
)
set_source_files_properties(${sm_sas_SOURCES} PROPERTIES
	COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;SCE_SAS_STATIC_RUNTIME"
	COMPILE_OPTIONS "-O3;-fdelete-null-pointer-checks;-mfloat-abi=hard;-fsigned-char")

# GCC libgcc runtime helpers + SSP bridge
set(sm_libgcc "${PSP2_SRC}/toolchains/libgcc")
set(sm_libgcc_SOURCES
	${sm_libgcc}/addsubsf3.S
	${sm_libgcc}/addsubdf3.S
	${sm_libgcc}/ldivmod.S
	${sm_libgcc}/uldivmod.S
	${sm_libgcc}/idiv_weak.S
	${sm_libgcc}/udiv_weak.S
	${sm_libgcc}/idiv_ft2.S
	${sm_libgcc}/udiv_ft2.S
	${sm_libgcc}/dvmd_tls.S
	${sm_libgcc}/div64_gnu.c
	${sm_libgcc}/udiv64_gnu.c
	${sm_libgcc}/d2lz.c
	${sm_libgcc}/d2ulz.c
	${sm_libgcc}/bpabi_gnu.c
	${CMAKE_CURRENT_SOURCE_DIR}/safemode_ssp.S
)
set_source_files_properties(
	${sm_libgcc}/div64_gnu.c ${sm_libgcc}/udiv64_gnu.c
	${sm_libgcc}/d2lz.c ${sm_libgcc}/d2ulz.c ${sm_libgcc}/bpabi_gnu.c PROPERTIES
	COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;IN_LIBGCC2"
	COMPILE_OPTIONS "-fno-stack-protector;-fbuilding-libgcc"
	INCLUDE_DIRECTORIES "${sm_libgcc};${sm_libgcc}/target;${PSP2_SRC}/contrib/gcc-4.8-2014.05/gcc;${PSP2_SRC}/contrib/gcc-4.8-2014.05/gcc/ginclude;${PSP2_SRC}/contrib/gcc-4.8-2014.05/libgcc;${PSP2_SRC}/contrib/gcc-4.8-2014.05/include")

# libpvf (3.65 GCC 4.8 hard-float with SSP)
set(sm_pvf "${PSP2_SRC}/sys/internal/usermode/src/libpvf")
set(sm_pvf_SOURCES
	${sm_pvf_patch_dir}/libpvf.c
	${sm_pvf_patch_dir}/pvf_gsub.c
	${sm_pvf_patch_dir}/pvf_rasterizer.c
)
set_source_files_properties(${sm_pvf_patch_dir}/libpvf.c ${sm_pvf_patch_dir}/pvf_gsub.c PROPERTIES
	COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48"
	COMPILE_OPTIONS "-O3;-fno-ipa-cp-clone;-mfloat-abi=hard"
	INCLUDE_DIRECTORIES "${sm_pvf};${FT2}/include")
set_source_files_properties(${sm_pvf_patch_dir}/pvf_rasterizer.c PROPERTIES
	COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48"
	COMPILE_OPTIONS "-O3;-fno-ipa-cp-clone;-fno-tree-switch-conversion;-mfloat-abi=hard"
	INCLUDE_DIRECTORIES "${sm_pvf};${FT2}/include")

# libSceFt2 (FreeType 2.4.9, GCC 4.8)
set(sm_ft2_SOURCES
	${FT2}/src/base/ftbase.c
	${FT2}/src/base/ftbitmap.c
	${FT2}/src/base/ftglyph.c
	${FT2_SCE}/src/base/ftinit.c
	${FT2}/src/base/ftdebug.c
	${FT2_SCE}/src/autofit/autofit.c
	${FT2_SCE}/src/truetype/truetype.c
	${FT2}/src/type1/type1.c
	${FT2}/src/cff/cff.c
	${FT2}/src/otvalid/otvalid.c
	${FT2}/src/base/ftotval.c
	${FT2_SCE}/src/base/ftsystem.c
	${FT2_SCE}/src/psaux/psaux.c
	${FT2}/src/psnames/psnames.c
	${FT2}/src/pshinter/pshinter.c
	${FT2}/src/raster/raster.c
	${FT2}/src/sfnt/sfnt.c
	${FT2}/src/smooth/smooth.c
)
set_source_files_properties(${sm_ft2_SOURCES} PROPERTIES
	COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;FT2_BUILD_LIBRARY;PAF_STATIC_BUILD"
	COMPILE_OPTIONS "-O3;-fstack-protector;-fhosted;-fbuiltin;-fdelete-null-pointer-checks;-ffunction-sections;-fdata-sections;-fsigned-char"
	INCLUDE_DIRECTORIES "${FT2_DIR}/include;${FT2_SCE}/include;${FT2}/include;${FT2}/src;${FT2}/src/base")
# Sony keeps all 193 functions of ftbase.c (including static destroy_size and ft_validator_run)
set_source_files_properties(${FT2}/src/base/ftbase.c PROPERTIES
	COMPILE_OPTIONS "-O3;-fstack-protector;-fhosted;-fbuiltin;-fdelete-null-pointer-checks;-fdata-sections;-fsigned-char")
set_source_files_properties(${FT2_DIR}/libc.c PROPERTIES
	COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;FT2_BUILD_LIBRARY;PAF_STATIC_BUILD;__stack_chk_fail=ft2_unused_stack_chk_fail"
	COMPILE_OPTIONS "-O3;-fstack-protector;-ffreestanding;-fno-builtin;-ffunction-sections;-fdata-sections;-fsigned-char")
set_source_files_properties(${FT2_DIR}/setjmp.S PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)

# bXCe (static XML library)
set(sm_bxce "${PSP2_SRC}/vsh/app/common/src/bXCe")
set(sm_bxce_SOURCES
	${sm_bxce}/attribute_list.cpp
	${sm_bxce}/document.cpp
	${sm_bxce}/allocator.cpp
	${sm_bxce}/name_table.cpp
	${sm_bxce}/node_list.cpp
	${sm_bxce}/tokenizer.cpp
	${sm_bxce}/parser.cpp
	${sm_bxce}/serializer.cpp
	${sm_bxce}/clib.cpp
	${sm_bxce}/dom_document.cpp
	${sm_bxce}/dom_document_builder.cpp
	${sm_bxce}/dom_document_builder_impl.cpp
	${sm_bxce}/dom_document_impl.cpp
	${sm_bxce}/dom_node_list.cpp
	${sm_bxce}/dom_node_list_impl.cpp
	${sm_bxce}/mem_allocator.cpp
	${sm_bxce}/result.cpp
	${sm_bxce}/attr.cpp
	${sm_bxce}/attr_impl.cpp
	${sm_bxce}/attr_list.cpp
	${sm_bxce}/attr_list_impl.cpp
	${sm_bxce}/sax_parser.cpp
	${sm_bxce}/sax_parser_impl.cpp
	${sm_bxce}/attribute.cpp
	${sm_bxce}/stack.cpp
)

# updater_core
set(sm_updater "${PSP2_SRC}/sys/internal/usermode/src/updater_core")
set(sm_updater_SOURCES
	${sm_updater_patch_dir}/updater_core.cpp
	${sm_updater}/parallel_copy_file.cpp
	${sm_updater}/parallel_operation_base.cpp
	${sm_updater}/partition_manager.cpp
	${sm_updater}/producer_consumer_channel.cpp
	${sm_updater_patch_dir}/pup_controller.cpp
	${sm_updater}/segment_analysis.cpp
	${sm_updater}/spkg_group_manager.cpp
	${sm_updater_patch_dir}/update_utility.cpp
	${sm_updater}/updater_array.cpp
	${sm_updater}/spkg_group.cpp
	${sm_updater_patch_dir}/spkg_group_diff.cpp
	${sm_updater}/spkg_group_full.cpp
	${sm_updater}/tar_archive.cpp
	${sm_updater}/memory_fat_fs.cpp
)

# mtpr2 + SafeMode static libmtp (USB-only)
set(sm_mtpr2 "${PSP2_SRC}/vsh/app/common/src/mtp/mtpr2")
set(sm_libmtp "${PSP2_SRC}/vsh/app/common/src/mtp/libmtp")
set(sm_mtpr2_SOURCES
	${sm_mtpr2}/mtpr2.cc
	${sm_mtpr2}/CCondvar.cc
	${sm_mtpr2}/Daemon.cc
	${sm_mtpr2}/FileBuf.cc
	${sm_mtpr2}/FileHandleTable.cc
	${sm_mtpr2}/MtpResponderHostFs.cc
	safemode_mtp_proto2.cpp
	${sm_mtpr2}/RingBuf.cc
	mtp/safemode_mtp_safe.cpp
	${sm_libmtp}/mtp_cmd.cpp
	mtp/safemode_mtp_context.cpp
	${sm_libmtp}/mtp_context_manager.cpp
	mtp/safemode_mtp_core.cpp
	mtp/safemode_mtp_dev.c
	${sm_libmtp}/mtp_driver.c
	${sm_libmtp}/mtp_http.cpp
	mtp/safemode_mtp_init.cpp
	${sm_libmtp}/mtp_prop.c
	${sm_mtp_queue_source}
	mtp/safemode_mtp_spec.c
	${sm_mtp_task_source}
	${sm_libmtp}/mtp_usb_monitor.c
	${sm_libmtp}/mtp_util.cpp
	${sm_libmtp}/mtp_xfer.c
	${sm_libmtp}/mtp_xml_allocator.cpp
	${sm_libmtp}/mtp_callback.c
	${sm_libmtp}/mtp_capability.cpp
	${sm_libmtp}/mtp_file.c
	${sm_libmtp}/mtp_host.c
)

set(sm_auth_reset "${PSP2_SRC}/vsh/app/shell/src/auth_reset_plugin")

psp2_module(os0_ue_safemode KIND user COMPILER snc SOURCES
	# SafeMode application & embedded assets
	format_memory_card_view.cpp
	rebuild_database_view.cpp
	safemode_app.cpp
	surveillance_view.cpp
	system_update_view.cpp
	vita_initialize_view.cpp
	safemode_paf_runtime.c
	system_update_wordprocessor.cpp
	embedded_resources.S
	${PSP2_SRC}/sys/sdk/target/src/crt0/crt0_main.c
	${PSP2_SRC}/sys/sdk/target/src/crt0/crt0_start.S

	# common_gui_dialog + msg_dialog_util (only the TUs Sony's static link pulls in)
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/layouts.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/common_gui_dialog.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/dialog.cpp
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog/msg_dialog_util.cpp

	# bXCe
	${sm_bxce_SOURCES}

	# system_update + console_info + format_partition
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_file.cpp
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_registry.cpp
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_version.cpp
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_updatelistparser.cpp
	${sm_uplist_source}
	${PSP2_SRC}/vsh/app/common/src/system_update/system_update_mtphttpfile.cpp
	${PSP2_SRC}/vsh/app/common/src/console_info/console_info.cpp
	${PSP2_SRC}/vsh/app/common/src/console_info/console_info_file.cpp
	${PSP2_SRC}/vsh/app/common/src/format_util/format_partition.c

	# Current 3.65 static PAF
	${PAF}/src/avout/sound.cpp
	${PAF}/src/avout/wave.c
	${PAF}/src/misc/buffer/buffer.cpp
	${PAF}/src/misc/file/bufferedfile.cpp
	${PAF}/src/misc/file/localfile.cpp
	${PAF}/src/misc/file/localfile_platform.cpp
	${PAF}/src/misc/file/memfile.cpp
	${PAF}/src/misc/file/openurl.cpp
	${PAF}/src/http/http.cpp
	${PAF}/src/misc/image/image/image.cpp
	${PAF}/src/misc/image/image/image_filter.cpp
	${PAF}/src/misc/image/image/image_array.cpp
	${PAF}/src/misc/image/image/image_attribute.cpp
	${PAF}/src/misc/image/image/image_blend.cpp
	${PAF}/src/misc/image/image/image_blur.cpp
	${PAF}/src/misc/image/image/image_bmp.cpp
	${PAF}/src/misc/image/image/image_convert.cpp
	${PAF}/src/misc/image/image/image_copy.cpp
	${PAF}/src/misc/image/image/image_copywithedge.cpp
	${PAF}/src/misc/image/image/image_create.cpp
	${PAF}/src/misc/image/image/image_crop.cpp
	${PAF}/src/misc/image/image/image_dds.cpp
	${PAF}/src/misc/image/image/image_fade.cpp
	${PAF}/src/misc/image/image/image_codec.cpp
	${PAF}/src/misc/image/image/image_flip.cpp
	${PAF}/src/misc/image/image/image_gif.cpp
	${PAF}/src/misc/image/image/image_gim.cpp
	${PAF}/src/misc/image/image/image_jpg.cpp
	${PAF}/src/misc/image/image/image_operation.cpp
	${PAF}/src/misc/image/image/image_paste.cpp
	${PAF}/src/misc/image/image/image_png.cpp
	${PAF}/src/misc/image/image/image_resize.cpp
	${PAF}/src/misc/image/image/image_rotate.cpp
	${PAF}/src/misc/image/image/image_roundcorner.cpp
	${PAF}/src/misc/image/image/image_sharpen.cpp
	${PAF}/src/misc/image/image/image_source.cpp
	${PAF}/src/misc/image/image/image_tif.cpp
	${PAF}/src/misc/image/image/image_transparentize.cpp
	${PAF}/src/misc/image/image/image_gxt.cpp
	${sm_jpeg_SOURCES}
	${PAF}/src/misc/image/libjpeg/jdatasrc_paf.cpp
	${PAF}/src/misc/image/libjpeg/jmem_paf.cpp
	${sm_png_SOURCES}
	${PAF}/src/ime/ime.cpp
	${sm_png_NEON}
	${sm_zlib_SOURCES}
	${sm_ces_SOURCES}
	${sm_zlib_CHECKSUM}
	${sm_zlib_INFFAST}
	${sm_squish_SOURCES}
	${sm_tiff_CODECS}
	${PAF}/src/misc/inputdevice/hidkeyboard/hidkeyboard.cpp
	${PAF}/src/misc/inputdevice/inputdevice.cpp
	${PAF}/src/misc/file/httpfile.cpp
	${PAF}/src/misc/file/httpfile_reader.cpp
	${PAF}/src/misc/file/httpfile_range_reader.cpp
	${PAF}/src/misc/file/error.c
	${PAF}/src/misc/compress/compress.cpp
	${PAF}/src/misc/datetime/datetime.cpp
	${PAF}/src/misc/file/dir.cpp
	${PAF}/src/misc/datetime/rtc.cpp
	${PAF}/src/thread/callqueue.cpp
	${PAF}/src/thread/cond.cpp
	${PAF}/src/thread/mutex.cpp
	${PAF}/src/thread/priority.cpp
	${PAF}/src/thread/rmutex.cpp
	${PAF}/src/thread/rwlock.cpp
	${PAF}/src/thread/semaphore.cpp
	${PAF}/src/thread/sleep.cpp
	${PAF}/src/thread/synccall.cpp
	${PAF}/src/thread/thread.cpp
	${PAF}/src/thread/thread_id_cache.cpp
	${PAF}/src/toplevel/framework.cpp
	${PAF}/src/common/call_list.c
	${PAF}/src/common/main_thread_call_list.c
	${PAF}/src/common/main_thread_call.c
	${PAF}/src/common/char_encoding.cpp
	${PAF}/src/common/string_util.cpp
	${PAF}/src/common/transition.cpp
	${PAF}/src/misc/inputdevice/hidrm/hidrm.cpp
	${PAF}/src/debug_gui/keyboard.cpp
	${PAF}/src/debug_gui/mouse.cpp
	${PAF}/src/graphics/gpu_clock.cpp
	${PAF}/src/misc/url/uri.c
	${PAF}/src/toplevel/template_cache.cpp
	${PAF}/src/graphics/camera_target.cpp
	${PAF}/src/common/resource_hooks.c
	${PAF}/src/common/frame_count.c
	${PAF}/src/common/halt_assert.c
	${PAF}/src/common/error_callback.cpp
	${PAF}/src/common/sequence.c
	${PAF}/src/common/job_call_queue.cpp
	${PAF}/src/common/job_slots.cpp
	${PAF}/src/common/path.cpp
	${PAF}/src/common/property_list.cpp
	${PAF}/src/common/ref_obj.cpp
	${PAF}/src/common/shared_string.cpp
	${PAF}/src/common/shared_ptr.c
	${PAF}/src/job/job.cpp
	${PAF}/src/math/ngp/matrix.cpp
	${PAF}/src/math/ngp/quaternion.cpp
	${PAF}/src/math/ngp/rect.cpp
	${PAF}/src/math/ngp/math.cpp
	${PAF}/src/misc/cache/cache_job_runner.cpp
	${sm_gif_SOURCES}
	${sm_tiff_SOURCES}
	${sm_squish_API}
	${PAF}/src/misc/cache/cache_base.cpp
	${PAF}/src/misc/cache/cache_image.cpp
	${PAF}/src/misc/cache/cache_manager.cpp
	${PAF}/src/misc/cache/cache_manager_impl.cpp
	${sm_encoded_string_source}
	${PAF}/src/misc/inputdevice/gesturelistener.cpp
	${PAF}/src/misc/inputdevice/motionsensor/motionsensor.cpp
	${PAF}/src/misc/inputdevice/pad/pad.cpp
	${PAF}/src/misc/inputdevice/touchscreen/touchscreen.cpp
	${PAF}/src/misc/inputdevice/btrm/btrm.cpp
	${PAF}/src/misc/module/module.cpp
	${PAF}/src/misc/module/module_impl.cpp
	${PAF}/src/system/system_param.cpp
	${PAF}/src/system/capability.cpp
	${PAF}/src/system/model.cpp
	${sm_timer_source}
	${PAF}/src/misc/timer/timerlistener.cpp
	${PAF}/src/misc/timer/timerlistenerlist.cpp
	${PAF}/src/misc/timer/timerqueue.cpp
	${PAF}/src/misc/timer/get_time.cpp
	${PAF}/src/misc/url/url.cpp
	${PAF}/src/misc/autotest_tty.cpp
	${PAF}/src/std/stdc/math.c
	${PAF}/src/std/stdc++/basic_string.cpp
	${PAF}/src/common/view.cpp
	${PAF}/src/toplevel/plugin.cpp
	${PAF}/src/versatileparam/idparam.cpp
	${PAF}/src/versatileparam/resourceparam.cpp
	${PAF}/src/versatileparam/versatileparam.cpp
	${sm_visualparam_source}
	${PAF}/src/resource/cxml/cxml.c
	${PAF}/src/resource/cxml/document.c
	${PAF}/src/resource/cxml/attribute.c
	${PAF}/src/resource/cxml/util.c
	${PAF}/src/resource/cxml/file.c
	${PAF}/src/resource/resource/resource_obj.cpp
	${PAF}/src/resource/resource/resource_obj_table.cpp
	${PAF}/src/graphics/arl/gxm/gxm_texture_gen.cpp
	${PAF}/src/graphics/arl/gxm/gxm_texture_load.cpp
	${PAF}/src/graphics/arl/gxm/gxm_arl_frontend.cpp
	${PAF}/src/graphics/arl/gxm/gxm_clear.cpp
	${PAF}/src/graphics/arl/gxm/gxm_shader.cpp
	${PAF}/src/graphics/arl/gxm/gxm_framebuffer_copy.cpp
	${PAF}/src/graphics/arl/gxm/gxm_scene_stack.cpp
	${PAF}/src/graphics/arl/gxm/gxm_surface.cpp
	${PAF}/src/graphics/arl/gxm/gxm_texture.cpp
	${PAF}/src/graphics/arl/gxm/gxm_vertex_array.cpp
	${PAF}/src/graphics/arl/gxm/gxm_vertex_array_spec.cpp
	${PAF}/src/graphics/drawobj/draw_obj.cpp
	${PAF}/src/graphics/drawobj/page_turn_obj.cpp
	${PAF}/src/graphics/drawobj/panel_obj.cpp
	${PAF}/src/graphics/drawobj/plane_obj.cpp
	${PAF}/src/graphics/drawobj/text_obj.cpp
	${PAF}/src/graphics/graphmem/graphmem.cpp
	${PAF}/src/graphics/gutil.cpp
	${PAF}/src/graphics/surface/surface.cpp
	${PAF}/src/graphics/surface/surface_base.cpp
	${PAF}/src/graphics/surface/surface_pool.cpp
	${PAF}/src/graphics/surface/surface_pool_allocator.cpp
	${PAF}/src/graphics/surface/surface_display.cpp
	${PAF}/src/graphics/surface/surface_texture.cpp
	${PAF}/src/graphics/surface/surface_screen.cpp
	${PAF}/src/graphics/text/attributed_string.cpp
	${PAF}/src/graphics/text/text_init.cpp
	${PAF}/src/graphics/text/text_graphics.cpp
	${PAF}/src/graphics/text/text_layout.cpp
	${PAF}/src/graphics/text/text_queue.cpp
	${PAF}/src/graphics/text/text_style.cpp
	${PAF}/src/graphics/text/text_surface.cpp
	${PAF}/src/graphics/text/text_surface_cache.cpp
	${PAF}/src/graphics/text/text_thread.cpp
	${PAF}/src/graphics/text/text_util.cpp
	${PAF}/src/graphics/drawobj/param.cpp
	${PAF}/src/graphics/camera.cpp
	${PAF}/src/graphics/renderer.cpp
	${PAF}/src/graphics/drawobj/fft_wave.cpp
	${PAF}/src/graphics/drawobj/fft_wave_surface.cpp
	${PAF}/src/graphics/drawobj/wave_renderer.cpp
	${sm_panel_renderer_source}
	${PAF}/src/graphics/drawobj/page_turn_renderer.cpp
	${PAF}/src/graphics/drawobj/env_auto.cpp
	${PAF}/src/graphics/drawobj/probe_background.cpp
	${PAF}/src/graphics/drawobj/env_probe.cpp
	${PAF}/src/graphics/drawobj/effect_unused.cpp
	${PAF}/src/graphics/drawobj/effect_globals.cpp
	${PAF}/src/graphics/drawobj/gate_blur.cpp
	${PAF}/src/graphics/drawobj/wave_switch.cpp
	${PAF}/src/graphics/drawobj/panel_obj_list.cpp
	${PAF}/src/graphics/drawobj/custom_trail.cpp
	${PAF}/src/graphics/drawobj/screen_copy.cpp
	${PAF}/src/graphics/drawobj/drawobj_factory.cpp
	${PAF}/src/widget/w_appicon_base.cpp
	${PAF}/src/widget/w_appicon_simple.cpp
	${sm_w_box_source}
	${PAF}/src/widget/w_busyindicator.cpp
	${PAF}/src/widget/w_button.cpp
	${PAF}/src/widget/w_button_base.cpp
	${PAF}/src/widget/w_camera.cpp
	${PAF}/src/widget/w_canvas.cpp
	${PAF}/src/widget/w_state_button_base.cpp
	${PAF}/src/widget/w_supplier.cpp
	${sm_w_text_source}
	${PAF}/src/widget/w_text_box.cpp
	${PAF}/src/widget/wutil.cpp
	${PAF}/src/widget/w_check_box.cpp
	${PAF}/src/widget/w_composite_button.cpp
	${PAF}/src/widget/w_composite_drawer.cpp
	${PAF}/src/widget/w_corner_button.cpp
	${PAF}/src/widget/w_dialog.cpp
	${PAF}/src/widget/w_directbar.cpp
	${PAF}/src/widget/w_file_list.cpp
	${PAF}/src/widget/w_group.cpp
	${PAF}/src/widget/w_image_button.cpp
	${PAF}/src/widget/w_image_slidebar.cpp
	${PAF}/src/widget/w_item_spin.cpp
	${PAF}/src/widget/w_list_item.cpp
	${PAF}/src/widget/w_list_view.cpp
	${PAF}/src/widget/w_num_spin.cpp
	${PAF}/src/widget/w_pageturn.cpp
	${PAF}/src/widget/w_pageturn_base.cpp
	${PAF}/src/widget/w_plane.cpp
	${PAF}/src/widget/w_plane_button.cpp
	${sm_w_progress_bar_source}
	${PAF}/src/widget/w_progress_bar_touch.cpp
	${PAF}/src/widget/w_radio_box.cpp
	${PAF}/src/widget/w_radio_button.cpp
	${PAF}/src/widget/w_rich_text.cpp
	${PAF}/src/widget/w_scene.cpp
	${PAF}/src/widget/w_scroll_view.cpp
	${PAF}/src/widget/w_scroll_view_base.cpp
	${PAF}/src/widget/w_scrollbar.cpp
	${PAF}/src/widget/w_scrollbar2d.cpp
	${PAF}/src/widget/w_scrollbar_touch.cpp
	${PAF}/src/widget/w_slidebar.cpp
	${PAF}/src/widget/w_sliding_drawer.cpp
	${PAF}/src/widget/w_speech_balloon.cpp
	${PAF}/src/widget/w_spin_base.cpp
	${PAF}/src/graphics/arl/gxm/gxm_default_textures.cpp
	${PAF}/src/graphics/arl/gxm/gxm_framebuffer_object.cpp
	${PAF}/src/graphics/drawobj/fft.cpp
	${PAF}/src/graphics/drawobj/default_shader.cpp
	${PAF}/src/graphics/surface/texture_format.cpp
	${PAF}/src/graphics/text/font_rasterizer_image.cpp
	${PAF}/src/graphics/text/font_rasterizer.cpp
	${PAF}/src/graphics/text/font_rasterizer_pvf.cpp
	${PAF}/src/graphics/text/glyph_metrics.cpp
	${PAF}/src/graphics/text/fontcache.c
	${PAF}/src/graphics/drawobj/blur.cpp
	${PAF}/src/graphics/drawobj/cube_map.cpp
	${PAF}/src/graphics/drawobj/depth_of_field.cpp
	${PAF}/src/graphics/drawobj/texture_ops.cpp
	${PAF}/src/graphics/drawobj/skydome.cpp
	${PAF}/src/graphics/drawobj/focus_shader.cpp
	${PAF}/src/widget/canvas_painter.cpp
	${PAF}/src/widget/text_box_edit_menu.cpp
	${PAF}/src/widget/text_auto_scroll.cpp
	${PAF}/src/widget/text_box_ime_listener.cpp
	${PAF}/src/widget/gesture_drag_ratio.cpp
	${PAF}/src/widget/gesture_drag_ratio_touch.cpp
	${PAF}/src/widget/gesture_drag.cpp
	${PAF}/src/graphics/state.c
	${PAF}/src/widget/core/environment.cpp
	${PAF}/src/widget/core/widget.cpp
	${PAF}/src/widget/core/widget_gesture_listener.cpp
	${PAF}/src/widget/core/animlistener.cpp
	${PAF}/src/widget/core/event.cpp
	${PAF}/src/widget/core/uiinputlistener.cpp
	${PAF}/src/widget/core/widget_gesture.cpp
	${PAF}/src/widget/core/focusinfo.cpp
	${PAF}/src/widget/core/focuser.cpp
	${PAF}/src/widget/core/resolution.cpp
	${PAF}/src/widget/core/handler.cpp
	${PAF}/src/widget/core/screen.cpp
	${PAF}/src/widget/core/layouter.cpp
	${PAF}/src/widget/state.c
	${PAF}/src/misc/hash/sha1.c
	${PAF}/src/std/stdc/static_runtime.c
	${PAF}/src/std/stdc++/new.c
	${PAF}/src/std/stdc++/atexit.c
	${PAF}/src/std/stdc++/guard.c
	${PAF}/src/std/stdc++/paf_crt_mgr.c
	${PAF}/src/std/stdc/ctype.c
	${PAF}/src/std/stdc/stdlib.c
	${PAF}/src/std/stdc/sort.c
	${PAF}/src/std/stdc/setjmp_abi.S
	${PAF}/src/std/stdc/fill.c
	${PAF}/src/std/stdc/stdio.c
	${sm_global_heap_source}
	${PAF}/src/misc/allocator/heap_allocator.cpp
	${PAF}/src/misc/allocator/range_allocator.cpp
	${PAF}/src/misc/allocator/pool_allocator.cpp
	${sm_dlmalloc_source}
	${PAF}/src/std/stdc/string.c
	${PAF}/src/std/stdc/memory.c
	safemode_memfill32.S
	${PAF}/src/std/stdc/printf.c
	${PAF}/src/std/stdc/format.c
	${PAF}/src/std/stdc/wprintf.c
	${PAF}/src/std/stdc/wformat.c
	${PAF}/cg/programs.S

	# updater_core + fat_format + fsutil
	${sm_updater_SOURCES}
	${PSP2_SRC}/sys/internal/kernel/src/appmgr/fat_format.c
	${PSP2_SRC}/sys/internal/usermode/src/fsutil/fs_util.c
	${PSP2_SRC}/sys/internal/usermode/src/fsutil/partition.c

	# sha1 + md5 + libsnc + mtpr2
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/sdk/target/src/md5/libmd5.c
	${PSP2_SRC}/sys/sdk/target/src/md5/md5.S
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64mod.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr1.c
	${sm_mtpr2_SOURCES}

	# libsas + deflt + libgcc + SDK stubs + libpvf + libSceFt2
	${sm_sas_SOURCES}
	${sm_libgcc_SOURCES}
	${PSP2_SRC}/sys/sdk/target/src/deflt/crc.S
	${PSP2_SRC}/sys/sdk/target/src/deflt/zlibhdr.c
	${PSP2_SRC}/sys/sdk/target/src/deflt/deflate.S
	${PSP2_SRC}/sys/sdk/target/src/deflt/deflate_common.c
	${PSP2_SRC}/sys/sdk/target/src/libSceSblSsUpdateMgr_stub/update_mgr_stub.c
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_stub.c
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_io_stub.c
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_nvs_stub.c
	safemode_vshbridge_stub.c
	${PSP2_SRC}/sys/sdk/target/src/libSceNpDrm_stub/npdrm_act_stub.c
	${sm_pvf_SOURCES}
	${FT2_DIR}/setjmp.S
	${FT2_DIR}/libc.c
	${sm_ft2_SOURCES}
)

# 3.65 PAF GPU programs compiled from Cg
include("${PAF}/cg/cg.cmake")
psp2_paf_cg(os0_ue_safemode "${PAF}/cg" programs.S)
include("${PSP2_SRC}/toolchains/libgcc/lib1funcs.cmake")
gcc48_use_lib1funcs(os0_ue_safemode)

target_compile_definitions(os0_ue_safemode PRIVATE
	PAF_STATIC_BUILD
	PAF_STATIC_STDIO_INIT
	PAF_LIBRARY_BUILD
	PSP2_STRIP_UNUSED
	UPDATE_MGR_STUB_ALL_CALLS
	VSH_IO_MOUNT_NO_PATH_SIZE
	CONSOLE_INFO_ENABLE_READ)

target_include_directories(os0_ue_safemode BEFORE PRIVATE
	"${sm_inc_override}"
	"${PAF}/include"
	"${PAF}"
	"${PAF}/src")
target_include_directories(os0_ue_safemode PRIVATE
	"${PSP2_SRC}/vsh/cdlg/src/msg_dialog"
	"${PSP2_SRC}/vsh/app/common/src"
	"${PSP2_SRC}/vsh/app/common/src/format_util"
	"${PSP2_SRC}/vsh/app/common/src/mtp/mtpr2"
	"${PSP2_SRC}/vsh/app/common/src/mtp/libmtp"
	"${PSP2_SRC}/sys/internal/kernel/src/appmgr"
	"${PSP2_SRC}/sys/internal/usermode/src"
	"${PSP2_SRC}/sys/internal/usermode/src/fsutil"
	"${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog"
	"${PSP2_SRC}/vsh/app/common/src/bXCe"
	"${PSP2_SRC}/sys/sdk/target/src/deflt"
	${sm_zlib_INCLUDE}
	${sm_jpeg_INCLUDE}
	${sm_png_INCLUDE}
	${sm_gif_INCLUDE}
	${sm_tiff_INCLUDE}
	${sm_squish_INCLUDE})

target_link_options(os0_ue_safemode PRIVATE
	-Wl,--gc-sections
	-Wl,--no-warn-mismatch
	-Wl,--defsym=module_start=_start
	-Wl,--defsym=sceProcessParam=__sce_process_param
	-Wl,--defsym=SceFt2_04DCBE87=FT_New_Memory
	-Wl,--defsym=sce_paf_private_exit=exit
	-Wl,--defsym=SceLibKernel_A7819967=sceKernelLockLwMutex
	-Wl,--defsym=SceLibKernel_499EA781=sceKernelUnlockLwMutex
	-Wl,--defsym=sceClibMemcpy=sceClibMemcpy_safe
	-Wl,--defsym=sceKernelCreateSema_16XX=sceKernelCreateSema
	# Keep rootless 0-caller functions retained by Sony's linker in safemode.elf
	-Wl,--undefined=CallListListenerInitialize
	-Wl,--undefined=FT_Activate_Size
	-Wl,--undefined=FT_Alloc
	-Wl,--undefined=FT_Angle_Diff
	-Wl,--undefined=FT_Atan2
	-Wl,--undefined=FT_Attach_File
	-Wl,--undefined=FT_Attach_Stream
	-Wl,--undefined=FT_Bitmap_Embolden
	-Wl,--undefined=FT_CMap_Done
	-Wl,--undefined=FT_CeilFix
	-Wl,--undefined=FT_Cos
	-Wl,--undefined=FT_Done_GlyphSlot
	-Wl,--undefined=FT_Done_Size
	-Wl,--undefined=FT_Face_GetCharVariantIndex
	-Wl,--undefined=FT_Face_GetCharVariantIsDefault
	-Wl,--undefined=FT_Face_GetCharsOfVariant
	-Wl,--undefined=FT_Face_GetVariantSelectors
	-Wl,--undefined=FT_Face_GetVariantsOfChar
	-Wl,--undefined=FT_FloorFix
	-Wl,--undefined=FT_Free
	-Wl,--undefined=FT_Get_Advances
	-Wl,--undefined=FT_Get_CMap_Format
	-Wl,--undefined=FT_Get_CMap_Language_ID
	-Wl,--undefined=FT_Get_Charmap_Index
	-Wl,--undefined=FT_Get_First_Char
	-Wl,--undefined=FT_Get_Name_Index
	-Wl,--undefined=FT_Get_Postscript_Name
	-Wl,--undefined=FT_Get_Renderer
	-Wl,--undefined=FT_Get_Sfnt_Name
	-Wl,--undefined=FT_Get_Sfnt_Name_Count
	-Wl,--undefined=FT_Get_Sfnt_Table
	-Wl,--undefined=FT_Get_SubGlyph_Info
	-Wl,--undefined=FT_Get_Track_Kerning
	-Wl,--undefined=FT_Get_TrueType_Engine_Type
	-Wl,--undefined=FT_GlyphSlot_Own_Bitmap
	-Wl,--undefined=FT_Glyph_Copy
	-Wl,--undefined=FT_Glyph_Get_CBox
	-Wl,--undefined=FT_Glyph_Transform
	-Wl,--undefined=FT_Library_Version
	-Wl,--undefined=FT_List_Add
	-Wl,--undefined=FT_List_Finalize
	-Wl,--undefined=FT_List_Find
	-Wl,--undefined=FT_List_Insert
	-Wl,--undefined=FT_List_Iterate
	-Wl,--undefined=FT_List_Remove
	-Wl,--undefined=FT_List_Up
	-Wl,--undefined=FT_Load_Char
	-Wl,--undefined=FT_Matrix_Multiply
	-Wl,--undefined=FT_Open_Face
	-Wl,--undefined=FT_Outline_Check
	-Wl,--undefined=FT_Outline_Done_Internal
	-Wl,--undefined=FT_Outline_Get_Bitmap
	-Wl,--undefined=FT_Outline_New_Internal
	-Wl,--undefined=FT_Outline_Reverse
	-Wl,--undefined=FT_QAlloc
	-Wl,--undefined=FT_QRealloc
	-Wl,--undefined=FT_Raccess_Get_DataOffsets
	-Wl,--undefined=FT_Raccess_Get_HeaderInfo
	-Wl,--undefined=FT_Raccess_Guess
	-Wl,--undefined=FT_Realloc
	-Wl,--undefined=FT_Reference_Face
	-Wl,--undefined=FT_Reference_Library
	-Wl,--undefined=FT_Remove_Module
	-Wl,--undefined=FT_Render_Glyph
	-Wl,--undefined=FT_Request_Size
	-Wl,--undefined=FT_Select_Size
	-Wl,--undefined=FT_Set_Debug_Hook
	-Wl,--undefined=FT_Set_Pixel_Sizes
	-Wl,--undefined=FT_Set_Renderer
	-Wl,--undefined=FT_Set_Transform
	-Wl,--undefined=FT_Sfnt_Table_Info
	-Wl,--undefined=FT_Sin
	-Wl,--undefined=FT_Sqrt32
	-Wl,--undefined=FT_Stream_Close
	-Wl,--undefined=FT_Stream_Free
	-Wl,--undefined=FT_Stream_GetULongLE
	-Wl,--undefined=FT_Stream_GetUOffset
	-Wl,--undefined=FT_Stream_GetUShortLE
	-Wl,--undefined=FT_Stream_New
	-Wl,--undefined=FT_Stream_ReadUOffset
	-Wl,--undefined=FT_Stream_ReadUShortLE
	-Wl,--undefined=FT_Stream_TryRead
	-Wl,--undefined=FT_Tan
	-Wl,--undefined=FT_Vector_From_Polar
	-Wl,--undefined=FT_Vector_Polarize
	-Wl,--undefined=FT_Vector_Unit
	-Wl,--undefined=TT_New_Context
	-Wl,--undefined=_ZN15CommonGuiDialog18GetDefaultPriorityEv
	-Wl,--undefined=_ZN3paf2ui22CornerButtonStyleParam4InitEv
	-Wl,--undefined=ft_glyphslot_free_bitmap
	-Wl,--undefined=ft_glyphslot_set_bitmap
	-Wl,--undefined=ft_highpow2
	-Wl,--undefined=ft_mem_dup
	-Wl,--undefined=ft_smooth_lcd_renderer_class
	-Wl,--undefined=ft_smooth_lcdv_renderer_class
	-Wl,--undefined=sceZlibIsValid
	-Wl,--undefined=strcpy
	-Wl,--undefined=strncpy
	# Keep addsubdf3.S, uldivmod.S, idiv_ft2.S, udiv_ft2.S entry points retained by Sony's linker
	-Wl,--undefined=__aeabi_dsub
	-Wl,--undefined=__aeabi_ui2d
	-Wl,--undefined=__aeabi_i2d
	-Wl,--undefined=__aeabi_f2d
	-Wl,--undefined=__aeabi_ul2d
	-Wl,--undefined=__aeabi_uldivmod
	-Wl,--undefined=__ft2_aeabi_idiv
	-Wl,--undefined=__ft2_aeabi_idivmod
	-Wl,--undefined=__ft2_aeabi_uidiv
	-Wl,--undefined=__ft2_aeabi_uidivmod
	# Keep rootless/archive functions retained by Sony's linker in SafeMode
	-Wl,--undefined=sce_paf_memfill32
	-Wl,--undefined=sceSha1BlockInit
	-Wl,--undefined=mtpCoreGetPendingOperation
	-Wl,--undefined=sceZlibGetCompressedData
	-Wl,--undefined=FT_OpenType_Free
	-Wl,--undefined=mtpStrgReset
	-Wl,--undefined=_stop
	-Wl,--undefined=sceMd5BlockInit
	-Wl,--undefined=sceMd5Digest
	-Wl,--undefined=af_glyph_hints_dump_edges
	-Wl,--undefined=af_glyph_hints_dump_points
	-Wl,--undefined=af_glyph_hints_dump_segments
	-Wl,--undefined=af_glyph_hints_get_num_segments
	-Wl,--undefined=af_glyph_hints_get_segment_offset
	-Wl,--undefined=_ZN3paf5graph12TextGraphicsC2EPNS_6thread6RMutexE
	-Wl,--undefined=_ZN3paf5graph12TextGraphicsD2Ev
	-Wl,--undefined=_ZN3paf2ui19DragGestureListenerC2EjjPv
	-Wl,--undefined=_ZN3paf2ui19DragGestureListenerD2Ev
	-Wl,--undefined=_ZN3paf2ui21ImageButtonStyleParam4InitEv
	-Wl,--undefined=_ZN3paf2ui14ScrollViewBase8SetFocusEPNS0_6Widget12SetFocusInfoE
	-Wl,--undefined=_ZN3paf3mapINS_12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEES6_NS_4lessIS6_EENS4_IS6_EEEixERKS6_
	-Wl,--undefined=_ZN3paf6common9SharedPtrINS_5graph14EffectRendererEE14DefaultDeleterEPS3_
	-Wl,--undefined=_ZN3paf5graph3arl13TextureSourceC1ERKNS_6common9SharedPtrINS1_13TextureObjectEEE
	-Wl,--undefined=_ZN3paf6vectorIPNS_5graph9ParamBaseENS_9allocatorIS3_EEE7reserveEj
	-Wl,--undefined=safemode_pvf_stack_chk_fail
	-Wl,--undefined=safemode_pvf_stack_chk_fail_tail
	-Wl,--undefined=safemode_ft2_stack_chk_fail
	-Wl,--undefined=safemode_ft2_stack_chk_fail_tail
	# Keep static archive PVF & FileList::TypeName functions retained by Sony's linker
	-Wl,--undefined=_ZN3paf2ui8FileList8TypeNameEv
	-Wl,--undefined=pvfSetDefaultCharSize
	-Wl,--undefined=pvfSetDefaultEmboldenRate
	-Wl,--undefined=pvfSetDefaultSkewValue
	-Wl,--undefined=pvfSetAutoHintMode
	-Wl,--undefined=pvfGetFontFace
	-Wl,--undefined=pvfGetCharMetricsDirect
	-Wl,--undefined=pvfGsubCompareGlyph
	-Wl,--undefined=pvfGsubCompareRange
	-Wl,--undefined=PvfGsubCheckTable
	-Wl,--undefined=PvfRasterizerSetAntiAlias
	-Wl,--undefined=PvfRasterizerSetForceAutohint
	# Keep libsas public API wrappers retained by Sony's linker
	-Wl,--undefined=sceSasCore
	-Wl,--undefined=sceSasCoreWithMix
	-Wl,--undefined=sceSasExit
	-Wl,--undefined=sceSasGetDryPeak
	-Wl,--undefined=sceSasGetEndState
	-Wl,--undefined=sceSasGetEnvelope
	-Wl,--undefined=sceSasGetGrain
	-Wl,--undefined=sceSasGetNeededMemorySize
	-Wl,--undefined=sceSasGetOutputmode
	-Wl,--undefined=sceSasGetPauseState
	-Wl,--undefined=sceSasGetPreMasterPeak
	-Wl,--undefined=sceSasGetWetPeak
	-Wl,--undefined=sceSasInit
	-Wl,--undefined=sceSasInitWithGrain
	-Wl,--undefined=sceSasSetADSR
	-Wl,--undefined=sceSasSetADSRmode
	-Wl,--undefined=sceSasSetDistortion
	-Wl,--undefined=sceSasSetEffect
	-Wl,--undefined=sceSasSetEffectParam
	-Wl,--undefined=sceSasSetEffectType
	-Wl,--undefined=sceSasSetEffectVolume
	-Wl,--undefined=sceSasSetGrain
	-Wl,--undefined=sceSasSetKeyOff
	-Wl,--undefined=sceSasSetKeyOn
	-Wl,--undefined=sceSasSetNoise
	-Wl,--undefined=sceSasSetOutputmode
	-Wl,--undefined=sceSasSetPause
	-Wl,--undefined=sceSasSetPitch
	-Wl,--undefined=sceSasSetSL
	-Wl,--undefined=sceSasSetSimpleADSR
	-Wl,--undefined=sceSasSetVoice
	-Wl,--undefined=sceSasSetVoicePCM
	-Wl,--undefined=sceSasSetVolume
	# Keep PAF widget TypeName() wrappers retained by Sony's linker
	-Wl,--undefined=_ZN3paf2ui13AppIconSimple8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui3Box8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui6Button8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui8CheckBox8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui15CompositeButton8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui15CompositeDrawer8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui12CornerButton8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui9DirectBar8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui5Group8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui11ImageButton8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui13ImageSlideBar8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui8ListItem8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui8ListView8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui7NumSpin8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui11PlaneButton8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui16ProgressBarTouch8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui8RichText8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui11ScrollBar2d8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui8SlideBar8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui13SlidingDrawer8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui13SpeechBalloon8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui8PageTurn8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui12PageTurnBase8TypeNameEv
	-Wl,--undefined=_ZN3paf2ui8Supplier8TypeNameEv
	-Wl,--undefined=_ZN3paf6common13property_list15PropertyElement8TypeNameEv
	# Keep Bucket-2 linked helpers where our caller inlined or simplified
	-Wl,--undefined=ScePafMisc_4B6BCFAF
	-Wl,--undefined=_ZN8safemode8MainView15isBootFlagClearEv
	-Wl,--undefined=ScePafMisc_069F8E86
	-Wl,--undefined=_ZN3paf3mapINS_12basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEEEPNS_5graph8ParamSetENS_4lessIS6_EENS4_IS9_EEED1Ev
	-Wl,--undefined=_ZN16SpkgGroupManager17GetSpackageHeaderEiP20SceUpdaterSpkgHeader
	-Wl,--undefined=_ZN3paf2ui16ScrollViewParentC1EPNS0_6WidgetEPNS2_11CreateParamE
	-Wl,--undefined=_ZN3paf4listIP15CommonGuiDialogNS_9allocatorIS2_EEE10push_frontERKS2_
	-Wl,--undefined=_ZN10MtpContextC1Ev
	-Wl,--undefined=_ZN13SpkgGroupDiff15extractManifestEi
	-Wl,--undefined=_ZN9SpkgGroupC1Ev
	-Wl,--undefined=_ZN21ParallelOperationBaseC1Ev)

if(NOT FW STREQUAL "3.650.011-CEX")
	target_sources(os0_ue_safemode PRIVATE ${PAF}/src/std/stdc/tty.cpp)
endif()

# crt0_main.c: SDK version matches each firmware (0x03650011 or 0x04000000)
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/crt0/crt0_main.c PROPERTIES
	COMPILE_DEFINITIONS "SCE_CRT0_SDK_VERSION=FW_SDK_VERSION")

# fat_format.c + partition.c (debug usermode formatter build, same as shell/dbrecovery)
set_source_files_properties(
	${PSP2_SRC}/sys/internal/kernel/src/appmgr/fat_format.c
	${PSP2_SRC}/sys/internal/usermode/src/fsutil/partition.c
	PROPERTIES
	COMPILE_DEFINITIONS "memset=sceClibMemset;memcpy=sceClibMemcpy_safe"
	COMPILE_OPTIONS "-UFW_DEBUG;-DFW_DEBUG=1;-DFAT_FORMAT_USER_KEEP_INLINE;-include;${sm_auth_reset}/auth_reset_fat_compat.h;-Xautoinlinesize=0;-Xrelaxalias=0")

# updater_core sources (autoinlinesize=24 matches psp2swu)
set_source_files_properties(${sm_updater_SOURCES} PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=24
	INCLUDE_DIRECTORIES "${sm_updater_patch_dir};${sm_updater}"
	COMPILE_DEFINITIONS "PSP2_STRIP_UNUSED;UPDATER_CORE_2014;UPDATER_CORE_VSH;sceClibMemcpy=sceClibMemcpy_safe;sceKernelExitThread=SceThreadmgrCoredumpTime_sceKernelExitThread;SceLibKernel_A7819967=sceKernelLockLwMutex;SceLibKernel_499EA781=sceKernelUnlockLwMutex")

# common_gui_dialog + msg_dialog_util (built by Sony with SNC default autoinlinesize=40)
set_source_files_properties(
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/layouts.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/common_gui_dialog.cpp
	${PSP2_SRC}/vsh/cdlg/src/common_gui_dialog/dialog.cpp
	${PSP2_SRC}/vsh/cdlg/src/msg_dialog/msg_dialog_util.cpp
	system_update_wordprocessor.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=40)

# SafeMode libmtp per-file flags (matches libmtp.suprx)
set_source_files_properties(${sm_mtpr2_SOURCES} PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=40
	INCLUDE_DIRECTORIES "${PSP2_SRC}/sys/sdk/target/src;${PSP2_SRC}/contrib/sqlite-3.7.6.3")
set_source_files_properties(${sm_mtp_queue_source}
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=0
	INCLUDE_DIRECTORIES "${sm_mtp_inline_dir};${sm_libmtp};${PSP2_SRC}/sys/sdk/target/src;${PSP2_SRC}/contrib/sqlite-3.7.6.3")
set_source_files_properties(${sm_mtp_task_source}
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=0;-include;${CMAKE_CURRENT_SOURCE_DIR}/mtp/safemode_mtp_compat.h"
	INCLUDE_DIRECTORIES "${sm_mtp_inline_dir};${sm_libmtp};${PSP2_SRC}/sys/sdk/target/src;${PSP2_SRC}/contrib/sqlite-3.7.6.3")
set_source_files_properties(${sm_libmtp}/mtp_xfer.c
	PROPERTIES COMPILE_OPTIONS "-Xautoinlinesize=40;-include;${CMAKE_CURRENT_SOURCE_DIR}/mtp/safemode_mtp_compat.h")
set_source_files_properties(${sm_libmtp}/mtp_driver.c PROPERTIES
	COMPILE_DEFINITIONS "MtpIfSendDataWithParam=sceMtpIfSendDataWithParam;MtpIfRecvDataWithParam=sceMtpIfRecvDataWithParam;MtpIfSendEvent=sceMtpIfSendEvent")

# deflt (GCC 4.8 + sceClibMemcpy_safe)
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/deflt/deflate.S
	PROPERTIES COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;DEFLATE_MEMCPY=sceClibMemcpy_safe")
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/deflt/zlibhdr.c
	${PSP2_SRC}/sys/sdk/target/src/deflt/deflate_common.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-Os;-funwind-tables;-ffunction-sections;-fdata-sections")
set_source_files_properties(
	${PAF}/src/std/stdc/setjmp_abi.S
	${CMAKE_CURRENT_SOURCE_DIR}/safemode_memfill32.S
	${PSP2_SRC}/sys/sdk/target/src/deflt/crc.S
	${PSP2_SRC}/sys/internal/kernel/src/sysmem/sha1_transform.S
	${PSP2_SRC}/sys/sdk/target/src/md5/md5.S
	${CMAKE_CURRENT_SOURCE_DIR}/safemode_ssp.S
	${sm_libgcc}/ldivmod.S
	${sm_libgcc}/uldivmod.S
	${sm_libgcc}/idiv_ft2.S
	${sm_libgcc}/udiv_ft2.S
	${sm_libgcc}/dvmd_tls.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)

# sha1 + md5 (GCC 4.8 without SSP)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/sha1/libsha1.c
	${PSP2_SRC}/sys/sdk/target/src/md5/libmd5.c
	PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder;-ffunction-sections")

# SDK stubs (GCC 4.8 without SSP)
set_source_files_properties(
	${PSP2_SRC}/sys/sdk/target/src/libSceSblSsUpdateMgr_stub/update_mgr_stub.c
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_stub.c
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_io_stub.c
	${PSP2_SRC}/sys/sdk/target/src/libSceVshBridge_stub/vshbridge_nvs_stub.c
	safemode_vshbridge_stub.c
	${PSP2_SRC}/sys/sdk/target/src/libSceNpDrm_stub/npdrm_act_stub.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder")
set_property(SOURCE
	${PSP2_SRC}/sys/sdk/target/src/libSceSblSsUpdateMgr_stub/update_mgr_stub.c
	APPEND PROPERTY COMPILE_DEFINITIONS "UPDATE_MGR_STUB_VSH;sceClibMemcpy=sceClibMemcpy_safe")

# Third-party and PAF per-file SNC inlining budgets (matching vsh/paf/CMakeLists.txt)
set_source_files_properties(${sm_jpeg_SOURCES} PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=32)
set_source_files_properties(${sm_png_SOURCES} PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=32 COMPILE_DEFINITIONS "PNG_USER_CONFIG;PNG_ARM_NEON")
set_source_files_properties(${sm_gif_SOURCES} PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=32 COMPILE_DEFINITIONS _GBA_NO_FILEIO)
set_source_files_properties(${sm_tiff_SOURCES} ${sm_tiff_CODECS} PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=32 COMPILE_DEFINITIONS NDEBUG)
set_source_files_properties(${sm_squish_SOURCES} ${sm_squish_API} PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=32 COMPILE_DEFINITIONS SQUISH_USE_NEON=1)
set_source_files_properties(${sm_zlib_SOURCES} ${sm_zlib_INFFAST} ${PSP2_PAF_ZLIB_CHECKSUM}/checksum.c
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=32)
set_source_files_properties(${PSP2_PAF_ZLIB_UPSTREAM}/zutil.c PROPERTIES
	COMPILE_DEFINITIONS MY_ZCALLOC)
set_source_files_properties("${sm_dlmalloc_source}" PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=21)

set_source_files_properties(
	${PAF}/src/misc/buffer/buffer.cpp ${PAF}/src/misc/cache/cache_base.cpp
	${PAF}/src/misc/cache/cache_manager.cpp ${PAF}/src/misc/cache/cache_manager_impl.cpp
	${PAF}/src/misc/cache/cache_job_runner.cpp ${PAF}/src/misc/file/dir.cpp
	${PAF}/src/misc/file/bufferedfile.cpp ${PAF}/src/job/job.cpp
	${PAF}/src/math/ngp/matrix.cpp ${PAF}/src/math/ngp/rect.cpp
	${PAF}/src/misc/allocator/heap_allocator.cpp ${PAF}/src/misc/allocator/range_allocator.cpp
	${PAF}/src/misc/allocator/pool_allocator.cpp
	${PAF}/src/thread/callqueue.cpp ${PAF}/src/thread/cond.cpp ${PAF}/src/thread/mutex.cpp
	${PAF}/src/thread/priority.cpp ${PAF}/src/thread/rmutex.cpp ${PAF}/src/thread/rwlock.cpp
	${PAF}/src/thread/semaphore.cpp ${PAF}/src/thread/sleep.cpp ${PAF}/src/thread/synccall.cpp
	${PAF}/src/thread/thread.cpp ${PAF}/src/thread/thread_id_cache.cpp
	${PAF}/src/misc/file/httpfile.cpp ${PAF}/src/misc/file/httpfile_reader.cpp
	${PAF}/src/misc/file/httpfile_range_reader.cpp ${PAF}/src/misc/file/localfile.cpp
	${PAF}/src/misc/file/localfile_platform.cpp ${PAF}/src/misc/file/memfile.cpp
	${PAF}/src/misc/file/openurl.cpp
	${PAF}/src/misc/inputdevice/gesturelistener.cpp
	${PAF}/src/misc/inputdevice/motionsensor/motionsensor.cpp
	${PAF}/src/misc/inputdevice/pad/pad.cpp ${PAF}/src/misc/inputdevice/touchscreen/touchscreen.cpp
	${PAF}/src/misc/inputdevice/btrm/btrm.cpp ${PAF}/src/misc/inputdevice/hidrm/hidrm.cpp
	${PAF}/src/misc/inputdevice/hidkeyboard/hidkeyboard.cpp
	${PAF}/src/misc/module/module.cpp ${PAF}/src/system/system_param.cpp
	${PAF}/src/misc/timer/timerlistener.cpp ${PAF}/src/misc/timer/timerlistenerlist.cpp
	${PAF}/src/misc/timer/get_time.cpp ${PAF}/src/misc/url/url.cpp ${PAF}/src/misc/datetime/rtc.cpp
	${PAF}/src/misc/autotest_tty.cpp ${PAF}/src/toplevel/framework.cpp ${PAF}/src/toplevel/plugin.cpp
	${PAF}/src/versatileparam/resourceparam.cpp ${PAF}/src/versatileparam/versatileparam.cpp
	${sm_visualparam_source}
	${PAF}/src/resource/resource/resource_obj.cpp ${PAF}/src/resource/resource/resource_obj_table.cpp
	${PAF}/src/debug_gui/keyboard.cpp ${PAF}/src/debug_gui/mouse.cpp
	${PAF}/src/graphics/arl/gxm/gxm_scene_stack.cpp ${PAF}/src/graphics/arl/gxm/gxm_surface.cpp
	${PAF}/src/graphics/arl/gxm/gxm_texture.cpp ${PAF}/src/graphics/arl/gxm/gxm_texture_gen.cpp
	${PAF}/src/graphics/arl/gxm/gxm_texture_load.cpp ${PAF}/src/graphics/arl/gxm/gxm_arl_frontend.cpp
	${PAF}/src/graphics/arl/gxm/gxm_clear.cpp ${PAF}/src/graphics/arl/gxm/gxm_framebuffer_copy.cpp
	${PAF}/src/graphics/arl/gxm/gxm_vertex_array.cpp ${PAF}/src/graphics/arl/gxm/gxm_vertex_array_spec.cpp
	${PAF}/src/graphics/arl/gxm/gxm_default_textures.cpp ${PAF}/src/graphics/arl/gxm/gxm_framebuffer_object.cpp
	${PAF}/src/graphics/drawobj/fft.cpp ${PAF}/src/graphics/drawobj/texture_ops.cpp
	${PAF}/src/graphics/drawobj/default_shader.cpp ${PAF}/src/graphics/surface/texture_format.cpp
	${PAF}/src/graphics/text/attributed_string.cpp ${PAF}/src/graphics/text/text_init.cpp
	${PAF}/src/graphics/text/font_rasterizer_image.cpp ${PAF}/src/graphics/text/font_rasterizer.cpp
	${PAF}/src/graphics/text/font_rasterizer_pvf.cpp ${PAF}/src/graphics/text/text_surface_cache.cpp
	${PAF}/src/graphics/drawobj/draw_obj.cpp ${PAF}/src/graphics/drawobj/bubble_obj.cpp
	${PAF}/src/graphics/drawobj/page_turn_obj.cpp ${PAF}/src/graphics/drawobj/panel_obj.cpp
	${PAF}/src/graphics/drawobj/plane_obj.cpp ${PAF}/src/graphics/drawobj/text_obj.cpp
	${PAF}/src/graphics/graphmem/graphmem.cpp ${PAF}/src/graphics/gutil.cpp
	${PAF}/src/graphics/surface/surface.cpp ${PAF}/src/graphics/surface/surface_base.cpp
	${PAF}/src/graphics/surface/surface_pool.cpp ${PAF}/src/graphics/surface/surface_pool_allocator.cpp
	${PAF}/src/graphics/surface/surface_display.cpp ${PAF}/src/graphics/surface/surface_texture.cpp
	${sm_w_box_source} ${PAF}/src/widget/w_busyindicator.cpp
	${PAF}/src/widget/w_button.cpp ${PAF}/src/widget/w_button_base.cpp
	${PAF}/src/widget/w_camera.cpp ${PAF}/src/widget/w_canvas.cpp
	${PAF}/src/widget/w_check_box.cpp ${PAF}/src/widget/w_composite_button.cpp
	${PAF}/src/widget/w_composite_drawer.cpp ${PAF}/src/widget/w_corner_button.cpp
	${PAF}/src/widget/w_dialog.cpp ${PAF}/src/widget/w_directbar.cpp
	${PAF}/src/widget/w_file_list.cpp ${PAF}/src/widget/w_group.cpp
	${PAF}/src/widget/w_image_button.cpp ${PAF}/src/widget/w_image_slidebar.cpp
	${PAF}/src/widget/w_item_spin.cpp ${PAF}/src/widget/w_list_item.cpp
	${PAF}/src/widget/w_num_spin.cpp ${PAF}/src/widget/w_pageturn.cpp
	${PAF}/src/widget/w_pageturn_base.cpp ${PAF}/src/widget/w_plane.cpp
	${PAF}/src/widget/w_plane_button.cpp ${sm_w_progress_bar_source}
	${PAF}/src/widget/w_progress_bar_touch.cpp ${PAF}/src/widget/w_radio_box.cpp
	${PAF}/src/widget/w_radio_button.cpp ${PAF}/src/widget/w_rich_text.cpp
	${PAF}/src/widget/w_scene.cpp ${sm_w_text_source}
	${PAF}/src/widget/w_text_box.cpp ${PAF}/src/widget/wutil.cpp
	${PAF}/src/widget/w_scroll_view.cpp ${PAF}/src/widget/w_scroll_view_base.cpp
	${PAF}/src/widget/w_scrollbar.cpp ${PAF}/src/widget/w_scrollbar2d.cpp
	${PAF}/src/widget/w_scrollbar_touch.cpp ${PAF}/src/widget/w_slidebar.cpp
	${PAF}/src/widget/w_sliding_drawer.cpp ${PAF}/src/widget/w_speech_balloon.cpp
	${PAF}/src/widget/w_spin_base.cpp ${PAF}/src/widget/w_state_button_base.cpp
	${PAF}/src/widget/text_auto_scroll.cpp
	${PAF}/src/widget/core/event.cpp ${PAF}/src/widget/core/uiinputlistener.cpp
	${PAF}/src/widget/core/widget_gesture.cpp ${PAF}/src/widget/core/focusinfo.cpp
	${PAF}/src/widget/core/focuser.cpp ${PAF}/src/widget/core/resolution.cpp
	${PAF}/src/widget/core/handler.cpp ${PAF}/src/widget/core/screen.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)

set_source_files_properties(${PAF}/src/widget/gesture_drag.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=50)
set_source_files_properties(${PAF}/src/widget/w_list_view.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=25)
set_source_files_properties(${PAF}/src/misc/cache/cache_image.cpp ${PAF}/src/misc/timer/timerqueue.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=16)
set_source_files_properties(${PAF}/src/graphics/surface/surface_screen.cpp
	${PAF}/src/common/string_util.cpp ${PAF}/src/graphics/text/fontcache.c
	${PAF}/src/graphics/drawobj/custom_trail.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=12)
set_source_files_properties(${PAF}/src/http/http.cpp ${PAF}/src/graphics/text/text_graphics.cpp
	${PAF}/src/graphics/text/text_queue.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=20)
set_source_files_properties(${PAF}/src/graphics/text/text_layout.cpp
	${PAF}/src/graphics/arl/gxm/gxm_shader.cpp ${PAF}/src/common/property_list.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=24)
set_source_files_properties(${sm_timer_source} PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=29)
set_source_files_properties(${PAF}/src/graphics/text/text_style.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=32)
# 3.65 SafeMode PAF memory.c calls sceClibMemcpy_safe/Memmove/Memset directly (not NEON stubs)
set_source_files_properties(${PAF}/src/std/stdc/memory.c
	PROPERTIES COMPILE_OPTIONS "-include;${CMAKE_CURRENT_SOURCE_DIR}/safemode_paf_memory.h")
