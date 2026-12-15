enable_language(CXX)
set(LIBC_DIR ${PSP2_SRC}/sys/internal/usermode/src/libc)
set(LIBSNC_DIR ${PSP2_SRC}/toolchains/libsnc)
set(SYSMEM_DIR ${PSP2_SRC}/sys/internal/kernel/src/sysmem)

include(${PSP2_SRC}/sys/internal/usermode/src/libkernel/heap.cmake)
include(${PSP2_SRC}/vsh/paf/cg/cg.cmake)
set(libc_dlmalloc_source "${CMAKE_CURRENT_BINARY_DIR}/dlmalloc-sce.c")
libkernel_prepare_heap(
	"${PSP2_SRC}/contrib/dlmalloc-2.8.3/malloc.c"
	"${LIBC_DIR}/dlmalloc_sce.patch"
	"${libc_dlmalloc_source}")

psp2_module(vs0_tarpatch_app_NPXS10095_stitch_core_prx KIND user COMPILER snc SOURCES
	stitch_core_prx.c
	src/stitch_core_adapter.cpp
	src/vt_camera.cpp
	src/camera_calibration.cpp
	src/vt_motion.cpp
	src/thread_controller.cpp
	src/thread_factory.cpp
	src/graphics_context.cpp
	src/gxm_shaders.cpp
	src/compute_shader.cpp
	src/capture_guide.cpp
	src/neighbor_map.cpp
	src/photo_list.cpp
	src/fast_math.cpp
	src/lite_feature_detector.cpp
	src/ransac.cpp
	src/fgcp.cpp
	cg/programs.S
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
	${LIBC_DIR}/strnlen_s.c
	${LIBC_DIR}/xvalues.c
	${LIBC_DIR}/xfwprep.c
	${LIBC_DIR}/printf.c
	${LIBC_DIR}/fprintf.c
	${LIBC_DIR}/snprintf.c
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
	${LIBC_DIR}/acosf.c
	${LIBC_DIR}/atanf.c
	${LIBC_DIR}/ceilf.c
	${LIBC_DIR}/fabsf.c
	${LIBC_DIR}/floorf.c
	${LIBC_DIR}/fmod.c
	${LIBC_DIR}/fmodf.c
	${LIBC_DIR}/sinf.c
	${LIBC_DIR}/sqrtf.c
	${LIBC_DIR}/tanf.c
	${LIBC_DIR}/feraiseexcept.c
	${LIBC_DIR}/fegetenv.c
	${LIBC_DIR}/fesetenv.c
	${LIBC_DIR}/xferaise.c
	${LIBC_DIR}/xfatan.c
	${LIBC_DIR}/xfsin.c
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
	${LIBC_DIR}/xthrow.cpp
	${LIBC_DIR}/syserror.cpp
	${LIBC_DIR}/statics.cpp
	${LIBC_DIR}/delop.cpp
	${LIBC_DIR}/delopnt.cpp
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
	${LIBC_DIR}/strnlen_s.c
	${LIBC_DIR}/xvalues.c
	${LIBC_DIR}/xfwprep.c
	${LIBC_DIR}/printf.c
	${LIBC_DIR}/fprintf.c
	${LIBC_DIR}/snprintf.c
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
	${LIBC_DIR}/acosf.c
	${LIBC_DIR}/atanf.c
	${LIBC_DIR}/ceilf.c
	${LIBC_DIR}/fabsf.c
	${LIBC_DIR}/floorf.c
	${LIBC_DIR}/fmod.c
	${LIBC_DIR}/fmodf.c
	${LIBC_DIR}/sinf.c
	${LIBC_DIR}/sqrtf.c
	${LIBC_DIR}/tanf.c
	${LIBC_DIR}/feraiseexcept.c
	${LIBC_DIR}/fegetenv.c
	${LIBC_DIR}/fesetenv.c
	${LIBC_DIR}/xferaise.c
	${LIBC_DIR}/xfatan.c
	${LIBC_DIR}/xfsin.c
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
	${LIBC_DIR}/xthrow.cpp
	${LIBC_DIR}/syserror.cpp
	${LIBC_DIR}/statics.cpp
	${LIBC_DIR}/delop.cpp
	${LIBC_DIR}/delopnt.cpp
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
set_source_files_properties(${LIBC_DIR}/xfail_s.c PROPERTIES
	COMPILE_DEFINITIONS "__STDC_WANT_LIB_EXT1__=1"
)
set_source_files_properties(${SYSMEM_DIR}/fill_core.S PROPERTIES
	COMPILE_DEFINITIONS "SetMemoryCore=memset;SYSCLIB_NO_STANDARD_ALIASES"
)
set_source_files_properties(${SYSMEM_DIR}/compare_core.S PROPERTIES
	COMPILE_DEFINITIONS "CompareMemoryCore=memcmp;SYSCLIB_NO_STANDARD_ALIASES"
)

set(STITCH_CORE_CXX_SRCS
	src/stitch_core_adapter.cpp
	src/vt_camera.cpp
	src/camera_calibration.cpp
	src/vt_motion.cpp
	src/thread_controller.cpp
	src/thread_factory.cpp
	src/graphics_context.cpp
	src/gxm_shaders.cpp
	src/compute_shader.cpp
	src/capture_guide.cpp
	src/neighbor_map.cpp
	src/photo_list.cpp
	src/fast_math.cpp
	src/lite_feature_detector.cpp
	src/ransac.cpp
	src/fgcp.cpp
)
set_source_files_properties(${STITCH_CORE_CXX_SRCS} PROPERTIES
	INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/src;$ENV{PSP2_SDK}/target/include;$ENV{PSP2_SDK}/target/include_common;${LIBC_DIR}/include"
	COMPILE_DEFINITIONS "__STDC_WANT_LIB_EXT1__=1"
)
set_source_files_properties(src/vt_motion.cpp PROPERTIES
	COMPILE_OPTIONS "-Xinlinemaxsize=400"
)

psp2_paf_cg(vs0_tarpatch_app_NPXS10095_stitch_core_prx cg)

target_compile_definitions(vs0_tarpatch_app_NPXS10095_stitch_core_prx PRIVATE PSP2_STRIP_UNUSED)
target_link_options(vs0_tarpatch_app_NPXS10095_stitch_core_prx PRIVATE
	-Wl,--gc-sections
	-Wl,--defsym=_fini=module_exit
	-Wl,--undefined=main
	-Wl,--undefined=atexit
	-Wl,--undefined=strncpy
	-Wl,--undefined=_ZSt7nothrow
)
