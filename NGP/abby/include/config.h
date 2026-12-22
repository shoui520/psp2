#ifndef ABBY_CONFIG_H
#define ABBY_CONFIG_H

/*
 * Abby (PS Vita BIC, TI bq27520) firmware configuration.
 * ABBY_FW is passed by the build system:
 *   0x0413 (FAT, DF v004a),
 *   0x0414 (late FAT, DF v004c), or
 *   0x0416 (Slim standalone Abby, dual-profile bq27520-G4 / ROM v0802+).
 */
#ifndef ABBY_FW
#define ABBY_FW             0x0414
#endif

#define ABBY_DEVICE_TYPE    0x0520U

#if ABBY_FW == 0x0413
#define ABBY_FW_VERSION     0x0413U
#define ABBY_HW_VERSION     0x00a3U
#define ABBY_DF_VERSION     0x004aU
#define ABBY_HDR_FW_WORD    0x3f0413UL
#define ABBY_HAS_DUAL_PROFILE 0
#define ABBY_HAS_ROM_V0802    0
#elif ABBY_FW == 0x0414
#define ABBY_FW_VERSION     0x0414U
#define ABBY_HW_VERSION     0x00a3U
#define ABBY_DF_VERSION     0x004cU
#define ABBY_HDR_FW_WORD    0x3f0414UL
#define ABBY_HAS_DUAL_PROFILE 0
#define ABBY_HAS_ROM_V0802    0
#elif ABBY_FW == 0x0416
#define ABBY_FW_VERSION     0x0416U
#define ABBY_HW_VERSION     0x00a9U
#define ABBY_DF_VERSION     0x004eU
#define ABBY_HDR_FW_WORD    0x3f0416UL
#define ABBY_HAS_DUAL_PROFILE 1
#define ABBY_HAS_ROM_V0802    1
#else
#error "Unsupported ABBY_FW (expected 0x0413, 0x0414, or 0x0416)"
#endif

/* Instruction Flash & Data Flash geometry */
#define ABBY_IF_START       0x0000U
#define ABBY_IF_WORDS       0x4000U   /* 16384 x 24-bit words (49152 bytes) */
#define ABBY_DF_START       0x4000U
#define ABBY_DF_SIZE        0x0400U   /* 1024 bytes (16 rows x 64 bytes) */
#define ABBY_DF_ROW_SIZE    64U
#define ABBY_DF_ROW_COUNT   16U
#define ABBY_DF_META_ROW    30U       /* ROM row index 0x1e (0x43c0..0x43ff) */
#define ABBY_DF_BACKUP_ROW  29U       /* ROM row index 0x1d (0x4380..0x43bf) */
#define ABBY_DF_PRIME_ROW   28U       /* ROM row index 0x1c (0x4340..0x437f) */

/* RAM geometry */
#define ABBY_RAM_START      0x0000U
#define ABBY_RAM_END        0x0400U
#define ABBY_PAGE0_SIZE     0x0100U
#define ABBY_STACK_BASE     0x02a0U
#define ABBY_STACK_TOP      0x0400U

#endif /* ABBY_CONFIG_H */
