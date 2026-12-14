# ScePaf was built with SNC. Every function is in C; it is PARTIAL until the libraries it links
# statically (libsas, libces) and its GXP shaders are built from source.
# PAF's heap is dlmalloc 2.8.4: pristine upstream from contrib plus Sony's changes
# (src/misc/allocator/dlmalloc/dlmalloc_sce.patch), applied at configure time into the build directory.
set(paf_dlmalloc_source "${CMAKE_CURRENT_BINARY_DIR}/src/misc/allocator/dlmalloc/dlmalloc.c")
configure_file("${PSP2_SRC}/contrib/dlmalloc-2.8.4/malloc.c" "${paf_dlmalloc_source}" COPYONLY)
execute_process(COMMAND patch -s "${paf_dlmalloc_source}"
	"${CMAKE_CURRENT_SOURCE_DIR}/src/misc/allocator/dlmalloc/dlmalloc_sce.patch"
	RESULT_VARIABLE paf_patch_result ERROR_VARIABLE paf_patch_error)
if(NOT paf_patch_result EQUAL 0)
	message(FATAL_ERROR "PAF's dlmalloc patch failed: ${paf_patch_error}")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
	"${PSP2_SRC}/contrib/dlmalloc-2.8.4/malloc.c"
	"${CMAKE_CURRENT_SOURCE_DIR}/src/misc/allocator/dlmalloc/dlmalloc_sce.patch")
# Sony's build inlined functions declared inline (class bodies) and only the smallest others:
# any budget from 4 to 12 reproduces TTY's and Output's constructors, Output::WaitSoundStopped
# and common::Utf8ToUtf16, 0 and 13 or more do not (2026-10-31).
set(MODULE_COMPILE_OPTIONS $<$<COMPILE_LANGUAGE:C,CXX>:-Xautoinlinesize=8>)
# zlib 1.2.5 unmodified, with libhttp's check values and paf's allocator (src/misc/zlib).
include("${CMAKE_CURRENT_SOURCE_DIR}/src/misc/zlib/zlib.cmake")
psp2_paf_zlib(paf_zlib)
# libjpeg 8c with Sony's changes (src/misc/image/libjpeg).
include("${CMAKE_CURRENT_SOURCE_DIR}/src/misc/image/libjpeg/libjpeg.cmake")
psp2_libjpeg_sce(paf_jpeg)
# libpng 1.5.10 with Sony's configuration (src/misc/image/libpng).
include("${CMAKE_CURRENT_SOURCE_DIR}/src/misc/image/libpng/libpng.cmake")
psp2_libpng_sce(paf_png)
# giflib 4.1.6 with Sony's changes (src/misc/image/giflib).
include("${CMAKE_CURRENT_SOURCE_DIR}/src/misc/image/giflib/giflib.cmake")
psp2_giflib_sce(paf_gif)
# libtiff 3.9.5 with Sony's changes (src/misc/image/libtiff).
include("${CMAKE_CURRENT_SOURCE_DIR}/src/misc/image/libtiff/libtiff.cmake")
psp2_libtiff_sce(paf_tiff)
# squish 1.11 (src/misc/image/squish).
include("${CMAKE_CURRENT_SOURCE_DIR}/src/misc/image/squish/squish.cmake")
psp2_paf_squish(paf_squish)
enable_language(CXX)
# libces, Sony's character-encoding library, linked statically (sys/internal/usermode/src/ces).
set(paf_ces ../../sys/internal/usermode/src/ces/libces/src)
set(paf_ces_SOURCES
	${paf_ces}/UCS/ces_ucs_context.c
	${paf_ces}/UCS/Str_UTF16_UTF8.c
	${paf_ces}/UCS/Str_UTF8_UTF16.c
	${paf_ces}/UCS/UTF16_UTF8.c
	${paf_ces}/UCS/UTF16BE_UTF8.c
	${paf_ces}/UCS/UTF8.c
	${paf_ces}/MBCS/MbcsCtx_Ucs.c
	${paf_ces}/JIS/JisProfile_SJis1997_CP932.c
	${paf_ces}/JIS/SJis_FromUCS.c
	${paf_ces}/JIS/SJis_FromUTF16.c
	${paf_ces}/JIS/SJis_ToUCS.c
	${paf_ces}/MBCS/ces_mbcs_context.c
	${paf_ces}/MBCS/Mbcs_FromUTF32.c
	${paf_ces}/MBCS/MbcsStr_FromUTF16.c
	${paf_ces}/MBCS/MbcsStr_ToUTF16.c
	${paf_ces}/GB/ces_gb_profile.c
	${paf_ces}/GB/GB_FromUTF16.c
	${paf_ces}/GB/GBProfile_GB18030_2000.c
	${paf_ces}/ces_context.c
	${paf_ces}/UCS/ces_ucs_callback.c
	${paf_ces}/UCS/UTF16.c
	${paf_ces}/UCS/UTF16BE.c
	${paf_ces}/UCS/UTF16LE.c
	${paf_ces}/SBCS/Sbc_UCS.c
	${paf_ces}/SBCS/ISO_646/ASCII.c
	${paf_ces}/JIS/jis1990_Ext_FromUcs.c
	${paf_ces}/JIS/jis1990_Ext_row85_94.c
	${paf_ces}/JIS/jis2004_row01_08.c
	${paf_ces}/JIS/jis2004_row13.c
	${paf_ces}/JIS/jis2004_row16_84.c
	${paf_ces}/JIS/jis2004_UcsCJKExB.c
	${paf_ces}/JIS/Jis_FromUCS.c
	${paf_ces}/JIS/JIS_X_0201_Katakana.c
	${paf_ces}/JIS/JisMenKuTen.c
	${paf_ces}/JIS/ShiftJIS.c
	${paf_ces}/MBCS/ces_mbcs_callback.c
	${paf_ces}/MBCS/Mbcs_FromUCS4.c
	${paf_ces}/MBCS/Mbcs_ToUTF16.c
	${paf_ces}/GB/gb18030_FromUcs.c
	${paf_ces}/GB/gb2byte1_Ucs.c
	${paf_ces}/GB/gb2byte2_Ucs.c
	${paf_ces}/GB/gb2byte3_Ucs.c
	${paf_ces}/GB/gb2byte4_Ucs.c
	${paf_ces}/GB/gb2byte5_Ucs.c
	${paf_ces}/GB/gb4byte_UcsBMP.c
	${paf_ces}/GB/GB_FromUCS.c
	${paf_ces}/GB/GB_ToUCS.c
	${paf_ces}/GB/gbc_FromUcsPrivate.c
	${paf_ces}/GB/gbk_FromUcs.c
	${paf_ces}/SBCS/ces_sbcs_profile.c
	${paf_ces}/JIS/jis2004_FromUcs.c
	${paf_ces}/MBCS/Mbcs_ToUCS4.c
	${paf_ces}/DBCS/DBCS.c
	${paf_ces}/GB/GB.c
	${paf_ces}/GB/gb2byte1_FromUcs.c
	${paf_ces}/GB/gb2byte2_FromUcs.c
	${paf_ces}/GB/gb2byte5_FromUcs.c
)
# the SDK's libces, built with SNC's own inlining (36..56 reproduce it), not libpaf's
set_source_files_properties(${paf_ces_SOURCES} PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=40)

# libsas, the SAS sound library (SceSasUser's code, on its AS audio system), linked statically
# (sys/internal/usermode/src/libsas).
set(paf_sas ../../sys/internal/usermode/src/libsas)
set(paf_sas_SOURCES
	${paf_sas}/as/as.c
	${paf_sas}/as/as_buss.c
	${paf_sas}/as/as_core.c
	${paf_sas}/as/as_rack.c
	${paf_sas}/as/as_util.c
	${paf_sas}/as/as_math.c
	${paf_sas}/as/as_task.c
	${paf_sas}/as/as_master.c
	${paf_sas}/as/as_mixer.c
	${paf_sas}/as/as_reverb.c
	${paf_sas}/as/as_synth.c
	${paf_sas}/as/as_synth_voice.c
	${paf_sas}/sas.c
	${paf_sas}/sas_internal.c
)
# Sony built libsas with GCC 4.8 at -O3 (its copies vectorized, with prefetches), keeping no NULL
# check after a dereference, with the hard-float calling convention (floats in s0) and
# signed chars
set_source_files_properties(${paf_sas_SOURCES} PROPERTIES
	COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;SCE_SAS_STATIC_RUNTIME" COMPILE_OPTIONS "-O3;-fdelete-null-pointer-checks;-mfloat-abi=hard;-fsigned-char")

# The GCC runtime libsas's code calls, which Sony's link took from GCC's libgcc: the float
# conversions and 32- and 64-bit divisions (lib1funcs.S, bpabi.c, libgcc2.c from contrib; the names SNC's runtime
# also defines are weak or relabelled, toolchains/libgcc/*_weak.S, *_gnu.c), and the
# stack guard GCC's frames check (as_ssp.S)
set(paf_libgcc ../../toolchains/libgcc)
set(paf_libgcc_SOURCES
	${paf_libgcc}/addsubsf3.S
	${paf_libgcc}/addsubdf3.S
	${paf_libgcc}/ldivmod.S
	${paf_libgcc}/uldivmod.S
	${paf_libgcc}/idiv_weak.S
	${paf_libgcc}/udiv_weak.S
	${paf_libgcc}/div64_gnu.c
	${paf_libgcc}/udiv64_gnu.c
	${paf_libgcc}/d2lz.c
	${paf_libgcc}/d2ulz.c
	${paf_libgcc}/bpabi_gnu.c
	${paf_sas}/as/as_ssp.S
)
set_source_files_properties(${paf_libgcc}/div64_gnu.c ${paf_libgcc}/udiv64_gnu.c ${paf_libgcc}/d2lz.c
	${paf_libgcc}/d2ulz.c ${paf_libgcc}/bpabi_gnu.c PROPERTIES
	COMPILE_DEFINITIONS "PSP2_COMPILER_GCC48;IN_LIBGCC2"
	COMPILE_OPTIONS "-fno-stack-protector;-fbuilding-libgcc"
	INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/${paf_libgcc};${CMAKE_CURRENT_SOURCE_DIR}/${paf_libgcc}/target;${PSP2_SRC}/contrib/gcc-4.8-2014.05/gcc;${PSP2_SRC}/contrib/gcc-4.8-2014.05/gcc/ginclude;${PSP2_SRC}/contrib/gcc-4.8-2014.05/libgcc;${PSP2_SRC}/contrib/gcc-4.8-2014.05/include")

psp2_module(vs0_sys_external_libpaf KIND user COMPILER snc SOURCES
	src/toplevel/module.c
	src/avout/sound.cpp
	src/avout/wave.c
	src/misc/buffer/buffer.cpp
	src/misc/file/bufferedfile.cpp
	src/misc/file/localfile.cpp
	src/misc/file/localfile_platform.cpp
	src/misc/file/memfile.cpp
	src/misc/file/openurl.cpp
	src/http/http.cpp
	src/misc/image/image/image.cpp
	src/misc/image/image/image_filter.cpp
	src/misc/image/image/image_array.cpp
	src/misc/image/image/image_attribute.cpp
	src/misc/image/image/image_blend.cpp
	src/misc/image/image/image_blur.cpp
	src/misc/image/image/image_bmp.cpp
	src/misc/image/image/image_convert.cpp
	src/misc/image/image/image_copy.cpp
	src/misc/image/image/image_copywithedge.cpp
	src/misc/image/image/image_create.cpp
	src/misc/image/image/image_crop.cpp
	src/misc/image/image/image_dds.cpp
	src/misc/image/image/image_fade.cpp
	src/misc/image/image/image_codec.cpp
	src/misc/image/image/image_flip.cpp
	src/misc/image/image/image_gif.cpp
	src/misc/image/image/image_gim.cpp
	src/misc/image/image/image_jpg.cpp
	src/misc/image/image/image_operation.cpp
	src/misc/image/image/image_paste.cpp
	src/misc/image/image/image_png.cpp
	src/misc/image/image/image_resize.cpp
	src/misc/image/image/image_rotate.cpp
	src/misc/image/image/image_roundcorner.cpp
	src/misc/image/image/image_sharpen.cpp
	src/misc/image/image/image_source.cpp
	src/misc/image/image/image_tif.cpp
	src/misc/image/image/image_transparentize.cpp
	src/misc/image/image/image_gxt.cpp
	${paf_jpeg_SOURCES}
	src/misc/image/libjpeg/jdatasrc_paf.cpp
	src/misc/image/libjpeg/jmem_paf.cpp
	${paf_png_SOURCES}
	src/ime/ime.cpp
	${paf_png_NEON}
	${paf_zlib_SOURCES}
	${paf_ces_SOURCES}
	${paf_zlib_CHECKSUM}
	${paf_zlib_INFFAST}
	${paf_squish_SOURCES}
	${paf_tiff_CODECS}
	src/misc/inputdevice/hidkeyboard/hidkeyboard.cpp
	src/misc/inputdevice/inputdevice.cpp
	src/misc/file/httpfile.cpp
	src/misc/file/httpfile_reader.cpp
	src/misc/file/httpfile_range_reader.cpp
	src/misc/file/error.c
	src/misc/compress/compress.cpp
	src/misc/datetime/datetime.cpp
	src/misc/file/dir.cpp
	src/misc/datetime/rtc.cpp
	src/thread/callqueue.cpp
	src/thread/cond.cpp
	src/thread/mutex.cpp
	src/thread/priority.cpp
	src/thread/rmutex.cpp
	src/thread/rwlock.cpp
	src/thread/semaphore.cpp
	src/thread/sleep.cpp
	src/thread/synccall.cpp
	src/thread/thread.cpp
	src/thread/thread_id_cache.cpp
	src/toplevel/framework.cpp
	src/common/call_list.c
	src/common/main_thread_call_list.c
	src/common/main_thread_call.c
	src/common/char_encoding.cpp
	src/common/string_util.cpp
	src/common/transition.cpp
	src/misc/inputdevice/hidrm/hidrm.cpp
	src/debug_gui/keyboard.cpp
	src/debug_gui/mouse.cpp
	src/graphics/gpu_clock.cpp
	src/misc/url/uri.c
	src/toplevel/template_cache.cpp
	src/graphics/camera_target.cpp
	src/common/resource_hooks.c
	src/common/frame_count.c
	src/common/halt_assert.c
	src/common/error_callback.cpp
	src/common/sequence.c
	src/common/job_call_queue.cpp
	src/common/job_slots.cpp
	src/common/path.cpp
	src/common/property_list.cpp
	src/common/ref_obj.cpp
	src/common/shared_string.cpp
	src/common/shared_ptr.c
	src/job/job.cpp
	src/math/ngp/matrix.cpp
	src/math/ngp/quaternion.cpp
	src/math/ngp/rect.cpp
	src/math/ngp/math.cpp
	src/misc/cache/cache_job_runner.cpp
	${paf_gif_SOURCES}
	${paf_tiff_SOURCES}
	${paf_squish_API}
	src/misc/cache/cache_base.cpp
	src/misc/cache/cache_image.cpp
	src/misc/cache/cache_manager.cpp
	src/misc/cache/cache_manager_impl.cpp
	src/common/encoded_string.cpp
	src/misc/inputdevice/gesturelistener.cpp
	src/misc/inputdevice/motionsensor/motionsensor.cpp
	src/misc/inputdevice/pad/pad.cpp
	src/misc/inputdevice/touchscreen/touchscreen.cpp
	src/misc/inputdevice/btrm/btrm.cpp
	src/misc/module/module.cpp
	src/misc/module/module_impl.cpp
	src/system/system_param.cpp
	src/system/capability.cpp
	src/system/model.cpp
	src/misc/timer/timer.cpp
	src/misc/timer/timerlistener.cpp
	src/misc/timer/timerlistenerlist.cpp
	src/misc/timer/timerqueue.cpp
	src/misc/timer/get_time.cpp
	src/misc/url/url.cpp
	src/misc/autotest_tty.cpp
	src/std/stdc/math.c
	src/std/stdc++/basic_string.cpp
	src/common/view.cpp
	src/toplevel/plugin.cpp
	src/versatileparam/idparam.cpp
	src/versatileparam/resourceparam.cpp
	src/versatileparam/versatileparam.cpp
	src/versatileparam/visualparam.cpp
	src/resource/cxml/cxml.c
	src/resource/cxml/document.c
	src/resource/cxml/attribute.c
	src/resource/cxml/util.c
	src/resource/cxml/file.c
	src/resource/resource/resource_obj.cpp
	src/resource/resource/resource_obj_table.cpp
	src/graphics/arl/gxm/gxm_texture_gen.cpp
	src/graphics/arl/gxm/gxm_texture_load.cpp
	src/graphics/arl/gxm/gxm_arl_frontend.cpp
	src/graphics/arl/gxm/gxm_clear.cpp
	src/graphics/arl/gxm/gxm_shader.cpp
	src/graphics/arl/gxm/gxm_framebuffer_copy.cpp
	src/graphics/arl/gxm/gxm_scene_stack.cpp
	src/graphics/arl/gxm/gxm_surface.cpp
	src/graphics/arl/gxm/gxm_texture.cpp
	src/graphics/arl/gxm/gxm_vertex_array.cpp
	src/graphics/arl/gxm/gxm_vertex_array_spec.cpp
	src/graphics/drawobj/bubble_obj.cpp
	src/graphics/drawobj/draw_obj.cpp
	src/graphics/drawobj/page_turn_obj.cpp
	src/graphics/drawobj/panel_obj.cpp
	src/graphics/drawobj/plane_obj.cpp
	src/graphics/drawobj/text_obj.cpp
	src/graphics/graphmem/graphmem.cpp
	src/graphics/gutil.cpp
	src/graphics/surface/surface.cpp
	src/graphics/surface/surface_base.cpp
	src/graphics/surface/surface_pool.cpp
	src/graphics/surface/surface_pool_allocator.cpp
	src/graphics/surface/surface_display.cpp
	src/graphics/surface/surface_texture.cpp
	src/graphics/surface/surface_screen.cpp
	src/graphics/text/attributed_string.cpp
	src/graphics/text/text_init.cpp
	src/graphics/text/text_graphics.cpp
	src/graphics/text/text_layout.cpp
	src/graphics/text/text_queue.cpp
	src/graphics/text/text_style.cpp
	src/graphics/text/text_surface.cpp
	src/graphics/text/text_surface_cache.cpp
	src/graphics/text/text_thread.cpp
	src/graphics/text/text_util.cpp
	src/graphics/drawobj/param.cpp
	src/graphics/camera.cpp
	src/graphics/renderer.cpp
	src/graphics/drawobj/fft_wave.cpp
	src/graphics/drawobj/fft_wave_surface.cpp
	src/graphics/drawobj/wave_renderer.cpp
	src/graphics/drawobj/panel_renderer.cpp
	src/graphics/drawobj/page_turn_renderer.cpp
	src/graphics/drawobj/env_auto.cpp
	src/graphics/drawobj/probe_background.cpp
	src/graphics/drawobj/env_probe.cpp
	src/graphics/drawobj/effect_unused.cpp
	src/graphics/drawobj/effect_globals.cpp
	src/graphics/drawobj/gate_blur.cpp
	src/graphics/drawobj/wave_switch.cpp
	src/graphics/drawobj/panel_obj_list.cpp
	src/graphics/drawobj/custom_trail.cpp
	src/graphics/drawobj/screen_copy.cpp
	src/graphics/drawobj/drawobj_factory.cpp
	src/widget/w_appicon2d.cpp
	src/widget/w_appicon_base.cpp
	src/widget/w_appicon_simple.cpp
	src/widget/w_box.cpp
	src/widget/w_busyindicator.cpp
	src/widget/w_button.cpp
	src/widget/w_button_base.cpp
	src/widget/w_camera.cpp
	src/widget/w_canvas.cpp
	src/widget/w_state_button_base.cpp
	src/widget/w_supplier.cpp
	src/widget/w_text.cpp
	src/widget/w_text_box.cpp
	src/widget/wutil.cpp
	src/widget/w_check_box.cpp
	src/widget/w_composite_button.cpp
	src/widget/w_composite_drawer.cpp
	src/widget/w_corner_button.cpp
	src/widget/w_dialog.cpp
	src/widget/w_directbar.cpp
	src/widget/w_file_list.cpp
	src/widget/w_group.cpp
	src/widget/w_image_button.cpp
	src/widget/w_image_slidebar.cpp
	src/widget/w_item_spin.cpp
	src/widget/w_list_item.cpp
	src/widget/w_list_view.cpp
	src/widget/w_num_spin.cpp
	src/widget/w_pageturn.cpp
	src/widget/w_pageturn_base.cpp
	src/widget/w_plane.cpp
	src/widget/w_plane_button.cpp
	src/widget/w_progress_bar.cpp
	src/widget/w_progress_bar_touch.cpp
	src/widget/w_radio_box.cpp
	src/widget/w_radio_button.cpp
	src/widget/w_rich_text.cpp
	src/widget/w_scene.cpp
	src/widget/w_scroll_view.cpp
	src/widget/w_scroll_view_base.cpp
	src/widget/w_scrollbar.cpp
	src/widget/w_scrollbar2d.cpp
	src/widget/w_scrollbar_touch.cpp
	src/widget/w_slidebar.cpp
	src/widget/w_sliding_drawer.cpp
	src/widget/w_speech_balloon.cpp
	src/widget/w_spin_base.cpp
	src/graphics/arl/gxm/gxm_default_textures.cpp
	src/graphics/arl/gxm/gxm_framebuffer_object.cpp
	src/graphics/drawobj/fft.cpp
	src/graphics/drawobj/default_shader.cpp
	src/graphics/surface/texture_format.cpp
	src/graphics/text/font_rasterizer_image.cpp
	src/graphics/text/font_rasterizer.cpp
	src/graphics/text/font_rasterizer_pvf.cpp
	src/graphics/text/glyph_metrics.cpp
	src/graphics/text/fontcache.c
	src/graphics/drawobj/blur.cpp
	src/graphics/drawobj/cube_map.cpp
	src/graphics/drawobj/depth_of_field.cpp
	src/graphics/drawobj/texture_ops.cpp
	src/graphics/drawobj/skydome.cpp
	src/graphics/drawobj/focus_shader.cpp
	src/widget/canvas_painter.cpp
	src/widget/text_box_edit_menu.cpp
	src/widget/text_auto_scroll.cpp
	src/widget/text_box_ime_listener.cpp
	src/widget/gesture_drag_ratio.cpp
	src/widget/gesture_drag_ratio_touch.cpp
	src/widget/gesture_drag.cpp
	src/graphics/state.c
	src/widget/core/environment.cpp
	src/widget/core/widget.cpp
	src/widget/core/widget_gesture_listener.cpp
	src/widget/core/animlistener.cpp
	src/widget/core/event.cpp
	src/widget/core/uiinputlistener.cpp
	src/widget/core/widget_gesture.cpp
	src/widget/core/focusinfo.cpp
	src/widget/core/focuser.cpp
	src/widget/core/resolution.cpp
	src/widget/core/handler.cpp
	src/widget/core/screen.cpp
	src/widget/core/layouter.cpp
	src/widget/state.c
	src/misc/hash/sha1.c
	src/std/stdc++/new.c
	src/std/stdc++/atexit.c
	src/std/stdc++/guard.c
	src/std/stdc++/paf_crt_mgr.c
	src/std/stdc/ctype.c
	src/std/stdc/stdlib.c
	src/std/stdc/sort.c
	src/std/stdc/setjmp_abi.S
	src/std/stdc/fill.c
	src/std/stdc/stdio.c
	src/std/stdc/global_heap.c
	src/misc/allocator/heap_allocator.cpp
	src/misc/allocator/range_allocator.cpp
	src/misc/allocator/pool_allocator.cpp
	${paf_dlmalloc_source}
	src/std/stdc/string.c
	src/std/stdc/memory.c
	src/std/stdc/tty.cpp
	src/std/stdc/printf.c
	src/std/stdc/format.c
	src/std/stdc/wprintf.c
	src/std/stdc/wformat.c
	../../sys/sdk/target/src/libsnc/i32ops.c
	../../sys/sdk/target/src/libsnc/aeabi_div0.c
	../../sys/sdk/target/src/libsnc/i64ops.c
	../../sys/sdk/target/src/libsnc/i64mod.c
	../../sys/sdk/target/src/libsnc/unwind_pr0.c
	../../sys/sdk/target/src/libsnc/unwind_pr1.c
	../../sys/sdk/target/src/deflt/crc.S
	../../sys/sdk/target/src/deflt/zlibhdr.c
	../../sys/sdk/target/src/deflt/deflate.S
	../../sys/sdk/target/src/deflt/deflate_common.c
	${paf_sas_SOURCES}
	${paf_libgcc_SOURCES}
	../../sys/sdk/target/src/libSceVshBridge_stub/vshbridge_stub.c
	libpaf.c
	cg/programs.S
)
# The GPU programs, compiled from Cg (cg/).
include("${CMAKE_CURRENT_SOURCE_DIR}/cg/cg.cmake")
psp2_paf_cg(vs0_sys_external_libpaf)
include(../../toolchains/libgcc/lib1funcs.cmake)
gcc48_use_lib1funcs(vs0_sys_external_libpaf)
# libpaf's own build of its headers (shared_string.h inlines what other modules import)
target_compile_definitions(vs0_sys_external_libpaf PRIVATE PAF_LIBRARY_BUILD)
# Sony linked with psp2ld --strip-unused, which drops functions nothing calls (giflib's
# AddExtensionBlock, ApplyTranslation, MakeExtension ...): each SNC function in its own section,
# and the link collects the unreferenced ones.
target_compile_definitions(vs0_sys_external_libpaf PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_sys_external_libpaf PRIVATE -Wl,--gc-sections)
# libsas passes floats in VFP registers (-mfloat-abi=hard) and the rest of libpaf does not;
# psp2ld does not compare the objects' float ABI attributes, GNU ld does unless told not to
target_link_options(vs0_sys_external_libpaf PRIVATE -Wl,--no-warn-mismatch)
# Functions present in Sony's linked libpaf with 0 direct BL callers (init_array/atexit hooks,
# static-archive libsas/libdeflt/libgcc/giflib/libtiff entries, and 2-byte unused stubs kept
# by psp2ld) that GNU ld --gc-sections would otherwise drop.
target_link_options(vs0_sys_external_libpaf PRIVATE
	-Wl,--undefined=_ZN3paf5image10BmpContext12TracePaletteEv
	-Wl,--undefined=_ZN3paf5image10BmpContext9TraceOpenEv
	-Wl,--undefined=_ZN3paf5image8BmpCodec11TraceDecodeEv
	-Wl,--undefined=_Z10PngWarningP14png_struct_defPKc
	-Wl,--undefined=_ZN3paf11inputdevice11hidkeyboard8ReservedEv
	-Wl,--undefined=CallListListenerInitialize
	-Wl,--undefined=SharedPtrInitialize
	-Wl,--undefined=PrintGifError
	-Wl,--undefined=TIFFMergeFieldInfo
	-Wl,--undefined=_TIFFGetExifFieldInfo
	-Wl,--undefined=TIFFCurrentRow
	-Wl,--undefined=TIFFSetFileName
	-Wl,--undefined=_ZN3paf5graph3arl14SceneDataStack6UnusedEv
	-Wl,--undefined=_ZN3paf5graph3arl13TextureObject7Unused2Ev
	-Wl,--undefined=_ZN3paf5graph14TextLayoutLine3NopEv
	-Wl,--undefined=_ZN3paf5graph8Renderer11DrawNothingEv
	-Wl,--undefined=_ZN3paf5graph13PanelRenderer7Unused0Ev
	-Wl,--undefined=_ZN3paf5graph13PanelRenderer7Unused1Ev
	-Wl,--undefined=_ZN3paf5graph16PageTurnRenderer7Unused0Ev
	-Wl,--undefined=_ZN3paf5graph16PageTurnRenderer7Unused1Ev
	-Wl,--undefined=_ZN3paf5graph12EffectUnusedEv
	-Wl,--undefined=_ZN3paf5graph17WaveSwitchNothingEv
	-Wl,--undefined=_ZN3paf2ui4Text9DoNothingEv
	-Wl,--undefined=_ZN3paf2ui17ImeListenerUnusedEv
	-Wl,--undefined=PafCrtManagerDestruct
	-Wl,--undefined=PafCrtManagerInitialize
	-Wl,--undefined=StdioInitialize
	-Wl,--undefined=GlobalHeapDestruct
	-Wl,--undefined=GlobalHeapInitialize
	-Wl,--undefined=sceZlibGetCompressedData
	-Wl,--undefined=sceZlibIsValid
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
	-Wl,--undefined=__fixdfdi
	-Wl,--undefined=__aeabi_drsub
	-Wl,--undefined=__aeabi_uldivmod
	-Wl,--undefined=_ZNK3paf2ui6Widget24get_resolution_data_pairEPKNS0_14ResolutionDataEjjjPS4_S5_
	-Wl,--undefined=_ZN3paf5graph12TextGraphicsC2EPNS_6thread6RMutexE
	-Wl,--undefined=_ZN3paf5graph12TextGraphicsD2Ev
	-Wl,--undefined=_ZN3paf2ui19DragGestureListenerC2EjjPv
	-Wl,--undefined=_ZN3paf2ui19DragGestureListenerD2Ev
)

# libSceDeflt (the SDK's deflate, built from sys/sdk/target/src/deflt) was built with GCC 4.8 like
# the SDK's other libraries; deflate.S is sceDeflateDecompress as Sony's assembly has it (libpaf's
# copy calls the _safe memcpy import)
set_source_files_properties(../../sys/sdk/target/src/deflt/deflate.S
	PROPERTIES COMPILE_DEFINITIONS DEFLATE_MEMCPY=sceClibMemcpy_safe)
set_source_files_properties(
	../../sys/sdk/target/src/deflt/zlibhdr.c ../../sys/sdk/target/src/deflt/deflate_common.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-Os;-funwind-tables;-ffunction-sections;-fdata-sections")

# the SceVshBridge stub library's wrapper, which Sony built with GCC 4.8 and without a stack
# guard, like the SDK's libraries in libhttp (2026-11-02)
set_source_files_properties(../../sys/sdk/target/src/libSceVshBridge_stub/vshbridge_stub.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48 COMPILE_OPTIONS -fno-stack-protector)

target_include_directories(vs0_sys_external_libpaf PRIVATE
	"${CMAKE_SOURCE_DIR}/sys/sdk/target/src/deflt"
	${paf_zlib_INCLUDE}
	${paf_jpeg_INCLUDE}
	${paf_png_INCLUDE}
	${paf_gif_INCLUDE}
	${paf_tiff_INCLUDE}
	${paf_squish_INCLUDE})

# paf::thread's and paf::job's constructors and destructors have full C2/D2 copies where 8 makes
# them call C1/D1, and CallQueue::Enqueue calls string::assign out of line; budgets 29 to 31 do
# both (2026-10-31).
set_source_files_properties(
	src/misc/buffer/buffer.cpp src/misc/cache/cache_base.cpp src/misc/cache/cache_manager.cpp
	src/misc/cache/cache_manager_impl.cpp src/misc/cache/cache_job_runner.cpp
	src/misc/file/dir.cpp src/misc/file/bufferedfile.cpp src/job/job.cpp src/math/ngp/matrix.cpp src/math/ngp/rect.cpp
	src/misc/allocator/heap_allocator.cpp src/misc/allocator/range_allocator.cpp src/misc/allocator/pool_allocator.cpp
	src/thread/callqueue.cpp src/thread/cond.cpp src/thread/mutex.cpp src/thread/priority.cpp
	src/thread/rmutex.cpp src/thread/rwlock.cpp src/thread/semaphore.cpp src/thread/sleep.cpp
	src/thread/synccall.cpp src/thread/thread.cpp src/thread/thread_id_cache.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)

# paf::ui::Box inlines calc_offset, anchor_to_orign and SetChildrenAdjustX/Y into
# their callers, which 8 calls out of line.
set_source_files_properties(src/widget/w_box.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
# paf::ui::BusyIndicatorStyleParam's constructor is inlined into its C2 and its factory.
set_source_files_properties(src/widget/w_busyindicator.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
# paf::ui::Button inlines its creators' style, label lookup and SetStyleType into their callers.
set_source_files_properties(src/widget/w_button.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_button_base.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_camera.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_canvas.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_check_box.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_composite_button.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_composite_drawer.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_corner_button.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_dialog.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_directbar.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_file_list.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_group.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_image_button.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_image_slidebar.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_item_spin.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_list_item.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
# paf::ui::listview::Segment::GetHeaderSize is inlined into ResetHeaderPosition, which 20 calls
# out of line; 30 inlines Cell::GetRect into ScePafWidget_9D5DB5D6, which Sony's calls.
set_source_files_properties(src/widget/w_list_view.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=25)
set_source_files_properties(src/widget/w_num_spin.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_pageturn.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_pageturn_base.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_plane.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_plane_button.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_progress_bar.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_progress_bar_touch.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_radio_box.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_radio_button.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_rich_text.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_scene.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
# paf::ui::Text inlines vector<IDParam>'s destructor into FriendAutoScroll, which 8 calls
# out of line.
set_source_files_properties(src/widget/w_text.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_text_box.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/wutil.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/core/event.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/core/uiinputlistener.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/core/widget_gesture.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/core/focusinfo.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/core/focuser.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/core/resolution.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/core/handler.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/core/screen.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
# paf::ui::ScrollView inlines its map and vector helpers and its style constructor.
set_source_files_properties(src/widget/w_scroll_view.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
# paf::ui::ScrollViewBase inlines SetOverScroll, SetDefaultScrollBar and its suppliers' Register.
set_source_files_properties(src/widget/w_scroll_view_base.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_scrollbar.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_scrollbar2d.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_scrollbar_touch.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_slidebar.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_sliding_drawer.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_speech_balloon.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_spin_base.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/w_state_button_base.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/widget/gesture_drag.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=50)

# libjpeg was built with SNC's default budget, 32 (its manual: the old -Xinllev's equivalent):
# read_markers inlines get_soi, get_dac, get_dri and first_marker, while write_scan_header and
# consume_markers keep their calls; 30 and 20 change these, none and 32 do not (2026-11-06).
set_source_files_properties(${paf_jpeg_SOURCES} PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=32)
# libpng too (SNC's default budget), built with its NEON filters (configure's --enable-arm-neon:
# png_read_filter_row installs arm/filter_neon.S's functions for 3 and 4 bytes a pixel).
set_source_files_properties(${paf_png_SOURCES} PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=32
	COMPILE_DEFINITIONS "PNG_USER_CONFIG;PNG_ARM_NEON")
# giflib too (_GBA_NO_FILEIO: no DGifOpenFileName, DGifOpenFileHandle or DGifSlurp).
set_source_files_properties(${paf_gif_SOURCES} PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=32
	COMPILE_DEFINITIONS _GBA_NO_FILEIO)
# libtiff too, without its asserts.
set_source_files_properties(${paf_tiff_SOURCES} ${paf_tiff_CODECS} PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=32 COMPILE_DEFINITIONS NDEBUG)
# squish too.
set_source_files_properties(${paf_squish_SOURCES} ${paf_squish_API} PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=32 COMPILE_DEFINITIONS SQUISH_USE_NEON=1)
# zlib too; zutil.c without its allocator (zalloc.c has paf's).
set_source_files_properties(${paf_zlib_SOURCES} ${paf_zlib_INFFAST} ${PSP2_PAF_ZLIB_CHECKSUM}/checksum.c
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=32)
set_source_files_properties(${PSP2_PAF_ZLIB_UPSTREAM}/zutil.c PROPERTIES
	COMPILE_DEFINITIONS MY_ZCALLOC)

# Sony's dlmalloc inlined init_mparams, init_top, segment_holding and internal_mallinfo but not
# init_user_mstate: budgets 21 to 24 do that, 20 or less keeps internal_mallinfo out of line
# (2026-10-31).
set_source_files_properties("${paf_dlmalloc_source}" PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=21)

# CacheImage's destructor stays out of line in its subclass's and its own deleting destructors,
# while IsResourcePath is inlined: budget 16 does both, 12 and 20 do not (2026-10-31).
set_source_files_properties(src/misc/cache/cache_image.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=16)

# The debug keyboard and mouse inline their buttons' and pointers' constructors and updates
# (2026-11-06).
set_source_files_properties(src/debug_gui/keyboard.cpp src/debug_gui/mouse.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)

# ScreenSurface inlines its table lookups and GetRawContext but calls InitDepthSurface,
# CreateRenderTarget and its complete destructor: budgets 12 to 20 do that, 24 and 30 inline
# them (2026-11-02).
set_source_files_properties(src/graphics/surface/surface_screen.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=12)

# AttributedString inlines the list's erase and destructor and its destructor's body into D0 and
# D2, and calls ClearStyleRuns, its attribute templates and the list's insert: budget 30 with
# those three noinline does that; 20 keeps D1 out of D0 and D2, 12 calls erase (2026-11-02).
set_source_files_properties(src/graphics/text/attributed_string.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)

# InitText inlines both rasterizer factories (the emoji one too): budget 30 does that, 20 calls
# CreateEmojiFontRasterizer, 40 inlines StopTextThreads (2026-11-02).
set_source_files_properties(src/graphics/text/text_init.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
# FontRasterizerImage: the glyph map's find and operator[] inline, its frame helpers stay calls
set_source_files_properties(src/graphics/text/font_rasterizer_image.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)

# TextGraphics: budget 16 and up inline the list's erase into UpdateChars and the vector's
# destructor into the destructors; 12 and below call them (2026-11-02).
set_source_files_properties(src/graphics/text/text_graphics.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=20)

# TextLayout inlines the vectors' destructors into its own and the context's: budget 24 does that
# and keeps HitTestChar, SetSelectionPos and MoveCaretUp as Sony's; 20 or less calls the
# destructors, 30 inlines too much into the hit tests (2026-11-02).
set_source_files_properties(src/graphics/text/text_layout.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=24)
set_source_files_properties(src/graphics/text/text_queue.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=20)
set_source_files_properties(src/graphics/text/text_style.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=32)
set_source_files_properties(src/graphics/text/text_surface_cache.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)

# The file units (HttpFile, LocalFile, MemFile, OpenUrl) were written and matched at the C++
# units' budget, 30 (2026-10-31): LocalFile's constructors inline CreateImpl, its destructor Close and DeleteImpl.
set_source_files_properties(
	src/misc/file/httpfile.cpp src/misc/file/httpfile_reader.cpp src/misc/file/httpfile_range_reader.cpp
	src/misc/file/localfile.cpp src/misc/file/localfile_platform.cpp src/misc/file/memfile.cpp
	src/misc/file/openurl.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)

# paf::http::Transaction's base destructor calls its complete one, which inlines Destroy: budget 20
# does that, 30 copies the complete one (2026-10-31).
set_source_files_properties(src/http/http.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=20)

# The gesture listeners inline map::find, the erase by key into erase(iterator) and
# GestureListener::Detach: budgets 24 to 31 do (2026-10-31).
set_source_files_properties(src/misc/inputdevice/gesturelistener.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)

# motionsensor's, pad's, touchscreen's, btrm's, hidrm's and hidkeyboard's Update inline the timer list's erase and Unlock
# (2026-10-31).
set_source_files_properties(src/misc/inputdevice/motionsensor/motionsensor.cpp src/misc/inputdevice/pad/pad.cpp
	src/misc/inputdevice/touchscreen/touchscreen.cpp src/misc/inputdevice/btrm/btrm.cpp src/misc/inputdevice/hidrm/hidrm.cpp
	src/misc/inputdevice/hidkeyboard/hidkeyboard.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)

# Module inlines map's operator[] and the interface table's find (2026-10-31).
set_source_files_properties(src/misc/module/module.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)

# paf::system::SystemParam's constructor inlines ReadParamFlags (2026-10-31).
set_source_files_properties(src/system/system_param.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)

# paf::Timer's InitTimer inlines ResetTimer, the custom elastic curves their "in"
# curve but not the parabolic ones theirs (2026-10-31).
set_source_files_properties(src/misc/timer/timer.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=29)

# TextAutoScroll's destructor inlines vector<IDParam>'s and Update inlines Stop; the
# budgets 12 to 24 inline neither, 40 more than Sony (2026-11-06).
set_source_files_properties(src/widget/text_auto_scroll.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)

# The timer listeners inline list erase, the destructor into D0 and D2, and the list
# constructor and destructor into Init and Exit (2026-11-01).
set_source_files_properties(src/misc/timer/timerlistener.cpp src/misc/timer/timerlistenerlist.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)
set_source_files_properties(src/misc/timer/timerqueue.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=16)
set_source_files_properties(src/misc/timer/get_time.cpp src/misc/url/url.cpp src/misc/datetime/rtc.cpp src/misc/autotest_tty.cpp
	src/toplevel/framework.cpp src/toplevel/plugin.cpp src/versatileparam/resourceparam.cpp
	src/versatileparam/versatileparam.cpp src/versatileparam/visualparam.cpp
	src/resource/resource/resource_obj.cpp src/resource/resource/resource_obj_table.cpp
	src/graphics/arl/gxm/gxm_scene_stack.cpp src/graphics/arl/gxm/gxm_surface.cpp
	src/graphics/arl/gxm/gxm_texture.cpp src/graphics/arl/gxm/gxm_texture_gen.cpp
	src/graphics/arl/gxm/gxm_texture_load.cpp src/graphics/arl/gxm/gxm_arl_frontend.cpp
	src/graphics/arl/gxm/gxm_clear.cpp src/graphics/arl/gxm/gxm_framebuffer_copy.cpp
	src/graphics/arl/gxm/gxm_vertex_array.cpp src/graphics/arl/gxm/gxm_vertex_array_spec.cpp
	src/graphics/arl/gxm/gxm_default_textures.cpp src/graphics/arl/gxm/gxm_framebuffer_object.cpp src/graphics/drawobj/fft.cpp
	src/graphics/drawobj/default_shader.cpp src/graphics/surface/texture_format.cpp
	src/graphics/text/font_rasterizer.cpp
	src/graphics/text/font_rasterizer_pvf.cpp
	src/graphics/drawobj/draw_obj.cpp
	src/graphics/drawobj/bubble_obj.cpp src/graphics/drawobj/page_turn_obj.cpp
	src/graphics/drawobj/panel_obj.cpp
	src/graphics/drawobj/plane_obj.cpp
	src/graphics/drawobj/text_obj.cpp
	src/graphics/graphmem/graphmem.cpp
	src/graphics/gutil.cpp
	src/graphics/surface/surface.cpp src/graphics/surface/surface_base.cpp src/graphics/surface/surface_pool.cpp
	src/graphics/surface/surface_pool_allocator.cpp src/graphics/surface/surface_display.cpp src/graphics/surface/surface_texture.cpp
	PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)

# The shader objects keep vector<uint8_t>'s copy constructor out of line in the binary
# loaders, which 30 inlines (2026-11-01).
set_source_files_properties(src/graphics/arl/gxm/gxm_shader.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=24)

# PropertyList inlines the value map's operator[] and StringElement::GetString but keeps the
# element map's operator[] out of line: budget 24 does since map's const find is defined out of
# the class (16 did before; 8 and 30 do not) (2026-11-01).
set_source_files_properties(src/common/property_list.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=24)
# FormatString and SetFormattedString inline vector<char>'s destructor from budget 12;
# 30 also inlines string_util::mapping's callees, which Sony calls (2026-11-01).
set_source_files_properties(src/common/string_util.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=12)

# The PVF font cache inlines initAllCacheSlots into myPvfCache_new and the slot helpers into
# freeAllCacheSlots, which stays a call: budgets 12 to 30 all do that (2026-11-06).
set_source_files_properties(src/graphics/text/fontcache.c PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=12)

# Sony inlined TextureOps::IsFlipped into the operations of its file and kept it out of line
# for its other callers (2026-11-06)
set_source_files_properties(src/graphics/drawobj/texture_ops.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=30)

# The custom trail's SharedPtr deleter inlines the outline's vector destructor at 12, as Sony's does (2026-11-06).
set_source_files_properties(src/graphics/drawobj/custom_trail.cpp PROPERTIES COMPILE_OPTIONS -Xautoinlinesize=12)
