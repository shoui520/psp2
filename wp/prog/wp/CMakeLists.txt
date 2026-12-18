# Welcome Park main executable (pd0:app/NPXS10007/eboot.bin)
enable_language(CXX)

set(WP_OPENCV_DIR "${PSP2_SRC}/contrib/opencv-2.1.0")
set(WP_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../..")

set(WP_OPENCV_SOURCES
	# Vendored pristine OpenCV 2.1.0
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvtables.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvcolor.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxconvert.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxarithm.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxmathfuncs.cpp
	# Sony-patched copy (throw delta in cv::error)
	${WP_ROOT_DIR}/opencv_compat/cxsystem.cpp
)

psp2_module(pd0_app_NPXS10007_eboot KIND user COMPILER snc SOURCES
	${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/crt0_main.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/deflt.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/common/src/sh_heap.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/common/src/sh_sync_obj.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/control/touch/src/touch_sys.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/surface_psp2.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/depthstencil_surface_psp2.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/clear_obj.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/display_buffers_psp2.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/shd_patcher.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/vrm_admin.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/wp_math.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/wp_font.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/wp_camera.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/wp_render_target.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/sound/src/snd_sys.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/sound/src/sndx_buss_fx.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/model_resources.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/model_pose.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/render_system.cpp
	${WP_OPENCV_SOURCES}
	${PSP2_SRC}/toolchains/libsnc/i64ops.c
	${PSP2_SRC}/toolchains/libsnc/i32ops.c
	${PSP2_SRC}/toolchains/libsnc/aeabi_div0.c
	${PSP2_SRC}/toolchains/libsnc/pure_virt.c
)

set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/crt0_main.c PROPERTIES
	COMPILE_OPTIONS "-Xblxcall=1")

set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/deflt.c PROPERTIES
	COMPILE_OPTIONS "-O1")

set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i64ops.c PROPERTIES
	COMPILE_DEFINITIONS "LIBSNC_0996")

target_include_directories(pd0_app_NPXS10007_eboot BEFORE PRIVATE
	"${WP_ROOT_DIR}/prog/common/inc"
	"${WP_ROOT_DIR}/prog/control/touch/inc"
	"${WP_ROOT_DIR}/prog/graphics/inc"
	"${WP_ROOT_DIR}/prog/sound/inc"
	"${WP_ROOT_DIR}/prog/app/inc"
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
set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/render_system.cpp PROPERTIES
	COMPILE_OPTIONS "-O3")


target_link_options(pd0_app_NPXS10007_eboot PRIVATE -Wl,--gc-sections)
