# Applies Sony's PSP2 header/source deltas to OpenCV 2.4.3 into the build
# directory, keeping contrib/opencv-2.4.3/ pristine and unmodified.
function(stitch_prepare_opencv_sce opencv_dir out_dir)
	file(MAKE_DIRECTORY "${out_dir}/include/opencv2/core")
	file(MAKE_DIRECTORY "${out_dir}/include/opencv2/stitching/detail")
	file(MAKE_DIRECTORY "${out_dir}/src")

	# 1. operations.hpp: route CV_XADD to cv::_interlockedExchangeAdd on PSP2
	file(READ "${opencv_dir}/modules/core/include/opencv2/core/operations.hpp" _ops_content)
	string(REPLACE
		"#elif defined WIN32 || defined _WIN32 || defined WINCE"
		"#elif defined WIN32 || defined _WIN32 || defined WINCE || defined __psp2__"
		_ops_patched "${_ops_content}"
	)
	file(CONFIGURE OUTPUT "${out_dir}/include/opencv2/core/operations.hpp" CONTENT "${_ops_patched}" @ONLY)

	# 2. core.hpp: remove OpenGL/GPU virtual methods from _InputArray (matches Sony's vtable)
	file(READ "${opencv_dir}/modules/core/include/opencv2/core/core.hpp" _core_content)
	string(REPLACE
		"    virtual GlBuffer getGlBuffer() const;\n    virtual GlTexture getGlTexture() const;\n    virtual gpu::GpuMat getGpuMat() const;\n"
		""
		_core_patched "${_core_content}"
	)
	file(CONFIGURE OUTPUT "${out_dir}/include/opencv2/core/core.hpp" CONTENT "${_core_patched}" @ONLY)

	# 3. motion_estimators.hpp: Sony's HomographyBasedEstimator::center_img_nums_
	#    and BundleAdjusterBase progress/weights/cancel_flag fields.
	file(READ "${opencv_dir}/modules/stitching/include/opencv2/stitching/detail/motion_estimators.hpp" _me_content)
	string(REPLACE
		"#include \"matchers.hpp\""
		"#include \"opencv2/stitching/detail/matchers.hpp\""
		_me_patched "${_me_content}"
	)
	string(REPLACE
		"#include \"util.hpp\""
		"#include \"opencv2/stitching/detail/util.hpp\""
		_me_patched "${_me_patched}"
	)
	string(REPLACE
		"#include \"camera.hpp\""
		"#include \"opencv2/stitching/detail/camera.hpp\""
		_me_patched "${_me_patched}"
	)
	string(REPLACE
		"    bool is_focals_estimated_;\n};"
		"    bool is_focals_estimated_;\n    std::vector<int> center_img_nums_;\npublic:\n    std::vector<int> getCenterImgNums() const { return center_img_nums_; }\n};"
		_me_patched "${_me_patched}"
	)
	string(REPLACE
		"    void setTermCriteria(const CvTermCriteria& term_criteria) { term_criteria_ = term_criteria; }"
		"    void setTermCriteria(const CvTermCriteria& term_criteria) { term_criteria_ = term_criteria; }\n\n    int getProgress() const { return progress_; }\n    void setCancelFlag(bool *flag) { cancel_flag_ = flag; }"
		_me_patched "${_me_patched}"
	)
	string(REPLACE
		"    // Connected images pairs\n    std::vector<std::pair<int,int> > edges_;\n};"
		"    // Connected images pairs\n    std::vector<std::pair<int,int> > edges_;\n    int total_iter_;\n    int progress_;\n    std::vector<double> pair_weights_;\n    bool *cancel_flag_;\n};"
		_me_patched "${_me_patched}"
	)
	string(REPLACE
		"class CV_EXPORTS BundleAdjusterRay : public BundleAdjusterBase\n{\npublic:\n    BundleAdjusterRay() : BundleAdjusterBase(4, 3) {}\n\nprivate:\n    void setUpInitialCameraParams(const std::vector<CameraParams> &cameras);\n    void obtainRefinedCameraParams(std::vector<CameraParams> &cameras) const;\n    void calcError(Mat &err);\n    void calcJacobian(Mat &jac);\n\n    Mat err1_, err2_;\n};"
		"class CV_EXPORTS BundleAdjusterRay : public BundleAdjusterBase\n{\npublic:\n    BundleAdjusterRay() : BundleAdjusterBase(4, 3) {}\n    int calcJacobianSub(int start_idx, int count, Mat &jac);\n\nprivate:\n    void setUpInitialCameraParams(const std::vector<CameraParams> &cameras);\n    void obtainRefinedCameraParams(std::vector<CameraParams> &cameras) const;\n    void calcError(Mat &err);\n    void calcError(Mat &err, Mat &cam_params, bool use_weight);\n    void calcJacobian(Mat &jac);\n    int requestCalcJacobianThread(int start_idx, int count, Mat &jac);\n\n    Mat err1_, err2_;\n};"
		_me_patched "${_me_patched}"
	)
	file(CONFIGURE OUTPUT "${out_dir}/include/opencv2/stitching/detail/motion_estimators.hpp" CONTENT "${_me_patched}" @ONLY)

	# 4. seam_finders.hpp: Sony's SeamFinder cancel_flag_, PairwiseSeamFinder::progress_,
	#    VoronoiSeamFinder::find stub, and GraphCutSeamFinder::getProgress()
	file(READ "${opencv_dir}/modules/stitching/include/opencv2/stitching/detail/seam_finders.hpp" _sf_content)
	string(REPLACE
		"#include <set>"
		"#include <set>\n#include <stdio.h>\nextern \"C\" int SceStitcherCoreAdapter_476F753B(const char *msg);"
		_sf_patched "${_sf_content}"
	)
	string(REPLACE
		"    virtual void find(const std::vector<Mat> &src, const std::vector<Point> &corners,\n                      std::vector<Mat> &masks) = 0;\n};"
		"    virtual void find(const std::vector<Mat> &src, const std::vector<Point> &corners,\n                      std::vector<Mat> &masks) = 0;\n    virtual int getProgress() const { return 0; }\n    void setCancelFlag(bool *flag) { cancel_flag_ = flag; }\nprotected:\n    SeamFinder() : cancel_flag_(0) {}\n    bool *cancel_flag_;\n};"
		_sf_patched "${_sf_patched}"
	)
	string(REPLACE
		"class CV_EXPORTS PairwiseSeamFinder : public SeamFinder\n{\npublic:\n    virtual void find(const std::vector<Mat> &src, const std::vector<Point> &corners,\n                      std::vector<Mat> &masks);\n\nprotected:\n    void run();\n    virtual void findInPair(size_t first, size_t second, Rect roi) = 0;\n\n    std::vector<Mat> images_;\n    std::vector<Size> sizes_;\n    std::vector<Point> corners_;\n    std::vector<Mat> masks_;\n};"
		"class CV_EXPORTS PairwiseSeamFinder : public SeamFinder\n{\npublic:\n    PairwiseSeamFinder() : progress_(0) {}\n    virtual void find(const std::vector<Mat> &src, const std::vector<Point> &corners,\n                      std::vector<Mat> &masks);\n    virtual int getProgress() const { return progress_; }\n\nprotected:\n    void run();\n    virtual void findInPair(size_t first, size_t second, Rect roi) = 0;\n\n    std::vector<Mat> images_;\n    std::vector<Size> sizes_;\n    std::vector<Point> corners_;\n    std::vector<Mat> masks_;\n    int progress_;\n};"
		_sf_patched "${_sf_patched}"
	)
	string(REPLACE
		"class CV_EXPORTS VoronoiSeamFinder : public PairwiseSeamFinder\n{\npublic:\n    virtual void find(const std::vector<Size> &size, const std::vector<Point> &corners,\n                      std::vector<Mat> &masks);"
		"class CV_EXPORTS VoronoiSeamFinder : public PairwiseSeamFinder\n{\npublic:\n    virtual void find(const std::vector<Mat> &src, const std::vector<Point> &corners,\n                      std::vector<Mat> &masks)\n    {\n        (void)src; (void)corners; (void)masks;\n        char buf[512];\n        snprintf(buf, 512, \"\\nError: VoronoiSeamFinder::find\\n\");\n        SceStitcherCoreAdapter_476F753B(buf);\n    }\n    virtual void find(const std::vector<Size> &size, const std::vector<Point> &corners,\n                      std::vector<Mat> &masks);"
		_sf_patched "${_sf_patched}"
	)
	string(REPLACE
		"    void find(const std::vector<Mat> &src, const std::vector<Point> &corners,\n              std::vector<Mat> &masks);\n\nprivate:\n    // To avoid GCGraph dependency"
		"    void find(const std::vector<Mat> &src, const std::vector<Point> &corners,\n              std::vector<Mat> &masks);\n    virtual int getProgress() const;\n\nprivate:\n    // To avoid GCGraph dependency"
		_sf_patched "${_sf_patched}"
	)
	file(CONFIGURE OUTPUT "${out_dir}/include/opencv2/stitching/detail/seam_finders.hpp" CONTENT "${_sf_patched}" @ONLY)

	# 4a. seam_finders.cpp: GraphCutSeamFinder::getProgress()
	file(READ "${opencv_dir}/modules/stitching/src/seam_finders.cpp" _sfsrc_content)
	string(REPLACE
		"void GraphCutSeamFinder::find(const vector<Mat> &src, const vector<Point> &corners,\n                              vector<Mat> &masks)\n{\n    impl_->find(src, corners, masks);\n}"
		"void GraphCutSeamFinder::find(const vector<Mat> &src, const vector<Point> &corners,\n                              vector<Mat> &masks)\n{\n    impl_->find(src, corners, masks);\n}\n\nint GraphCutSeamFinder::getProgress() const\n{\n    return impl_->getProgress();\n}"
		_sfsrc_patched "${_sfsrc_content}"
	)
	file(CONFIGURE OUTPUT "${out_dir}/src/seam_finders.cpp" CONTENT "${_sfsrc_patched}" @ONLY)

	# 4c. warpers.hpp: Sony's PlaneWarper stubs (0x8109a7b8..0x8109a8d4)
	file(READ "${opencv_dir}/modules/stitching/include/opencv2/stitching/detail/warpers.hpp" _wp_content)
	string(REPLACE
		"#include \"opencv2/core/core.hpp\""
		"#include \"opencv2/core/core.hpp\"\n#include <stdio.h>\nextern \"C\" int SceStitcherCoreAdapter_476F753B(const char *msg);"
		_wp_patched "${_wp_content}"
	)
	string(REPLACE
		"#include \"warpers_inl.hpp\""
		"#include \"opencv2/stitching/detail/warpers_inl.hpp\""
		_wp_patched "${_wp_patched}"
	)
	string(REPLACE
		"class CV_EXPORTS PlaneWarper : public RotationWarperBase<PlaneProjector>\n{\npublic:\n    PlaneWarper(float scale = 1.f) { projector_.scale = scale; }\n\n    void setScale(float scale) { projector_.scale = scale; }\n\n    Point2f warpPoint(const Point2f &pt, const Mat &K, const Mat &R, const Mat &T);"
		"class CV_EXPORTS PlaneWarper : public RotationWarperBase<PlaneProjector>\n{\npublic:\n    PlaneWarper(float scale = 1.f) { projector_.scale = scale; }\n\n    void setScale(float scale) { projector_.scale = scale; }\n\n    virtual Point2f warpPoint(const Point2f &pt, const Mat &K, const Mat &R)\n    {\n        (void)pt; (void)K; (void)R;\n        char buf[512];\n        snprintf(buf, 512, \"\\nError: PlaneWarper::waroPoint\\n\");\n        SceStitcherCoreAdapter_476F753B(buf);\n        return Point2f(0.f, 0.f);\n    }\n    virtual Rect buildMaps(Size src_size, const Mat &K, const Mat &R, Mat &xmap, Mat &ymap)\n    {\n        (void)src_size; (void)K; (void)R; (void)xmap; (void)ymap;\n        char buf[512];\n        snprintf(buf, 512, \"\\nError: PlaneWarper::buildMaps\\n\");\n        SceStitcherCoreAdapter_476F753B(buf);\n        return Rect(0, 0, 0, 0);\n    }\n    virtual Point warp(const Mat &src, const Mat &K, const Mat &R, int interp_mode, int border_mode, Mat &dst)\n    {\n        (void)src; (void)K; (void)R; (void)interp_mode; (void)border_mode; (void)dst;\n        char buf[512];\n        snprintf(buf, 512, \"\\nError: PlaneWarper::warp\\n\");\n        SceStitcherCoreAdapter_476F753B(buf);\n        return Point(0, 0);\n    }\n    virtual void warpBackward(const Mat &src, const Mat &K, const Mat &R, int interp_mode, int border_mode, Size dst_size, Mat &dst)\n    {\n        (void)src; (void)K; (void)R; (void)interp_mode; (void)border_mode; (void)dst_size; (void)dst;\n        char buf[512];\n        snprintf(buf, 512, \"\\nError: PlaneWarper::warpBackward\\n\");\n        SceStitcherCoreAdapter_476F753B(buf);\n    }\n    virtual Rect warpRoi(Size src_size, const Mat &K, const Mat &R)\n    {\n        (void)src_size; (void)K; (void)R;\n        char buf[512];\n        snprintf(buf, 512, \"\\nError: PlaneWarper::warpRoi\\n\");\n        SceStitcherCoreAdapter_476F753B(buf);\n        return Rect(0, 0, 0, 0);\n    }\n\n    Point2f warpPoint(const Point2f &pt, const Mat &K, const Mat &R, const Mat &T);"
		_wp_patched "${_wp_patched}"
	)
	file(CONFIGURE OUTPUT "${out_dir}/include/opencv2/stitching/detail/warpers.hpp" CONTENT "${_wp_patched}" @ONLY)

	# 4d. warpers_inl.hpp: Sony's GPU-accelerated RotationWarperBase<P>::buildMaps
	file(READ "${opencv_dir}/modules/stitching/include/opencv2/stitching/detail/warpers_inl.hpp" _wpi_content)
	string(REPLACE
		"#include \"warpers.hpp\""
		"#include \"opencv2/stitching/detail/warpers.hpp\"\nextern \"C\" {\nvoid StitcherCoreAdapter_CS_Create(int *outRet, void **outShader);\nvoid StitcherCoreAdapter_CS_Release(int *outRet, void *shader);\nint StitcherCoreAdapter_CS_ExecuteBackwardShader(int *outRet, void *shader, const float *krInv, const void *outSize, const void *topLeft, const void *imageSize, float scale);\nvoid StitcherCoreAdapter_CS_GetBackwordShaderOutputBuffer(int *outRet, void *shader, void **outBuf);\n}\nnamespace cv { namespace detail {\nclass StitchCoreVec2 {\npublic:\n    StitchCoreVec2(float vx, float vy) : x(vx), y(vy) {}\n    virtual ~StitchCoreVec2() {}\n    float x, y;\n};\n} }"
		_wpi_patched "${_wpi_content}"
	)
	string(REPLACE
		"    xmap.create(dst_br.y - dst_tl.y + 1, dst_br.x - dst_tl.x + 1, CV_32F);\n    ymap.create(dst_br.y - dst_tl.y + 1, dst_br.x - dst_tl.x + 1, CV_32F);\n\n    float x, y;\n    for (int v = dst_tl.y; v <= dst_br.y; ++v)\n    {\n        for (int u = dst_tl.x; u <= dst_br.x; ++u)\n        {\n            projector_.mapBackward(static_cast<float>(u), static_cast<float>(v), x, y);\n            xmap.at<float>(v - dst_tl.y, u - dst_tl.x) = x;\n            ymap.at<float>(v - dst_tl.y, u - dst_tl.x) = y;\n        }\n    }"
		"    int coreRet = 0;\n    void *csHandle = 0;\n    StitcherCoreAdapter_CS_Create(&coreRet, &csHandle);\n    if (coreRet != 0) {\n        char buf[512];\n        snprintf(buf, 512, \"StitcherCoreAdapter_CS_Create() error.\\n\");\n        SceStitcherCoreAdapter_476F753B(buf);\n    }\n    int mapW = (dst_br.x - dst_tl.x + 2) & ~1;\n    int mapH = dst_br.y - dst_tl.y + 1;\n    StitchCoreVec2 texSize(static_cast<float>(mapW), static_cast<float>(mapH));\n    StitchCoreVec2 roiTl(static_cast<float>(dst_tl.x), static_cast<float>(dst_tl.y));\n    StitchCoreVec2 roiSize(static_cast<float>(dst_br.x - dst_tl.x + 1), static_cast<float>(mapH));\n    StitcherCoreAdapter_CS_ExecuteBackwardShader(&coreRet, csHandle, projector_.r_kinv, &texSize, &roiTl, &roiSize, projector_.scale);\n    if (coreRet != 0) {\n        char buf[512];\n        snprintf(buf, 512, \"StitcherCoreAdapter_CS_ExecuteBackwardShader() error.\\n\");\n        SceStitcherCoreAdapter_476F753B(buf);\n    }\n    void *outBuf = 0;\n    StitcherCoreAdapter_CS_GetBackwordShaderOutputBuffer(&coreRet, csHandle, &outBuf);\n    if (coreRet != 0) {\n        char buf[512];\n        snprintf(buf, 512, \"StitcherCoreAdapter_CS_GetBackwordShaderOutputBuffer() error.\\n\");\n        SceStitcherCoreAdapter_476F753B(buf);\n    }\n    Mat tmp(mapH, mapW, CV_32FC2, outBuf);\n    Mat dst;\n    tmp.copyTo(dst);\n    xmap = dst;\n    (void)ymap;\n    StitcherCoreAdapter_CS_Release(&coreRet, csHandle);\n    if (coreRet != 0) {\n        char buf[512];\n        snprintf(buf, 512, \"StitcherCoreAdapter_CS_Release() error.\\n\");\n        SceStitcherCoreAdapter_476F753B(buf);\n    }"
		_wpi_patched "${_wpi_patched}"
	)
	file(CONFIGURE OUTPUT "${out_dir}/include/opencv2/stitching/detail/warpers_inl.hpp" CONTENT "${_wpi_patched}" @ONLY)

	# 4b. util.hpp: Sony's util.hpp includes <iostream> unconditionally (72B __sti___*),
	#     with ENABLE_LOG defaulting to 0 and overridden to 1 in motion_estimators.cpp.
	file(READ "${opencv_dir}/modules/stitching/include/opencv2/stitching/detail/util.hpp" _util_content)
	string(REPLACE
		"#include <list>\n#include \"opencv2/core/core.hpp\"\n\n#define ENABLE_LOG 0"
		"#include <list>\n#include <iostream>\n#include \"opencv2/core/core.hpp\"\n\n#ifndef ENABLE_LOG\n#define ENABLE_LOG 0\n#endif"
		_util_patched "${_util_content}"
	)
	string(REPLACE
		"#include \"util_inl.hpp\""
		"#include \"opencv2/stitching/detail/util_inl.hpp\""
		_util_patched "${_util_patched}"
	)
	file(CONFIGURE OUTPUT "${out_dir}/include/opencv2/stitching/detail/util.hpp" CONTENT "${_util_patched}" @ONLY)

	# 5. matrix.cpp: remove OpenGL/GPU branches from _InputArray / _OutputArray
	file(READ "${opencv_dir}/modules/core/src/matrix.cpp" _mat_content)
	string(REPLACE
		"GlBuffer _InputArray::getGlBuffer() const\n{\n    int k = kind();\n\n    CV_Assert(k == OPENGL_BUFFER);\n    //if( k == OPENGL_BUFFER )\n    {\n        const GlBuffer* buf = (const GlBuffer*)obj;\n        return *buf;\n    }\n}\n\nGlTexture _InputArray::getGlTexture() const\n{\n    int k = kind();\n\n    CV_Assert(k == OPENGL_TEXTURE);\n    //if( k == OPENGL_TEXTURE )\n    {\n        const GlTexture* tex = (const GlTexture*)obj;\n        return *tex;\n    }\n}\n\ngpu::GpuMat _InputArray::getGpuMat() const\n{\n    int k = kind();\n\n    CV_Assert(k == GPU_MAT);\n    //if( k == GPU_MAT )\n    {\n        const gpu::GpuMat* d_mat = (const gpu::GpuMat*)obj;\n        return *d_mat;\n    }\n}\n"
		""
		_mat_patched "${_mat_content}"
	)
	string(REPLACE
		"    if( k == OPENGL_BUFFER )\n    {\n        CV_Assert( i < 0 );\n        const GlBuffer* buf = (const GlBuffer*)obj;\n        return buf->size();\n    }\n\n    if( k == OPENGL_TEXTURE )\n    {\n        CV_Assert( i < 0 );\n        const GlTexture* tex = (const GlTexture*)obj;\n        return tex->size();\n    }\n\n    CV_Assert( k == GPU_MAT );\n    //if( k == GPU_MAT )\n    {\n        CV_Assert( i < 0 );\n        const gpu::GpuMat* d_mat = (const gpu::GpuMat*)obj;\n        return d_mat->size();\n    }"
		"    return Size();"
		_mat_patched "${_mat_patched}"
	)
	string(REPLACE
		"    if( k == OPENGL_BUFFER )\n        return ((const GlBuffer*)obj)->type();\n\n    if( k == OPENGL_TEXTURE )\n        return ((const GlTexture*)obj)->type();\n\n    CV_Assert( k == GPU_MAT );\n    //if( k == GPU_MAT )\n        return ((const gpu::GpuMat*)obj)->type();"
		"    CV_Error(CV_StsBadArg, \"Unknown/unsupported array type\");\n    return -1;"
		_mat_patched "${_mat_patched}"
	)
	string(REPLACE
		"    if( k == OPENGL_BUFFER )\n        return ((const GlBuffer*)obj)->empty();\n\n    if( k == OPENGL_TEXTURE )\n        return ((const GlTexture*)obj)->empty();\n\n    CV_Assert( k == GPU_MAT );\n    //if( k == GPU_MAT )\n        return ((const gpu::GpuMat*)obj)->empty();"
		"    if( k == OPENGL_BUFFER )\n        CV_Error(CV_StsNotImplemented, \"OPENGL_BUFFER is not implemented\");\n    if( k == OPENGL_TEXTURE )\n        CV_Error(CV_StsNotImplemented, \"OPENGL_TEXTURE is not implemented\");\n    if( k == GPU_MAT )\n        CV_Error(CV_StsNotImplemented, \"GPU_MAT is not implemented\");\n    return true;"
		_mat_patched "${_mat_patched}"
	)
	string(REPLACE
		"    if( k == GPU_MAT && i < 0 && !allowTransposed && fixedDepthMask == 0 )\n    {\n        CV_Assert(!fixedSize() || ((gpu::GpuMat*)obj)->size() == _sz);\n        CV_Assert(!fixedType() || ((gpu::GpuMat*)obj)->type() == mtype);\n        ((gpu::GpuMat*)obj)->create(_sz, mtype);\n        return;\n    }\n"
		""
		_mat_patched "${_mat_patched}"
	)
	string(REPLACE
		"    if( k == GPU_MAT && i < 0 && !allowTransposed && fixedDepthMask == 0 )\n    {\n        CV_Assert(!fixedSize() || ((gpu::GpuMat*)obj)->size() == Size(cols, rows));\n        CV_Assert(!fixedType() || ((gpu::GpuMat*)obj)->type() == mtype);\n        ((gpu::GpuMat*)obj)->create(rows, cols, mtype);\n        return;\n    }\n"
		""
		_mat_patched "${_mat_patched}"
	)
	string(REPLACE
		"    if( k == GPU_MAT )\n    {\n        ((gpu::GpuMat*)obj)->release();\n        return;\n    }\n\n"
		""
		_mat_patched "${_mat_patched}"
	)
	file(CONFIGURE OUTPUT "${out_dir}/src/matrix.cpp" CONTENT "${_mat_patched}" @ONLY)

	# 6. system.cpp: sceKernelGetProcessTimeWide, vsnprintf in format, no throw in error
	file(READ "${opencv_dir}/modules/core/src/system.cpp" _sys_content)
	string(REPLACE
		"#elif defined __MACH__ && defined __APPLE__\n    return (int64)mach_absolute_time();"
		"#elif defined __MACH__ && defined __APPLE__\n    return (int64)mach_absolute_time();\n#elif defined __psp2__\n    return (int64)sceKernelGetProcessTimeWide();"
		_sys_patched "${_sys_content}"
	)
	string(REPLACE
		"    vsprintf( buf, fmt, args );"
		"    vsnprintf( buf, sizeof(buf), fmt, args );"
		_sys_patched "${_sys_patched}"
	)
	string(REPLACE
		"    throw exc;"
		"    (void)exc;"
		_sys_patched "${_sys_patched}"
	)
	file(CONFIGURE OUTPUT "${out_dir}/src/system.cpp" CONTENT "${_sys_patched}" @ONLY)

	# 7. CvLevMarq.cpp: extract CvLevMarq + cvRodrigues2 + cv::Rodrigues from calibration.cpp
	file(READ "${opencv_dir}/modules/calib3d/src/calibration.cpp" _cal_content)
	string(FIND "${_cal_content}" "// reimplementation of dAB.m" _lm_end)
	string(SUBSTRING "${_cal_content}" 0 ${_lm_end} _lm_part1)
	string(FIND "${_cal_content}" "CV_IMPL int cvRodrigues2(" _rod_start)
	string(FIND "${_cal_content}" "CV_IMPL void cvProjectPoints2(" _rod_end)
	math(EXPR _rod_len "${_rod_end} - ${_rod_start}")
	string(SUBSTRING "${_cal_content}" ${_rod_start} ${_rod_len} _lm_part2)
	string(FIND "${_cal_content}" "void cv::Rodrigues(" _rodcpp_start)
	string(FIND "${_cal_content}" "void cv::matMulDeriv(" _rodcpp_end)
	math(EXPR _rodcpp_len "${_rodcpp_end} - ${_rodcpp_start}")
	string(SUBSTRING "${_cal_content}" ${_rodcpp_start} ${_rodcpp_len} _lm_part3)
	file(CONFIGURE OUTPUT "${out_dir}/src/CvLevMarq.cpp" CONTENT "${_lm_part1}\n${_lm_part2}\n${_lm_part3}\n" @ONLY)

	# 8. distransform.cpp: Sony removed the CV_DIST_LABEL_CCOMP contours branch
	file(READ "${opencv_dir}/modules/imgproc/src/distransform.cpp" _dt_content)
	string(REPLACE
		"                CvSeq *contours = 0;\n                cv::Ptr<CvMemStorage> st = cvCreateMemStorage();\n                cv::Ptr<CvMat> src_copy = cvCreateMat( size.height+border*2, size.width+border*2, src->type );\n                cvCopyMakeBorder(src, src_copy, cvPoint(border, border), IPL_BORDER_CONSTANT, cvScalarAll(255));\n                cvCmpS( src_copy, 0, src_copy, CV_CMP_EQ );\n                cvFindContours( src_copy, st, &contours, sizeof(CvContour),\n                               CV_RETR_CCOMP, CV_CHAIN_APPROX_SIMPLE, cvPoint(-border, -border));\n\n                for( int label = 1; contours != 0; contours = contours->h_next, label++ )\n                {\n                    CvScalar area_color = cvScalarAll(label);\n                    cvDrawContours( labels, contours, area_color, area_color, -255, -1, 8 );\n                }"
		"                (void)border;"
		_dt_patched "${_dt_content}"
	)
	file(CONFIGURE OUTPUT "${out_dir}/src/distransform.cpp" CONTENT "${_dt_patched}" @ONLY)

	# 9. matchers.hpp: inline MatchesInfo methods (Sony did not link matchers.cpp)
	file(READ "${opencv_dir}/modules/stitching/include/opencv2/stitching/detail/matchers.hpp" _mt_content)
	string(REPLACE
		"    MatchesInfo();\n    MatchesInfo(const MatchesInfo &other);\n    const MatchesInfo& operator =(const MatchesInfo &other);"
		"    MatchesInfo() : src_img_idx(-1), dst_img_idx(-1), num_inliers(0), confidence(0) {}\n    MatchesInfo(const MatchesInfo &other) { *this = other; }\n    const MatchesInfo& operator =(const MatchesInfo &other)\n    {\n        src_img_idx = other.src_img_idx;\n        dst_img_idx = other.dst_img_idx;\n        matches = other.matches;\n        inliers_mask = other.inliers_mask;\n        num_inliers = other.num_inliers;\n        H = other.H.clone();\n        confidence = other.confidence;\n        return *this;\n    }"
		_mt_patched "${_mt_content}"
	)
	file(CONFIGURE OUTPUT "${out_dir}/include/opencv2/stitching/detail/matchers.hpp" CONTENT "${_mt_patched}" @ONLY)

	# 10. motion_estimators.cpp: Sony's multi-threaded BundleAdjusterRay::calcJacobian & 2-arg calcError
	file(READ "${opencv_dir}/modules/stitching/src/motion_estimators.cpp" _mesrc_content)
	string(REPLACE
		"#include \"precomp.hpp\""
		"#include \"precomp.hpp\"\n#include \"stitch_core_imports.h\"\n#include <stdio.h>"
		_mesrc_patched "${_mesrc_content}"
	)
	string(REPLACE
		"    // Leave only consistent image pairs\n    edges_.clear();\n    for (int i = 0; i < num_images_ - 1; ++i)\n    {\n        for (int j = i + 1; j < num_images_; ++j)\n        {\n            const MatchesInfo& matches_info = pairwise_matches_[i * num_images_ + j];\n            if (matches_info.confidence > conf_thresh_)\n                edges_.push_back(make_pair(i, j));\n        }\n    }"
		"    // Leave only consistent image pairs\n    edges_.clear();\n    pair_weights_.assign(num_images_ * num_images_, 1.0);\n    for (int i = 0; i < num_images_ - 1; ++i)\n    {\n        for (int j = i + 1; j < num_images_; ++j)\n        {\n            const MatchesInfo& matches_info = pairwise_matches_[i * num_images_ + j];\n            if (matches_info.confidence > conf_thresh_)\n            {\n                edges_.push_back(make_pair(i, j));\n                if (matches_info.confidence > 1.99 || matches_info.confidence > 0.99)\n                {\n                    char buf[512];\n                    snprintf(buf, sizeof(buf), \"image weight(srcImgNum, dstImgNum, weight): (%d, %d, %lf)\\n\", i, j, 1.0);\n                    SceStitcherCoreAdapter_476F753B(buf);\n                    pair_weights_[i * num_images_ + j] = 1.0;\n                }\n            }\n        }\n    }\n    if (cancel_flag_ != 0 && *cancel_flag_) return;"
		_mesrc_patched "${_mesrc_patched}"
	)
	string(REPLACE
		"    int iter = 0;\n    for(;;)\n    {\n        const CvMat* _param = 0;\n        CvMat* _jac = 0;\n        CvMat* _err = 0;\n\n        bool proceed = solver.update(_param, _jac, _err);\n\n        cvCopy(_param, &matParams);\n\n        if (!proceed || !_err)\n            break;\n\n        if (_jac)\n        {\n            calcJacobian(jac);\n            CvMat tmp = jac;\n            cvCopy(&tmp, _jac);\n        }\n\n        if (_err)\n        {\n            calcError(err);\n            LOG_CHAT(\".\");\n            iter++;\n            CvMat tmp = err;\n            cvCopy(&tmp, _err);\n        }\n    }"
		"    float prev_err = 3.4028235e38f;\n    int iter = 0;\n    int small_diff_cnt = 0;\n    int progress_step = 0;\n    for(;;)\n    {\n        if (iter <= 10 && (iter % 2) == 0)\n            progress_ = progress_step / 10;\n        progress_step += 100;\n        const CvMat* _param = 0;\n        CvMat* _jac = 0;\n        CvMat* _err = 0;\n\n        bool proceed = solver.update(_param, _jac, _err);\n        cvCopy(_param, &matParams);\n\n        float cur_err = static_cast<float>(sqrt(err.dot(err)));\n        {\n            char buf[512];\n            snprintf(buf, sizeof(buf), \"err: %f\\n\", static_cast<double>(cur_err));\n            SceStitcherCoreAdapter_476F753B(buf);\n        }\n        if (!proceed || !_err || iter >= 10)\n            break;\n        if (fabsf(prev_err - cur_err) < 0.01f)\n        {\n            if (++small_diff_cnt == 2)\n                break;\n        }\n        else\n        {\n            small_diff_cnt = 0;\n        }\n        prev_err = cur_err;\n\n        if (_jac)\n        {\n            calcJacobian(jac);\n            if (cancel_flag_ != 0 && *cancel_flag_) return;\n            CvMat tmp = jac;\n            cvCopy(&tmp, _jac);\n        }\n\n        if (_err)\n        {\n            calcError(err);\n            if (0 >= ::cv::detail::stitchingLogLevel())\n            {\n                std::cout << \".\";\n                std::cout.flush();\n            }\n            iter++;\n            CvMat tmp = err;\n            cvCopy(&tmp, _err);\n        }\n    }"
		_mesrc_patched "${_mesrc_patched}"
	)
	string(REPLACE
		"void BundleAdjusterRay::calcError(Mat &err)\n{\n    err.create(total_num_matches_ * 3, 1, CV_64F);\n\n    int match_idx = 0;\n    for (size_t edge_idx = 0; edge_idx < edges_.size(); ++edge_idx)\n    {\n        int i = edges_[edge_idx].first;\n        int j = edges_[edge_idx].second;\n        double f1 = cam_params_.at<double>(i * 4, 0);\n        double f2 = cam_params_.at<double>(j * 4, 0);\n\n        double R1[9];\n        Mat R1_(3, 3, CV_64F, R1);\n        Mat rvec(3, 1, CV_64F);\n        rvec.at<double>(0, 0) = cam_params_.at<double>(i * 4 + 1, 0);\n        rvec.at<double>(1, 0) = cam_params_.at<double>(i * 4 + 2, 0);\n        rvec.at<double>(2, 0) = cam_params_.at<double>(i * 4 + 3, 0);\n        Rodrigues(rvec, R1_);\n\n        double R2[9];\n        Mat R2_(3, 3, CV_64F, R2);\n        rvec.at<double>(0, 0) = cam_params_.at<double>(j * 4 + 1, 0);\n        rvec.at<double>(1, 0) = cam_params_.at<double>(j * 4 + 2, 0);\n        rvec.at<double>(2, 0) = cam_params_.at<double>(j * 4 + 3, 0);\n        Rodrigues(rvec, R2_);"
		"void BundleAdjusterRay::calcError(Mat &err, Mat &cam_params, bool use_weight)\n{\n    (void)use_weight;\n    err.create(total_num_matches_ * 3, 1, CV_64F);\n\n    int match_idx = 0;\n    for (size_t edge_idx = 0; edge_idx < edges_.size(); ++edge_idx)\n    {\n        int i = edges_[edge_idx].first;\n        int j = edges_[edge_idx].second;\n        double f1 = cam_params.at<double>(i * 4, 0);\n        double f2 = cam_params.at<double>(j * 4, 0);\n\n        double R1[9];\n        Mat R1_(3, 3, CV_64F, R1);\n        Mat rvec(3, 1, CV_64F);\n        rvec.at<double>(0, 0) = cam_params.at<double>(i * 4 + 1, 0);\n        rvec.at<double>(1, 0) = cam_params.at<double>(i * 4 + 2, 0);\n        rvec.at<double>(2, 0) = cam_params.at<double>(i * 4 + 3, 0);\n        Rodrigues(rvec, R1_);\n\n        double R2[9];\n        Mat R2_(3, 3, CV_64F, R2);\n        rvec.at<double>(0, 0) = cam_params.at<double>(j * 4 + 1, 0);\n        rvec.at<double>(1, 0) = cam_params.at<double>(j * 4 + 2, 0);\n        rvec.at<double>(2, 0) = cam_params.at<double>(j * 4 + 3, 0);\n        Rodrigues(rvec, R2_);"
		_mesrc_patched "${_mesrc_patched}"
	)
	string(REPLACE
		"void BundleAdjusterRay::calcJacobian(Mat &jac)\n{\n    jac.create(total_num_matches_ * 3, num_images_ * 4, CV_64F);\n\n    double val;\n    const double step = 1e-3;\n\n    for (int i = 0; i < num_images_; ++i)\n    {\n        for (int j = 0; j < 4; ++j)\n        {\n            val = cam_params_.at<double>(i * 4 + j, 0);\n            cam_params_.at<double>(i * 4 + j, 0) = val - step;\n            calcError(err1_);\n            cam_params_.at<double>(i * 4 + j, 0) = val + step;\n            calcError(err2_);\n            calcDeriv(err1_, err2_, 2 * step, jac.col(i * 4 + j));\n            cam_params_.at<double>(i * 4 + j, 0) = val;\n        }\n    }\n}"
		"void BundleAdjusterRay::calcError(Mat &err)\n{\n    calcError(err, cam_params_, true);\n}\n\nnamespace {\nclass CalcJacobianThreadArg {\npublic:\n    CalcJacobianThreadArg(BundleAdjusterRay *ba, int startIdx, int count, Mat *jac)\n        : m_serialId(0), m_ba(ba), m_startIdx(startIdx), m_count(count), m_jac(jac) {}\n    virtual ~CalcJacobianThreadArg() {}\n    int m_serialId;\n    BundleAdjusterRay *m_ba;\n    int m_startIdx;\n    int m_count;\n    Mat *m_jac;\n};\n\nstatic int CalcJacobianThreadFunc(void *arg)\n{\n    CalcJacobianThreadArg *tArg = static_cast<CalcJacobianThreadArg *>(arg);\n    int ret = tArg->m_ba->calcJacobianSub(tArg->m_startIdx, tArg->m_count, *tArg->m_jac);\n    int coreRet = 0;\n    StitcherCoreAdapter_NotifyFinishedThread(&coreRet, tArg->m_serialId, ret);\n    if (coreRet != 0) {\n        char buf[512];\n        snprintf(buf, sizeof(buf), \"StitcherCoreAdapter_NotifyFinished() error.\\n\");\n        SceStitcherCoreAdapter_476F753B(buf);\n    }\n    delete tArg;\n    return ret;\n}\n} // namespace\n\nint BundleAdjusterRay::requestCalcJacobianThread(int start_idx, int count, Mat &jac)\n{\n    CalcJacobianThreadArg *tArg = new CalcJacobianThreadArg(this, start_idx, count, &jac);\n    if (tArg == 0) {\n        char buf[512];\n        snprintf(buf, sizeof(buf), \"memory allocate error!!!\\n\");\n        SceStitcherCoreAdapter_476F753B(buf);\n    }\n    int coreRet = 0;\n    StitcherCoreAdapter_RequestThread(&coreRet, &tArg->m_serialId, CalcJacobianThreadFunc, tArg, 0);\n    if (coreRet != 0) {\n        char buf[512];\n        snprintf(buf, sizeof(buf), \"StitcherCoreAdapter_RequestThread() error.\\n\");\n        SceStitcherCoreAdapter_476F753B(buf);\n    }\n    return tArg->m_serialId;\n}\n\nvoid BundleAdjusterRay::calcJacobian(Mat &jac)\n{\n    jac.create(total_num_matches_ * 3, num_images_ * 4, CV_64F);\n    std::vector<unsigned int> threadIds;\n    int half = num_images_ / 2;\n    threadIds.push_back(requestCalcJacobianThread(0, half, jac));\n    threadIds.push_back(requestCalcJacobianThread(half, num_images_ - half, jac));\n    {\n        char buf[512];\n        snprintf(buf, sizeof(buf), \"calcError wait process...\\n\");\n        SceStitcherCoreAdapter_476F753B(buf);\n    }\n    for (size_t i = 0; i < threadIds.size(); ++i) {\n        int coreRet = 0;\n        int threadRet = 0;\n        StitcherCoreAdapter_JoinThread(&coreRet, threadIds[i], &threadRet, 0, true);\n        if (coreRet != 0) {\n            char buf[512];\n            snprintf(buf, sizeof(buf), \"StitcherCoreAdapter_JoinThread() error.\\n\");\n            SceStitcherCoreAdapter_476F753B(buf);\n        }\n        if (threadRet != 0) {\n            char buf[512];\n            snprintf(buf, sizeof(buf), \"calc error thread error : 0x%08x\\n\", threadRet);\n            SceStitcherCoreAdapter_476F753B(buf);\n        }\n        if (cancel_flag_ != 0 && *cancel_flag_) {\n            StitcherCoreAdapter_ClearThreads(&coreRet);\n            if (coreRet != 0) {\n                char buf[512];\n                snprintf(buf, sizeof(buf), \"StitcherCoreAdapter_ClearThreads() error.\\n\");\n                SceStitcherCoreAdapter_476F753B(buf);\n            }\n            break;\n        }\n    }\n}\n\nint BundleAdjusterRay::calcJacobianSub(int start_idx, int count, Mat &jac)\n{\n    Mat cam_params_copy;\n    cam_params_.copyTo(cam_params_copy);\n    Mat err1, err2;\n    const double step = 1e-3;\n    for (int i = start_idx; i < start_idx + count; ++i) {\n        int64 t = getTickCount();\n        for (int j = 0; j < 4; ++j) {\n            int idx = i * 4 + j;\n            double val = cam_params_copy.at<double>(idx, 0);\n            cam_params_copy.at<double>(idx, 0) = val - step;\n            calcError(err1, cam_params_copy, false);\n            cam_params_copy.at<double>(idx, 0) = val + step;\n            calcError(err2, cam_params_copy, false);\n            Mat col = jac.col(idx);\n            for (int r = 0; r < err1.rows; ++r)\n                col.at<double>(r, 0) = (err2.at<double>(r, 0) - err1.at<double>(r, 0)) / (2 * step);\n            cam_params_copy.at<double>(idx, 0) = val;\n        }\n        char buf[512];\n        snprintf(buf, sizeof(buf), \"calcError process time: %d, %f sec\\n\", i, (getTickCount() - t) / getTickFrequency());\n        SceStitcherCoreAdapter_476F753B(buf);\n    }\n    return 0;\n}"
		_mesrc_patched "${_mesrc_patched}"
	)
	file(CONFIGURE OUTPUT "${out_dir}/src/motion_estimators.cpp" CONTENT "${_mesrc_patched}" @ONLY)

	# 11. color.cpp: Sony stripped Lab, Luv, and Bayer cases from cv::cvtColor
	file(READ "${opencv_dir}/modules/imgproc/src/color.cpp" _col_content)
	string(REPLACE
		"        case CV_BGR2Lab: case CV_RGB2Lab: case CV_LBGR2Lab: case CV_LRGB2Lab:"
		"#if 0\n        case CV_BGR2Lab: case CV_RGB2Lab: case CV_LBGR2Lab: case CV_LRGB2Lab:"
		_col_patched "${_col_content}"
	)
	string(REPLACE
		"        case CV_YUV2BGR_NV21:  case CV_YUV2RGB_NV21:  case CV_YUV2BGR_NV12:  case CV_YUV2RGB_NV12:"
		"#endif\n        case CV_YUV2BGR_NV21:  case CV_YUV2RGB_NV21:  case CV_YUV2BGR_NV12:  case CV_YUV2RGB_NV12:"
		_col_patched "${_col_patched}"
	)
	file(CONFIGURE OUTPUT "${out_dir}/src/color.cpp" CONTENT "${_col_patched}" @ONLY)

	# 12. imgwarp.cpp: Sony removed eager doInitAllInterTab2D static initializer
	file(READ "${opencv_dir}/modules/imgproc/src/imgwarp.cpp" _iw_content)
	string(REPLACE
		"static bool initAllInterTab2D()\n{\n    return  initInterTab2D( INTER_LINEAR, false ) &&\n            initInterTab2D( INTER_LINEAR, true ) &&\n            initInterTab2D( INTER_CUBIC, false ) &&\n            initInterTab2D( INTER_CUBIC, true ) &&\n            initInterTab2D( INTER_LANCZOS4, false ) &&\n            initInterTab2D( INTER_LANCZOS4, true );\n}\n\nstatic volatile bool doInitAllInterTab2D = initAllInterTab2D();"
		""
		_iw_patched "${_iw_content}"
	)
	file(CONFIGURE OUTPUT "${out_dir}/src/imgwarp.cpp" CONTENT "${_iw_patched}" @ONLY)

	# 13. matop.cpp: Sony's empty virtual overrides silencing SNC #611-D overloaded-virtual warnings
	file(READ "${opencv_dir}/modules/core/src/matop.cpp" _mo_content)
	string(REPLACE
		"    void add(const MatExpr& e1, const Scalar& s, MatExpr& res) const;\n    void subtract(const Scalar& s, const MatExpr& expr, MatExpr& res) const;\n    void multiply(const MatExpr& e1, double s, MatExpr& res) const;\n    void divide(double s, const MatExpr& e, MatExpr& res) const;"
		"    void add(const MatExpr&, const MatExpr&, MatExpr&) const {}\n    void add(const MatExpr& e1, const Scalar& s, MatExpr& res) const;\n    void subtract(const MatExpr&, const MatExpr&, MatExpr&) const {}\n    void subtract(const Scalar& s, const MatExpr& expr, MatExpr& res) const;\n    void multiply(const MatExpr&, const MatExpr&, MatExpr&, double) const {}\n    void multiply(const MatExpr& e1, double s, MatExpr& res) const;\n    void divide(const MatExpr&, const MatExpr&, MatExpr&, double) const {}\n    void divide(double s, const MatExpr& e, MatExpr& res) const;"
		_mo_patched "${_mo_content}"
	)
	string(REPLACE
		"class MatOp_Bin : public MatOp\n{\npublic:\n    MatOp_Bin() {}\n    virtual ~MatOp_Bin() {}\n\n    bool elementWise(const MatExpr& /*expr*/) const { return true; }\n    void assign(const MatExpr& expr, Mat& m, int type=-1) const;\n\n    void multiply(const MatExpr& e1, double s, MatExpr& res) const;\n    void divide(double s, const MatExpr& e, MatExpr& res) const;"
		"class MatOp_Bin : public MatOp\n{\npublic:\n    MatOp_Bin() {}\n    virtual ~MatOp_Bin() {}\n\n    bool elementWise(const MatExpr& /*expr*/) const { return true; }\n    void assign(const MatExpr& expr, Mat& m, int type=-1) const;\n\n    void multiply(const MatExpr&, const MatExpr&, MatExpr&, double) const {}\n    void multiply(const MatExpr& e1, double s, MatExpr& res) const;\n    void divide(const MatExpr&, const MatExpr&, MatExpr&, double) const {}\n    void divide(double s, const MatExpr& e, MatExpr& res) const;"
		_mo_patched "${_mo_patched}"
	)
	string(REPLACE
		"    void add(const MatExpr& e1, const MatExpr& e2, MatExpr& res) const;\n    void subtract(const MatExpr& e1, const MatExpr& e2, MatExpr& res) const;\n    void multiply(const MatExpr& e, double s, MatExpr& res) const;"
		"    void add(const MatExpr& e1, const MatExpr& e2, MatExpr& res) const;\n    void add(const MatExpr&, const Scalar&, MatExpr&) const {}\n    void subtract(const MatExpr& e1, const MatExpr& e2, MatExpr& res) const;\n    void subtract(const Scalar&, const MatExpr&, MatExpr&) const {}\n    void multiply(const MatExpr&, const MatExpr&, MatExpr&, double) const {}\n    void multiply(const MatExpr& e, double s, MatExpr& res) const;"
		_mo_patched "${_mo_patched}"
	)
	string(REPLACE
		"    void multiply(const MatExpr& e1, double s, MatExpr& res) const;\n    void transpose(const MatExpr& expr, MatExpr& res) const;"
		"    void multiply(const MatExpr&, const MatExpr&, MatExpr&, double) const {}\n    void multiply(const MatExpr& e1, double s, MatExpr& res) const;\n    void transpose(const MatExpr& expr, MatExpr& res) const;"
		_mo_patched "${_mo_patched}"
	)
	string(REPLACE
		"class MatOp_Initializer : public MatOp\n{\npublic:\n    MatOp_Initializer() {}\n    virtual ~MatOp_Initializer() {}\n\n    bool elementWise(const MatExpr& /*expr*/) const { return false; }\n    void assign(const MatExpr& expr, Mat& m, int type=-1) const;\n\n    void multiply(const MatExpr& e, double s, MatExpr& res) const;"
		"class MatOp_Initializer : public MatOp\n{\npublic:\n    MatOp_Initializer() {}\n    virtual ~MatOp_Initializer() {}\n\n    bool elementWise(const MatExpr& /*expr*/) const { return false; }\n    void assign(const MatExpr& expr, Mat& m, int type=-1) const;\n\n    void multiply(const MatExpr&, const MatExpr&, MatExpr&, double) const {}\n    void multiply(const MatExpr& e, double s, MatExpr& res) const;"
		_mo_patched "${_mo_patched}"
	)
	file(CONFIGURE OUTPUT "${out_dir}/src/matop.cpp" CONTENT "${_mo_patched}" @ONLY)
endfunction()
