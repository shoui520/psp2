# Welcome Park main executable (pd0:app/NPXS10007/eboot.bin)
# Sources live in wp/prog/{app,common,control,graphics,np,sound,HelloFace_110511},
# static helpers in wp/{sdk,avplayer,sndx,libpk}, and pristine OpenCV 2.1.0 + FLANN
# in contrib/opencv-2.1.0/.

enable_language(CXX)
set(WP_OPENCV_DIR "${PSP2_SRC}/contrib/opencv-2.1.0")
set(WP_ROOT_DIR "${CMAKE_CURRENT_LIST_DIR}/../..")

set(WP_EBOOT_SOURCES
	# 0.996 static SDK / runtime / helpers
	"${WP_ROOT_DIR}/sdk/crt0_main.c"
	"${WP_ROOT_DIR}/sdk/runtime.c"
	"${WP_ROOT_DIR}/sdk/cxxabi_rtti.cpp"
	"${WP_ROOT_DIR}/sdk/eboot_cxx_compat.cpp"
	"${WP_ROOT_DIR}/sdk/deflt.c"
	"${WP_ROOT_DIR}/sdk/png_dec.c"
	"${WP_ROOT_DIR}/sdk/mt19937.c"

	# 0.996 static libSceAvPlayer, SoundX, and libPK
	"${WP_ROOT_DIR}/avplayer/avplayer.cpp"
	"${WP_ROOT_DIR}/sndx/sndx_system.c"
	"${WP_ROOT_DIR}/sndx/sndx_builder.c"
	"${WP_ROOT_DIR}/libpk/pk_core.cpp"

	# Welcome Park core engine (wp/prog/*)
	"${WP_ROOT_DIR}/prog/common/src/sh_heap.cpp"
	"${WP_ROOT_DIR}/prog/common/src/sh_sync_obj.cpp"
	"${WP_ROOT_DIR}/prog/common/src/file_sys.cpp"
	"${WP_ROOT_DIR}/prog/control/touch/src/touch_sys.cpp"
	"${WP_ROOT_DIR}/prog/graphics/src/vrm_admin.cpp"
	"${WP_ROOT_DIR}/prog/graphics/src/surface_psp2.cpp"
	"${WP_ROOT_DIR}/prog/graphics/src/depthstencil_surface_psp2.cpp"
	"${WP_ROOT_DIR}/prog/graphics/src/display_buffers_psp2.cpp"
	"${WP_ROOT_DIR}/prog/graphics/src/shd_patcher.cpp"
	"${WP_ROOT_DIR}/prog/graphics/src/clear_obj.cpp"
	"${WP_ROOT_DIR}/prog/sound/src/snd_sys.cpp"
	"${WP_ROOT_DIR}/prog/np/src/trophy.cpp"

	# Welcome Park application, menus, and minigames
	"${WP_ROOT_DIR}/prog/app/motctrl/src/motctrl.cpp"
	"${WP_ROOT_DIR}/prog/app/chara/src/chara.cpp"
	"${WP_ROOT_DIR}/prog/app/cdialog/src/cdialog.cpp"
	"${WP_ROOT_DIR}/prog/app/menu/src/menu.cpp"
	"${WP_ROOT_DIR}/prog/app/avplayer/src/avplayer_seq.cpp"
	"${WP_ROOT_DIR}/prog/app/firsttouch/src/btouch_ring.cpp"
	"${WP_ROOT_DIR}/prog/app/firsttouch/src/btouch_phase.cpp"
	"${WP_ROOT_DIR}/prog/app/survival/src/survival_seq.cpp"
	"${WP_ROOT_DIR}/prog/app/photopazzle/src/photopazzle_seq.cpp"
	"${WP_ROOT_DIR}/prog/app/boundwave/src/boundwave_seq.cpp"
	"${WP_ROOT_DIR}/prog/app/topmenuseq/src/pict.cpp"
	"${WP_ROOT_DIR}/prog/app/topmenuseq/src/topmenu2_seq.cpp"

	# HelloFace minigame (OpenCV 2.1.0 + FLANN)
	"${WP_ROOT_DIR}/prog/HelloFace_110511/src/bpm_archive.cpp"
	"${WP_ROOT_DIR}/prog/HelloFace_110511/src/face_detector.cpp"
	"${WP_ROOT_DIR}/prog/HelloFace_110511/src/hello_face_seq.cpp"

	# Vendored pristine OpenCV 2.1.0 + bundled FLANN
	"${WP_OPENCV_DIR}/3rdparty/flann/algorithms/dist.cpp"
	"${WP_OPENCV_DIR}/3rdparty/flann/flann.cpp"
	"${WP_OPENCV_DIR}/3rdparty/flann/nn/index_testing.cpp"
	"${WP_OPENCV_DIR}/3rdparty/flann/util/logger.cpp"
	"${WP_OPENCV_DIR}/3rdparty/flann/util/random.cpp"
	"${WP_OPENCV_DIR}/3rdparty/flann/util/saving.cpp"
	"${WP_OPENCV_DIR}/src/cxcore/cxalloc.cpp"
	"${WP_OPENCV_DIR}/src/cxcore/cxarithm.cpp"
	"${WP_OPENCV_DIR}/src/cxcore/cxarray.cpp"
	"${WP_OPENCV_DIR}/src/cxcore/cxconvert.cpp"
	"${WP_OPENCV_DIR}/src/cxcore/cxcopy.cpp"
	"${WP_OPENCV_DIR}/src/cxcore/cxdatastructs.cpp"
	"${WP_OPENCV_DIR}/src/cxcore/cxdrawing.cpp"
	"${WP_OPENCV_DIR}/src/cxcore/cxdxt.cpp"
	"${WP_OPENCV_DIR}/src/cxcore/cxflann.cpp"
	"${WP_OPENCV_DIR}/src/cxcore/cxmathfuncs.cpp"
	"${WP_OPENCV_DIR}/src/cxcore/cxmatmul.cpp"
	"${WP_OPENCV_DIR}/src/cxcore/cxmatrix.cpp"
	"${WP_OPENCV_DIR}/src/cxcore/cxstat.cpp"
	"${WP_OPENCV_DIR}/src/cxcore/cxsystem.cpp"
	"${WP_OPENCV_DIR}/src/cxcore/cxtables.cpp"
	"${WP_OPENCV_DIR}/src/cv/cvaccum.cpp"
	"${WP_OPENCV_DIR}/src/cv/cvapprox.cpp"
	"${WP_OPENCV_DIR}/src/cv/cvcanny.cpp"
	"${WP_OPENCV_DIR}/src/cv/cvcolor.cpp"
	"${WP_OPENCV_DIR}/src/cv/cvcontours.cpp"
	"${WP_OPENCV_DIR}/src/cv/cvconvhull.cpp"
	"${WP_OPENCV_DIR}/src/cv/cvderiv.cpp"
	"${WP_OPENCV_DIR}/src/cv/cvfilter.cpp"
	"${WP_OPENCV_DIR}/src/cv/cvimgwarp.cpp"
	"${WP_OPENCV_DIR}/src/cv/cvmatchcontours.cpp"
	"${WP_OPENCV_DIR}/src/cv/cvmoments.cpp"
	"${WP_OPENCV_DIR}/src/cv/cvmorph.cpp"
	"${WP_OPENCV_DIR}/src/cv/cvrotcalipers.cpp"
	"${WP_OPENCV_DIR}/src/cv/cvshapedescr.cpp"
	"${WP_OPENCV_DIR}/src/cv/cvsmooth.cpp"
	"${WP_OPENCV_DIR}/src/cv/cvtables.cpp"
	"${WP_OPENCV_DIR}/src/cv/cvtemplmatch.cpp"
	"${WP_OPENCV_DIR}/src/cv/cvthresh.cpp"
	"${WP_OPENCV_DIR}/src/cv/cvutils.cpp"
)

if(COMMAND wp_module)
	set(_wp_tgt wp_eboot)
	wp_module(${_wp_tgt} KIND user COMPILER snc SELF_NAME eboot.bin SOURCES ${WP_EBOOT_SOURCES})
else()
	set(_wp_tgt pd0_app_NPXS10007_eboot)
	psp2_module(${_wp_tgt} KIND user COMPILER snc SOURCES ${WP_EBOOT_SOURCES})
endif()

target_include_directories(${_wp_tgt} BEFORE PRIVATE
	$<$<COMPILE_LANGUAGE:CXX>:$ENV{PSP2_SDK}/target/include>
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
	"${WP_ROOT_DIR}/include"
	"${WP_ROOT_DIR}/sdk"
	"${WP_ROOT_DIR}/avplayer"
	"${WP_ROOT_DIR}/sndx"
	"${WP_ROOT_DIR}/libpk"
	"${WP_ROOT_DIR}/prog/common/inc"
	"${WP_ROOT_DIR}/prog/control/touch/inc"
	"${WP_ROOT_DIR}/prog/graphics/inc"
	"${WP_ROOT_DIR}/prog/sound/inc"
	"${WP_ROOT_DIR}/prog/np/inc"
	"${WP_ROOT_DIR}/prog/app/motctrl/inc"
	"${WP_ROOT_DIR}/prog/app/chara/inc"
	"${WP_ROOT_DIR}/prog/app/cdialog/inc"
	"${WP_ROOT_DIR}/prog/app/menu/inc"
	"${WP_ROOT_DIR}/prog/app/avplayer/inc"
	"${WP_ROOT_DIR}/prog/app/firsttouch/inc"
	"${WP_ROOT_DIR}/prog/app/survival/inc"
	"${WP_ROOT_DIR}/prog/app/photopazzle/inc"
	"${WP_ROOT_DIR}/prog/app/boundwave/inc"
	"${WP_ROOT_DIR}/prog/app/topmenuseq/inc"
	"${WP_ROOT_DIR}/prog/HelloFace_110511/inc"
)

target_compile_definitions(${_wp_tgt} PRIVATE
	PSP2_STRIP_UNUSED
	CVAPI_EXPORTS
	HAVE_ALLOCA_H=0
)

target_compile_options(${_wp_tgt} PRIVATE
	$<$<COMPILE_LANGUAGE:CXX>:-Xc+=exceptions>
)

target_link_options(${_wp_tgt} PRIVATE -Wl,--gc-sections)
