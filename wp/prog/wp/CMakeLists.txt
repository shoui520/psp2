# Welcome Park main executable (pd0:app/NPXS10007/eboot.bin)
enable_language(CXX)

set(WP_OPENCV_DIR "${PSP2_SRC}/contrib/opencv-2.1.0")
set(WP_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../..")

file(READ "${WP_OPENCV_DIR}/3rdparty/flann/algorithms/kmeans_index.h" _WP_KMEANS_H)
string(REPLACE "void centers_init()" "inline void centers_init()" _WP_KMEANS_H "${_WP_KMEANS_H}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/flann_kmeans_index_inline.h" "${_WP_KMEANS_H}")

set(WP_OPENCV_SOURCES
	# Vendored pristine OpenCV 2.1.0
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvtables.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvcolor.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxconvert.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxarithm.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxmathfuncs.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxcopy.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxdrawing.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxmatrix.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxdatastructs.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxarray.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvmoments.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvthresh.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvshapedescr.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvimgwarp.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvutils.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvrotcalipers.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvapprox.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvconvhull.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvderiv.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvaccum.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvmorph.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvsmooth.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvtemplmatch.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxdxt.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxstat.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxtables.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvfilter.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvmatchcontours.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxmatmul.cpp
	# Sony-patched copies (debug allocator hooks & throw delta in cv::error)
	${WP_ROOT_DIR}/opencv_compat/cxalloc.cpp
	${WP_ROOT_DIR}/opencv_compat/cxsystem.cpp
	${WP_ROOT_DIR}/opencv_compat/cvcontours.cpp
	${WP_ROOT_DIR}/opencv_compat/cxflann.cpp
	${WP_ROOT_DIR}/opencv_compat/flann.cpp
	${WP_OPENCV_DIR}/3rdparty/flann/algorithms/dist.cpp
	${WP_ROOT_DIR}/opencv_compat/flann_index_testing.cpp
	${WP_ROOT_DIR}/opencv_compat/flann_logger.cpp
	${WP_ROOT_DIR}/opencv_compat/flann_random.cpp
	${WP_ROOT_DIR}/opencv_compat/flann_saving.cpp
)

set(WP_SHADER_DIR "${WP_ROOT_DIR}/prog/graphics/shader")
set(WP_SHADER_MANIFEST "${WP_SHADER_DIR}/wp_shaders.json")
set(WP_EMBEDDED_SHADERS_C "${CMAKE_CURRENT_BINARY_DIR}/wp_embedded_shaders.c")
set(WP_EMBEDDED_SHADERS_H "${CMAKE_CURRENT_BINARY_DIR}/wp_embedded_shaders.h")
file(GLOB WP_SHADER_CG_FILES "${WP_SHADER_DIR}/*.cg")
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_custom_command(
	OUTPUT "${WP_EMBEDDED_SHADERS_C}" "${WP_EMBEDDED_SHADERS_H}"
	COMMAND "${Python3_EXECUTABLE}" -I "${WP_ROOT_DIR}/tools/wp_cgc.py" embed-bundle
		"${WP_SHADER_MANIFEST}"
		--out-c "${WP_EMBEDDED_SHADERS_C}"
		--out-h "${WP_EMBEDDED_SHADERS_H}"
		--work-dir "${CMAKE_CURRENT_BINARY_DIR}/wp_gxp"
	DEPENDS "${WP_SHADER_MANIFEST}" ${WP_SHADER_CG_FILES} "${WP_ROOT_DIR}/tools/wp_cgc.py"
	COMMENT "Compiling Welcome Park Cg shaders with SDK 0.996 psp2cgc.exe"
)

psp2_module(pd0_app_NPXS10007_eboot KIND user COMPILER snc SOURCES
	${WP_EMBEDDED_SHADERS_C}
	${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/crt0_main.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/deflt.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/gziphdr.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/deflate.S
	${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/deflate_stream.S
	${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/deflate_common.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/avplayer_api.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/avplayer_core.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/avplayer_mp4.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/avplayer_dec.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/avplayer_pool.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/avplayer_util.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/png.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/common/src/sh_heap.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/common/src/sh_sync_obj.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/common/src/wp_timer.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/common/src/wp_job_queue.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/control/touch/src/touch_sys.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/surface_psp2.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/depthstencil_surface_psp2.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/clear_obj.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/display_buffers_psp2.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/shd_patcher.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/vrm_admin.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/gxm_cmd_exec.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/wp_math.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/wp_font.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/wp_camera.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/wp_render_target.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/render_light_source.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/render_params.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/render_queue.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/render_system.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/sound/src/snd_sys.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/sound/src/sndx_helpers.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/sound/src/sndx_libc.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/sound/src/sndx_log.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/sound/src/sndx_system.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/sound/src/sndx_resource.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/sound/src/sndx_instance.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/sound/src/sndx_stream.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/sound/src/sndx_player.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/sound/src/sndx_player_wave.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/sound/src/sndx_player_sequence.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/sound/src/sndx_buss_fx.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/sound/src/sndx_engine_sas2_psp2.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/sound/src/sndx_sas.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/sound/src/sndx_fx_synth.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/sound/src/sndx_audioout_psp2.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/sound/src/sndxs_file_system.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/sound/src/sndxs_file_instance.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/sound/src/sndxs_file_request.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/sound/src/sndx_builder.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/model_resources.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/model_pose.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/model_extra.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/model_shader.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/model_define.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_mutex.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_memory.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_material.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_object_extra.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_file.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_helpers.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_helpers2.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_anim_blend.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_display.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_input_tracker.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_savedata.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_system_helpers.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_trophy.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_sound.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_random.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/text_window.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_bpm_loader.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_bpm_memory.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_bpm_path.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_bpm_archive.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_bpm_locale.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_bpm_stream.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_gui_panel.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_gui_widgets.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_gui_font_pool.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_gui_audio.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/wp_gui_material.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_canvas.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_fade.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/app_scene.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/avplayer/src/avplayer_seq.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/menu/src/menu.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/topmenuseq/src/top_icon_ball.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/topmenuseq/src/top_obj.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/topmenuseq/src/top_globe.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/topmenuseq/src/top_globe_model.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/topmenuseq/src/pict.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/topmenuseq/src/opening.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/topmenuseq/src/topmenu2_seq.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/boundwave/src/boundwave_seq.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/survival/src/survival_seq.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/firsttouch/src/firsttouch_seq.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/firsttouch/src/firsttouch_stage.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/firsttouch/src/firsttouch_timer.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/firsttouch/src/btouch_phase.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/firsttouch/src/btouch_ring.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/firsttouch/src/firsttouch_hand.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/firsttouch/src/flick_phase.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/firsttouch/src/flick_stage.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/firsttouch/src/tap_phase.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/slide/src/slide_seq.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/cdialog/src/cdialog.cpp
	${WP_OPENCV_SOURCES}
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${PSP2_SRC}/toolchains/libsnc/pure_virt.c
	${WP_ROOT_DIR}/opencv_compat/wp_error.cpp
)

set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/crt0_main.c PROPERTIES
	COMPILE_OPTIONS "-Xblxcall=1")

set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/deflt.c PROPERTIES
	COMPILE_OPTIONS "-O1")

set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/gziphdr.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-Os;-fno-stack-protector")

set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/png.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-Os;-fno-stack-protector")

set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/deflate_common.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-Os;-fno-stack-protector;-fno-move-loop-invariants")

set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i64ops.c PROPERTIES
	COMPILE_DEFINITIONS "LIBSNC_0996")

target_include_directories(pd0_app_NPXS10007_eboot BEFORE PRIVATE
	"${CMAKE_CURRENT_BINARY_DIR}"
	"${WP_ROOT_DIR}/prog/common/inc"
	"${WP_ROOT_DIR}/prog/control/touch/inc"
	"${WP_ROOT_DIR}/prog/graphics/inc"
	"${WP_ROOT_DIR}/prog/sound/inc"
	"${WP_ROOT_DIR}/prog/app/inc"
	"${WP_ROOT_DIR}/prog/app/cdialog/inc"
	"${WP_ROOT_DIR}/prog/app/menu/inc"
	"${WP_ROOT_DIR}/prog/app/firsttouch/inc"
	"${WP_ROOT_DIR}/prog/app/boundwave/inc"
	"${WP_ROOT_DIR}/prog/app/survival/inc"
	"${WP_ROOT_DIR}/prog/app/slide/inc"
	"${WP_ROOT_DIR}/prog/app/topmenuseq/inc"
	"${WP_ROOT_DIR}/opencv_compat"
	"${WP_OPENCV_DIR}/include"
	"${WP_OPENCV_DIR}/include/opencv"
	"${WP_OPENCV_DIR}/3rdparty"
	"${WP_OPENCV_DIR}/3rdparty/include"
	"${WP_OPENCV_DIR}/3rdparty/flann"
	"${WP_OPENCV_DIR}/3rdparty/flann/algorithms"
	"${WP_OPENCV_DIR}/3rdparty/flann/nn"
	"${WP_OPENCV_DIR}/3rdparty/flann/util"
	"${WP_OPENCV_DIR}/src/cxcore"
	"${WP_OPENCV_DIR}/src/cv"
)

target_compile_definitions(pd0_app_NPXS10007_eboot PRIVATE
	NDEBUG
	PSP2_STRIP_UNUSED
	CVAPI_EXPORTS
	HAVE_ALLOCA_H=0
)

set_source_files_properties(${WP_OPENCV_SOURCES} PROPERTIES
	COMPILE_OPTIONS "-Xfastmath=1")

set_source_files_properties(${WP_ROOT_DIR}/opencv_compat/cxsystem.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cxcore/cxsystem.cpp\"")
set_source_files_properties(${WP_ROOT_DIR}/opencv_compat/cvcontours.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cv/cvcontours.cpp\"")
set_source_files_properties(${WP_ROOT_DIR}/opencv_compat/cxflann.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cxcore/cxflann.cpp\"")
set_source_files_properties(${WP_ROOT_DIR}/opencv_compat/flann.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/3rdparty/flann/flann.cpp\"")
set_source_files_properties(${WP_OPENCV_DIR}/3rdparty/flann/algorithms/dist.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/3rdparty/flann/algorithms/dist.cpp\"")
set_source_files_properties(${WP_ROOT_DIR}/opencv_compat/flann_index_testing.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/3rdparty/flann/nn/index_testing.cpp\"")
set_source_files_properties(${WP_ROOT_DIR}/opencv_compat/flann_logger.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/3rdparty/flann/util/logger.cpp\"")
set_source_files_properties(${WP_ROOT_DIR}/opencv_compat/flann_random.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/3rdparty/flann/util/random.cpp\"")
set_source_files_properties(${WP_ROOT_DIR}/opencv_compat/flann_saving.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/3rdparty/flann/util/saving.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvthresh.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cv/cvthresh.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvmoments.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cv/cvmoments.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvshapedescr.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cv/cvshapedescr.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvimgwarp.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cv/cvimgwarp.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvcolor.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cv/cvcolor.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxarithm.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cxcore/cxarithm.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxconvert.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cxcore/cxconvert.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxmathfuncs.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cxcore/cxmathfuncs.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxdrawing.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cxcore/cxdrawing.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxmatrix.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cxcore/cxmatrix.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxdatastructs.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cxcore/cxdatastructs.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxarray.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cxcore/cxarray.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvutils.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cv/cvutils.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvrotcalipers.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cv/cvrotcalipers.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvapprox.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cv/cvapprox.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvconvhull.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cv/cvconvhull.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvderiv.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cv/cvderiv.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvaccum.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cv/cvaccum.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvmorph.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cv/cvmorph.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvsmooth.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cv/cvsmooth.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvtemplmatch.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cv/cvtemplmatch.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxdxt.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cxcore/cxdxt.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxstat.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cxcore/cxstat.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvfilter.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cv/cvfilter.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvmatchcontours.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cv/cvmatchcontours.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxmatmul.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cxcore/cxmatmul.cpp\"")

set_source_files_properties(${WP_ROOT_DIR}/opencv_compat/wp_error.cpp PROPERTIES
	COMPILE_OPTIONS "-Xblxcall=1")

set_source_files_properties(
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/render_system.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/render_queue.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/render_params.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/model_define.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_object_extra.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_file.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_savedata.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_trophy.cpp
	PROPERTIES COMPILE_OPTIONS "-O3")

set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_anim_blend.cpp PROPERTIES
	COMPILE_OPTIONS "-Xthumb=0")
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_bpm_locale.cpp PROPERTIES
	COMPILE_OPTIONS "-Xinlinesize=300;-Xinlinemaxsize=1200")

set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_mutex.cpp PROPERTIES
	COMPILE_OPTIONS "-O0")

set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_random.cpp PROPERTIES
	COMPILE_OPTIONS "-O1")

target_link_options(pd0_app_NPXS10007_eboot PRIVATE -Wl,--gc-sections)
