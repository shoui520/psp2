/*
 * startup.c - Grover's start code, called from start.S where the miniboot loaded NBL, with
 * the MMU off: the pins, the clocks, the resets and the power switches set up (the
 * register writes of the EMMA Mobile 1's boot loaders, by the board's revision), the first
 * page tables and the MMU, then NBL's sections put in place
 *
 * It runs at its physical addresses until the MMU is on, so what it keeps is in its own
 * data, not in the BSS, which is cleared at its end.
 */
#include <sys/param.h>
#include <arm/armreg.h>

#include "arm/mmu.h"
#include "em1/mp200reg.h"

#define	CPU_MHZ			500	/* the cycle counter's rate */
#define	POWER_TIMEOUT		1000000	/* microseconds */
#define	FATAL_POWER		'D'

#define	GPIO_ERROR_LED		(1 << 9)	/* GPIO 73 */

/* the board revision's pins in GP_IH: GPIO 52-53 and 54-55 */
#define	BOARD_REV(in)		((((in) >> 21) & 0xc) | (((in) << 10) >> 30))

#define	RAM_SIZE		0x10000000

/* the first level table and the vectors' second level table, below NBL's stacks */
#define	STARTUP_L1		((u_int32_t *)0x31ff8000)
#define	STARTUP_L2		((u_int32_t *)0x31ffc000)
#define	VECTOR_PAGE		0xffff0000
#define	VECTOR_PAGE_PA		0x31ffd000

#define	STARTUP_DATA		__attribute__((__section__(".data")))

#define	CP15_READ(reg) __extension__ ({						\
	u_int cp15_value;							\
	__asm __volatile("mrc p15, 0, %0, " reg : "=r" (cp15_value));		\
	cp15_value;								\
})
#define	CP15_WRITE(reg, value)							\
	__asm __volatile("mcr p15, 0, %0, " reg : : "r" (value))

/* a register's offset in its block and its value; REG_INIT_END ends a table */
struct reg_init {
	u_int32_t	offset;
	u_int32_t	value;
};
#define	REG_INIT_END		{ 0xffffffff, 0 }

/* the SMU's reset requests and clock gates */
struct smu_param {
	u_int32_t	resetreq0;
	u_int32_t	resetreq1;
	u_int32_t	resetreq2;
	u_int32_t	resetreq3;
	u_int32_t	gclkctrl0;
	u_int32_t	gclkctrl1;
	u_int32_t	gclkctrl2;
	u_int32_t	gclkctrl3;
	u_int32_t	gclkctrl4;
	u_int32_t	ahbclkctrl0;
	u_int32_t	ahbclkctrl1;
	u_int32_t	apbclkctrl0;
	u_int32_t	apbclkctrl1;
	u_int32_t	apbclkctrl2;
	u_int32_t	clkctrl;
	u_int32_t	clkctrl1;
};

/* the pins' drive current */
struct drive_param {
	u_int32_t	drive0;		/* but its bits 19:10, which stay */
	u_int32_t	drive1;
	u_int32_t	drive2;
};
#define	DRIVE0_KEEP		0x000ffc00

extern u_char __bios_start[], __bios_end[], __bios_load[];
extern u_char __bss_start[], __bss_end[];
extern u_char exception_vectors[], exception_vectors_end[];

void	memcpy32 __P((void *, const void *, u_int));
void	memset32 __P((void *, u_int, u_int));
void	cache_sync __P((void));
void	cycle_wait __P((u_int));

void	board_error __P((void));
u_int	board_ram_size __P((void));
int	board_rev __P((void));
struct smu_param *board_smu_param __P((void));
struct drive_param *board_drive_param __P((void));
void	reg_init __P((u_int32_t, const struct reg_init *));
void	startup_gio __P((void));
void	startup_chg __P((void));
void	startup_async_bus __P((void));
void	startup_auto_frq __P((void));
void	startup_power __P((void));
void	startup_board __P((void));
void	startup_mmu __P((void));
void	uart_putc_raw __P((int));
void	uart_putc __P((int));
void	smu_write_enabled __P((u_int, u_int, u_int32_t));
void	startup_udelay __P((u_int));
void	startup __P((void));
void	startup_sections __P((void));

void	fatal __P((int, int)) __attribute__((__noreturn__));	/* fatal.c */

/* what the later revisions change in startup_gio()'s and startup_chg()'s settings */
static const struct reg_init gpio_rev1_init[] = {
	{ GP_E1H, 0x12020000 },
	{ GP_E1HH, 0x40801844 },
	REG_INIT_END
};

static const struct reg_init gpio_rev3_init[] = {
	{ GP_OLL, 0x04000400 },
	{ GP_E1H, 0x120a0000 },
	{ GP_OLHH, 0x10001000 },
	{ GP_OHHH, 0x00010001 },
	{ GP_E0HH, 0x00004000 },
	{ GP_E1HH, 0x000018c4 },
	REG_INIT_END
};

static const struct reg_init pin_rev1_init[] = {
	{ CHG_PULL_G48, 0x51555606 },
	{ CHG_PULL_G56, 0x55505405 },
	{ CHG_PULL_G64, 0x51455055 },
	{ CHG_PULL_G72, 0x21510515 },
	{ CHG_PULL_G80, 0x10600501 },
	{ CHG_PULL_G88, 0x50001666 },
	REG_INIT_END
};

static const struct reg_init pin_rev2_init[] = {
	{ CHG_PINSEL_G00, 0x00000000 },
	{ CHG_PINSEL_G16, 0x00000000 },
	{ CHG_PINSEL_G32, 0x00000000 },
	{ CHG_PULL_G00, 0x11666424 },
	{ CHG_PULL_G08, 0x44444111 },
	{ CHG_PULL_G16, 0x44444444 },
	{ CHG_PULL_G24, 0x44444444 },
	{ CHG_PULL_G32, 0x44444444 },
	{ CHG_PULL_G40, 0x44444444 },
	{ CHG_PULL_G48, 0x44646406 },
	{ CHG_PULL_G56, 0x66606404 },
	{ CHG_PULL_G64, 0x61466066 },
	{ CHG_PULL_G72, 0x10410416 },
	{ CHG_PULL_G80, 0x00600641 },
	{ CHG_PULL_G88, 0x51001666 },
	REG_INIT_END
};

static const struct reg_init pin_rev3_init[] = {
	{ CHG_PINSEL_G00, 0x00000000 },
	{ CHG_PINSEL_G16, 0x00000000 },
	{ CHG_PINSEL_G32, 0x00000000 },
	{ CHG_PINSEL_G80, 0x05552800 },
	{ CHG_PULL_G00, 0x11666424 },
	{ CHG_PULL_G08, 0x44444111 },
	{ CHG_PULL_G16, 0x44444444 },
	{ CHG_PULL_G24, 0x44444444 },
	{ CHG_PULL_G32, 0x44444444 },
	{ CHG_PULL_G40, 0x44444444 },
	{ CHG_PULL_G48, 0x54551406 },
	{ CHG_PULL_G56, 0x55505405 },
	{ CHG_PULL_G64, 0x11455055 },
	{ CHG_PULL_G72, 0x14410416 },
	{ CHG_PULL_G80, 0x40655641 },
	{ CHG_PULL_G88, 0x44001666 },
	REG_INIT_END
};

static int board_rev_valid STARTUP_DATA = 0;
static int board_rev_value STARTUP_DATA = 0;

/* the pins' functions and pulls */
static struct reg_init pin_init[] = {
	{ CHG_PINSEL_G00, 0x55000000 },
	{ CHG_PINSEL_G16, 0x55555555 },
	{ CHG_PINSEL_G32, 0x50115055 },
	{ CHG_PINSEL_G48, 0x00000001 },
	{ CHG_PINSEL_G64, 0x00000000 },
	{ CHG_PINSEL_G80, 0x05552940 },
	{ CHG_PINSEL_G96, 0x55555555 },
	{ CHG_PINSEL_G112, 0x00000555 },
	{ CHG_PINSEL_SP0, 0x00000000 },
	{ CHG_PINSEL_DTV, 0x00000001 },
	{ CHG_PINSEL_SD0, 0x00000000 },
	{ CHG_PINSEL_SD1, 0x00000000 },
	{ CHG_PINSEL_IIC2, 0x00000000 },
	{ CHG_PINSEL_REFCLK0, 0x00000000 },
	{ CHG_PULL_G00, 0x11555515 },
	{ CHG_PULL_G08, 0x00000111 },
	{ CHG_PULL_G16, 0x00000000 },
	{ CHG_PULL_G24, 0x00000000 },
	{ CHG_PULL_G32, 0x00000000 },
	{ CHG_PULL_G40, 0x00000200 },
	{ CHG_PULL_G48, 0x51551116 },
	{ CHG_PULL_G56, 0x11111115 },
	{ CHG_PULL_G64, 0x00101101 },
	{ CHG_PULL_G72, 0x22550515 },
	{ CHG_PULL_G80, 0x00600552 },
	{ CHG_PULL_G88, 0x00001666 },
	{ CHG_PULL_G96, 0x44444444 },
	{ CHG_PULL_G104, 0x04064044 },
	{ CHG_PULL_G112, 0x00666660 },
	{ CHG_PULL0, 0x50000004 },
	{ CHG_PULL1, 0x55550600 },
	{ CHG_PULL2, 0x60661661 },
	{ CHG_PULL3, 0x00000000 },
	{ CHG_CTRL_AB0_BOOT, 0x00000001 },
	REG_INIT_END
};

/* the GPIOs' directions, levels and interrupts */
static struct reg_init gpio_init[] = {
	{ GP_OLL, 0x00020002 },
	{ GP_OHL, 0x00000000 },
	{ GP_E1L, 0x000007c2 },
	{ GP_E0L, 0xfffff83d },
	{ GP_IDSL, 0xffffffff },
	{ GP_GSWL, 0x00000000 },
	{ GP_IDT0L, 0x00020000 },
	{ GP_IDT1L, 0x00000100 },
	{ GP_IDT2L, 0x00000000 },
	{ GP_IDT3L, 0x00000000 },
	{ GP_IIRL, 0xffffffff },
	{ GP_IIAL, 0x00000491 },
	{ GP_IENL, 0x00000000 },
	{ GP_OLH, 0x00000000 },
	{ GP_OHH, 0x00000000 },
	{ GP_E1H, 0x00000000 },
	{ GP_E0H, 0xffffffff },
	{ GP_IDSH, 0xffffffff },
	{ GP_GSWH, 0x00000000 },
	{ GP_IDT0H, 0x00000000 },
	{ GP_IDT1H, 0x00000000 },
	{ GP_IDT2H, 0x00000000 },
	{ GP_IDT3H, 0x00000000 },
	{ GP_IIRH, 0xffffffff },
	{ GP_IIAH, 0x00000000 },
	{ GP_IENH, 0x00000000 },
	{ GP_OLHH, 0x00000000 },
	{ GP_OHHH, 0x00000000 },
	{ GP_E1HH, 0x0041c200 },
	{ GP_E0HH, 0xffbe3dff },
	{ GP_IDSHH, 0xffffffff },
	{ GP_GSWHH, 0x00000000 },
	{ GP_IDT0HH, 0x00000000 },
	{ GP_IDT1HH, 0x00b00000 },
	{ GP_IDT2HH, 0x00000000 },
	{ GP_IDT3HH, 0x00000000 },
	{ GP_IIRHH, 0xffffffff },
	{ GP_IIAHH, 0x00002000 },
	{ GP_IENHH, 0x00000000 },
	{ GP_OLHHH, 0x00000000 },
	{ GP_OHHHH, 0x00000000 },
	{ GP_E1HHH, 0x00000000 },
	{ GP_E0HHH, 0xffffffff },
	{ GP_IDSHHH, 0xffffffff },
	{ GP_GSWHHH, 0x00000000 },
	{ GP_IDT0HHH, 0x00000000 },
	{ GP_IDT1HHH, 0x00000000 },
	{ GP_IDT2HHH, 0x00000000 },
	{ GP_IDT3HHH, 0x00000000 },
	{ GP_IIRHHH, 0xffffffff },
	{ GP_IIAHHH, 0x00000000 },
	{ GP_IENHHH, 0x00000000 },
	REG_INIT_END
};

static struct drive_param drive_rev0 = { 0xaaa002aa, 0xa5aaaaaa, 0x00022aaa };
static struct drive_param drive_rev2 = { 0x40000000, 0x00ff4004, 0x00000000 };
static struct drive_param drive_rev3 = { 0x00000000, 0x04ff4004, 0x00000000 };

static struct smu_param smu_rev0 = {
	0xbff0c027, 0x7e4b3fff, 0x00001e7f, 0x0000001e,
	0x760000f8, 0xffffc1f7, 0x601f79fe, 0xf8607fff, 0x000003f0,
	0xfffefff3, 0x0000ffff, 0x0001f5ff, 0x0000affe, 0x0000000c,
	0x0000003f, 0x00000003
};

static struct smu_param smu_rev2 = {
	0xbfe04007, 0x14403fff, 0x0000147f, 0x0000001e,
	0x76000000, 0x00ffc1f7, 0x600009f8, 0x00607fff, 0x000000f0,
	0xfdcefff3, 0x0000bfff, 0x0001d1ff, 0x0000affe, 0x0000000c,
	0x0000003f, 0x00000003
};

/* everything as it is, but the devices at 0xe0000000 and the DRAM, cached, at 0xc0000000 */
static struct mmu_map section_map[] = {
	{ 0x00000000, 0x00000000, 0xffffffff, L1_S_AP(AP_KRW) | L1_S_B },
	{ 0xa0000000, 0xa0000000, 0x0001ffff, L1_S_AP(AP_KRW) | L1_S_B },
	{ 0xe0000000, 0xc0000000, 0x0fffffff, L1_S_AP(AP_KRW) | L1_S_B },
	{ 0xc0000000, 0x30000000, 0x0fffffff, L1_S_AP(AP_KRW) | L1_S_C | L1_S_B },
	{ 0x30000000, 0x30000000, 0x0fffffff, L1_S_AP(AP_KRW) | L1_S_B },
	{ 0, 0, 0, 0 }
};

/* the last megabyte by pages, for the vectors' page */
static struct mmu_map page_map[] = {
	{ 0xfff00000, 0xfff00000, 0x000fffff, L2_AP0(AP_KRW) | L2_B },
	{ VECTOR_PAGE, VECTOR_PAGE_PA, 0x00000fff, L2_AP0(AP_KRW) | L2_C },
	{ 0, 0, 0, 0 }
};

/* light the error LED */
void
board_error()
{

	GIO_REG(GP_E1HH) |= GPIO_ERROR_LED;
	GIO_REG(GP_OLHH) = GPIO_ERROR_LED << 16 | GPIO_ERROR_LED;
}

u_int
board_ram_size()
{

	return (RAM_SIZE);
}

/* the board's revision, read from its pins once */
int
board_rev()
{
	u_int32_t in;

	if (board_rev_valid)
		return (board_rev_value);
	in = GIO_REG(GP_IH);
	board_rev_valid = 1;
	board_rev_value = BOARD_REV(in);
	return (board_rev_value);
}

struct smu_param *
board_smu_param()
{

	if (board_rev() == 0 || board_rev() == 1)
		return (&smu_rev0);
	return (&smu_rev2);
}

struct drive_param *
board_drive_param()
{

	switch (board_rev()) {
	case 0:
	case 1:
		return (&drive_rev0);
	case 2:
		return (&drive_rev2);
	default:
		return (&drive_rev3);
	}
}

void
reg_init(base, table)
	u_int32_t base;
	const struct reg_init *table;
{

	for (; table->offset != 0xffffffff; table++)
		MP200_REG(base + table->offset) = table->value;
}

/* initialize GIO */
void
startup_gio()
{

	reg_init(MP200_GPIO_BASE, gpio_init);
}

/* set CHG, with the pulls */
void
startup_chg()
{

	reg_init(MP200_CHG_BASE, pin_init);
}

/* the first boards' asynchronous bus, and the wait timing of the asynchronous bus */
void
startup_async_bus()
{

	if (board_rev() == 0 || board_rev() == 1) {
		AB0_REG(AB0_CS0BASEADD) = 0x00000000;
		AB0_REG(AB0_CS0BITCOMP) = 0xf0000000;
		AB0_REG(AB0_CS0WAITCTRL) = 0x02000700;
		AB0_REG(AB0_CS0WAITCTRL_W) = 0x00010300;
		AB0_REG(AB0_CS0READCTRL) = 0x00000010;
		AB0_REG(AB0_CS0CONTROL) = 0x00010103;
		AB0_REG(AB0_FLASHCOMSET) = 1;
	}
	SMU_REG(SMU_AB1_U70WAITCTRL) = 0x00010200;
	SMU_REG(SMU_AB1_U71WAITCTRL) = 0x00010200;
	SMU_REG(SMU_AB1_U72WAITCTRL) = 0x00010200;
	SMU_REG(SMU_AB1_IICWAITCTRL) = 0x00000300;
	SMU_REG(SMU_AB1_SDIAWAITCTRL) = 0x00000300;
	SMU_REG(SMU_AB1_SDIBWAITCTRL) = 0x00000300;
	SMU_REG(SMU_AB1_SDICWAITCTRL) = 0x00000300;
	SMU_REG(SMU_AB1_U70READCTRL) = 0;
	SMU_REG(SMU_AB1_U71READCTRL) = 0;
	SMU_REG(SMU_AB1_U72READCTRL) = 0;
	SMU_REG(SMU_AB1_IICREADCTRL) = 0;
	SMU_REG(SMU_AB1_SDIAREADCTRL) = 0;
	SMU_REG(SMU_AB1_SDIBREADCTRL) = 0;
	SMU_REG(SMU_AB1_SDICREADCTRL) = 0;
}

/* the PLL's automatic frequency change */
void
startup_auto_frq()
{

	SMU_REG(SMU_AUTO_FRQ_MASK0) = 0x00002860;
	SMU_REG(SMU_AUTO_FRQ_MASK1) = 0x0000dced;
	SMU_REG(SMU_AUTO_FRQ_MASK3) = 0x00000007;
	SMU_REG(SMU_DFS_HALFMODE) = 0;
	SMU_REG(SMU_AUTO_FRQ_CHANGE) = 0x90000001;
	SMU_REG(SMU_PLL2CTRL0) = 0x74;
	SMU_REG(SMU_PLL2CTRL1) = 0;
	SMU_REG(SMU_PLLVDDWAIT) = 1;
	SMU_REG(SMU_PLLLOCKTIME) = 2;
}

/* the power switches' automatic control (the later boards' L3 off first), and power saving */
void
startup_power()
{
	int timeout;

	if (board_rev() == 0 || board_rev() == 1)
		SMU_REG(SMU_POWERSW_ACTRL_EN) = 1;
	else {
		timeout = POWER_TIMEOUT;
		SMU_REG(SMU_POWERSW_ENA) = 4;
		SMU_REG(SMU_POWERSW_ACTRL_EN) = 1;
		SMU_REG(SMU_ADSPSW_ACTRL) = 0;
		for (;;) {
			if ((SMU_REG(SMU_POWERSW_STATUS) & 2) == 0)
				break;
			startup_udelay(1);
			if (--timeout == 0)
				fatal(FATAL_POWER, 1);
		}
		timeout = POWER_TIMEOUT;
		SMU_REG(SMU_POWERSW_ACTRL_EN) = 0;
		SMU_REG(SMU_ADSP_BUB) = 7;
		SMU_REG(SMU_POWERSW_ENA) = 0;
		SMU_REG(SMU_LOG3SW_ACTRLEN) = 0x100;
		SMU_REG(SMU_LOG3SW_ACTRL) = 0;
		for (;;) {
			if ((SMU_REG(SMU_LOG3SW_ACTRL) & 0x10000) == 0)
				break;
			startup_udelay(1);
			if (--timeout == 0)
				fatal(FATAL_POWER, 2);
		}
		SMU_REG(SMU_LOG3SW_ACTRLEN) = 0;
	}
	SMU_REG(SMU_AUTO_MODE_EN) = 0x00020000;
	SMU_REG(SMU_NORMALB_DIV) = 0x00344211;
	SMU_REG(SMU_NORMALC_DIV) = 0x00244222;
	SMU_REG(SMU_NORMALD_DIV) = 0x00344333;
	SMU_REG(SMU_ECONOMY_DIV) = 0x00244200;
	SMU_REG(SMU_STANDBY_DIV) = 0x00055500;
	SMU_REG(SMU_POWERON_DIV) = 0x00133100;
	SMU_REG(SMU_QR_CLKDIV) = 0x00020402;
	SMU_REG(ASMU_PWRCNT) = 0;
}

/*
 * The secure interrupt mask's initial value, the LCD clock's divider, the USB core and the
 * AXI bus, then the later boards' GPIOs and pins.
 */
void
startup_board()
{

	AINT_REG(AINT_IT0_IENS0) = 0xffffffff;
	AINT_REG(AINT_IT0_IENS1) = 0xffffffff;
	AINT_REG(AINT_IT0_IENS2) = 0xffffffff;
	SMU_REG(SMU_DIVLCDLCLK) = 0x42;
	SMU_REG(ASMU_SEL_BIGWEST) = 1;
	AXI_REG(AXI_LAZY_LOCK) = 2;
	if (board_rev() == 0)
		return;
	switch (board_rev()) {
	case 1:
	case 2:
		reg_init(MP200_GPIO_BASE, gpio_rev1_init);
		break;
	default:
		reg_init(MP200_GPIO_BASE, gpio_rev3_init);
		break;
	}
	switch (board_rev()) {
	case 1:
		reg_init(MP200_CHG_BASE, pin_rev1_init);
		break;
	case 2:
		reg_init(MP200_CHG_BASE, pin_rev2_init);
		break;
	default:
		reg_init(MP200_CHG_BASE, pin_rev3_init);
		break;
	}
}

void
startup_mmu()
{

	mmu_map_sections(STARTUP_L1, section_map);
	mmu_map_pages(STARTUP_L1, STARTUP_L2, page_map);
	mmu_enable(STARTUP_L1, 0, 0);
}

void
uart_putc_raw(c)
	int c;
{

	while ((*(volatile u_char *)(MP200_UART0_BASE + UART_LSR) & UART_LSR_TEMT) == 0)
		;
	*(volatile u_char *)(MP200_UART0_BASE + UART_THR) = c;
}

void
uart_putc(c)
	int c;
{

	if (c == '\n')
		uart_putc_raw('\r');
	uart_putc_raw(c);
}

/* an SMU register written while its enable register lets it be */
void
smu_write_enabled(enable, reg, value)
	u_int enable, reg;
	u_int32_t value;
{

	SMU_REG(enable) = 0xffffffff;
	SMU_REG(reg) = value;
	SMU_REG(enable) = 0;
}

void
startup_udelay(usec)
	u_int usec;
{

	cycle_wait(usec * CPU_MHZ);
}

void
startup()
{
	struct smu_param *smu;
	struct drive_param *drive;

	startup_gio();
	startup_chg();

	/* PLL3, which needs 800 us before its use */
	smu = board_smu_param();
	SMU_REG(SMU_PLL3CTRL1) = 0xff;
	SMU_REG(SMU_PLL3CTRL0) = 0x39;
	SMU_REG(SMU_PLL3CTRL1) = 0;
	startup_udelay(800);

	/* release the resets */
	smu_write_enabled(SMU_RESETREQ0ENA, SMU_RESETREQ0, smu->resetreq0);
	smu_write_enabled(SMU_RESETREQ1ENA, SMU_RESETREQ1, smu->resetreq1);
	smu_write_enabled(SMU_RESETREQ2ENA, SMU_RESETREQ2, smu->resetreq2);
	smu_write_enabled(SMU_RESETREQ3ENA, SMU_RESETREQ3, smu->resetreq3);
	startup_udelay(100);

	/* disable the unused clock lines */
	smu_write_enabled(SMU_GCLKCTRL0ENA, SMU_GCLKCTRL0, smu->gclkctrl0);
	smu_write_enabled(SMU_GCLKCTRL1ENA, SMU_GCLKCTRL1, smu->gclkctrl1);
	smu_write_enabled(SMU_GCLKCTRL2ENA, SMU_GCLKCTRL2, smu->gclkctrl2);
	smu_write_enabled(SMU_GCLKCTRL3ENA, SMU_GCLKCTRL3, smu->gclkctrl3);
	smu_write_enabled(SMU_GCLKCTRL4ENA, SMU_GCLKCTRL4, smu->gclkctrl4);

	/* enable the automatic clock control */
	SMU_REG(SMU_AHBCLKCTRL0) = smu->ahbclkctrl0;
	SMU_REG(SMU_AHBCLKCTRL1) = smu->ahbclkctrl1;
	SMU_REG(SMU_APBCLKCTRL0) = smu->apbclkctrl0;
	SMU_REG(SMU_APBCLKCTRL1) = smu->apbclkctrl1;
	SMU_REG(SMU_APBCLKCTRL2) = smu->apbclkctrl2;
	SMU_REG(SMU_CLKCTRL) = smu->clkctrl;
	SMU_REG(SMU_CLKCTRL1) = smu->clkctrl1;

	/* set the drive current */
	drive = board_drive_param();
	CHG_REG(CHG_DRIVE0) = (CHG_REG(CHG_DRIVE0) & DRIVE0_KEEP) |
	    (drive->drive0 & ~DRIVE0_KEEP);
	CHG_REG(CHG_DRIVE1) = drive->drive1;
	CHG_REG(CHG_DRIVE2) = drive->drive2;

	startup_async_bus();
	startup_auto_frq();
	startup_power();
	startup_board();
	startup_mmu();
	startup_sections();
	CP15_WRITE("c1, c0, 0",
	    CP15_READ("c1, c0, 0") | CPU_CONTROL_IC_ENABLE | CPU_CONTROL_DC_ENABLE);
}

/*
 * With the MMU on: the BIOS table copied to its address, the BSS cleared, and the vectors
 * copied to the high vectors' page, which the CPU then uses.
 */
void
startup_sections()
{
	u_int control = 0;

	memcpy32(__bios_start, __bios_load, __bios_end - __bios_start);
	memset32(__bss_start, 0, __bss_end - __bss_start);
	memcpy32((void *)VECTOR_PAGE, exception_vectors,
	    exception_vectors_end - exception_vectors);
	cache_sync();
	__asm __volatile("mrc p15, 0, %0, c1, c0, 0\n"
	    "\torr %0, %0, #0x2000\n"		/* CPU_CONTROL_VECRELOC */
	    "\tmcr p15, 0, %0, c1, c0, 0" : "+r" (control));
}
