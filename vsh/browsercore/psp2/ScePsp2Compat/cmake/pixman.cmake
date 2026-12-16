# pixman 0.28.2 (+ ARM NEON) for ScePsp2Compat
set(COMPAT_PIXMAN_DIR "${PSP2_SRC}/contrib/pixman-0.28.2/pixman")
set(COMPAT_PIXMAN_CFG "${CMAKE_CURRENT_LIST_DIR}/../config/pixman")

set(COMPAT_PIXMAN_C_SOURCES
	"${COMPAT_PIXMAN_DIR}/pixman.c"
	"${COMPAT_PIXMAN_DIR}/pixman-access.c"
	"${COMPAT_PIXMAN_DIR}/pixman-access-accessors.c"
	"${COMPAT_PIXMAN_DIR}/pixman-bits-image.c"
	"${COMPAT_PIXMAN_DIR}/pixman-combine32.c"
	"${COMPAT_PIXMAN_DIR}/pixman-combine-float.c"
	"${CMAKE_CURRENT_LIST_DIR}/../src/pixman/pixman-conical-gradient.c"
	"${COMPAT_PIXMAN_DIR}/pixman-edge.c"
	"${COMPAT_PIXMAN_DIR}/pixman-edge-accessors.c"
	"${COMPAT_PIXMAN_DIR}/pixman-fast-path.c"
	"${COMPAT_PIXMAN_DIR}/pixman-general.c"
	"${COMPAT_PIXMAN_DIR}/pixman-glyph.c"
	"${CMAKE_CURRENT_LIST_DIR}/../src/pixman/pixman-gradient-walker.c"
	"${COMPAT_PIXMAN_DIR}/pixman-image.c"
	"${COMPAT_PIXMAN_DIR}/pixman-implementation.c"
	"${CMAKE_CURRENT_LIST_DIR}/../src/pixman/pixman-linear-gradient.c"
	"${COMPAT_PIXMAN_DIR}/pixman-matrix.c"
	"${COMPAT_PIXMAN_DIR}/pixman-noop.c"
	"${CMAKE_CURRENT_LIST_DIR}/../src/pixman/pixman-radial-gradient.c"
	"${COMPAT_PIXMAN_DIR}/pixman-region16.c"
	"${COMPAT_PIXMAN_DIR}/pixman-region32.c"
	"${COMPAT_PIXMAN_DIR}/pixman-solid-fill.c"
	"${COMPAT_PIXMAN_DIR}/pixman-timer.c"
	"${COMPAT_PIXMAN_DIR}/pixman-trap.c"
	"${COMPAT_PIXMAN_DIR}/pixman-utils.c"
	"${COMPAT_PIXMAN_DIR}/pixman-arm.c"
	"${CMAKE_CURRENT_LIST_DIR}/../src/pixman/pixman-arm-neon.c"
	"${COMPAT_PIXMAN_DIR}/pixman-x86.c"
	"${COMPAT_PIXMAN_DIR}/pixman-ppc.c"
	"${COMPAT_PIXMAN_DIR}/pixman-mips.c"
)

set(COMPAT_PIXMAN_ASM_SOURCES
	"${CMAKE_CURRENT_LIST_DIR}/../src/pixman/pixman-arm-neon-asm.S"
	"${COMPAT_PIXMAN_DIR}/pixman-arm-neon-asm-bilinear.S"
	"${CMAKE_CURRENT_LIST_DIR}/../src/pixman/pixman-arm-neon-psp2.S"
)

set(COMPAT_PIXMAN_SOURCES ${COMPAT_PIXMAN_C_SOURCES} ${COMPAT_PIXMAN_ASM_SOURCES})

set_source_files_properties(${COMPAT_PIXMAN_C_SOURCES} PROPERTIES
	COMPILE_OPTIONS "-O2;-Xssp=strong"
	COMPILE_DEFINITIONS "NDEBUG;HAVE_CONFIG_H;PACKAGE=pixman"
	INCLUDE_DIRECTORIES "${COMPAT_PIXMAN_CFG};${COMPAT_PIXMAN_DIR};${COMPAT_POSIX_INC};$ENV{PSP2_SDK}/target/include;$ENV{PSP2_SDK}/target/include_common"
)

set_source_files_properties(${COMPAT_PIXMAN_ASM_SOURCES} PROPERTIES
	COMPILE_DEFINITIONS "__ELF__;__ARM_NEON__;USE_ARM_NEON"
	INCLUDE_DIRECTORIES "${COMPAT_PIXMAN_CFG};${COMPAT_PIXMAN_DIR}"
)
