/*
 * miniboot.c - the CP's first stage
 *
 * The boot ROM reads the miniboot (4 KiB) from the eMMC to the SRAM. It checks its own
 * CRC, sets up the DDR (memc_init(), with a DQS delay training per byte lane), reads stage
 * 2 (NBL) from the eMMC right after itself to DRAM, checks and decrypts it, and jumps to
 * it. When the board's boot switch is off it reads and runs a spare 4 KiB program instead,
 * telling the next miniboot through the boot flags in WDT0_TM_SET.
 *
 * Errors print "#<part>:<step>" on UART0, light the error LED and stop.
 */
#include "mp200.h"
#include "miniboot.h"

#define MEMC_TEST_WORDS		32		/* the training's test area, at DRAM_BASE */
#define MEMC_TEST_END		((unsigned int *)DRAM_BASE + MEMC_TEST_WORDS)
#define MEMC_PATTERN_EVEN	0xaaaaaaaa
#define MEMC_PATTERN_ODD	0x55555555
#define MEMC_DELAYS		64		/* the DQS delay is 6 bits */
#define MEMC_LANES		4
#define MEMC_WINDOW_MIN		5		/* the narrowest window of passing delays */
#define MEMC_TIMEOUT		1000000

#define MMC_TIMEOUT		1000000
#define MMC_SECTOR_SIZE		512
#define MMC_ROM_ADDR_LIMIT	0x200		/* a ROM read address below it is a sector */

/* SDIC commands: the command index and the response type */
#define MMC_CMD_RSP_R1B			(5 << 8)
#define MMC_SWITCH			(6 | MMC_CMD_RSP_R1B)
#define MMC_READ_MULTIPLE_BLOCK		18

/* the eMMC's CMD6 argument: write the EXT_CSD byte HS_TIMING */
#define MMC_SWITCH_MODE_WRITE_BYTE	3
#define EXT_CSD_HS_TIMING		185
#define MMC_HS_TIMING_ARG \
	((MMC_SWITCH_MODE_WRITE_BYTE << 24) | (EXT_CSD_HS_TIMING << 16) | (1 << 8))

#define MMC_OPTION_HIGH_SPEED	0x00ee
#define MMC_CLK_HIGH_SPEED	0x0700

/* the error LED, GPIO 73 */
#define GPIO_ERROR_LED		(1 << 9)

/* does the byte lane of a equal that of b */
int memc_lane_equal(unsigned int a, unsigned int b, int lane)
{
	unsigned int mask = 0xff << (lane * 8);

	return (a & mask) == (b & mask);
}

/*
 * memc_training - find each byte lane's DQS delay
 *
 * Every delay is tried on all four lanes at once with a test pattern; a lane's window is
 * the delays from its second-lowest to its second-highest passing one (a lone passing delay
 * at either end does not count), and its delay is the window's middle plus the board's
 * offset.
 */
void memc_training(const struct memc_param *param)
{
	unsigned int pass[MEMC_LANES][MEMC_DELAYS];
	unsigned int errors[MEMC_LANES];
	unsigned int ahbclk, clkctrl, delays, even, odd;
	int delay;
	unsigned int first, second, last, prev;
	unsigned int *test;
	int lane, shift;

	memset32(pass, 0, sizeof(pass));
	ahbclk = readl(SMU_AHBCLKCTRL1);
	writel(ahbclk & ~0x10, SMU_AHBCLKCTRL1);
	clkctrl = readl(SMU_CLKCTRL);
	writel(clkctrl & ~1, SMU_CLKCTRL);

	for (delay = 0; delay < MEMC_DELAYS; delay++) {
		memset32(errors, 0, sizeof(errors));
		delays = 0;
		for (lane = MEMC_LANES - 1; lane >= 0; lane--)
			delays |= (delay & 0x3f) << (lane * 8);
		writel(delays, MEMC_DQS_DELAY);

		for (test = (unsigned int *)DRAM_BASE; test != MEMC_TEST_END; test += 2) {
			test[0] = MEMC_PATTERN_EVEN;
			test[1] = MEMC_PATTERN_ODD;
		}
		for (test = (unsigned int *)DRAM_BASE; test < MEMC_TEST_END; test += 2) {
			even = test[0];
			odd = test[1];
			for (lane = 0; lane < MEMC_LANES; lane++) {
				if (!memc_lane_equal(even, MEMC_PATTERN_EVEN, lane))
					errors[lane]++;
			}
			for (lane = 0; lane < MEMC_LANES; lane++) {
				if (!memc_lane_equal(odd, MEMC_PATTERN_ODD, lane))
					errors[lane]++;
			}
		}
		for (lane = 0; lane < MEMC_LANES; lane++)
			pass[lane][delay] = errors[lane] == 0 ? delay + 1 : 0;
	}

	delays = 0;
	shift = 24;
	for (lane = 0; lane < MEMC_LANES; lane++) {
		for (first = 0; first < MEMC_DELAYS; first++) {
			if (pass[lane][first] != 0)
				break;
		}
		if (first == MEMC_DELAYS)
			fatal(FATAL_TRAINING, 1);
		for (second = first + 1; second < MEMC_DELAYS; second++) {
			if (pass[lane][second] != 0)
				break;
		}
		if (second == MEMC_DELAYS)
			fatal(FATAL_TRAINING, 2);
		for (last = MEMC_DELAYS - 1; last > 0; last--) {
			if (pass[lane][last] != 0)
				break;
		}
		if (last == 0)
			fatal(FATAL_TRAINING, 3);
		for (prev = last - 1; prev > 0; prev--) {
			if (pass[lane][prev] != 0)
				break;
		}
		if (prev == 0)
			fatal(FATAL_TRAINING, 4);

		if (last - prev != 1)
			last = prev;
		if (second - first != 1)
			first = second;
		if (last - first <= MEMC_WINDOW_MIN)
			fatal(FATAL_TRAINING, 5);

		delays |= ((param->dqs_offset[lane] + ((last + first) >> 1)) & 0x3f) << shift;
		shift -= 8;
	}

	writel(ahbclk | 0x10, SMU_AHBCLKCTRL1);
	writel(clkctrl | 1, SMU_CLKCTRL);
	writel(delays, MEMC_DQS_DELAY);
}

void fatal(int part, int step)
{
	int letter = '?';

	uart_putc('\n');
	uart_putc('#');
	uart_putc(part);
	uart_putc(':');
	if (step > 0) {
		if (step <= 26)
			letter = 'a' + step - 1;
	}
	uart_putc(letter);
	uart_putc('\n');
	board_error(part, step);
	miniboot_erase();
	for (;;)
		;
}

void udelay(unsigned int usec)
{
	cycle_wait(usec * 500);		/* the CPU runs at 500 MHz */
}

/* bring up the DDR controller with the board's settings */
void memc_init(void)
{
	const struct memc_param *param;
	unsigned int width, ctrl;
	int timeout = MEMC_TIMEOUT;

	param = board_memc_param();
	writel((readl(CHG_DRIVE0) & ~0xffc00) | (param->drive & 0xffc00), CHG_DRIVE0);
	width = param->ddr_flags & 1 ? 0x10 : 0;
	ctrl = param->ddr_flags & 2 ? 0x20 : 0;

	writel(1, SMU_MEMCCLK270_SEL);
	writel(6, MEMC_DLL_CTRL);
	for (;;) {
		if ((readl(MEMC_DLL_CTRL) & 2) != 0)
			break;
		udelay(1);
		if (--timeout == 0)
			fatal(FATAL_MEMC, 1);
	}
	writel(param->dqs_delay, MEMC_DQS_DELAY);
	writel(0, SMU_MEMCCLK270_SEL);
	writel(param->dll_ctrl, MEMC_DLL_CTRL);
	writel(param->ddr_mode, MEMC_DDR_MODE);
	writel(param->ddr_timing0, MEMC_DDR_TIMING0);
	writel(param->ddr_timing1, MEMC_DDR_TIMING1);
	writel(width | ctrl | 0x0d, MEMC_DDR_CTRL);
	udelay(200);

	timeout = MEMC_TIMEOUT;
	writel(param->ddr_timing2, MEMC_DDR_TIMING2);
	writel(width | ctrl | 0x08, MEMC_DDR_CTRL);
	for (;;) {
		if ((readl(MEMC_DDR_CTRL) & 0x300) == 0x300)
			break;
		if (--timeout == 0)
			fatal(FATAL_MEMC, 2);
	}
	writel(param->auto_refresh, MEMC_AUTO_REFRESH);
	writel(width | ctrl | 0x80, MEMC_DDR_CTRL);
	writel(param->ddr_mrs, MEMC_DDR_MRS);
	writel(param->ddr_emrs, MEMC_DDR_EMRS);
	writel(param->ddr_emrs2, MEMC_DDR_EMRS2);

	writel(0xffff, SMU_AHBCLKCTRL1);
	writel(0x3f, SMU_CLKCTRL);
	memc_training(param);
	writel(param->config, MEMC_CONFIG);
	writel(param->timing, MEMC_TIMING);
}

/* light the error LED */
void board_error(int part, int step)
{
	writel(readl(GP_E1HH) | GPIO_ERROR_LED, GP_E1HH);
	writel((GPIO_ERROR_LED << 16) | GPIO_ERROR_LED, GP_OLHH);
}

void mmc_command(unsigned int command)
{
	int timeout = MMC_TIMEOUT;

	writel(0, MP200_MMC_INFO1);
	writel(0, MP200_MMC_INFO2);
	writel(command & 0xffff, MP200_MMC_CMD);
	for (;;) {
		if ((readl(MP200_MMC_INFO1) & MMC_INFO_EOC) != 0)
			break;
		if ((readl(MP200_MMC_INFO2) & (MMC_INFO_ALLERR >> 16)) != 0)
			break;
		udelay(1);
		if (--timeout == 0)
			fatal(FATAL_BOOT, 1);
	}
	if ((readl(MP200_MMC_INFO2) & (MMC_INFO_ALLERR >> 16)) != 0)
		fatal(FATAL_BOOT, 2);
	writel(readl(MP200_MMC_INFO1) & ~MMC_INFO_EOC, MP200_MMC_INFO1);
}

/* the boot ROM's last read left its address: a small one is a sector number */
int mmc_sector_addressed(void)
{
	return ((readl(MP200_MMC_ARG0) & 0xffff) | ((readl(MP200_MMC_ARG1) & 0xffff) << 16)) <
	       MMC_ROM_ADDR_LIMIT;
}

/* the eMMC address offset bytes after what the boot ROM read (the miniboot) */
unsigned int mmc_boot_address(unsigned int offset, int sector)
{
	unsigned int end, rom;

	rom = (readl(MP200_MMC_ARG0) & 0xffff) | (readl(MP200_MMC_ARG1) << 16);
	end = offset + (readl(MP200_MMC_SECCNT) << 9);
	if (sector)
		return rom + (end + MMC_SECTOR_SIZE - 1) / MMC_SECTOR_SIZE;
	return rom + end;
}

void mmc_read(unsigned int addr, unsigned short *dst, unsigned int size)
{
	unsigned int sectors, sector, status;
	int halfwords, i;
	int timeout;

	sectors = (size + MMC_SECTOR_SIZE - 1) / MMC_SECTOR_SIZE;
	writel(sectors, MP200_MMC_SECCNT);
	writel(MMC_STOP_MULTI, MP200_MMC_STOP);
	writel(addr & 0xffff, MP200_MMC_ARG0);
	writel(addr >> 16, MP200_MMC_ARG1);
	mmc_command(MMC_READ_MULTIPLE_BLOCK);

	halfwords = (int)readl(MP200_MMC_SIZE) / 2;
	for (sector = 0; sector != sectors; sector++) {
		timeout = MMC_TIMEOUT;
		for (;;) {
			status = readl(MP200_MMC_INFO2);
			if ((status & ((MMC_INFO_BRE | MMC_INFO_ALLERR) >> 16)) != 0)
				break;
			udelay(1);
			if (--timeout == 0)
				fatal(FATAL_BOOT, 3);
		}
		if ((status & (MMC_INFO_ALLERR >> 16)) != 0)
			fatal(FATAL_BOOT, 4);
		writel(status & ~(MMC_INFO_BRE >> 16), MP200_MMC_INFO2);
		for (i = 0; i < halfwords; i++)
			*dst++ = readl(MP200_MMC_BUF0);
	}

	timeout = MMC_TIMEOUT;
	for (;;) {
		if ((readl(MP200_MMC_INFO1) & MMC_INFO_RWEND) != 0)
			break;
		if ((readl(MP200_MMC_INFO2) & (MMC_INFO_ALLERR >> 16)) != 0)
			fatal(FATAL_BOOT, 6);
		udelay(1);
		if (--timeout == 0)
			fatal(FATAL_BOOT, 5);
	}
	writel(readl(MP200_MMC_INFO1) & ~(MMC_INFO_RWEND | MMC_INFO_EOC), MP200_MMC_INFO1);
}

/* switch the eMMC to high speed timing, and the clock with it */
void mmc_high_speed(void)
{
	int timeout = MMC_TIMEOUT;

	writel(readl(MP200_MMC_OPTION) | MMC_OPTION_HIGH_SPEED, MP200_MMC_OPTION);
	writel(MMC_HS_TIMING_ARG & 0xffff, MP200_MMC_ARG0);
	writel(MMC_HS_TIMING_ARG >> 16, MP200_MMC_ARG1);
	mmc_command(MMC_SWITCH);
	for (;;) {
		if ((readl(MP200_MMC_INFO2) & (MMC_INFO_DAT0 >> 16)) != 0)
			break;
		udelay(1);
		if (--timeout == 0)
			fatal(FATAL_BOOT, 7);
	}
	writel(MMC_CLK_HIGH_SPEED, MP200_MMC_CLK_CTRL);
}

/* decrypt size bytes at addr in place: each word is XORed with the key and the word before */
void xor_decrypt(void *addr, unsigned int size, unsigned int iv, unsigned int key)
{
	unsigned int *word = addr;
	unsigned int *end = word + size / 4;
	unsigned int cipher;

	while (word != end) {
		cipher = *word;
		*word++ = cipher ^ key ^ iv;
		iv = cipher;
	}
}

unsigned int crc32(unsigned int crc, const unsigned char *src, unsigned int size)
{
	unsigned int table[256];
	unsigned int i, value;
	int n, bit;

	for (n = 0; n < 256; n++) {
		value = n;
		for (bit = 0; bit < 8; bit++)
			value = value & 1 ? (value >> 1) ^ 0xedb88320 : value >> 1;
		table[n] = value;
	}
	crc = ~crc;
	for (i = 0; i != size; i++)
		crc = table[(crc ^ src[i]) & 0xff] ^ (crc >> 8);
	return ~crc;
}

void nbl_decrypt(void)
{
	xor_decrypt((void *)(NBL_BASE + miniboot_param.crypt_offset), miniboot_param.crypt_size,
		    miniboot_param.iv, miniboot_param.key);
}

void boot_flag_set(unsigned int value, unsigned int mask)
{
	writel((readl(WDT0_TM_SET) & ~mask) | value, WDT0_TM_SET);
}

void nbl_check(void)
{
	if (crc32(0, (const unsigned char *)NBL_BASE, miniboot_param.nbl_size) !=
	    miniboot_param.nbl_crc)
		fatal(FATAL_BOOT, 9);
}

void uart_setup(void)
{
	writel(readl(CHG_PULL0) | 0x40000000, CHG_PULL0);
	uart_init();
}

/*
 * nbl_load - read stage 2 to DRAM, check it and decrypt it
 *
 * After the spare program the UART and the eMMC's high speed are set up already.
 */
unsigned int nbl_load(int after_spare, int sector)
{
	unsigned int addr;

	if (!after_spare) {
		uart_setup();
		memc_init();
		addr = mmc_boot_address(0, sector);
		mmc_high_speed();
	} else {
		memc_init();
		addr = mmc_boot_address(0, sector);
	}
	mmc_read(addr, (unsigned short *)NBL_BASE, miniboot_param.nbl_size);
	nbl_check();
	nbl_decrypt();
	return NBL_BASE;
}

void miniboot_param_clear(void)
{
	memset32(&miniboot_param, 0, sizeof(miniboot_param));
}

/* nothing of the keys stays in the SRAM */
void miniboot_erase(void)
{
	miniboot_param_clear();
}

void miniboot_main(void)
{
	unsigned int seed, key1, key2, crc, size, mode, addr, entry;
	int in_dram, sector;

	/* the parameter block, encrypted for this board */
	seed = board_id();
	key1 = seed * BOARD_SEED_MUL + BOARD_SEED_ADD;
	key2 = key1 * BOARD_SEED_MUL + BOARD_SEED_ADD;
	xor_decrypt(&miniboot_param, sizeof(miniboot_param), key1, key2);

	crc = miniboot_param.crc;
	miniboot_param.crc = 0;
	size = (unsigned int)miniboot_size;
	if (crc32(0, (const unsigned char *)_start, size) != crc) {
		uart_setup();
		fatal(FATAL_BOOT, 8);
	}

	mode = (readl(CHG_BOOT_MODE) >> 1) & 7;
	in_dram = mode != BOOT_MODE_EMMC && mode != BOOT_MODE_EMMC_ALT;
	if (in_dram) {
		/* stage 2 is in DRAM already */
		nbl_check();
		nbl_decrypt();
		entry = NBL_BASE;
	} else if ((readl(WDT0_TM_SET) & BOOT_FLAG_SPARE) == 0) {
		sector = mmc_sector_addressed();
		if (board_boot_switch()) {
			entry = nbl_load(0, sector);
		} else {
			boot_flag_set(BOOT_FLAG_SPARE, BOOT_FLAG_SPARE);
			boot_flag_set(sector ? 0 : BOOT_FLAG_BYTE_ADDR, BOOT_FLAG_BYTE_ADDR);
			uart_setup();
			addr = mmc_boot_address(MINIBOOT_SPARE_END - size, sector);
			mmc_high_speed();
			mmc_read(addr, (unsigned short *)(_start + size), size);
			entry = (unsigned int)_start + size;
		}
	} else {
		/* the spare ran and reset: stage 2 now */
		unsigned int flags = readl(WDT0_TM_SET);

		writel(0, WDT0_TM_SET);
		entry = nbl_load(1, !(flags & BOOT_FLAG_BYTE_ADDR));
	}

	miniboot_param_clear();
	cache_sync();
	((void (*)(void))entry)();
}
