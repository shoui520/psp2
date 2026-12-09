#ifndef NGP_TOUCH_CYPRESS_PSOC4_REGS_H
#define NGP_TOUCH_CYPRESS_PSOC4_REGS_H

#include <stdint.h>

#define REG32(addr) (*(volatile uint32_t *)(uintptr_t)(addr))
#define REG16(addr) (*(volatile uint16_t *)(uintptr_t)(addr))
#define REG8(addr)  (*(volatile uint8_t  *)(uintptr_t)(addr))

/* =========================================================================
 * ARM Cortex-M0 System Control Space (SCS)
 * ========================================================================= */
#define SYST_CSR              REG32(0xE000E010U)
#define SYST_RVR              REG32(0xE000E014U)
#define SYST_CVR              REG32(0xE000E018U)

#define NVIC_ISER             REG32(0xE000E100U)
#define NVIC_ICER             REG32(0xE000E180U)
#define NVIC_ICPR             REG32(0xE000E280U)
#define NVIC_IPR(n)           REG32(0xE000E400U + 4U * (uint32_t)(n))

#define SCB_AIRCR             REG32(0xE000ED0CU)
#define SCB_SCR               REG32(0xE000ED10U)

#define SCB_AIRCR_SYSRESETREQ 0x05FA0004U
#define SCB_SCR_SLEEPDEEP     (1U << 2)

/* =========================================================================
 * PSoC 4 High-Speed I/O Matrix (HSIOM) - 0x40020000
 * ========================================================================= */
#define HSIOM_PORT_SEL(port)  REG32(0x40020000U + 0x100U * (uint32_t)(port))

/* =========================================================================
 * PSoC 4 System Resources Subsystem (SRSS) - 0x40030000
 * ========================================================================= */
#define SRSS_CLK_SELECT       REG32(0x40030000U)
#define SRSS_PWR_PWRSYS_TRIM1 REG32(0x40030004U)
#define SRSS_CLK_ILO_CONFIG   REG32(0x4003002CU)
#define SRSS_CLK_IMO_SELECT   REG32(0x40030028U)
#define SRSS_WDT_DISABLE_KEY  REG32(0x40030038U)
#define SRSS_WDT_COUNTER      REG32(0x4003003CU)
#define SRSS_WDT_MATCH        REG32(0x40030040U)
#define SRSS_SRSS_INTR        REG32(0x40030044U)
#define SRSS_SRSS_INTR_MASK   REG32(0x4003004CU)
#define SRSS_RES_CAUSE        REG32(0x40030054U)

#define SRSS_CLK_IMO_CONFIG   REG32(0x40030F08U)
#define SRSS_CLK_IMO_TRIM1    REG32(0x40030F0CU)
#define SRSS_CLK_IMO_TRIM2    REG32(0x40030F10U)
#define SRSS_CLK_IMO_TRIM3    REG32(0x40030F18U)

#define SRSS_WDT_KEY_VALUE    0xACED8865U

/* SFlash factory trim / silicon die info */
#define SFLASH_IMO_TRIM1_BASE 0x0FFFF1CDU
#define SFLASH_IMO_TRIM3_BASE 0x0FFFF1B4U
#define SFLASH_PWR_TRIM_WORD  REG16(0x0FFFF152U)
#define SFLASH_DIE_INFO_BASE  0x0FFFF178U

/* =========================================================================
 * PSoC 4 GPIO Ports - 0x40040000 (stride 0x100 per port)
 * ========================================================================= */
#define GPIO_PRT_DR(port)     REG32(0x40040000U + 0x100U * (uint32_t)(port) + 0x00U)
#define GPIO_PRT_PS(port)     REG32(0x40040000U + 0x100U * (uint32_t)(port) + 0x04U)
#define GPIO_PRT_PC(port)     REG32(0x40040000U + 0x100U * (uint32_t)(port) + 0x08U)
#define GPIO_PRT_PC2(port)    REG32(0x40040000U + 0x100U * (uint32_t)(port) + 0x14U)

/* =========================================================================
 * PSoC 4 Serial Communication Block (SCB0: EZ-I2C / EZ-SPI) - 0x40050000
 * ========================================================================= */
#define SCB0_CTRL             REG32(0x40050000U)
#define SCB0_STATUS           REG32(0x40050008U)
#define SCB0_EZ_STATUS        REG32(0x4005000CU)
#define SCB0_SPI_CTRL         REG32(0x40050020U)
#define SCB0_I2C_CTRL         REG32(0x40050060U)
#define SCB0_TX_CTRL          REG32(0x40050200U)
#define SCB0_RX_CTRL          REG32(0x40050300U)
#define SCB0_RX_MATCH         REG32(0x40050310U)
#define SCB0_EZ_TX_DATA(i)    REG32(0x40050400U + 4U * (uint32_t)(i))
#define SCB0_EZ_RX_DATA(i)    REG32(0x40050800U + 4U * (uint32_t)(i))

#define SCB0_INTR_I2C_EC      REG32(0x40050E80U)
#define SCB0_INTR_I2C_MASK    REG32(0x40050E88U)
#define SCB0_INTR_I2C_MASKED  REG32(0x40050E8CU)
#define SCB0_INTR_SPI_EC      REG32(0x40050EC0U)
#define SCB0_INTR_SPI_MASK    REG32(0x40050EC8U)
#define SCB0_INTR_SPI_MASKED  REG32(0x40050ECCU)

/* =========================================================================
 * PSoC 4 CPU Subsystem (CPUSS / SROM SYSREQ / Flash) - 0x40100000
 * ========================================================================= */
#define CPUSS_CONFIG          REG32(0x40100000U)
#define CPUSS_SYSREQ          REG32(0x40100004U)
#define CPUSS_SYSARG          REG32(0x40100008U)
#define CPUSS_FLASH_CTL       REG32(0x40100030U)

#define CPUSS_SYSREQ_GO       0x80000000U
#define CPUSS_SROM_KEY1       0xB6U
#define CPUSS_SROM_KEY2_BASE  0xD3U

/* =========================================================================
 * Cypress TrueTouch Gen5 Capacitive Sensing Engine (MSC / CSD) - 0x400A0000
 * ========================================================================= */
#define CSD_CTRL              REG32(0x400A0000U)
#define CSD_CMD               REG32(0x400A0008U)
#define CSD_TX_CFG0           REG32(0x400A0020U)
#define CSD_TX_CFG1           REG32(0x400A0024U)
#define CSD_SUBCONV_OFFSET    REG32(0x400A0028U)
#define CSD_NOISE_CTL         REG32(0x400A0030U)
#define CSD_TIMING_CTL        REG32(0x400A0050U)
#define CSD_RX_GAIN_CTL       REG32(0x400A0060U)
#define CSD_ANALOG_STATUS     REG32(0x400A0064U)
#define CSD_MOD_CTL           REG32(0x400A0080U)
#define CSD_IDAC_RANGE        REG32(0x400A00A0U)
#define CSD_AFE_MODE          REG32(0x400A00B0U)
#define CSD_AFE_BIAS          REG32(0x400A00B4U)
#define CSD_VREF_CTL          REG32(0x400A00E0U)
#define CSD_PWR_CTL           REG32(0x400A00F0U)
#define CSD_TEST_CTL          REG32(0x400A00F8U)

#define CSD_TX_MASK0          REG32(0x400A0200U)
#define CSD_TX_MASK1          REG32(0x400A0204U)
#define CSD_TX_MASK2          REG32(0x400A0208U)

#define CSD_SEQ_CFG0          REG32(0x400A0400U)
#define CSD_SEQ_CFG1          REG32(0x400A0404U)

#define CSD_INTR_FAULT        REG32(0x400A0FC0U)
#define CSD_INTR_FAULT_MASK   REG32(0x400A0FC8U)
#define CSD_INTR_SCAN         REG32(0x400A0FD0U)
#define CSD_INTR_SCAN_MASK    REG32(0x400A0FD8U)

#define CSD_ACCUM_BASE        ((volatile uint32_t *)0x400A4000U)
#define CSD_ACCUM_HWORD       ((volatile uint16_t *)0x400A4000U)
#define CSD_SEQ_RAM           ((volatile uint32_t *)0x400A5000U)
#define CSD_PIN_CFG           ((volatile uint32_t *)0x400A6000U)
#define CSD_PIN_DEFAULT       REG32(0x400A6100U)
#define CSD_IDAC_CH           ((volatile uint32_t *)0x400A7000U)

/* SRAM relocated vector table */
#define SRAM_VECTORS          ((volatile uint32_t *)0x20000000U)

/* NVIC IRQ numbers on Cypress CY8CTMA4xx (PSoC 4 TrueTouch Gen5) */
#define IRQ_WDT               3
#define IRQ_SCB0              4
#define IRQ_CSD_SCAN          5
#define IRQ_CSD_FAULT         6

#endif /* NGP_TOUCH_CYPRESS_PSOC4_REGS_H */
