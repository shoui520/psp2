# Welcome Park main executable (pd0:app/NPXS10007/eboot.bin)
enable_language(CXX)

set(WP_OPENCV_DIR "${PSP2_SRC}/contrib/opencv-2.1.0")
set(WP_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../..")

file(READ "${WP_OPENCV_DIR}/3rdparty/flann/algorithms/kmeans_index.h" _WP_KMEANS_H)
string(REPLACE "void centers_init()" "inline void centers_init()" _WP_KMEANS_H "${_WP_KMEANS_H}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/flann_kmeans_index_inline.h" "${_WP_KMEANS_H}")
file(READ "${WP_OPENCV_DIR}/3rdparty/flann/algorithms/autotuned_index.h" _WP_AUTOTUNED_H)
string(REPLACE
	"bestParams = new KMeansIndexParams(kmeansCost.second);\n            bestCost = kmeansCost.first.totalCost;"
	"bestParams = new KMeansIndexParams(kmeansCost.second);\n            printf(\"---------------- BINGO 1 ! -----------------\\n\");\n            bestCost = kmeansCost.first.totalCost;"
	_WP_AUTOTUNED_H "${_WP_AUTOTUNED_H}")
string(REPLACE
	"bestParams = new KDTreeIndexParams(kdtreeCost.second);\n            bestCost = kdtreeCost.first.totalCost;"
	"bestParams = new KDTreeIndexParams(kdtreeCost.second);\n            printf(\"---------------- BINGO 2 ! -----------------\\n\");\n            bestCost = kdtreeCost.first.totalCost;"
	_WP_AUTOTUNED_H "${_WP_AUTOTUNED_H}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/flann_autotuned_index.h" "${_WP_AUTOTUNED_H}")

file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/opencv_inc/flann")
file(READ "${WP_OPENCV_DIR}/3rdparty/flann/flann.h" _WP_FLANN_H)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/opencv_inc/flann.h" "${_WP_FLANN_H}")
file(READ "${WP_OPENCV_DIR}/3rdparty/flann/flann.hpp" _WP_FLANN_HPP)
string(REPLACE "throw FLANNException(\"I don't know which index to load\");" "" _WP_FLANN_HPP "${_WP_FLANN_HPP}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/opencv_inc/flann/flann.hpp" "${_WP_FLANN_HPP}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/opencv_inc/flann.hpp" "${_WP_FLANN_HPP}")

# Sony's Welcome Park redirects OpenCV cvAlloc/cvFree_/fastMalloc/fastFree to cvAllocDebug/cvFreeDebug
# in the headers so every call site passes (__FILE__, __LINE__) directly. Generate build-dir headers
# so contrib/opencv-2.1.0/ remains 100% pristine.
file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/opencv_inc/opencv")
file(READ "${WP_OPENCV_DIR}/include/opencv/cv.h" _WP_CV_H)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/opencv_inc/opencv/cv.h" "${_WP_CV_H}")

file(READ "${WP_OPENCV_DIR}/include/opencv/cxcore.h" _WP_CXCORE_H)
string(REPLACE "CVAPI(void*)  cvAlloc( size_t size );"
	"#include \"cxalloc_compat.h\"\n#define cvAlloc(size) cvAllocDebug(16, (size), __FILE__, __LINE__)"
	_WP_CXCORE_H "${_WP_CXCORE_H}")
string(REPLACE "CVAPI(void)   cvFree_( void* ptr );"
	"#define cvFree_(ptr) cvFreeDebug((ptr), __FILE__, __LINE__)"
	_WP_CXCORE_H "${_WP_CXCORE_H}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/opencv_inc/opencv/cxcore.h" "${_WP_CXCORE_H}")

file(READ "${WP_OPENCV_DIR}/include/opencv/cxcore.hpp" _WP_CXCORE_HPP)
string(REPLACE "CV_EXPORTS void* fastMalloc(size_t);"
	"#define fastMalloc(size) ::cvAllocDebug(16, (size), __FILE__, __LINE__)"
	_WP_CXCORE_HPP "${_WP_CXCORE_HPP}")
string(REPLACE "CV_EXPORTS void fastFree(void* ptr);"
	"#define fastFree(ptr) ::cvFreeDebug((ptr), __FILE__, __LINE__)"
	_WP_CXCORE_HPP "${_WP_CXCORE_HPP}")
string(REPLACE "void copyTo(vector<_Tp>& vec, const Range& range=Range::all()) const;"
	"__attribute__((always_inline)) void copyTo(vector<_Tp>& vec, const Range& range=Range::all()) const;"
	_WP_CXCORE_HPP "${_WP_CXCORE_HPP}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/opencv_inc/opencv/cxcore.hpp" "${_WP_CXCORE_HPP}")

file(READ "${WP_OPENCV_DIR}/include/opencv/cxmat.hpp" _WP_CXMAT_HPP)
string(REPLACE "inline Mat::Mat(int _rows, int _cols, int _type)"
	"inline __attribute__((always_inline)) Mat::Mat(int _rows, int _cols, int _type)"
	_WP_CXMAT_HPP "${_WP_CXMAT_HPP}")
string(REPLACE "static inline Mat cvarrToMat(const CvArr* arr, bool copyData=false,"
	"static __attribute__((noinline)) Mat cvarrToMat(const CvArr* arr, bool copyData=false,"
	_WP_CXMAT_HPP "${_WP_CXMAT_HPP}")
string(REPLACE "inline void Mat::create(int _rows, int _cols, int _type)"
	"#ifdef WP_NOINLINE_MAT_CREATE\ninline __attribute__((noinline)) void Mat::create(int _rows, int _cols, int _type)\n#else\ninline void Mat::create(int _rows, int _cols, int _type)\n#endif"
	_WP_CXMAT_HPP "${_WP_CXMAT_HPP}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/opencv_inc/opencv/cxmat.hpp" "${_WP_CXMAT_HPP}")

file(READ "${WP_OPENCV_DIR}/include/opencv/cxoperations.hpp" _WP_CXOPERATIONS_HPP)
string(REPLACE "template<typename _Tp> inline void Seq<_Tp>::copyTo(vector<_Tp>& vec, const Range& range) const"
	"template<typename _Tp> inline __attribute__((always_inline)) void Seq<_Tp>::copyTo(vector<_Tp>& vec, const Range& range) const"
	_WP_CXOPERATIONS_HPP "${_WP_CXOPERATIONS_HPP}")
string(REPLACE "static inline void scalarToRawData(const Scalar& s, void* buf, int type, int unroll_to=0)"
	"static __attribute__((noinline)) void scalarToRawData(const Scalar& s, void* buf, int type, int unroll_to=0)"
	_WP_CXOPERATIONS_HPP "${_WP_CXOPERATIONS_HPP}")
string(REPLACE "template<typename _Tp> template<typename T2> inline void Scalar_<_Tp>::convertTo(T2* buf, int cn, int unroll_to) const"
	"#ifdef WP_NOINLINE_SCALAR_CONVERT\ntemplate<typename _Tp> template<typename T2> __attribute__((noinline)) void Scalar_<_Tp>::convertTo(T2* buf, int cn, int unroll_to) const\n#else\ntemplate<typename _Tp> template<typename T2> inline void Scalar_<_Tp>::convertTo(T2* buf, int cn, int unroll_to) const\n#endif"
	_WP_CXOPERATIONS_HPP "${_WP_CXOPERATIONS_HPP}")
string(REPLACE "template<typename _Tp> inline Seq<_Tp>::Seq( const CvSeq* _seq ) : seq((CvSeq*)_seq)"
	"#ifdef WP_NOINLINE_SEQ_CTOR\ntemplate<typename _Tp> __attribute__((noinline)) Seq<_Tp>::Seq( const CvSeq* _seq ) : seq((CvSeq*)_seq)\n#else\ntemplate<typename _Tp> inline Seq<_Tp>::Seq( const CvSeq* _seq ) : seq((CvSeq*)_seq)\n#endif"
	_WP_CXOPERATIONS_HPP "${_WP_CXOPERATIONS_HPP}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/opencv_inc/opencv/cxoperations.hpp" "${_WP_CXOPERATIONS_HPP}")

if(DEFINED ENV{PSP2_SDK_0996} AND EXISTS "$ENV{PSP2_SDK_0996}/target/include/vector")
	file(READ "$ENV{PSP2_SDK_0996}/target/include/vector" _WP_STL_VECTOR)
	string(REPLACE "\tvoid reserve(size_type _Count)"
		"#ifdef WP_NOINLINE_VECTOR_RESERVE\n\t__attribute__((noinline)) void reserve(size_type _Count)\n#else\n\tvoid reserve(size_type _Count)\n#endif"
		_WP_STL_VECTOR "${_WP_STL_VECTOR}")
	string(REGEX REPLACE "\tvoid resize\\(size_type _Newsize\\)\r?\n"
		"#ifdef WP_NOINLINE_VECTOR_RESIZE1\n\t__attribute__((noinline)) void resize(size_type _Newsize)\n#else\n\tvoid resize(size_type _Newsize)\n#endif\n"
		_WP_STL_VECTOR "${_WP_STL_VECTOR}")
	string(REPLACE "\tvoid resize(size_type _Newsize, _Ty _Val)"
		"#ifdef WP_NOINLINE_VECTOR_RESIZE2\n\t__attribute__((noinline)) void resize(size_type _Newsize, _Ty _Val)\n#else\n\tvoid resize(size_type _Newsize, _Ty _Val)\n#endif"
		_WP_STL_VECTOR "${_WP_STL_VECTOR}")
	string(REPLACE "\tvoid _Insert_n(iterator _Where,"
		"#ifdef WP_NOINLINE_VECTOR_RESIZE2\n\t__attribute__((always_inline)) void _Insert_n(iterator _Where,\n#else\n\tvoid _Insert_n(iterator _Where,\n#endif"
		_WP_STL_VECTOR "${_WP_STL_VECTOR}")
	string(REGEX REPLACE "\tvector\\(\\)\r?\n\t\t: _Mybase\\(\\)"
		"#ifdef WP_NOINLINE_VECTOR_CTOR\n\t__attribute__((noinline)) vector()\n#else\n\tvector()\n#endif\n\t\t: _Mybase()"
		_WP_STL_VECTOR "${_WP_STL_VECTOR}")
	file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/opencv_inc/vector" "${_WP_STL_VECTOR}")
endif()
if(DEFINED ENV{PSP2_SDK_0996} AND EXISTS "$ENV{PSP2_SDK_0996}/target/include/utility")
	file(READ "$ENV{PSP2_SDK_0996}/target/include/utility" _WP_STL_UTILITY)
	string(REPLACE "\ttypedef _Ty2 second_type;"
		"\ttypedef _Ty2 second_type;\n#ifdef WP_NOINLINE_PAIR_DTOR\n\t__attribute__((noinline)) ~pair() {}\n#endif"
		_WP_STL_UTILITY "${_WP_STL_UTILITY}")
	file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/opencv_inc/utility" "${_WP_STL_UTILITY}")
endif()

# Trim Sony-stripped (unused) OpenCV 2.1.0 functions at build time using wp/opencv_compat/cv_trim_spec.txt
# so contrib/opencv-2.1.0/ stays 100% pristine while SNC 0.996's single-.text TUs only emit Sony-used code.
find_program(WP_PYTHON3 python3 REQUIRED)
set(_WP_CV_TRIM_SPEC "${WP_ROOT_DIR}/opencv_compat/cv_trim_spec.txt")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_WP_CV_TRIM_SPEC}")
set(_WP_CV_TRIMMED_TUS
	"cxcore/cxconvert.cpp"
	"cxcore/cxarithm.cpp"
	"cxcore/cxmathfuncs.cpp"
	"cxcore/cxcopy.cpp"
	"cxcore/cxdrawing.cpp"
	"cxcore/cxmatrix.cpp"
	"cxcore/cxdatastructs.cpp"
	"cxcore/cxarray.cpp"
	"cxcore/cxdxt.cpp"
	"cxcore/cxstat.cpp"
	"cxcore/cxmatmul.cpp"
	"cv/cvmoments.cpp"
	"cv/cvthresh.cpp"
	"cv/cvshapedescr.cpp"
	"cv/cvimgwarp.cpp"
	"cv/cvutils.cpp"
	"cv/cvapprox.cpp"
	"cv/cvconvhull.cpp"
	"cv/cvderiv.cpp"
	"cv/cvaccum.cpp"
	"cv/cvmorph.cpp"
	"cv/cvsmooth.cpp"
	"cv/cvtemplmatch.cpp"
	"cv/cvfilter.cpp"
)
set(_WP_CV_TRIMMED_SRCS "")
foreach(_rel ${_WP_CV_TRIMMED_TUS})
	get_filename_component(_base "${_rel}" NAME)
	execute_process(COMMAND "${WP_PYTHON3}" "${WP_ROOT_DIR}/opencv_compat/trim_cv_tu.py"
		--spec "${_WP_CV_TRIM_SPEC}"
		"${WP_OPENCV_DIR}/src/${_rel}" "${CMAKE_CURRENT_BINARY_DIR}/${_base}"
		RESULT_VARIABLE _wp_trim_rc)
	if(NOT _wp_trim_rc EQUAL 0)
		message(FATAL_ERROR "trim_cv_tu.py failed on ${_rel}")
	endif()
	list(APPEND _WP_CV_TRIMMED_SRCS "${CMAKE_CURRENT_BINARY_DIR}/${_base}")
	set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/${_base}" PROPERTIES
		COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/${_rel}\"")
endforeach()
file(READ "${CMAKE_CURRENT_BINARY_DIR}/cvimgwarp.cpp" _WP_CVIMGWARP_CPP)
string(REPLACE
	"Size ssize = src.size();"
	"Size ssize = src.size();\n    CV_Assert( ssize.area() > 0 );"
	_WP_CVIMGWARP_CPP "${_WP_CVIMGWARP_CPP}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/cvimgwarp.cpp" "${_WP_CVIMGWARP_CPP}")
execute_process(COMMAND "${WP_PYTHON3}" "${WP_ROOT_DIR}/opencv_compat/trim_cv_tu.py"
	--spec "${_WP_CV_TRIM_SPEC}"
	"${WP_OPENCV_DIR}/src/cv/cvcontours.cpp" "${CMAKE_CURRENT_BINARY_DIR}/cvcontours_trimmed.cpp"
	RESULT_VARIABLE _wp_trim_rc)
if(NOT _wp_trim_rc EQUAL 0)
	message(FATAL_ERROR "trim_cv_tu.py failed on cvcontours.cpp")
endif()

set(WP_OPENCV_SOURCES
	# Vendored pristine OpenCV 2.1.0 (untrimmed)
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvtables.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvcolor.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvrotcalipers.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cxcore/cxtables.cpp
	${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvmatchcontours.cpp
	# Vendored pristine OpenCV 2.1.0 (build-dir trimmed of Sony-stripped unused funcs)
	${_WP_CV_TRIMMED_SRCS}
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
	${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/avplayer_base.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/png.c
	${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/fastmath.c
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
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_light_global.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_helpers2.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_anim_blend.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_anim_blend_neon.S
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_display.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_input_tracker.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_savedata.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_system_helpers.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_trophy.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_trophy_thread.cpp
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
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_gui_bpm_loader.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_gui_tex_commit.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_gui_finder_overlay.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_gui_canvas_view.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_gui_overlay_tick.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_gui_overlay_inner.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_gui_overlay_text.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_gui_render_collect.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_gui_display_surfaces.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_gui_shader_meta.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_gui_font_pool.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_gui_audio.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_gui_audio_bank.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_gui_audio_crc.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/wp_gui_material.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/graphics/src/wp_gui_pk_alloc.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_canvas.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_fade.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/app_scene.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/main.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/avplayer/src/avplayer_seq.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/menu/src/menu.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/menu/src/menu_touch_me.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/menu/src/menu_activity.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/menu/src/menu_tables.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/topmenuseq/src/top_icon_ball.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/topmenuseq/src/top_obj.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/topmenuseq/src/top_globe.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/topmenuseq/src/top_globe_model.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/topmenuseq/src/top_globe_render.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/topmenuseq/src/pict.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/topmenuseq/src/opening.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/topmenuseq/src/topmenu2_seq.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/boundwave/src/boundwave_seq.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/boundwave/src/boundwave_reartouch.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/boundwave/src/boundwave_mic.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/survival/src/survival_seq.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/firsttouch/src/firsttouch_seq.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/firsttouch/src/firsttouch_stage.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/firsttouch/src/firsttouch_timer.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/firsttouch/src/btouch_phase.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/firsttouch/src/btouch_adj.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/firsttouch/src/btouch_ring.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/firsttouch/src/btouch_ring_util.cpp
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
	${PSP2_SRC}/toolchains/libsnc/unwind_pr0.c
	${PSP2_SRC}/toolchains/libsnc/unwind_pr1.c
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
	COMPILE_OPTIONS "-O2;-fno-stack-protector")

set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/fastmath.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-O2;-fno-stack-protector;-fno-function-sections;-fno-math-errno")

set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/../../sdk/deflate_common.c PROPERTIES
	COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-Os;-fno-stack-protector;-fno-move-loop-invariants")

set_source_files_properties(${PSP2_SRC}/toolchains/libsnc/i64ops.c PROPERTIES
	COMPILE_DEFINITIONS "LIBSNC_0996")

target_include_directories(pd0_app_NPXS10007_eboot BEFORE PRIVATE
	"${CMAKE_CURRENT_BINARY_DIR}"
	"${CMAKE_CURRENT_BINARY_DIR}/opencv_inc"
	"${CMAKE_CURRENT_BINARY_DIR}/opencv_inc/opencv"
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
	COMPILE_OPTIONS "-Xfastmath=1;-DWP_CV_ALLOC_HOOK=2")
set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/cvfilter.cpp" PROPERTIES
	COMPILE_OPTIONS "-Xfastmath=1;-DWP_CV_ALLOC_HOOK=2;-DWP_NOINLINE_MAT_CREATE;-DWP_NOINLINE_VECTOR_CTOR")
set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/cxarithm.cpp" PROPERTIES
	COMPILE_OPTIONS "-Xfastmath=1;-DWP_CV_ALLOC_HOOK=2;-DWP_NOINLINE_SCALAR_CONVERT")
set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/cxdrawing.cpp" PROPERTIES
	COMPILE_OPTIONS "-Xfastmath=1;-DWP_CV_ALLOC_HOOK=2;-DWP_NOINLINE_VECTOR_RESERVE")
set_source_files_properties(${WP_ROOT_DIR}/opencv_compat/cvcontours.cpp PROPERTIES
	COMPILE_OPTIONS "-Xfastmath=1;-DWP_CV_ALLOC_HOOK=2;-DWP_NOINLINE_VECTOR_RESIZE1;-DWP_NOINLINE_SEQ_CTOR")

set_source_files_properties(${WP_ROOT_DIR}/opencv_compat/cxsystem.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cxcore/cxsystem.cpp\"")
set_source_files_properties(${WP_ROOT_DIR}/opencv_compat/cvcontours.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cv/cvcontours.cpp\"")
set_source_files_properties(${WP_ROOT_DIR}/opencv_compat/cxflann.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cxcore/cxflann.cpp\"")
set_source_files_properties(${WP_ROOT_DIR}/opencv_compat/flann.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/3rdparty/flann/flann.cpp\";WP_FLANN_NO_THROW=1")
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
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvcolor.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cv/cvcolor.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvrotcalipers.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cv/cvrotcalipers.cpp\"")
set_source_files_properties(${PSP2_SRC}/contrib/opencv-2.1.0/src/cv/cvmatchcontours.cpp PROPERTIES
	COMPILE_DEFINITIONS "__FILE__=\"z:/bx34ar/program/opencv/src/cv/cvmatchcontours.cpp\"")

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
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_trophy_thread.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/main.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/topmenuseq/src/topmenu2_seq.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/boundwave/src/boundwave_seq.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/boundwave/src/boundwave_reartouch.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/boundwave/src/boundwave_mic.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/survival/src/survival_seq.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/slide/src/slide_seq.cpp
	${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/firsttouch/src/tap_phase.cpp
	PROPERTIES COMPILE_OPTIONS "-O3")

set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/boundwave/src/boundwave_seq.cpp PROPERTIES
	COMPILE_OPTIONS "-O3;-DWP_NOINLINE_VECTOR_RESIZE2")

set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/wp_bpm_locale.cpp PROPERTIES
	COMPILE_OPTIONS "-Xinlinesize=300;-Xinlinemaxsize=1200;-DWP_NOINLINE_PAIR_DTOR")

set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_mutex.cpp PROPERTIES
	COMPILE_OPTIONS "-O0")

set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/../../prog/app/src/chara_random.cpp PROPERTIES
	COMPILE_OPTIONS "-O1")

target_link_options(pd0_app_NPXS10007_eboot PRIVATE -Wl,--gc-sections)
