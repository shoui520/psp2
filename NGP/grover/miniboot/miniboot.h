/*
 * miniboot.h - the CP's first stage
 */
#ifndef MINIBOOT_H
#define MINIBOOT_H

/*
 * The boot ROM loads the miniboot (miniboot_size bytes, from miniboot.lds) to the SRAM at
 * _start. The spare program is the same size, read to the SRAM after it from the eMMC
 * address MINIBOOT_SPARE_END - miniboot_size after the miniboot.
 */
#define MINIBOOT_SPARE_END	0x80000

#define NBL_BASE		0x31f01000	/* where stage 2 runs, DRAM */
#define DRAM_BASE		0x30000000

#define BOARD_SEED_MUL		1103515245	/* the LCRNG of the parameter block's keys */
#define BOARD_SEED_ADD		12345

/* the boot ROM's boot modes (CHG_BOOT_MODE bits 3:1) that load the miniboot from the eMMC */
#define BOOT_MODE_EMMC		1
#define BOOT_MODE_EMMC_ALT	6

/* the boot flags in WDT0_TM_SET, for the spare program and the next reset */
#define BOOT_FLAG_SPARE		(1 << 2)	/* the spare ran: load stage 2 without it */
#define BOOT_FLAG_BYTE_ADDR	(1 << 3)	/* the eMMC takes byte addresses */

/* fatal(): the failing part, printed as "#<part>:<letter>" */
#define FATAL_MEMC		'A'
#define FATAL_TRAINING		'B'
#define FATAL_BOOT		'C'

#ifndef __ASSEMBLY__

/*
 * The parameter block, the last 32 bytes of the miniboot, written by the packer
 * (tools/mknui.py). It is stored chained-XOR encrypted with two keys from the board seed
 * (board_id()), and decrypted in place first. Stage 2 is stored chained-XOR encrypted
 * with iv and key.
 */
struct miniboot_param {
	unsigned int salt;		/* random, the chain's first word */
	unsigned int crc;		/* crc32 of the miniboot, with this field 0 */
	unsigned int nbl_size;		/* bytes of stage 2 to read */
	unsigned int nbl_crc;		/* crc32 of stage 2 as stored */
	unsigned int iv;
	unsigned int key;
	unsigned int crypt_offset;	/* the encrypted part of stage 2 */
	unsigned int crypt_size;
};

/* the DDR settings, from the board */
struct memc_param {
	unsigned int ddr_flags;		/* bit 0, 1: MEMC_DDR_CTRL bits 4, 5 */
	unsigned int config;		/* MEMC_CONFIG */
	unsigned int timing;		/* MEMC_TIMING */
	unsigned int auto_refresh;	/* MEMC_AUTO_REFRESH */
	unsigned int ddr_timing0;
	unsigned int ddr_timing1;
	unsigned int ddr_timing2;
	unsigned int ddr_mrs;
	unsigned int ddr_emrs;
	unsigned int ddr_emrs2;
	unsigned int dll_ctrl;
	unsigned int dqs_delay;		/* before the training */
	unsigned int ddr_mode;
	unsigned int drive;		/* CHG_DRIVE0 bits 19:10 */
	unsigned int dqs_offset[4];	/* added to each lane's trained delay */
};

extern char _start[];
extern char miniboot_size[];
extern struct miniboot_param miniboot_param;
extern const struct memc_param *(*const board_memc_param)(void);

/* start.S */
void memcpy32(void *dst, const void *src, unsigned int size);
void memset32(void *dst, unsigned int value, unsigned int size);
void cycle_wait(unsigned int cycles);
void cache_sync(void);

/* miniboot.c */
int memc_lane_equal(unsigned int a, unsigned int b, int lane);
void memc_training(const struct memc_param *param);
void fatal(int part, int step) __attribute__((noreturn));
void udelay(unsigned int usec);
void memc_init(void);
void board_error(int part, int step);
void mmc_command(unsigned int command);
int mmc_sector_addressed(void);
unsigned int mmc_boot_address(unsigned int offset, int sector);
void mmc_read(unsigned int addr, unsigned short *dst, unsigned int size);
void mmc_high_speed(void);
void xor_decrypt(void *addr, unsigned int size, unsigned int iv, unsigned int key);
unsigned int crc32(unsigned int crc, const unsigned char *src, unsigned int size);
void nbl_decrypt(void);
void boot_flag_set(unsigned int value, unsigned int mask);
void nbl_check(void);
void uart_setup(void);
unsigned int nbl_load(int after_spare, int sector);
void miniboot_param_clear(void);
void miniboot_erase(void);
void miniboot_main(void);

/* uart.c */
void uart_putc(int c);
int uart_init(void);

/* board.c */
int board_boot_switch(void);
unsigned int board_id(void);

/* memc_param.c */
const struct memc_param *memc_param(void);

#endif /* __ASSEMBLY__ */

#endif /* MINIBOOT_H */
