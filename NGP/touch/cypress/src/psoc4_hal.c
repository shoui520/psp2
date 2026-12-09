/*
 * psoc4_hal.c - Cypress PSoC 4 (CY8CTMA4xx, ARM Cortex-M0) Hardware Abstraction Layer
 *
 * Reimplements original firmware 0xCB0C..0xD5CE:
 *   - Vector table relocation to SRAM (0xD1AE)
 *   - System clocks, IMO trim, ILO frequency calibration (0xCDAE, 0xCE98, 0xCEEC, 0xD514, 0xD566)
 *   - Watchdog timer, 64-bit microsecond clock, 3-slot software timer engine (0xCB0C..0xCD92, 0xCF32..0xD13C)
 *   - Cortex-M0 NVIC, Sleep/DeepSleep WFI, System Reset (0xCE4C..0xCF2C, 0xCFC2..0xD006)
 *   - GPIO & HSIOM pin control (0xD20A..0xD2B8)
 *   - SROM SYSREQ syscalls, Silicon ID/Die Info, Flash Row Write (0xD014..0xD09A, 0xD4CC..0xD512)
 *   - SCB0 EZ-I2C / EZ-SPI slave controller & ISR (0xD2C4..0xD49E)
 */
#include "firmware.h"

extern const uint32_t g_flash_vectors[4];
extern void Default_Fault_Handler(void);

/* =========================================================================
 * HAL Internal State (original 0x20000588..0x200005AF & 0x20002068..0x200020BB)
 * ========================================================================= */
typedef struct SwTimerSlot {
	void   (*callback)(int slot);
	uint32_t reserved;
	uint64_t deadline_us;
} SwTimerSlot;

static uint8_t  s_wdt_was_disabled = 0;       /* 0x20000588 */
static uint32_t s_wdt_max_ticks    = 0xFFFFU; /* 0x2000058C */
static uint32_t s_imo_mhz          = 24U;     /* 0x20000590 */
static uint32_t s_ilo_period_q8    = 0x1900U; /* 0x20000594 */
static void   (*s_wdt_match_cb)(void) = NULL; /* 0x20000598 */
static uint32_t s_ilo_cur_period_q8 = 0x1900U;/* 0x2000059C */

static uint32_t s_scb_tx_expected  = 0;       /* 0x200005A0 */
static uint32_t s_scb_rx_count     = 0;       /* 0x200005A4 */
static uint8_t  s_scb_initialized  = 0;       /* 0x200005A8 */
static void   (*s_scb_event_cb)(uint32_t) = NULL; /* 0x200005AC */

static SwTimerSlot s_timers[3];               /* 0x20002068..0x20002097 */
static uint16_t    s_wdt_last_cnt  = 0;       /* 0x20002098 */
static uint64_t    s_uptime_us     = 0;       /* 0x200020A0 */
static uint8_t     s_ilo_recal_due = 0;       /* 0x200020A9 */
static int         s_ilo_timer_id  = -1;      /* 0x200020AC */

static volatile uint32_t *s_scb_intr_reg        = NULL; /* 0x200020B0 */
static volatile uint32_t *s_scb_intr_mask_reg   = NULL; /* 0x200020B4 */
static volatile uint32_t *s_scb_intr_masked_reg = NULL; /* 0x200020B8 */

/* =========================================================================
 * Vector Relocation (0xD1AE) & Busy-Wait Delay (0xD1F0, 0xCD04, 0xCD1C)
 * ========================================================================= */
void hal_relocate_vectors(void)
{
	int i;
	for (i = 31; i >= 0; i--) {
		if (i < 4)
			SRAM_VECTORS[i] = g_flash_vectors[i];
		else
			SRAM_VECTORS[i] = (uint32_t)(uintptr_t)&Default_Fault_Handler;
	}
	CPUSS_CONFIG |= 1U; /* VECS_IN_RAM */
	app_entry();
}

void hal_delay_cycles(uint32_t cycles)
{
	volatile uint32_t loops = cycles >> 2;
	while (loops != 0U)
		loops--;
}

void hal_delay_ms(uint32_t ms)
{
	uint32_t per_ms = (1000000U * s_imo_mhz + 999U) >> 10;
	hal_delay_cycles(ms * per_ms);
}

void hal_delay_us(uint32_t us)
{
	uint32_t per_us = (1000000U * s_imo_mhz + 999999U) >> 20;
	hal_delay_cycles(us * per_us);
}

/* =========================================================================
 * Cortex-M0 NVIC, Sleep & Reset (0xCE4C..0xCF2C, 0xCFC2..0xD006, 0xD13C)
 * ========================================================================= */
void hal_nvic_set_vector(int irq, void (*handler)(void))
{
	SRAM_VECTORS[16 + irq] = (uint32_t)(uintptr_t)handler;
}

void hal_nvic_enable(int irq)
{
	NVIC_ISER = 1U << (irq & 0x0F);
}

void hal_nvic_disable(int irq)
{
	NVIC_ICER = 1U << (irq & 0x0F);
}

void hal_nvic_clear_pending(int irq)
{
	NVIC_ICPR |= 1U << (irq & 0x1F);
}

void hal_nvic_set_priority(uint32_t irq, uint32_t prio)
{
	uint32_t shift = 8U * (irq & 3U) + 6U;
	uint32_t key = irq_save();
	uint32_t val = NVIC_IPR(irq >> 2) & ~(3U << shift);
	NVIC_IPR(irq >> 2) = val | ((prio & 3U) << shift);
	irq_restore(key);
}

void hal_enter_sleep(int mode)
{
	if (mode == 1)
		SCB_SCR &= ~SCB_SCR_SLEEPDEEP;
	else
		SCB_SCR |= SCB_SCR_SLEEPDEEP;

	__asm__ volatile("dmb\n\tisb\n\twfi" ::: "memory");

	if (mode == 2 && (int32_t)SRSS_CLK_ILO_CONFIG < 0) {
		uint32_t start = SRSS_WDT_COUNTER;
		while (SRSS_WDT_COUNTER == start)
			;
	}
}

void hal_enter_deep_sleep(void)
{
	hal_enter_sleep(2);
}

void hal_wait_for_cond(int sleep_mode, int (*cond)(void *), void *arg)
{
	for (;;) {
		uint32_t key = irq_save();
		if (cond(arg) != 0) {
			irq_restore(key);
			return;
		}
		hal_enter_sleep(sleep_mode);
		irq_restore(key);
	}
}

void hal_wait_sleep_cond(int (*cond)(void *), void *arg)
{
	hal_wait_for_cond(1, cond, arg);
}

void hal_wait_deepsleep_cond(int (*cond)(void *), void *arg)
{
	hal_wait_for_cond(2, cond, arg);
}

void hal_system_reset(void)
{
	SCB_AIRCR = SCB_AIRCR_SYSRESETREQ;
}

void hal_fatal_halt(void)
{
	(void)irq_save();
	for (;;)
		;
}

/* =========================================================================
 * System Clocks, IMO Trim & ILO Calibration (0xCDAE, 0xCE98, 0xCEEC, 0xCFAA)
 * ========================================================================= */
static void wdt_isr(void)
{
	SRSS_SRSS_INTR |= 1U;
	SRSS_SRSS_INTR_MASK &= ~1U;
	if (s_wdt_match_cb != NULL)
		s_wdt_match_cb();
}

void hal_set_imo_mhz(uint32_t mhz)
{
	uint32_t cur_sel = SRSS_CLK_IMO_CONFIG & 7U;
	uint32_t new_sel = (mhz - 24U) >> 2;

	if (new_sel >= cur_sel) {
		uint32_t wait = (mhz == 48U) ? (16U | 2U) : 1U;
		CPUSS_FLASH_CTL = wait;
	}

	SRSS_CLK_IMO_CONFIG = 0U;
	SRSS_CLK_IMO_TRIM1 = REG8(SFLASH_IMO_TRIM1_BASE + mhz);
	SRSS_CLK_IMO_TRIM2 = 0U;
	SRSS_CLK_IMO_TRIM3 = REG8(SFLASH_IMO_TRIM3_BASE + mhz);
	hal_delay_cycles(50U);

	if (mhz > 24U) {
		SRSS_CLK_IMO_CONFIG = new_sel - 1U;
		hal_delay_cycles(50U);
		SRSS_CLK_IMO_CONFIG = new_sel;
	}

	if (new_sel < cur_sel) {
		uint32_t wait = (mhz == 48U) ? (16U | 2U) : 1U;
		CPUSS_FLASH_CTL = wait;
	}

	SRSS_PWR_PWRSYS_TRIM1 = ((uint32_t)(SFLASH_PWR_TRIM_WORD & 0x03FFU) * mhz) / 48U;
	s_imo_mhz = mhz;
}

uint32_t hal_calibrate_ilo(void)
{
	uint32_t key = irq_save();
	uint32_t t0, t1, elapsed, period_q8;

	t0 = SRSS_WDT_COUNTER;
	while (SRSS_WDT_COUNTER == t0)
		;

	SYST_CVR = 0U;
	t1 = SRSS_WDT_COUNTER;
	while (SRSS_WDT_COUNTER == t1)
		;

	elapsed = 0x00FFFFFFU - (SYST_CVR & 0x00FFFFFFU);
	period_q8 = (elapsed << 8) / s_imo_mhz;

	/* Sanity clamp ILO tick period (nominal ~31.25 us => ~8000 in Q8) */
	if (period_q8 < 4000U || period_q8 > 16000U) {
		s_ilo_cur_period_q8 = s_ilo_period_q8;
	} else {
		s_ilo_cur_period_q8 = period_q8;
		s_ilo_period_q8 = period_q8;
	}

	irq_restore(key);
	return s_ilo_cur_period_q8;
}

void hal_sys_init(void)
{
	hal_set_imo_mhz(48U);
	SRSS_CLK_IMO_SELECT = 16U;
	hal_nvic_enable(IRQ_WDT);
	SRSS_WDT_DISABLE_KEY = SRSS_WDT_KEY_VALUE;
	s_wdt_was_disabled = 0U;
	hal_nvic_set_vector(IRQ_WDT, wdt_isr);
	SYST_CSR = 5U; /* Enable + CPU clock */
	SYST_RVR = 0x00FFFFFFU;
	(void)hal_calibrate_ilo();
}

int hal_get_reset_cause(void)
{
	uint32_t cause = SRSS_RES_CAUSE;
	if ((cause & 1U) != 0U)
		return 1;
	if ((cause & 0x10U) != 0U)
		return 2;
	return 0;
}

void hal_clk_pump_enable(int enable)
{
	if (enable != 0)
		SRSS_CLK_SELECT |= 0x00800000U;
	else
		SRSS_CLK_SELECT &= ~0x00800000U;
}

/* =========================================================================
 * Watchdog & 64-bit Microsecond Software Timers (0xCB0C..0xCD84, 0xCF4A..0xD13C)
 * ========================================================================= */
static uint32_t floor_log2(uint32_t val)
{
	uint32_t n = 0;
	while ((val >>= 1) != 0U)
		n++;
	return n;
}

void hal_wdt_set_period(uint32_t ms)
{
	uint32_t target_us = (1000U * ms) / 3U;
	uint32_t ticks = ((0xFFFFU * s_ilo_cur_period_q8) >> 8) / target_us;
	uint32_t ignore_bits = floor_log2(ticks);
	s_wdt_max_ticks = (1U << (16U - ignore_bits)) - 1U;
	SRSS_WDT_MATCH = (SRSS_WDT_MATCH & 0xFFF0FFFFU) | (ignore_bits << 16);
}

void hal_wdt_enable(void)
{
	SRSS_WDT_DISABLE_KEY = 0U;
	s_wdt_was_disabled = 1U;
}

void hal_wdt_clear(void)
{
	SRSS_SRSS_INTR |= 1U;
}

void hal_wdt_disable_for_sleep(void)
{
	s_wdt_was_disabled = (SRSS_WDT_DISABLE_KEY != SRSS_WDT_KEY_VALUE) ? 1U : 0U;
	SRSS_WDT_DISABLE_KEY = SRSS_WDT_KEY_VALUE;
	SRSS_CLK_ILO_CONFIG &= ~0x80000000U;
}

void hal_wdt_restore_after_sleep(void)
{
	SRSS_WDT_DISABLE_KEY = SRSS_WDT_KEY_VALUE;
	SRSS_CLK_ILO_CONFIG |= 0x80000000U;
	SRSS_WDT_DISABLE_KEY = (s_wdt_was_disabled != 0U) ? 0U : SRSS_WDT_KEY_VALUE;
	(void)hal_calibrate_ilo();
}

void hal_wdt_schedule_match(uint32_t us, void (*cb)(void))
{
	uint32_t key = irq_save();
	uint32_t delta = (us << 8) / s_ilo_cur_period_q8;
	if (delta < 5U)
		delta = 5U;
	s_wdt_match_cb = cb;
	SRSS_WDT_MATCH = (SRSS_WDT_MATCH & 0x000F0000U) |
	                 (uint16_t)(SRSS_WDT_COUNTER + delta);
	SRSS_SRSS_INTR_MASK |= 1U;
	irq_restore(key);
}

static void timer_update_uptime(void)
{
	uint16_t now = (uint16_t)SRSS_WDT_COUNTER;
	uint16_t diff = (s_wdt_last_cnt > now)
		? (uint16_t)(0xFFFFU - s_wdt_last_cnt + now)
		: (uint16_t)(now - s_wdt_last_cnt);
	s_uptime_us += ((uint64_t)s_ilo_cur_period_q8 * (uint64_t)diff) >> 8;
	s_wdt_last_cnt = now;
}

uint64_t timer_get_us(void)
{
	uint32_t key = irq_save();
	timer_update_uptime();
	uint64_t now = s_uptime_us;
	irq_restore(key);
	return now;
}

uint32_t timer_get_ms(void)
{
	uint32_t key = irq_save();
	timer_update_uptime();
	uint32_t ms = (uint32_t)(s_uptime_us / 1000ULL);
	irq_restore(key);
	return ms;
}

static void timer_dispatch(void)
{
	uint32_t key = irq_save();
	uint64_t earliest;
	int earliest_idx;

	for (;;) {
		int i;
		earliest = 0xFFFFFFFFFFFFFFFFULL;
		earliest_idx = -1;

		for (i = 2; i >= 0; i--) {
			if (s_timers[i].callback != NULL && s_timers[i].deadline_us != 0ULL) {
				if (s_timers[i].deadline_us < timer_get_us() + 50ULL) {
					s_timers[i].deadline_us = 0ULL;
					s_timers[i].callback(i);
				} else if (s_timers[i].deadline_us < earliest) {
					earliest = s_timers[i].deadline_us;
					earliest_idx = i;
				}
			}
		}

		if (earliest >= timer_get_us() + 50ULL)
			break;

		if (earliest_idx >= 0) {
			s_timers[earliest_idx].deadline_us = 0ULL;
			s_timers[earliest_idx].callback(earliest_idx);
		}
	}

	if (earliest != 0xFFFFFFFFFFFFFFFFULL) {
		uint32_t max_us = (s_wdt_max_ticks * s_ilo_cur_period_q8) >> 8;
		uint64_t now = timer_get_us();
		uint32_t rem = (now >= earliest) ? 0U : (uint32_t)(earliest - now);
		if (rem > max_us)
			rem = max_us;
		hal_wdt_schedule_match(rem, timer_dispatch);
	}

	irq_restore(key);
}

static void timer_ilo_recal_cb(int slot)
{
	(void)slot;
	s_ilo_recal_due = 1U;
}

void timer_arm(int handle, uint32_t us)
{
	uint32_t key = irq_save();
	if (handle >= 0 && handle < 3) {
		s_timers[handle].deadline_us = timer_get_us() + us;
		timer_dispatch();
	}
	irq_restore(key);
}

int timer_alloc(void (*cb)(int))
{
	uint32_t key = irq_save();
	int i;
	for (i = 2; i >= 0; i--) {
		if (s_timers[i].callback == NULL) {
			s_timers[i].callback = cb;
			s_timers[i].deadline_us = 0ULL;
			break;
		}
	}
	irq_restore(key);
	return i;
}

void timer_init(void)
{
	int i;
	for (i = 0; i < 3; i++) {
		s_timers[i].callback = NULL;
		s_timers[i].reserved = 0U;
		s_timers[i].deadline_us = 0ULL;
	}
	s_wdt_last_cnt = 0U;
	s_uptime_us = 0ULL;
	timer_update_uptime();
	s_ilo_recal_due = 0U;
	s_ilo_timer_id = timer_alloc(timer_ilo_recal_cb);
	timer_arm(s_ilo_timer_id, 30000000U); /* 30s ILO recalibration interval */
}

void timer_poll_ilo_recal(void)
{
	if (s_ilo_recal_due == 1U) {
		s_ilo_recal_due = 0U;
		(void)hal_calibrate_ilo();
		timer_arm(s_ilo_timer_id, 30000000U);
	}
}

/* =========================================================================
 * GPIO & HSIOM Pin Control (0xD20A..0xD2B8)
 * ========================================================================= */
void gpio_set_pin_table(int idx, int value)
{
	volatile uint32_t *reg = g_gpio_pin_table[idx].reg;
	uint32_t mask = g_gpio_pin_table[idx].mask;
	if (value != 0)
		*reg |= mask;
	else
		*reg &= ~mask;
}

void gpio_config_pin(int port, int pin, int hsiom, int drive_mode)
{
	uint32_t hshift = 4U * (uint32_t)pin;
	uint32_t pshift = 3U * (uint32_t)pin;
	HSIOM_PORT_SEL(port) = (HSIOM_PORT_SEL(port) & ~(0x0FU << hshift)) |
	                       ((uint32_t)(hsiom & 0x0F) << hshift);
	GPIO_PRT_PC(port) = (GPIO_PRT_PC(port) & ~(0x07U << pshift)) |
	                    ((uint32_t)(drive_mode & 0x07) << pshift);
}

void gpio_set_drive_mode(int port, int pin, int drive_mode)
{
	uint32_t pshift = 3U * (uint32_t)pin;
	GPIO_PRT_PC(port) = (GPIO_PRT_PC(port) & ~(0x07U << pshift)) |
	                    ((uint32_t)(drive_mode & 0x07) << pshift);
}

void gpio_set_slew_mode(int port, int fast)
{
	uint32_t bit = 1U << 25;
	if (fast == 1)
		GPIO_PRT_PC(port) |= bit;
	else
		GPIO_PRT_PC(port) &= ~bit;
}

void gpio_write_pin(int port, int pin, int value)
{
	uint32_t bit = 1U << (uint32_t)pin;
	if (value != 0)
		GPIO_PRT_DR(port) |= bit;
	else
		GPIO_PRT_DR(port) &= ~bit;
}

int gpio_read_pin(int port, int pin)
{
	return (int)((GPIO_PRT_PS(port) >> (uint32_t)pin) & 1U);
}

/* =========================================================================
 * SROM SYSREQ, Silicon ID & Flash Programming (0xD014..0xD09A, 0xD4CC..0xD5CE)
 * ========================================================================= */
uint32_t srom_sysreq(uint32_t opcode, uint32_t *arg_word)
{
	uint32_t key = irq_save();
	uint8_t *b = (uint8_t *)arg_word;
	b[0] = CPUSS_SROM_KEY1;
	b[1] = (uint8_t)(CPUSS_SROM_KEY2_BASE + opcode);
	CPUSS_SYSARG = *arg_word;
	CPUSS_SYSREQ = opcode | CPUSS_SYSREQ_GO;
	while ((int32_t)CPUSS_SYSREQ < 0)
		;
	uint32_t res = CPUSS_SYSARG;
	irq_restore(key);
	return res;
}

int srom_get_silicon_id(SiliconDieInfo *out)
{
	uint32_t arg = 0U;
	uint32_t res = srom_sysreq(0U, &arg);
	if ((res >> 28) != 0x0AU)
		return 0;

	out->silicon_id = (uint16_t)(res & 0xFFFFU);
	out->family_id  = (uint16_t)(CPUSS_SYSREQ & 0x0FFFU);
	out->revision   = (uint8_t)((res >> 16) & 0xFFU);
	out->lot_id[0]  = REG8(SFLASH_DIE_INFO_BASE + 0U);
	out->lot_id[1]  = REG8(SFLASH_DIE_INFO_BASE + 1U);
	out->lot_id[2]  = REG8(SFLASH_DIE_INFO_BASE + 2U);
	out->wafer_id   = REG8(SFLASH_DIE_INFO_BASE + 3U);
	out->die_x      = REG8(SFLASH_DIE_INFO_BASE + 4U);
	out->die_y      = REG8(SFLASH_DIE_INFO_BASE + 5U);
	out->die_sort   = REG8(SFLASH_DIE_INFO_BASE + 6U);
	out->die_minor  = REG8(SFLASH_DIE_INFO_BASE + 7U);
	return 1;
}

typedef struct FlashClockSave {
	uint8_t imo_sel;
	uint8_t imo_cfg;
	uint8_t imo_trim1;
	uint8_t imo_trim3;
	uint8_t flash_ctl;
} FlashClockSave;

static int flash_prepare_clocks(FlashClockSave *save)
{
	uint32_t key = irq_save();
	save->imo_sel   = (uint8_t)SRSS_CLK_IMO_SELECT;
	save->imo_cfg   = (uint8_t)(SRSS_CLK_IMO_CONFIG & 7U);
	save->imo_trim1 = (uint8_t)SRSS_CLK_IMO_TRIM1;
	save->imo_trim3 = (uint8_t)SRSS_CLK_IMO_TRIM3;
	save->flash_ctl = (uint8_t)CPUSS_FLASH_CTL;

	/* SROM opcode 0x15 = Write User SFlash / Prep Flash Clock */
	CPUSS_SYSARG = 0xE8B6U;
	CPUSS_SYSREQ = 0x80000015U;
	while ((int32_t)CPUSS_SYSREQ < 0)
		;
	uint32_t res = CPUSS_SYSARG;
	irq_restore(key);
	return (res == 0xA0000000U) ? 0 : 4;
}

static void flash_restore_clocks(const FlashClockSave *save)
{
	SRSS_CLK_IMO_SELECT = save->imo_sel;
	if (save->imo_cfg > 6U)
		CPUSS_FLASH_CTL = (CPUSS_FLASH_CTL & ~3U) | (save->flash_ctl & 3U);

	SRSS_CLK_IMO_CONFIG = 0U;
	SRSS_CLK_IMO_TRIM1 = save->imo_trim1;
	SRSS_CLK_IMO_TRIM2 = 0U;
	SRSS_CLK_IMO_TRIM3 = save->imo_trim3;

	if (save->imo_cfg != 0U) {
		hal_delay_cycles(50U);
		SRSS_CLK_IMO_CONFIG = (uint32_t)(save->imo_cfg - 1U);
		hal_delay_cycles(50U);
		SRSS_CLK_IMO_CONFIG = save->imo_cfg;
	}
	if (save->imo_cfg < 6U)
		CPUSS_FLASH_CTL = (CPUSS_FLASH_CTL & ~3U) | (save->flash_ctl & 3U);
}

static int flash_write_internal(void *dst, const void *src, uint32_t len, int fill_mode)
{
	FlashClockSave save;
	if (flash_prepare_clocks(&save) != 0)
		return 4;
	int rc = rom_flash_write_row(dst, src, len, fill_mode);
	flash_restore_clocks(&save);
	return rc;
}

int flash_write_bytes(void *dst, const void *src, uint32_t len)
{
	return flash_write_internal(dst, src, len, 0);
}

int flash_fill_bytes(void *dst, uint32_t value, uint32_t len)
{
	uint32_t tmp[2];
	tmp[0] = value;
	tmp[1] = len;
	return flash_write_internal(dst, tmp, len, 1);
}

/* =========================================================================
 * SCB0 EZ-I2C / EZ-SPI Slave Controller (0xD2C4..0xD49E)
 * ========================================================================= */
static void scb0_isr(void)
{
	uint32_t masked = *s_scb_intr_masked_reg;
	uint32_t events = 0U;

	if ((masked & 8U) != 0U) {
		while ((int32_t)SCB0_EZ_STATUS < 0)
			;
		uint32_t tx_cnt = SCB0_EZ_STATUS & 0x1FFU;
		*s_scb_intr_reg = 8U;
		if (tx_cnt >= s_scb_tx_expected)
			events |= 4U; /* TX read-complete */
	}

	if ((masked & 4U) != 0U) {
		*s_scb_intr_reg = 4U;
		events |= 2U; /* RX write-complete */
		while ((int32_t)SCB0_EZ_STATUS < 0)
			;
		s_scb_rx_count = ((SCB0_EZ_STATUS >> 16) & 0x1FFU) - 256U;
	}

	if ((masked & 1U) != 0U) {
		*s_scb_intr_reg = 1U;
		events |= 1U; /* Address match / bus active */
	}

	if (s_scb_event_cb != NULL)
		s_scb_event_cb(events);
}

int scb0_init(void)
{
	SCB0_CTRL = 0x00021300U;
	SCB0_STATUS = 0x01000000U;
	hal_nvic_set_vector(IRQ_SCB0, scb0_isr);
	hal_nvic_set_priority(IRQ_SCB0, 1U);
	hal_nvic_clear_pending(IRQ_SCB0);
	hal_nvic_enable(IRQ_SCB0);
	s_scb_initialized = 1U;
	return 1;
}

void scb0_enable(void)
{
	SCB0_CTRL |= 0x80000000U;
}

void scb0_disable(void)
{
	SCB0_CTRL &= ~0x80000000U;
}

int scb0_configure(const ScbConfig *cfg)
{
	SCB0_CTRL &= ~0x80000000U;

	if (cfg->mode != 0U) {
		/* SPI slave mode */
		const uint8_t *b = (const uint8_t *)&cfg->addr_or_cfg;
		SCB0_CTRL = (SCB0_CTRL & 0xFCFFFFFFU) | 0x01000000U;
		SCB0_SPI_CTRL = ((uint32_t)b[1] << 2) | ((uint32_t)b[2] << 3) | ((uint32_t)b[0] << 24);
		SCB0_TX_CTRL = (uint32_t)b[3] - 1U;
		SCB0_RX_CTRL = (uint32_t)b[3] - 1U;
		s_scb_intr_reg        = &SCB0_INTR_SPI_EC;
		s_scb_intr_mask_reg   = &SCB0_INTR_SPI_MASK;
		s_scb_intr_masked_reg = &SCB0_INTR_SPI_MASKED;
	} else {
		/* I2C slave mode (7-bit address in cfg->addr_or_cfg, e.g. 0x64) */
		SCB0_CTRL &= 0xFCFFFFFFU;
		SCB0_I2C_CTRL |= 0x40000000U;
		SCB0_TX_CTRL = 0x0107U;
		SCB0_RX_CTRL = 0x0107U;
		SCB0_RX_MATCH = (cfg->addr_or_cfg << 1) | 0x00FF0000U;
		SCB0_I2C_CTRL |= 0x40000000U;
		s_scb_intr_reg        = &SCB0_INTR_I2C_EC;
		s_scb_intr_mask_reg   = &SCB0_INTR_I2C_MASK;
		s_scb_intr_masked_reg = &SCB0_INTR_I2C_MASKED;
	}

	*s_scb_intr_mask_reg = 0x0DU; /* ADDR_MATCH | WRITE_STOP | READ_STOP */
	SCB0_CTRL |= 0x80000000U;
	return 0;
}

void scb0_set_callback(void (*cb)(uint32_t events))
{
	uint32_t key = irq_save();
	s_scb_event_cb = cb;
	irq_restore(key);
}

void scb0_write_tx(const uint8_t *buf, uint32_t len)
{
	uint32_t key = irq_save();
	s_scb_tx_expected = len;
	irq_restore(key);

	while (len-- != 0U)
		SCB0_EZ_TX_DATA(len) = buf[len];
}

uint32_t scb0_read_rx(uint8_t *buf, uint32_t max_len)
{
	uint32_t key = irq_save();
	uint32_t n = (s_scb_rx_count < max_len) ? s_scb_rx_count : max_len;
	irq_restore(key);

	while ((SCB0_EZ_STATUS & 0x40000000U) != 0U)
		;

	uint32_t i;
	for (i = 0U; i < n; i++)
		buf[i] = (uint8_t)SCB0_EZ_RX_DATA(i);
	return n;
}
