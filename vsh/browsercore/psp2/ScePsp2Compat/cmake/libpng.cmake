# libpng 1.5.10 (+ ARM NEON) for ScePsp2Compat
set(COMPAT_PNG_DIR "${PSP2_SRC}/contrib/libpng-1.5.10")
set(COMPAT_PNG_CFG "${CMAKE_CURRENT_LIST_DIR}/../config/libpng")

set(COMPAT_PNG_C_SOURCES
	"${COMPAT_PNG_DIR}/png.c"
	"${COMPAT_PNG_DIR}/pngerror.c"
	"${COMPAT_PNG_DIR}/pngget.c"
	"${COMPAT_PNG_DIR}/pngmem.c"
	"${COMPAT_PNG_DIR}/pngpread.c"
	"${COMPAT_PNG_DIR}/pngread.c"
	"${COMPAT_PNG_DIR}/pngrio.c"
	"${COMPAT_PNG_DIR}/pngrtran.c"
	"${COMPAT_PNG_DIR}/pngrutil.c"
	"${COMPAT_PNG_DIR}/pngset.c"
	"${COMPAT_PNG_DIR}/pngtrans.c"
	"${COMPAT_PNG_DIR}/pngwio.c"
	"${COMPAT_PNG_DIR}/pngwrite.c"
	"${COMPAT_PNG_DIR}/pngwtran.c"
	"${COMPAT_PNG_DIR}/pngwutil.c"
)

set(COMPAT_PNG_ASM_SOURCES
	"${COMPAT_PNG_DIR}/arm/filter_neon.S"
)

set(COMPAT_PNG_SOURCES ${COMPAT_PNG_C_SOURCES} ${COMPAT_PNG_ASM_SOURCES})

set_source_files_properties(${COMPAT_PNG_C_SOURCES} PROPERTIES
	COMPILE_OPTIONS "-O2;-Xssp=strong"
	COMPILE_DEFINITIONS "NDEBUG;PNG_ARM_NEON"
	INCLUDE_DIRECTORIES "${COMPAT_PNG_CFG};${COMPAT_PNG_DIR};${PSP2_SRC}/contrib/zlib-1.2.6;${COMPAT_POSIX_INC};$ENV{PSP2_SDK}/target/include;$ENV{PSP2_SDK}/target/include_common"
)

set_source_files_properties(${COMPAT_PNG_ASM_SOURCES} PROPERTIES
	COMPILE_DEFINITIONS "__ELF__;__ARM_NEON__"
	INCLUDE_DIRECTORIES "${COMPAT_PNG_CFG};${COMPAT_PNG_DIR}"
)
