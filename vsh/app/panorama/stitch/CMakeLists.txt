enable_language(CXX)
set(LIBC_DIR ${PSP2_SRC}/sys/internal/usermode/src/libc)
set(LIBSNC_DIR ${PSP2_SRC}/toolchains/libsnc)
set(SYSMEM_DIR ${PSP2_SRC}/sys/internal/kernel/src/sysmem)
set(OPENCV_DIR ${PSP2_SRC}/contrib/opencv-2.4.3)

include(${PSP2_SRC}/sys/internal/usermode/src/libkernel/heap.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/opencv_sce.cmake)
set(OPENCV_PATCHED_DIR "${CMAKE_CURRENT_BINARY_DIR}/opencv-patched")
stitch_prepare_opencv_sce("${OPENCV_DIR}" "${OPENCV_PATCHED_DIR}")
set(libc_dlmalloc_source "${CMAKE_CURRENT_BINARY_DIR}/dlmalloc-sce.c")
libkernel_prepare_heap(
	"${PSP2_SRC}/contrib/dlmalloc-2.8.3/malloc.c"
	"${LIBC_DIR}/dlmalloc_sce.patch"
	"${libc_dlmalloc_source}")

set(OPENCV_CORE_SRCS
	${OPENCV_DIR}/modules/core/src/alloc.cpp
	${OPENCV_DIR}/modules/core/src/arithm.cpp
	${OPENCV_DIR}/modules/core/src/array.cpp
	${OPENCV_DIR}/modules/core/src/convert.cpp
	${OPENCV_DIR}/modules/core/src/copy.cpp
	${OPENCV_DIR}/modules/core/src/datastructs.cpp
	${OPENCV_DIR}/modules/core/src/lapack.cpp
	${OPENCV_DIR}/modules/core/src/mathfuncs.cpp
	${OPENCV_DIR}/modules/core/src/matmul.cpp
	${OPENCV_PATCHED_DIR}/src/matop.cpp
	${OPENCV_PATCHED_DIR}/src/matrix.cpp
	${OPENCV_DIR}/modules/core/src/parallel.cpp
	${OPENCV_DIR}/modules/core/src/stat.cpp
	${OPENCV_PATCHED_DIR}/src/system.cpp
	${OPENCV_DIR}/modules/core/src/tables.cpp
)

set(OPENCV_IMGPROC_SRCS
	${OPENCV_PATCHED_DIR}/src/color.cpp
	${OPENCV_DIR}/modules/imgproc/src/deriv.cpp
	${OPENCV_PATCHED_DIR}/src/distransform.cpp
	${OPENCV_DIR}/modules/imgproc/src/filter.cpp
	${OPENCV_DIR}/modules/imgproc/src/floodfill.cpp
	${OPENCV_PATCHED_DIR}/src/imgwarp.cpp
	${OPENCV_DIR}/modules/imgproc/src/morph.cpp
	${OPENCV_DIR}/modules/imgproc/src/pyramids.cpp
	${OPENCV_DIR}/modules/imgproc/src/smooth.cpp
	${OPENCV_DIR}/modules/imgproc/src/tables.cpp
	${OPENCV_DIR}/modules/imgproc/src/thresh.cpp
	${OPENCV_DIR}/modules/imgproc/src/utils.cpp
)

set(OPENCV_STITCHING_SRCS
	${OPENCV_PATCHED_DIR}/src/CvLevMarq.cpp
	${OPENCV_DIR}/modules/stitching/src/autocalib.cpp
	${OPENCV_DIR}/modules/stitching/src/blenders.cpp
	${OPENCV_DIR}/modules/stitching/src/camera.cpp
	${OPENCV_DIR}/modules/stitching/src/exposure_compensate.cpp
	${OPENCV_PATCHED_DIR}/src/motion_estimators.cpp
	${OPENCV_PATCHED_DIR}/src/seam_finders.cpp
	${OPENCV_DIR}/modules/stitching/src/util.cpp
	${OPENCV_DIR}/modules/stitching/src/warpers.cpp
)

psp2_module(vs0_tarpatch_app_NPXS10095_stitch_prx KIND user COMPILER snc SOURCES
	stitch_prx.c
	src/opencv_psp2.cpp
	src/stitch_config.cpp
	src/crop.cpp
	src/stitch_adapter.cpp
	src/stitcher.cpp
	${OPENCV_CORE_SRCS}
	${OPENCV_IMGPROC_SRCS}
	${OPENCV_STITCHING_SRCS}
	${PSP2_SRC}/sys/internal/usermode/src/crt/crt0_prx.c
	${LIBC_DIR}/abort.c
	${LIBC_DIR}/_exit.c
	${LIBC_DIR}/exit.c
	${LIBC_DIR}/psp2time.c
	${LIBC_DIR}/psp2io_static.c
	${LIBC_DIR}/xfiles.c
	${LIBC_DIR}/xlock.c
	${LIBC_DIR}/xmtx.c
	${LIBC_DIR}/dinkumtls.c
	${LIBC_DIR}/fclose.c
	${LIBC_DIR}/fflush.c
	${LIBC_DIR}/fwrite.c
	${LIBC_DIR}/fputs.c
	${LIBC_DIR}/fputc.c
	${LIBC_DIR}/fgetc.c
	${LIBC_DIR}/fgetpos.c
	${LIBC_DIR}/fgetwc.c
	${LIBC_DIR}/fputwc.c
	${LIBC_DIR}/fseek.c
	${LIBC_DIR}/fsetpos.c
	${LIBC_DIR}/setvbuf.c
	${LIBC_DIR}/ungetc.c
	${LIBC_DIR}/ungetwc.c
	${LIBC_DIR}/wmemcpy.c
	${LIBC_DIR}/xtolower.c
	${LIBC_DIR}/xtoupper.c
	${LIBC_DIR}/xfgpos.c
	${LIBC_DIR}/xfspos.c
	${LIBC_DIR}/xfrprep.c
	${LIBC_DIR}/xwfrprep.c
	${LIBC_DIR}/xwfwprep.c
	${LIBC_DIR}/strnlen_s.c
	${LIBC_DIR}/xvalues.c
	${LIBC_DIR}/xfwprep.c
	${LIBC_DIR}/printf.c
	${LIBC_DIR}/fprintf.c
	${LIBC_DIR}/snprintf.c
	${LIBC_DIR}/vsnprintf.c
	${LIBC_DIR}/sprintf_s.c
	${LIBC_DIR}/memcpy_s.c
	${LIBC_DIR}/xfail_s.c
	${LIBC_DIR}/xprintf.c
	${LIBC_DIR}/xvacopy.c
	${LIBC_DIR}/xctype.c
	${LIBC_DIR}/xwctomb.c
	${LIBC_DIR}/xldtob.c
	${LIBC_DIR}/xldscale.c
	${LIBC_DIR}/xldunscal.c
	${LIBC_DIR}/div.c
	${LIBC_DIR}/ldiv.c
	${LIBC_DIR}/xlitob.c
	${LIBC_DIR}/xgenld.c
	${LIBC_DIR}/xmbtowc.c
	${LIBC_DIR}/xfloat.c
	${LIBC_DIR}/malloc.c
	"${libc_dlmalloc_source}"
	${LIBC_DIR}/cxa_atexit.c
	${LIBC_DIR}/cxa_guard.c
	${LIBC_DIR}/bsearch.c
	${LIBC_DIR}/abs.c
	${LIBC_DIR}/memcpy.S
	${SYSMEM_DIR}/fill_core.S
	${SYSMEM_DIR}/memchr.S
	${SYSMEM_DIR}/strchr.S
	${SYSMEM_DIR}/strlen.S
	${SYSMEM_DIR}/strrchr.S
	${SYSMEM_DIR}/compare_core.S
	${SYSMEM_DIR}/strncpy.S
	${LIBC_DIR}/acos.c
	${LIBC_DIR}/acosf.c
	${LIBC_DIR}/asinf.c
	${LIBC_DIR}/atan2f.c
	${LIBC_DIR}/ceil.c
	${LIBC_DIR}/ceilf.c
	${LIBC_DIR}/exp.c
	${LIBC_DIR}/fabsf.c
	${LIBC_DIR}/floorf.c
	${LIBC_DIR}/fmod.c
	${LIBC_DIR}/fmodf.c
	${LIBC_DIR}/sinf.c
	${LIBC_DIR}/sqrt.c
	${LIBC_DIR}/sqrtf.c
	${LIBC_DIR}/tanf.c
	${LIBC_DIR}/feraiseexcept.c
	${LIBC_DIR}/fegetenv.c
	${LIBC_DIR}/fesetenv.c
	${LIBC_DIR}/xferaise.c
	${LIBC_DIR}/xatan.c
	${LIBC_DIR}/xexp.c
	${LIBC_DIR}/xfatan.c
	${LIBC_DIR}/xflog.c
	${LIBC_DIR}/xfsin.c
	${LIBC_DIR}/xlog.c
	${LIBC_DIR}/xsin.c
	${LIBC_DIR}/xquad.c
	${LIBC_DIR}/xfvalues.c
	${LIBC_DIR}/xfquad.c
	${LIBC_DIR}/xfdscale.c
	${LIBC_DIR}/xfdint.c
	${LIBC_DIR}/xfdnorm.c
	${LIBC_DIR}/xfdtest.c
	${LIBC_DIR}/xfdunscal.c
	${LIBC_DIR}/xfprec.c
	${LIBC_DIR}/xdint.c
	${LIBC_DIR}/xdnorm.c
	${LIBC_DIR}/xdscale.c
	${LIBC_DIR}/xdtest.c
	${LIBC_DIR}/xdunscal.c
	${LIBC_DIR}/xprec.c
	${LIBC_DIR}/unwind_pr.cpp
	${LIBC_DIR}/unwind_pr_static.c
	${LIBC_DIR}/cppsemantics.cpp
	${LIBC_DIR}/unwinder_static.c
	${LIBC_DIR}/unwinder_asm.S
	${LIBC_DIR}/snc_personality.c
	${LIBC_DIR}/cxxabi_typeinfo.cpp
	${LIBC_DIR}/terminate.cpp
	${LIBC_DIR}/nothrow.cpp
	${LIBC_DIR}/exception.cpp
	${LIBC_DIR}/typeinfo.cpp
	${LIBC_DIR}/rtglobals.cpp
	${LIBC_DIR}/badalloc.cpp
	${LIBC_DIR}/stdexcept.cpp
	${LIBC_DIR}/debug.cpp
	${LIBC_DIR}/syserror.cpp
	${LIBC_DIR}/xthrow.cpp
	${LIBC_DIR}/statics.cpp
	${LIBC_DIR}/delop.cpp
	${LIBC_DIR}/delopnt.cpp
	${LIBC_DIR}/delopv.cpp
	${LIBC_DIR}/ios.cpp
	${LIBC_DIR}/iostream.cpp
	${LIBC_DIR}/wiostream.cpp
	${LIBC_DIR}/xmutex.cpp
	${LIBC_DIR}/uncaught.cpp
	${LIBC_DIR}/system_error.cpp
	${LIBC_DIR}/delaop.cpp
	${LIBC_DIR}/delaopnt.cpp
	${LIBC_DIR}/new.cpp
	${LIBC_DIR}/newopnt.cpp
	${LIBC_DIR}/newaop.cpp
	${LIBC_DIR}/newaopnt.cpp
	${LIBC_DIR}/newrep.cpp
	${LIBSNC_DIR}/rtti.c
	${LIBSNC_DIR}/error.c
	${LIBSNC_DIR}/pure_virt.c
	${LIBSNC_DIR}/i64ops.c
	${LIBSNC_DIR}/i32ops.c
	${LIBSNC_DIR}/aeabi_div0.c
)

set(LIBC_C_SRCS
	${LIBC_DIR}/abort.c
	${LIBC_DIR}/_exit.c
	${LIBC_DIR}/exit.c
	${LIBC_DIR}/psp2time.c
	${LIBC_DIR}/psp2io_static.c
	${LIBC_DIR}/xfiles.c
	${LIBC_DIR}/xlock.c
	${LIBC_DIR}/xmtx.c
	${LIBC_DIR}/dinkumtls.c
	${LIBC_DIR}/fclose.c
	${LIBC_DIR}/fflush.c
	${LIBC_DIR}/fwrite.c
	${LIBC_DIR}/fputs.c
	${LIBC_DIR}/fputc.c
	${LIBC_DIR}/fgetc.c
	${LIBC_DIR}/fgetpos.c
	${LIBC_DIR}/fgetwc.c
	${LIBC_DIR}/fputwc.c
	${LIBC_DIR}/fseek.c
	${LIBC_DIR}/fsetpos.c
	${LIBC_DIR}/setvbuf.c
	${LIBC_DIR}/ungetc.c
	${LIBC_DIR}/ungetwc.c
	${LIBC_DIR}/wmemcpy.c
	${LIBC_DIR}/xtolower.c
	${LIBC_DIR}/xtoupper.c
	${LIBC_DIR}/xfgpos.c
	${LIBC_DIR}/xfspos.c
	${LIBC_DIR}/xfrprep.c
	${LIBC_DIR}/xwfrprep.c
	${LIBC_DIR}/xwfwprep.c
	${LIBC_DIR}/strnlen_s.c
	${LIBC_DIR}/xvalues.c
	${LIBC_DIR}/xfwprep.c
	${LIBC_DIR}/printf.c
	${LIBC_DIR}/fprintf.c
	${LIBC_DIR}/snprintf.c
	${LIBC_DIR}/vsnprintf.c
	${LIBC_DIR}/sprintf_s.c
	${LIBC_DIR}/memcpy_s.c
	${LIBC_DIR}/xfail_s.c
	${LIBC_DIR}/xprintf.c
	${LIBC_DIR}/xvacopy.c
	${LIBC_DIR}/xctype.c
	${LIBC_DIR}/xwctomb.c
	${LIBC_DIR}/xldtob.c
	${LIBC_DIR}/xldscale.c
	${LIBC_DIR}/xldunscal.c
	${LIBC_DIR}/div.c
	${LIBC_DIR}/ldiv.c
	${LIBC_DIR}/xlitob.c
	${LIBC_DIR}/xgenld.c
	${LIBC_DIR}/xmbtowc.c
	${LIBC_DIR}/xfloat.c
	${LIBC_DIR}/malloc.c
	"${libc_dlmalloc_source}"
	${LIBC_DIR}/cxa_atexit.c
	${LIBC_DIR}/cxa_guard.c
	${LIBC_DIR}/bsearch.c
	${LIBC_DIR}/abs.c
	${LIBC_DIR}/acos.c
	${LIBC_DIR}/acosf.c
	${LIBC_DIR}/asinf.c
	${LIBC_DIR}/atan2f.c
	${LIBC_DIR}/ceil.c
	${LIBC_DIR}/ceilf.c
	${LIBC_DIR}/exp.c
	${LIBC_DIR}/fabsf.c
	${LIBC_DIR}/floorf.c
	${LIBC_DIR}/fmod.c
	${LIBC_DIR}/fmodf.c
	${LIBC_DIR}/sinf.c
	${LIBC_DIR}/sqrt.c
	${LIBC_DIR}/sqrtf.c
	${LIBC_DIR}/tanf.c
	${LIBC_DIR}/feraiseexcept.c
	${LIBC_DIR}/fegetenv.c
	${LIBC_DIR}/fesetenv.c
	${LIBC_DIR}/xferaise.c
	${LIBC_DIR}/xatan.c
	${LIBC_DIR}/xexp.c
	${LIBC_DIR}/xfatan.c
	${LIBC_DIR}/xflog.c
	${LIBC_DIR}/xfsin.c
	${LIBC_DIR}/xlog.c
	${LIBC_DIR}/xsin.c
	${LIBC_DIR}/xquad.c
	${LIBC_DIR}/xfvalues.c
	${LIBC_DIR}/xfquad.c
	${LIBC_DIR}/xfdscale.c
	${LIBC_DIR}/xfdint.c
	${LIBC_DIR}/xfdnorm.c
	${LIBC_DIR}/xfdtest.c
	${LIBC_DIR}/xfdunscal.c
	${LIBC_DIR}/xfprec.c
	${LIBC_DIR}/xdint.c
	${LIBC_DIR}/xdnorm.c
	${LIBC_DIR}/xdscale.c
	${LIBC_DIR}/xdtest.c
	${LIBC_DIR}/xdunscal.c
	${LIBC_DIR}/xprec.c
	${LIBC_DIR}/unwind_pr_static.c
	${LIBC_DIR}/unwinder_static.c
	${LIBC_DIR}/snc_personality.c
)
set_source_files_properties(${LIBC_C_SRCS} PROPERTIES
	INCLUDE_DIRECTORIES "${LIBC_DIR}/include;${LIBC_DIR}"
	COMPILE_DEFINITIONS "__STDC_WANT_LIB_EXT1__=1"
)

set(LIBC_CXX_SRCS
	${LIBC_DIR}/unwind_pr.cpp
	${LIBC_DIR}/cppsemantics.cpp
	${LIBC_DIR}/cxxabi_typeinfo.cpp
	${LIBC_DIR}/terminate.cpp
	${LIBC_DIR}/nothrow.cpp
	${LIBC_DIR}/exception.cpp
	${LIBC_DIR}/typeinfo.cpp
	${LIBC_DIR}/rtglobals.cpp
	${LIBC_DIR}/badalloc.cpp
	${LIBC_DIR}/stdexcept.cpp
	${LIBC_DIR}/debug.cpp
	${LIBC_DIR}/syserror.cpp
	${LIBC_DIR}/xthrow.cpp
	${LIBC_DIR}/statics.cpp
	${LIBC_DIR}/delop.cpp
	${LIBC_DIR}/delopnt.cpp
	${LIBC_DIR}/delopv.cpp
	${LIBC_DIR}/ios.cpp
	${LIBC_DIR}/iostream.cpp
	${LIBC_DIR}/wiostream.cpp
	${LIBC_DIR}/xmutex.cpp
	${LIBC_DIR}/uncaught.cpp
	${LIBC_DIR}/system_error.cpp
	${LIBC_DIR}/delaop.cpp
	${LIBC_DIR}/delaopnt.cpp
	${LIBC_DIR}/new.cpp
	${LIBC_DIR}/newopnt.cpp
	${LIBC_DIR}/newaop.cpp
	${LIBC_DIR}/newaopnt.cpp
	${LIBC_DIR}/newrep.cpp
)
set_source_files_properties(${LIBC_CXX_SRCS} PROPERTIES
	INCLUDE_DIRECTORIES "$ENV{PSP2_SDK}/target/include;${LIBC_DIR}/include;${LIBC_DIR}"
	COMPILE_OPTIONS "-Xc+=exceptions;-Xstd=cpp11"
)
set_source_files_properties(
	${LIBC_DIR}/syserror.cpp PROPERTIES
	COMPILE_OPTIONS "-O3;-Xc+=exceptions;-Xstd=cpp11"
)
set_source_files_properties(
	${LIBC_DIR}/cppsemantics.cpp PROPERTIES
	COMPILE_OPTIONS "-Xc+=exceptions;-Xstd=cpp11;-Xblxcall=1"
)
set_source_files_properties(
	${LIBC_DIR}/unwind_pr.cpp
	${LIBC_DIR}/cxxabi_typeinfo.cpp
	${LIBC_DIR}/rtglobals.cpp PROPERTIES
	COMPILE_OPTIONS "-Xc+=exceptions;-Xblxcall=1"
)
set_source_files_properties(${LIBC_DIR}/typeinfo.cpp PROPERTIES
	COMPILE_DEFINITIONS SCE_LIBC_STATIC_VOID_AND_NULLPTR
)
set_source_files_properties(
	${LIBC_DIR}/snc_personality.c
	${LIBC_DIR}/unwind_pr_static.c
	${LIBC_DIR}/unwinder_static.c PROPERTIES
	COMPILE_OPTIONS -Xblxcall=1
)
set_source_files_properties(${LIBSNC_DIR}/rtti.c PROPERTIES
	LANGUAGE CXX
	INCLUDE_DIRECTORIES "$ENV{PSP2_SDK}/target/include;${LIBC_DIR}"
	COMPILE_OPTIONS "-Tp;-Xc+=exceptions;-Xstd=cpp11;-Xblxcall=1"
)
set_source_files_properties(${LIBSNC_DIR}/error.c PROPERTIES
	LANGUAGE CXX
	INCLUDE_DIRECTORIES "$ENV{PSP2_SDK}/target/include;${LIBC_DIR}/include;${LIBC_DIR}"
	COMPILE_OPTIONS "-Tp;-Xc+=exceptions;-Xstd=cpp11"
)
set_source_files_properties(${LIBSNC_DIR}/i64ops.c PROPERTIES
	COMPILE_OPTIONS "-Xssp=all"
)
set_source_files_properties(${SYSMEM_DIR}/fill_core.S PROPERTIES
	COMPILE_DEFINITIONS "SetMemoryCore=memset;SYSCLIB_NO_STANDARD_ALIASES"
)
set_source_files_properties(${SYSMEM_DIR}/compare_core.S PROPERTIES
	COMPILE_DEFINITIONS "CompareMemoryCore=memcmp;SYSCLIB_NO_STANDARD_ALIASES"
)

set(OPENCV_INCLUDES
	"${OPENCV_PATCHED_DIR}/include"
	"${CMAKE_CURRENT_SOURCE_DIR}/include"
	"${OPENCV_DIR}/include"
	"${OPENCV_DIR}/modules/core/include"
	"${OPENCV_DIR}/modules/imgproc/include"
	"${OPENCV_DIR}/modules/stitching/include"
	"${OPENCV_DIR}/modules/features2d/include"
	"${OPENCV_DIR}/modules/flann/include"
	"${OPENCV_DIR}/modules/calib3d/include"
	"$ENV{PSP2_SDK}/target/include"
	"$ENV{PSP2_SDK}/target/include_common"
	"${LIBC_DIR}/include"
)

set_source_files_properties(${OPENCV_CORE_SRCS} PROPERTIES
	INCLUDE_DIRECTORIES "${OPENCV_INCLUDES};${OPENCV_DIR}/modules/core/src"
	COMPILE_DEFINITIONS "NDEBUG;CVAPI_EXPORTS;HAVE_ALLOCA_H=0;OPENCV_CAN_BREAK_BINARY_COMPATIBILITY"
)
set_source_files_properties(${OPENCV_PATCHED_DIR}/src/system.cpp PROPERTIES
	COMPILE_OPTIONS "-include;${CMAKE_CURRENT_SOURCE_DIR}/include/opencv_sce_sys.h"
)
set_source_files_properties(${OPENCV_IMGPROC_SRCS} PROPERTIES
	INCLUDE_DIRECTORIES "${OPENCV_INCLUDES};${OPENCV_DIR}/modules/imgproc/src"
	COMPILE_DEFINITIONS "NDEBUG;CVAPI_EXPORTS;HAVE_ALLOCA_H=0;OPENCV_CAN_BREAK_BINARY_COMPATIBILITY"
)
set_source_files_properties(${OPENCV_STITCHING_SRCS} PROPERTIES
	INCLUDE_DIRECTORIES "${OPENCV_INCLUDES};${OPENCV_DIR}/modules/stitching/src"
	COMPILE_DEFINITIONS "NDEBUG;CVAPI_EXPORTS;HAVE_ALLOCA_H=0;OPENCV_CAN_BREAK_BINARY_COMPATIBILITY;ENABLE_LOG=0"
)
set_source_files_properties(${OPENCV_PATCHED_DIR}/src/motion_estimators.cpp ${OPENCV_PATCHED_DIR}/src/seam_finders.cpp PROPERTIES
	INCLUDE_DIRECTORIES "${OPENCV_INCLUDES};${OPENCV_DIR}/modules/stitching/src;${CMAKE_CURRENT_SOURCE_DIR}/src"
	COMPILE_DEFINITIONS "NDEBUG;CVAPI_EXPORTS;HAVE_ALLOCA_H=0;OPENCV_CAN_BREAK_BINARY_COMPATIBILITY;ENABLE_LOG=0"
)
set_source_files_properties(${OPENCV_PATCHED_DIR}/src/CvLevMarq.cpp PROPERTIES
	INCLUDE_DIRECTORIES "${OPENCV_INCLUDES};${OPENCV_DIR}/modules/calib3d/src;${OPENCV_DIR}/modules/core/src"
	COMPILE_DEFINITIONS "NDEBUG;CVAPI_EXPORTS;HAVE_ALLOCA_H=0;OPENCV_CAN_BREAK_BINARY_COMPATIBILITY"
)
set_source_files_properties(src/opencv_psp2.cpp src/stitch_config.cpp src/crop.cpp src/stitch_adapter.cpp src/stitcher.cpp PROPERTIES
	INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/src;${OPENCV_INCLUDES}"
	COMPILE_DEFINITIONS "NDEBUG;CVAPI_EXPORTS;HAVE_ALLOCA_H=0;OPENCV_CAN_BREAK_BINARY_COMPATIBILITY;__STDC_WANT_LIB_EXT1__=1;ENABLE_LOG=0"
)

target_compile_definitions(vs0_tarpatch_app_NPXS10095_stitch_prx PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_tarpatch_app_NPXS10095_stitch_prx PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=_fini=__module_exit__
	-Wl,--undefined=main
	-Wl,--undefined=atexit
	-Wl,--undefined=strncpy
	-Wl,--undefined=_ZSt7nothrow
	-Wl,--undefined=_ZSt13_Syserror_mapi
	-Wl,--undefined=_ZN2cv14setStitchErrorEi
	-Wl,--undefined=_ZN2cv14getStitchErrorEv
	-Wl,--undefined=_ZNSoC1EPSt15basic_streambufIcSt11char_traitsIcEEb
	-Wl,--undefined=_ZNSt13basic_ostreamIwSt11char_traitsIwEEC1EPSt15basic_streambufIwS1_Eb
	-Wl,--undefined=_ZNSt6vectorIN2cv5Size_IiEESaIS2_EE6resizeEj
	-Wl,--undefined=_ZNSt6vectorIN2cv6Point_IiEESaIS2_EE6resizeEj
	-Wl,--undefined=_ZN2cv7Scalar_IdE3allEd
	-Wl,--undefined=_ZSteqIcSt11char_traitsIcESaIcEEbRKSbIT_T0_T1_EPKS3_
	-Wl,--undefined=_ZN2cv3Mat6createENS_5Size_IiEEi
)
