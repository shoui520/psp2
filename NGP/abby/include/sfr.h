#ifndef ABBY_SFR_H
#define ABBY_SFR_H

#include "types.h"

/*
 * Memory-mapped Special Function Registers (0x8000..0x80ff) of TI bq27520.
 * All 29 active SFR addresses verified from instruction flash disassembly.
 */
#define SFR_REG(addr)       (*(volatile uint8_t *)(uintptr_t)(addr))

/* Wakeup / Comm / I2C controller */
#define SFR_WAKE_STAT       SFR_REG(0x8013)
#define SFR_COMM_CTRL       SFR_REG(0x8014)
#define SFR_I2C_ADDR        SFR_REG(0x8016)
#define SFR_I2C_CFG         SFR_REG(0x8017)
#define SFR_I2C_ABORT       SFR_REG(0x8020)
#define SFR_I2C_BUSY        SFR_REG(0x8023)

/* Coulomb Counter (Integrating ADC) */
#define SFR_CC_CTRL         SFR_REG(0x8030)
#define SFR_CC_MODE         SFR_REG(0x8031)
#define SFR_CC_DATA_H       SFR_REG(0x8032)
#define SFR_CC_DATA_L       SFR_REG(0x8033)

/* Voltage / Temperature Multiplexed ADC */
#define SFR_ADC_CTRL        SFR_REG(0x8040)
#define SFR_ADC_DATA_H      SFR_REG(0x8041)
#define SFR_ADC_DATA_L      SFR_REG(0x8042)

/* Clock, System Control & Watchdog */
#define SFR_CLK_CTRL        SFR_REG(0x8050)
#define SFR_CLK_TRIM        SFR_REG(0x8053)
#define SFR_SYS_CTRL        SFR_REG(0x8060)
#define SFR_WDT_FEED        SFR_REG(0x8061)

/* Dedicated GPIO / Thermistor / BAT_DET / BAT_GD */
#define SFR_GPIO_OUT0       SFR_REG(0x8070)
#define SFR_GPIO_CFG0       SFR_REG(0x8071)
#define SFR_GPIO_BIAS       SFR_REG(0x8072)
#define SFR_GPIO_IN         SFR_REG(0x8073)
#define SFR_PWR_STAT        SFR_REG(0x8075)
#define SFR_GPIO_DIR        SFR_REG(0x8076)
#define SFR_GPIO_OUT1       SFR_REG(0x8078)
#define SFR_GPIO_BAT_LOW    SFR_REG(0x8079)
#define SFR_TS_PULLUP       SFR_REG(0x807c)

/* Interrupt controller & low-power sleep */
#define SFR_IRQ_ACK         SFR_REG(0x8090)
#define SFR_IRQ_EN          SFR_REG(0x8091)
#define SFR_IRQ_EDGE        SFR_REG(0x8092)
#define SFR_IRQ_WAKE        SFR_REG(0x8093)
#define SFR_LPM_CTRL        SFR_REG(0x80b0)

/* Bit definitions */
#define WAKE_STAT_FLAG      BIT8(7)

#define COMM_CTRL_EN        BIT8(5)
#define COMM_CTRL_WAKE      BIT8(2)
#define I2C_SLAVE_ADDR_8B   0xaaU
#define I2C_ABORT_SET       0x80U
#define I2C_BUSY_FLAG       BIT8(7)

#define CC_CTRL_ENABLE      BIT8(7)
#define CC_MODE_CAL_SHORT   BIT8(2)

#define ADC_MUX_OFF         0x00U
#define ADC_MUX_TEMP        0x02U
#define ADC_MUX_VCELL       0x03U

#define SYS_CTRL_DF_PROG    0x05U
#define SYS_CTRL_SLEEP      0x07U
#define SYS_CTRL_FLAG       BIT8(3)

#define GPIO_BIT_BIAS       BIT8(0)
#define GPIO_BIT_CAL_IN     BIT8(0)
#define GPIO_BIT_BAT_GD     BIT8(3)
#define GPIO_BIT_BAT_LOW    BIT8(1)
#define PWR_STAT_HIB_WAKE   BIT8(1)

#define IRQ_BIT_WAKE        BIT8(1)
#define IRQ_BIT_TIMER       BIT8(2)
#define IRQ_BIT_ADC         BIT8(3)
#define IRQ_BIT_CC          BIT8(4)
#define IRQ_BIT_COMM_RX     BIT8(6)
#define IRQ_BIT_COMM_TX     BIT8(7)

#endif /* ABBY_SFR_H */
