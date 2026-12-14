/*
 * target.c - Grover, the target: its board's type and switches from the GPIO block, how it
 * boots, the key its programs are verified with and its default password (both scrambled),
 * its memory, its SD interfaces and the MMC devices' units on them, and the platform's
 * hooks: the file systems checked at start, the LAN controller out of reset, the TLP
 * information cleared or passed on
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>
#include <asm/arch/grover/board.h>

#include "stand.h"
#include "nbl_mach.h"
#include "nbl.h"
#include "passwd.h"
#include "dkio.h"
#include "gpio.h"
#include "target.h"
#include "dev/mmc.h"
#include "em1/sdi.h"

/* the TLP information (as sdmdrv's platform_terminate_tlp_info()), cleared or set for Linux */
int	tlp_terminate __P((void));
int	tlp_setup_linux __P((void));

/* the key the SD card's programs are verified with, scrambled as the password below */
static const u_char verify_key[6] = {
	0x32, 0xd8, 0x3a, 0xdc, 0x30, 0xd8
};

/* the default password: its bytes xor 0x55 and 0xaa in turn */
static const u_char scrambled_passwd[12] = {
	0x3e, 0xef, 0x27, 0xc7, 0x1c, 0xde, 0x32, 0xd8, 0x1a, 0xdc, 0x10, 0xd8
};

static int boot = -1;			/* TARGET_BOOT_*, once read */
static u_char diag_mode;		/* DIPSW1 was on */
static char default_passwd[PASSWD_MAX + 1];

/* the SD interfaces (the kernel's arch-mp200 names): the card slots, then the eMMC */
#define	MP200_SDIA_BASE	0x50050000
#define	MP200_SDIB_BASE	0x50060000
#define	MP200_SDIC_BASE	0x50090000

#define	SDI_HOST(base) {						\
	.regs		= (base),					\
	.ops		= &em1sdi_ops,					\
	.ocr_avail	= SD_OCR_HCS | MMC_VDD_30_31,			\
	.caps		= MMC_CAP_4_BIT_DATA | MMC_CAP_HS,		\
	.nslots		= MMC_MAX_SLOTS,				\
}

static struct mmc_controller sdi_controllers[] = {
	{ SDI_HOST(MP200_SDIA_BASE), { { .types = MMC_BUS_SD | MMC_BUS_MMC } } },
	{ SDI_HOST(MP200_SDIB_BASE), { { .types = MMC_BUS_SD | MMC_BUS_MMC } } },
	{ SDI_HOST(MP200_SDIC_BASE), { { .types = MMC_BUS_MMC } } },
};

/* "mmc": the card slots' cards; "emmc": the eMMC */
const struct mmc_unit mmc_units[] = {
	{ 0, 0, 1 },
	{ 1, 0, 1 },
};
const struct mmc_unit emmc_units[] = {
	{ 2, 0, 1 },
};
const int mmc_nunits = sizeof(mmc_units) / sizeof(mmc_units[0]);
const int emmc_nunits = sizeof(emmc_units) / sizeof(emmc_units[0]);
const int mmc_ncontrollers = sizeof(sdi_controllers) / sizeof(sdi_controllers[0]);
struct mmc_controller *mmc_controllers = sdi_controllers;

int
target_get_verify_key(key, len)
	const u_char **key;
	int *len;
{

	*key = verify_key;
	*len = sizeof(verify_key);
	return (0);
}

/* the user program in diag mode, else the recovery kernel while GPIO 74 is high */
int
target_get_boot()
{

	if (boot != -1)
		return (boot);
	if (diag_mode)
		boot = TARGET_BOOT_USER;
	else if (GIO_REG(GP_IHH) & GP_IN_BIT(GPIO_P74))
		boot = TARGET_BOOT_RECOVERY;
	else
		boot = TARGET_BOOT_NORMAL;
	return (boot);
}

int
target_get_info(item)
	int item;
{

	switch (item) {
	case TARGET_BOOT:
		return (target_get_boot());
	case TARGET_CONSOLE:
		return (1);
	case TARGET_DIAG_MODE:
		return (diag_mode == 1);
	case TARGET_SD_PROGRAM:
		return (target_get_boot() != TARGET_BOOT_USER);
	default:
		return (-1);
	}
}

void
target_read_dipsw()
{

	if (GP_IN(GP_IL, GROVER_GPIO_DIPSW1) == 1)
		diag_mode = 1;
}

char *
target_default_passwd()
{
	int i;

	for (i = 0; i < sizeof(scrambled_passwd); i++)
		default_passwd[i] = scrambled_passwd[i] ^ (i & 1 ? 0xaa : 0x55);
	default_passwd[i] = '\0';
	return (default_passwd);
}

int
target_sdi_set_power()
{

	return (0);
}

int
target_sdi_set_vdd()
{

	return (0);
}

int
target_sdi_lock()
{

	return (0);
}

/* GROVER_BOARD_ID_*, from GPIO 52 and 53 (its low bits) and 55 and 56 */
int
target_get_type()
{
	static int read, type;
	u_int32_t in;

	if (read)
		return (type);
	read = 1;
	in = GIO_REG(GP_IH);
	type = ((in >> (GPIO_P55 - 32 - 2)) & 0xc) | ((in >> (GPIO_P52 - 32)) & 0x3);
	return (type);
}

u_long
target_get_ram_size()
{

	return (0x10000000);
}

int
target_get_revision()
{

	return (target_get_type());
}

void
target_init_early()
{
}

void
target_init()
{
}

void
target_init_late()
{
}

void
target_hw_setup()
{
}

void
target_user_prepare()
{
}

void
target_user_start()
{
}

void
target_user_end()
{
}

/* the TLP information cleared, the console on and GPIO 73 high */
void
target_fatal()
{

	tlp_terminate();
	console_enable();
	GIO_REG(GP_OLHH) = GP_OUT_HIGH(GPIO_P73);
}

void
target_invoke_linux()
{

	tlp_setup_linux();
}

/* fsck of a device's uvfat volume: its result, or open()'s */
int
do_fsck(devname)
	const char *devname;
{
	char path[64];
	int fd, error, flags;

	flags = 1;
	snprintf(path, sizeof(path), "%s:uvfat:", devname);
	if ((fd = open(path, F_READ | F_NOINFLATE)) < 0)
		return (fd);
	if ((error = ioctl(fd, FIOFSCK, (char *)&flags)) < 0)
#line 144
		NBL_ERR(" fsck failed: %d : errno = %d : devname = %s\n", error, errno,
		    devname);
	close(fd);
	return (error);
}

void
target_hw_setup_late()
{

	boot_time_add("NBL: fsck start");
	do_fsck("emmca5");
	do_fsck("emmca6");
	do_fsck("emmca7");
	do_fsck("emmca8");
	boot_time_add("NBL: fsck done");
	if (target_get_type() == GROVER_BOARD_ID_EMEVA01_GCP01 ||
	    target_get_type() == GROVER_BOARD_ID_GCP02) {
		udelay(200);
		GIO_REG(GP_OLHH) = GP_OUT_HIGH(GROVER_GPIO_LAN_RESET);
		udelay(1);
	}
}

void
target_hw_setup_early()
{

	target_read_dipsw();
}

u_long
target_get_linux_mem_size()
{

	return (0x0e000000);
}

u_long
target_fsimage_end()
{

	return (0x40000000);
}

u_long
target_fsimage_start()
{

	return (0x3e000000);
}
