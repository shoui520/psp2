/*
 * mmc.c - diag mmc: print an MMC or SD card's registers (CID, CSD, EXT_CSD)
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "dkio.h"
#include "cmd.h"
#include "diag.h"

#define TARGET_DIAG_MODE	4	/* target_info()'s: 1 in diag mode */

/* diag mmc's commands */
#define DIAG_MMC_CID		0
#define DIAG_MMC_CSD		1
#define DIAG_MMC_EXTCSD		2

#define MMC_REG_BITS		128	/* of a CID or CSD */
#define MMC_EXT_CSD_LEN		512

/* a field of the CSD at csd or of the CID at reg.cid: its first bit and its bits */
#define CSD_BITS(start, size)	mmc_get_bits(csd, MMC_REG_BITS, (start), (size))
#define CID_BITS(start, size)	mmc_get_bits(reg.cid, MMC_REG_BITS, (start), (size))

/* bits start..start + size - 1 of a register of len bits, its most significant word first */
static u_int32_t
mmc_get_bits(const u_int32_t *bits, int len, int start, int size)
{
	const int i = len / 32 - start / 32 - 1;
	const int shift = start & 31;
	u_int32_t value;

	value = bits[i] >> shift;
	if (size + shift > 32)
		value |= bits[i - 1] << (32 - shift);
	return (value & ~(~0U << size));
}

int
diag_mmc_print_csd_mmc(const u_int32_t *csd)
{
	printf("CSD = 0x%08x%08x%08x%08x\n", csd[0], csd[1], csd[2], csd[3]);
	printf("CSD structure = 0x%01x\n", CSD_BITS(126, 2));
	printf("System specification version = 0x%01x\n", CSD_BITS(122, 4));
	printf("Data read access-time 1 = 0x%02x\n", CSD_BITS(112, 8));
	printf("Data read access-time 2 = 0x%02x\n", CSD_BITS(104, 8));
	printf("Max bus clock frequency = 0x%02x\n", CSD_BITS(96, 8));
	printf("Card command classes = 0x%03x\n", CSD_BITS(84, 12));
	printf("Max read data block length = 0x%01x\n", CSD_BITS(80, 4));
	printf("Partial blocks for read allowed = 0x%01x\n", CSD_BITS(79, 1));
	printf("Write block misalignment = 0x%01x\n", CSD_BITS(78, 1));
	printf("Read block misalignment = 0x%01x\n", CSD_BITS(77, 1));
	printf("DSR implemented = 0x%01x\n", CSD_BITS(76, 1));
	printf("Device size = 0x%03x\n", CSD_BITS(62, 12));
	printf("Max read current @ VDD min = 0x%01x\n", CSD_BITS(59, 3));
	printf("Max read current @ VDD max = 0x%01x\n", CSD_BITS(56, 3));
	printf("Max write current @ VDD min = 0x%01x\n", CSD_BITS(53, 3));
	printf("Max write current @ VDD max = 0x%01x\n", CSD_BITS(50, 3));
	printf("Device size multiplier = 0x%01x\n", CSD_BITS(47, 3));
	printf("Erase group size = 0x%02x\n", CSD_BITS(42, 5));
	printf("Erase group size multiplier= 0x%02x\n", CSD_BITS(37, 5));
	printf("Write protect group size = 0x%02x\n", CSD_BITS(32, 5));
	printf("Write protect group enable = 0x%01x\n", CSD_BITS(31, 1));
	printf("Manufacturer default ECC = 0x%01x\n", CSD_BITS(29, 2));
	printf("Write speed factor = 0x%01x\n", CSD_BITS(26, 3));
	printf("Max write data block length = 0x%01x\n", CSD_BITS(22, 4));
	printf("Partial blocks for write allowed = 0x%01x\n", CSD_BITS(21, 1));
	printf("Content protection application = 0x%01x\n", CSD_BITS(16, 1));
	printf("File format group = 0x%01x\n", CSD_BITS(15, 1));
	printf("Copy flag (OTP) = 0x%01x\n", CSD_BITS(14, 1));
	printf("Permanent write protection = 0x%01x\n", CSD_BITS(13, 1));
	printf("Temporary write protection = 0x%01x\n", CSD_BITS(12, 1));
	printf("File format = 0x%01x\n", CSD_BITS(10, 2));
	printf("ECC code = 0x%01x\n", CSD_BITS(8, 2));
	return (0);
}

static void
diag_mmc_usage(void)
{
	printf("usage: diag mmc <command> <device>\n");
	printf("  diag mmc cid      <device>\n");
	printf("  diag mmc csd      <device>\n");
	printf("  diag mmc extcsd  <device>\n");
}

static int
diag_mmc_print_csd_sd(const u_int32_t *csd)
{
	u_int32_t structure;

	structure = CSD_BITS(126, 2);
	printf("CSD = 0x%08x%08x%08x%08x\n", csd[0], csd[1], csd[2], csd[3]);
	if (structure == 0) {
		/* SD 1.0 */
		printf("CSD structure = 0x%01x\n", structure);
		printf("Data read access-time-1 = 0x%02x\n", CSD_BITS(112, 8));
		printf("Data read access-time-2 = 0x%02x\n", CSD_BITS(104, 8));
		printf("Max data transfer rate = 0x%02x\n", CSD_BITS(96, 8));
		printf("Card command classes = 0x%03x\n", CSD_BITS(84, 12));
		printf("Max read data block length = 0x%01x\n", CSD_BITS(80, 4));
		printf("Partial blocks for read allowed = 0x%01x\n", CSD_BITS(79, 1));
		printf("Write block misalignment = 0x%01x\n", CSD_BITS(78, 1));
		printf("Read block misalignment = 0x%01x\n", CSD_BITS(77, 1));
		printf("DSR implemented = 0x%01x\n", CSD_BITS(76, 1));
		printf("Device size = 0x%03x\n", CSD_BITS(62, 12));
		printf("Max read current @ VDD min = 0x%01x\n", CSD_BITS(59, 3));
		printf("Max read current @ VDD max = 0x%01x\n", CSD_BITS(56, 3));
		printf("Max write current @ VDD min = 0x%01x\n", CSD_BITS(53, 3));
		printf("Max write current @ VDD max = 0x%01x\n", CSD_BITS(50, 3));
		printf("Device size multiplier = 0x%01x\n", CSD_BITS(47, 3));
		printf("Erase single block enable = 0x%01x\n", CSD_BITS(46, 1));
		printf("Erase sector size = 0x%02x\n", CSD_BITS(39, 7));
		printf("Write protect group size = 0x%02x\n", CSD_BITS(32, 7));
		printf("Write protect group enable = 0x%01x\n", CSD_BITS(31, 1));
		printf("Write speed factor = 0x%01x\n", CSD_BITS(26, 3));
		printf("Max write data block length = 0x%01x\n", CSD_BITS(22, 4));
		printf("Partial blocks for write allowed = 0x%01x\n", CSD_BITS(21, 1));
		printf("File format group = 0x%01x\n", CSD_BITS(15, 1));
		printf("Copy flag = 0x%01x\n", CSD_BITS(14, 1));
		printf("Permanent write protection = 0x%01x\n", CSD_BITS(13, 1));
		printf("Temporary write protection = 0x%01x\n", CSD_BITS(12, 1));
		printf("File format = 0x%01x\n", CSD_BITS(10, 2));
		return (0);
	}
	if (structure == 1) {
		/* SD 2.0, high capacity */
		printf("CSD structure = 0x%01x\n", structure);
		printf("Data read access-time-1 = 0x%02x\n", CSD_BITS(112, 8));
		printf("Data read access-time-2 = 0x%02x\n", CSD_BITS(104, 8));
		printf("Max data transfer rate = 0x%02x\n", CSD_BITS(96, 8));
		printf("Card command classes = 0x%03x\n", CSD_BITS(84, 12));
		printf("Max read data block length = 0x%01x\n", CSD_BITS(80, 4));
		printf("Partial blocks for read allowed = 0x%01x\n", CSD_BITS(79, 1));
		printf("Write block misalignment = 0x%01x\n", CSD_BITS(78, 1));
		printf("Read block misalignment = 0x%01x\n", CSD_BITS(77, 1));
		printf("DSR implemented = 0x%01x\n", CSD_BITS(76, 1));
		printf("Device size = 0x%06x\n", CSD_BITS(48, 22));
		printf("Erase single block enable = 0x%01x\n", CSD_BITS(46, 1));
		printf("Erase sector size = 0x%02x\n", CSD_BITS(39, 7));
		printf("Write protect group size = 0x%02x\n", CSD_BITS(32, 7));
		printf("Write protect group enable = 0x%01x\n", CSD_BITS(31, 1));
		printf("Write speed factor = 0x%01x\n", CSD_BITS(26, 3));
		printf("Max write data block length = 0x%01x\n", CSD_BITS(22, 4));
		printf("Partial blocks for write allowed = 0x%01x\n", CSD_BITS(21, 1));
		printf("File format group = 0x%01x\n", CSD_BITS(15, 1));
		printf("Copy flag = 0x%01x\n", CSD_BITS(14, 1));
		printf("Permanent write protection = 0x%01x\n", CSD_BITS(13, 1));
		printf("Temporary write protection = 0x%01x\n", CSD_BITS(12, 1));
		printf("File format = 0x%01x\n", CSD_BITS(10, 2));
		return (0);
	}
#line 312
	NBL_ERR("unknown SD CSD version");
	return (-1);
}

int
diag_mmc_print_csd(int fd)
{
	u_int32_t csd[4];
	int type;

	if (ioctl(fd, DIOCMMCGTYPE, (char *)&type) < 0 ||
	    ioctl(fd, DIOCMMCGCSD, (char *)csd) < 0)
		return (-1);
	switch (type) {
	case MMC_TYPE_MMC:
		return (diag_mmc_print_csd_mmc(csd));
	case MMC_TYPE_SD:
		return (diag_mmc_print_csd_sd(csd));
	}
	return (-1);
}

int
diag_mmc_cmd(int argc, char **argv)
{
	union {
		u_int32_t cid[4];
		u_char ext_csd[MMC_EXT_CSD_LEN];
	} reg;
	int type, fd, cmd, ret, i;

	if (argc < 3) {
		diag_mmc_usage();
		return (1);
	}
	ret = target_info(TARGET_DIAG_MODE);
	if (ret != 1) {
#line 482
		NBL_ERR("not DIAG MODE\n");
		return (-1);
	}
	if (strcmp(argv[1], "cid") == 0)
		cmd = DIAG_MMC_CID;
	else if (strcmp(argv[1], "csd") == 0)
		cmd = DIAG_MMC_CSD;
	else if (strcmp(argv[1], "extcsd") == 0)
		cmd = DIAG_MMC_EXTCSD;
	else {
		diag_mmc_usage();
		return (1);
	}
	fd = open(argv[2], F_READ | F_NOINFLATE);
	if (fd < 0) {
		printf("Can't open %s", argv[2]);
		return (1);
	}
	switch (cmd) {
	case DIAG_MMC_CID:
		if (ioctl(fd, DIOCMMCGTYPE, (char *)&type) < 0 ||
		    ioctl(fd, DIOCMMCGCID, (char *)reg.cid) < 0) {
			ret = -1;
			break;
		}
		if (type == MMC_TYPE_MMC) {
			printf("CID = 0x%08x%08x%08x%08x\n", reg.cid[0], reg.cid[1], reg.cid[2],
			    reg.cid[3]);
			printf("Manufacturer ID = 0x%02x\n", CID_BITS(120, 8));
			printf("Card/BGA = 0x%01x\n", CID_BITS(112, 2));
			printf("OEM/Application ID = 0x%02x\n", CID_BITS(104, 8));
			printf("Product name = %c%c%c%c%c%c\n", CID_BITS(96, 8),
			    CID_BITS(88, 8), CID_BITS(80, 8), CID_BITS(72, 8), CID_BITS(64, 8),
			    CID_BITS(56, 8));
			printf("Product revision = 0x%02x\n", CID_BITS(48, 8));
			printf("Product serial number = 0x%08x\n", CID_BITS(16, 32));
			printf("Manufacturing date = %02d.%04d\n", CID_BITS(12, 4),
			    CID_BITS(8, 4) + 1997);
			ret = 0;
		} else if (type == MMC_TYPE_SD) {
			printf("CID = 0x%08x%08x%08x%08x\n", reg.cid[0], reg.cid[1], reg.cid[2],
			    reg.cid[3]);
			printf("Manufacturer ID = 0x%02x\n", CID_BITS(120, 8));
			printf("OEM/Application ID = 0x%04x\n", CID_BITS(104, 16));
			printf("Product name = %c%c%c%c%c\n", CID_BITS(96, 8), CID_BITS(88, 8),
			    CID_BITS(80, 8), CID_BITS(72, 8), CID_BITS(64, 8));
			printf("Product revision = 0x%02x\n", CID_BITS(56, 8));
			printf("Product serial number = 0x%08x\n", CID_BITS(24, 32));
			printf("Manufacturing date = %02d.%04d\n", CID_BITS(8, 4),
			    CID_BITS(12, 8) + 2000);
			ret = 0;
		} else
			ret = -1;
		break;
	case DIAG_MMC_CSD:
		ret = diag_mmc_print_csd(fd);
		break;
	case DIAG_MMC_EXTCSD:
		if (ioctl(fd, DIOCMMCGEXTCSD, (char *)reg.ext_csd) < 0) {
			ret = -1;
			break;
		}
		printf("EXTCSD = ");
		for (i = 0; i < MMC_EXT_CSD_LEN; i++)
			printf("%02x", reg.ext_csd[i]);
		printf("\n");
		printf("Supported Command Sets = 0x%02x\n", reg.ext_csd[504]);
		printf("Boot information = 0x%02x\n", reg.ext_csd[228]);
		printf("Boot partition size = 0x%02x\n", reg.ext_csd[226]);
		printf("Access size = 0x%02x\n", reg.ext_csd[225]);
		printf("High-capacity erase unit size = 0x%02x\n", reg.ext_csd[224]);
		printf("High-capacity erase timeout = 0x%02x\n", reg.ext_csd[223]);
		printf("Reliable write sector count = 0x%02x\n", reg.ext_csd[222]);
		printf("High-capacity write protect group size = 0x%02x\n", reg.ext_csd[221]);
		printf("Sleep current (VCC) = 0x%02x\n", reg.ext_csd[220]);
		printf("Sleep current (VCCQ) = 0x%02x\n", reg.ext_csd[219]);
		printf("Sleep/awake timeout = 0x%02x\n", reg.ext_csd[217]);
		printf("Sector Count = 0x%08x\n", reg.ext_csd[212] | reg.ext_csd[213] << 8 |
		    reg.ext_csd[214] << 16 | reg.ext_csd[215] << 24);
		printf("Minimum Write Performance for 8bit at 52MHz = 0x%02x\n",
		    reg.ext_csd[210]);
		printf("Minimum Read Performance for 8bit at 52MHz = 0x%02x\n",
		    reg.ext_csd[209]);
		printf("Minimum Write Performance for 8bit at 26MHz, for 4bit at 52MHz"
		    " = 0x%02x\n",
		    reg.ext_csd[208]);
		printf("Minimum Read Performance for 8bit at 26MHz, for 4bit at 52MHz"
		    " = 0x%02x\n",
		    reg.ext_csd[207]);
		printf("Minimum Write Performance for 4bit at 26MHz = 0x%02x\n",
		    reg.ext_csd[206]);
		printf("Minimum Read Performance for 4bit at 26MHz = 0x%02x\n",
		    reg.ext_csd[205]);
		printf("Power class for 26MHz at 3.6V = 0x%02x\n", reg.ext_csd[203]);
		printf("Power class for 52MHz at 3.6V = 0x%02x\n", reg.ext_csd[202]);
		printf("Power class for 26MHz at 1.95V = 0x%02x\n", reg.ext_csd[201]);
		printf("Power class for 52MHz at 1.95V = 0x%02x\n", reg.ext_csd[200]);
		printf("Card type = 0x%02x\n", reg.ext_csd[196]);
		printf("CSD structure version = 0x%02x\n", reg.ext_csd[194]);
		printf("Extended CSD revision = 0x%02x\n", reg.ext_csd[192]);
		printf("Command set = 0x%02x\n", reg.ext_csd[191]);
		printf("Command set revision = 0x%02x\n", reg.ext_csd[189]);
		printf("Power class = 0x%02x\n", reg.ext_csd[187]);
		printf("High-speed interface timing = 0x%02x\n", reg.ext_csd[185]);
		printf("Bus width mode = 0x%02x\n", reg.ext_csd[183]);
		printf("Erased memory content = 0x%02x\n", reg.ext_csd[181]);
		printf("Boot configuration = 0x%02x\n", reg.ext_csd[179]);
		printf("Boot bus width1 = 0x%02x\n", reg.ext_csd[177]);
		printf("High-density erase group definition = 0x%02x\n", reg.ext_csd[175]);
		ret = 0;
		break;
	default:
#line 516
		NBL_ERR("Unknown command %d\n", cmd);
		ret = 1;
		break;
	}
	close(fd);
	return (ret);
}
