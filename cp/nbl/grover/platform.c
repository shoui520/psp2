/*
 * platform.c - Grover's platform: the machine (nbl_mach) and its calls, NBL's start
 * (platform_init: the caches' geometry, the timer, the memory, the console, the SD
 * interfaces and SDM, then loader()), Linux's boot with its tag list, and the timer the
 * delays and times are read from
 */
#include <sys/param.h>
#include <lib/libkern/libkern.h>
#include <asm/arch/grover/board.h>
#include <lib/libsa/loadfile.h>
#include <arm/armreg.h>

#include "stand.h"
#include "nbl_mach.h"
#include "nbl.h"
#include "nblargs.h"
#include "nblcfg.h"
#include "cmd.h"
#include "dkio.h"
#include "arm/cpufunc.h"
#include "arm/linux.h"
#include "arm/target.h"
#include "em1/clock.h"
#include "em1/sdi.h"
#include "platform.h"

#define	MACH_TYPE_GROVER	2071	/* Linux's machine type (arch/arm/tools/mach-types) */

/* the memory as NBL maps it: the RAM at 0xc0000000 (physical 0x30000000) */
#define	PHYS_OFFSET		0x30000000	/* the kernel's */
#define	VIRT_TO_PHYS(va)	(((va) & 0x0fffffff) | PHYS_OFFSET)
#define	RAM_START		0xc0008000	/* where images load: the kernel's place */
#define	RAM_END			0xc1e00000
#define	SYSMEM_TOP		0xc1f00000	/* NBL's start */
#define	SYSMEM_SIZE		0x100000
#define	KERNEL_ADDR		0xc0008000	/* zreladdr */
#define	ATAGS_ADDR		0xc0000100	/* params_phys */
#define	INITRD_ADDR		0xc0a00000
#define	INITRD_SIZE		0x01400000
#define	SHEAP_START		0xc2000000	/* the second heap (salloc) */
#define	SHEAP_END		0xc3000000
#define	HEAP_END		0xc1fea000	/* the heap, from NBL's end */

/* what platform_sysmem_init() reserves: NBLArgs' param memory, the boot time log */
#define	NBLARGS_PARAM_SIZE	0x5000
#define	BOOTTIME_SIZE		0x2000

/* the SDM's file device, which only SDM writes */
#define	SDM_FILE_DEV		"emmca::"

/* timer 0, counting up from 0 at 11.4688 MHz (the kernel's arch-mp200 names) */
#define	MP200_TIMER0_BASE	0xc0000000
#define	MP200_SMU_BASE		0xc0110000
#define	SMU_TI0TIN_SEL		(IO_ADDRESS(MP200_SMU_BASE) + 0x0138)
#define	TIMER_REG(off)		(*(volatile u_int32_t *)(IO_ADDRESS(MP200_TIMER0_BASE) + (off)))
#define	TM_OP			0x00
#define	TM_SET			0x08	/* the count it wraps at */
#define	TM_RCR			0x0c	/* the count */
#define	TM_EN			0x00000001
#define	TSTART			0x00000002
#define	TIMER_RATE		11468800

extern char end[];

char	*nblargs_param;
static u_int msec_wraps;		/* get_msec's: the times the count wrapped, */
static u_int msec_last;			/* and the last reading */
static u_int timer_rate;		/* Hz */
static u_int timer_mhz;			/* rounded up */
static u_int timer_khz;

static void	platform_invoke_linux __P((u_long, char *));
static void	platform_halt __P((void));
static void	platform_invoke_user __P((void));
static void	platform_hw_setup __P((void));
static int	platform_is_valid_addr __P((u_long));
static int	platform_is_valid_range __P((u_long, u_long));
static u_long	platform_virt_to_phys __P((u_long));
static void	platform_cache_disable __P((void));
static void	platform_cache_enable __P((void));
static void	platform_icache_sync_range __P((u_long, u_long));
static void	platform_dcache_wbinv_range __P((u_long, u_long));
static void	platform_fatal __P((void));
static void	platform_udelay __P((u_int));
static void	platform_get_timestamp __P((struct timestamp *));
static int	platform_timestamp_to_usec __P((struct timestamp *));
static int	platform_get_msec __P((void));

struct nbl_mach nbl_mach = {
	.ram_start		= RAM_START,
	.ram_end		= RAM_END,
	.sysmem_top		= SYSMEM_TOP,
	.kernel_addr		= KERNEL_ADDR,
	.initrd_addr		= INITRD_ADDR,
	.initrd_size		= INITRD_SIZE,
	.boottime_size		= BOOTTIME_SIZE,
	.hw_setup		= platform_hw_setup,
	.halt			= platform_halt,
	.invoke_user		= platform_invoke_user,
	.invoke_linux		= platform_invoke_linux,
	.nblcfg_get		= nblcfg_sdmwl_get,
	.nblcfg_set		= nblcfg_sdmwl_set,
	.target_info		= target_get_info,
	.putchar		= console_putchar,
	.getchar		= console_getchar,
	.getchar_nowait		= console_getchar_nowait,
	.is_valid_addr		= platform_is_valid_addr,
	.is_valid_range		= platform_is_valid_range,
	.virt_to_phys		= platform_virt_to_phys,
	.cache_disable		= platform_cache_disable,
	.cache_enable		= platform_cache_enable,
	.dcache_wb_all		= armv5_dcache_wbinv_all,
	.icache_sync_all	= armv5_icache_sync_all,
	.icache_sync_range	= platform_icache_sync_range,
	.dcache_wbinv_all	= armv5_dcache_wbinv_all,
	.dcache_wbinv_range	= platform_dcache_wbinv_range,
	.udelay			= platform_udelay,
	.get_timestamp		= platform_get_timestamp,
	.timestamp_to_usec	= platform_timestamp_to_usec,
	.get_msec		= platform_get_msec,
	.fatal			= platform_fatal,
};

/* Linux at `entry' (-1: the image loaded's, else the kernel's place) with `cmdline' */
static void
platform_invoke_linux(entry, cmdline)
	u_long entry;
	char *cmdline;
{
	struct linux_boot boot;
	struct tag *tag;
	u_long initrd_start, initrd_size;

	boot_time_add("NBL: platform_invoke_linux()");
	printf("%s:%s(entry %p, args %p)\n", basename("linux.c"), __func__, (void *)entry,
	    cmdline);
	tag = arm_set_atag_core((struct tag *)ATAGS_ADDR);
	tag = arm_set_atag_revision(tag, target_get_revision());
	tag = arm_set_atag_mem(tag, PHYS_OFFSET, target_get_linux_mem_size());
	initrd_start = marks[MARK_INITRD_START];
	initrd_size = marks[MARK_INITRD_SIZE];
	if (initrd_start != -1 && initrd_size != -1)
		tag = arm_set_atag_initrd2(tag, VIRT_TO_PHYS(initrd_start), initrd_size);
	tag = arm_set_atag_cmdline(tag, cmdline);
	arm_set_atag_none(tag);
	target_invoke_linux();
	nbl_shutdown();
	if (entry == -1)
		entry = marks[MARK_ENTRY] != -1 ? marks[MARK_ENTRY] : KERNEL_ADDR;
	memset(&boot, 0, sizeof(boot));
	boot.entry = (void (*) __P((int, u_long, u_long)))VIRT_TO_PHYS(entry);
	boot.atags = VIRT_TO_PHYS(ATAGS_ADDR);
	boot.machine = MACH_TYPE_GROVER;
	boot.control_clear = 0;
	boot.control_set = 0;
	arm_invoke_linux(&boot);
}

/* a word's address in the RAM images load to: 0, else -1 */
static int
platform_is_valid_addr(addr)
	u_long addr;
{

	if ((addr & 3) == 0 && nbl_mach.ram_start <= addr && addr < nbl_mach.ram_end)
		return (0);
	return (-1);
}

static int
platform_is_valid_range(addr, len)
	u_long addr, len;
{

	if ((addr & 3) == 0 && addr >= nbl_mach.ram_start && nbl_mach.ram_end >= addr &&
	    nbl_mach.ram_end - addr >= len)
		return (0);
	return (-1);
}

static u_long
platform_virt_to_phys(va)
	u_long va;
{

	return (VIRT_TO_PHYS(va));
}

u_long
platform_io_address(pa)
	u_long pa;
{

	return (IO_ADDRESS(pa));
}

static void
platform_fatal()
{

	target_fatal();
}

static void
platform_dcache_wbinv_range(va, len)
	u_long va, len;
{

	armv5_dcache_wbinv_range(va, len);
}

static void
platform_icache_sync_range(va, len)
	u_long va, len;
{

	armv5_icache_sync_range(va, len);
}

/* the CP15 control register's caches */
#define	CPU_CONTROL_CACHES	(CPU_CONTROL_IC_ENABLE | CPU_CONTROL_DC_ENABLE)

static void
platform_cache_enable()
{

	cpufunc_control(CPU_CONTROL_CACHES, CPU_CONTROL_CACHES);
}

static void
platform_cache_disable()
{

	armv5_dcache_wbinv_all();
	cpufunc_control(CPU_CONTROL_CACHES, 0);
	armv5_idcache_wbinv_all();
}

/* the CPU waits for an interrupt, for good */
static void
platform_halt()
{

	printf("System is halted\n");
	__asm __volatile("mcr p15, 0, r0, c7, c0, 4");
	for (;;)
		;
}

/* the user program: the shell, between the target's hooks */
static void
platform_invoke_user()
{

	target_user_prepare();
	target_user_start();
	shell();
	target_user_end();
	platform_halt();
}

static void
platform_hw_setup()
{

	target_hw_setup_early();
	target_hw_setup();
	target_hw_setup_late();
}

/* SDM's file device read only, for the file systems on it */
static __inline __attribute__((__always_inline__)) void
protect_sdm_file_dev()
{
	int fd, ro;

	if ((fd = open(SDM_FILE_DEV, F_READ | F_RAW | F_NOINFLATE)) < 0) {
#line 194
		NBL_ERR("cannot open %s\n", SDM_FILE_DEV);
		return;
	}
	ro = 1;
	if (ioctl(fd, DIOCSRO, (char *)&ro) < 0)
#line 202
		NBL_ERR("cannot set %s read only(errno=%d)\n", SDM_FILE_DEV, errno);
	if (close(fd) < 0)
#line 209
		NBL_ERR("cannot close %s\n", SDM_FILE_DEV);
}

/* the system memory, and what is kept in it for Linux */
static __inline __attribute__((__always_inline__)) void
platform_sysmem_init()
{
	void *mem;

	sysmem_init(SYSMEM_SIZE);
	if ((mem = sysmem_alloc(NBLARGS_PARAM_SIZE, 0)) == NULL)
#line 342
		NBL_ERR("cannot reserve sysmem for NBLArgs param.\n");
	nblargs_param = mem;
	if ((mem = sysmem_alloc(BOOTTIME_SIZE, 0)) == NULL)
#line 350
		NBL_ERR("cannot reserve sysmem for boottime\n");
	nbl_mach.boottime_addr = mem;
}

/* NBL's start, from the start code */
void
platform_init()
{

	get_cachetype_cp15();
	platform_timer_init();
	clear_marks();
	platform_sysmem_init();
	setsheap((void *)SHEAP_START, (void *)SHEAP_END);
	setheap((void *)roundup((u_long)end, 256), (void *)HEAP_END);
	uart_setup();
	nbl_mach.cpu_mhz = em1_clock_get_rate(EM1_CLOCK_CPU) / 1000000;
	snprintf(nbl_mach.name, sizeof(nbl_mach.name), "%s", "Grover");
	nbl_mach.ram_size = target_get_ram_size();
	boot_time_init();
	boot_time_add("NBL: platfrom_init()");
	target_init();
	em1sdi_init();
	protect_sdm_file_dev();
	sdm_register_flash();
	nbl_sdmwl_init();
	nbl_sdmlog_open();
	nblargs_init((void *)NBLARGS_STD_ADDR);
	target_init_late();
	loader();
}

static int
platform_timestamp_to_usec(ts)
	struct timestamp *ts;
{

	return (ts->count_lo / timer_mhz);
}

/* milliseconds since the timer started, past the count's wraps */
static int
platform_get_msec()
{
	u_int msec;

	msec = TIMER_REG(TM_RCR) / timer_khz;
	if (msec < msec_last)
		msec_wraps++;
	msec_last = msec;
	return (msec + msec_wraps * (0x100000000ULL / timer_khz));
}

static void
platform_udelay(usec)
	u_int usec;
{
	u_int ticks, start;

	ticks = usec * timer_mhz;
	start = TIMER_REG(TM_RCR);
	while (TIMER_REG(TM_RCR) - start <= ticks)
		;
}

static void
platform_get_timestamp(ts)
	struct timestamp *ts;
{

	ts->count_lo = TIMER_REG(TM_RCR);
	ts->count_hi = 0;
}

void
platform_timer_init()
{
	u_int rate;

	*(volatile u_int32_t *)SMU_TI0TIN_SEL = 0;
	rate = em1_clock_set_rate(EM1_CLOCK_TIM, TIMER_RATE, EM1_CLOCK_EVEN);
	timer_rate = rate;
	timer_mhz = howmany(rate, 1000000);
	timer_khz = howmany(rate, 1000);
	TIMER_REG(TM_SET) = 0xffffffff;
	TIMER_REG(TM_OP) = TSTART | TM_EN;
}
