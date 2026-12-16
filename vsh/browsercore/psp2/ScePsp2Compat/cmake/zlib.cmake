# zlib 1.2.6 for ScePsp2Compat
set(COMPAT_ZLIB_DIR "${PSP2_SRC}/contrib/zlib-1.2.6")

set(COMPAT_ZLIB_C_SOURCES
	"${COMPAT_ZLIB_DIR}/compress.c"
	"${COMPAT_ZLIB_DIR}/deflate.c"
	"${COMPAT_ZLIB_DIR}/inffast.c"
	"${COMPAT_ZLIB_DIR}/inflate.c"
	"${COMPAT_ZLIB_DIR}/inftrees.c"
	"${COMPAT_ZLIB_DIR}/trees.c"
	"${COMPAT_ZLIB_DIR}/uncompr.c"
	"${COMPAT_ZLIB_DIR}/zutil.c"
)

set(COMPAT_ZLIB_ASM_SOURCES
	"${CMAKE_CURRENT_LIST_DIR}/../src/zlib/adler32_neon.S"
	"${CMAKE_CURRENT_LIST_DIR}/../src/zlib/crc32_neon.S"
)

set(COMPAT_ZLIB_SOURCES ${COMPAT_ZLIB_C_SOURCES} ${COMPAT_ZLIB_ASM_SOURCES})

set_source_files_properties(${COMPAT_ZLIB_C_SOURCES} PROPERTIES
	COMPILE_OPTIONS "-O2;-Xssp=strong"
	COMPILE_DEFINITIONS "NDEBUG"
	INCLUDE_DIRECTORIES "${COMPAT_ZLIB_DIR};${COMPAT_POSIX_INC};$ENV{PSP2_SDK}/target/include;$ENV{PSP2_SDK}/target/include_common"
)
