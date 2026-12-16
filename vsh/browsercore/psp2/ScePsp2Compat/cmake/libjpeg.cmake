# libjpeg-turbo 1.3.1 (JPEG v8 + ARM NEON SIMD) for ScePsp2Compat
set(COMPAT_JPEG_DIR "${PSP2_SRC}/contrib/libjpeg-turbo-1.3.1")
set(COMPAT_JPEG_CFG "${CMAKE_CURRENT_LIST_DIR}/../config/libjpeg")

set(COMPAT_JPEG_C_SOURCES
	"${COMPAT_JPEG_DIR}/jcapimin.c"
	"${COMPAT_JPEG_DIR}/jcapistd.c"
	"${COMPAT_JPEG_DIR}/jccoefct.c"
	"${COMPAT_JPEG_DIR}/jccolor.c"
	"${COMPAT_JPEG_DIR}/jcdctmgr.c"
	"${COMPAT_JPEG_DIR}/jchuff.c"
	"${COMPAT_JPEG_DIR}/jcinit.c"
	"${COMPAT_JPEG_DIR}/jcmainct.c"
	"${COMPAT_JPEG_DIR}/jcmarker.c"
	"${COMPAT_JPEG_DIR}/jcmaster.c"
	"${COMPAT_JPEG_DIR}/jcomapi.c"
	"${COMPAT_JPEG_DIR}/jcparam.c"
	"${COMPAT_JPEG_DIR}/jcphuff.c"
	"${COMPAT_JPEG_DIR}/jcprepct.c"
	"${COMPAT_JPEG_DIR}/jcsample.c"
	"${COMPAT_JPEG_DIR}/jctrans.c"
	"${COMPAT_JPEG_DIR}/jdapimin.c"
	"${COMPAT_JPEG_DIR}/jdapistd.c"
	"${COMPAT_JPEG_DIR}/jdatadst.c"
	"${COMPAT_JPEG_DIR}/jdatasrc.c"
	"${COMPAT_JPEG_DIR}/jdcoefct.c"
	"${COMPAT_JPEG_DIR}/jdcolor.c"
	"${COMPAT_JPEG_DIR}/jddctmgr.c"
	"${COMPAT_JPEG_DIR}/jdhuff.c"
	"${COMPAT_JPEG_DIR}/jdinput.c"
	"${COMPAT_JPEG_DIR}/jdmainct.c"
	"${COMPAT_JPEG_DIR}/jdmarker.c"
	"${COMPAT_JPEG_DIR}/jdmaster.c"
	"${COMPAT_JPEG_DIR}/jdmerge.c"
	"${COMPAT_JPEG_DIR}/jdphuff.c"
	"${COMPAT_JPEG_DIR}/jdpostct.c"
	"${COMPAT_JPEG_DIR}/jdsample.c"
	"${COMPAT_JPEG_DIR}/jdtrans.c"
	"${COMPAT_JPEG_DIR}/jerror.c"
	"${COMPAT_JPEG_DIR}/jfdctflt.c"
	"${COMPAT_JPEG_DIR}/jfdctfst.c"
	"${COMPAT_JPEG_DIR}/jfdctint.c"
	"${COMPAT_JPEG_DIR}/jidctflt.c"
	"${COMPAT_JPEG_DIR}/jidctfst.c"
	"${COMPAT_JPEG_DIR}/jidctint.c"
	"${COMPAT_JPEG_DIR}/jidctred.c"
	"${COMPAT_JPEG_DIR}/jquant1.c"
	"${COMPAT_JPEG_DIR}/jquant2.c"
	"${COMPAT_JPEG_DIR}/jutils.c"
	"${COMPAT_JPEG_DIR}/jmemmgr.c"
	"${COMPAT_JPEG_DIR}/jmemnobs.c"
	"${COMPAT_JPEG_DIR}/jaricom.c"
	"${COMPAT_JPEG_DIR}/jcarith.c"
	"${COMPAT_JPEG_DIR}/jdarith.c"
	"${COMPAT_JPEG_DIR}/simd/jsimd_arm.c"
)

set(COMPAT_JPEG_ASM_SOURCES
	"${COMPAT_JPEG_DIR}/simd/jsimd_arm_neon.S"
)

set(COMPAT_JPEG_SOURCES ${COMPAT_JPEG_C_SOURCES} ${COMPAT_JPEG_ASM_SOURCES})

set_source_files_properties(${COMPAT_JPEG_C_SOURCES} PROPERTIES
	COMPILE_OPTIONS "-O2;-Xssp=strong"
	COMPILE_DEFINITIONS "NDEBUG;HAVE_CONFIG_H;WITH_SIMD"
	INCLUDE_DIRECTORIES "${COMPAT_JPEG_CFG};${COMPAT_JPEG_DIR};${COMPAT_JPEG_DIR}/simd;${COMPAT_POSIX_INC};$ENV{PSP2_SDK}/target/include;$ENV{PSP2_SDK}/target/include_common"
)

set_source_files_properties(${COMPAT_JPEG_ASM_SOURCES} PROPERTIES
	COMPILE_DEFINITIONS "__ELF__;__ARM_NEON__"
	INCLUDE_DIRECTORIES "${COMPAT_JPEG_CFG};${COMPAT_JPEG_DIR}/simd"
)
