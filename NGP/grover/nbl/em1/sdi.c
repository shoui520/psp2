/*
 * sdi.c - the EMMA Mobile 1's SD interfaces as mmc.c's controllers: a command and its data,
 * moved by the DMA controller (dmac.c) or through the FIFO, polled
 */
#include <sys/param.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "nbl_mach.h"
#include "arm/target.h"
#include "dev/mmc.h"
#include "grover/platform.h"
#include "clock.h"
#include "dmac.h"
#include "sdi.h"

/* the SD interfaces (the kernel's arch-mp200 hardware.h) */
#define	MP200_SDIA_BASE		0x50050000
#define	MP200_SDIB_BASE		0x50060000
#define	MP200_SDIC_BASE		0x50090000

/* an interface's registers (the kernel's drivers/mmc/host/mp200_mmc.h) */
#define	MP200_MMC_CMD		0x0000
#define	MP200_MMC_PORTSEL	0x0004	/* its slots: bits 8-10 their number */
#define	MP200_MMC_ARG0		0x0008
#define	MP200_MMC_ARG1		0x000c
#define	MP200_MMC_STOP		0x0010
#define	MP200_MMC_SECCNT	0x0014
#define	MP200_MMC_RSP0		0x0018
#define	MP200_MMC_RSP1		0x001c
#define	MP200_MMC_RSP2		0x0020
#define	MP200_MMC_RSP3		0x0024
#define	MP200_MMC_RSP4		0x0028
#define	MP200_MMC_RSP5		0x002c
#define	MP200_MMC_RSP6		0x0030
#define	MP200_MMC_RSP7		0x0034
#define	MP200_MMC_INFO1		0x0038
#define	MP200_MMC_INFO2		0x003c
#define	MP200_MMC_INFO1_MASK	0x0040
#define	MP200_MMC_INFO2_MASK	0x0044
#define	MP200_MMC_CLK_CTRL	0x0048
#define	MP200_MMC_SIZE		0x004c
#define	MP200_MMC_OPTION	0x0050
#define	MP200_MMC_BUF0		0x0060
#define	MP200_MMC_CC_EXT_MODE	0x01b0
#define	MP200_MMC_SOFT_RST	0x01c0
#define	MP200_MMC_DMASD		0x0300	/* the FIFO, for the DMA controller */

#define	SDI_REG(host, reg)	(*(volatile u_int32_t *)(IO_ADDRESS((host)->regs) + (reg)))

#define	MMC_CMD_ACMD		(1 << 6)
#define	MMC_CMD_RSP_NONE	(3 << 8)
#define	MMC_CMD_RSP_R1		(4 << 8)
#define	MMC_CMD_RSP_R1B		(5 << 8)
#define	MMC_CMD_RSP_R2		(6 << 8)
#define	MMC_CMD_RSP_R3		(7 << 8)
#define	MMC_CMD_DATA		(1 << 11)
#define	MMC_CMD_READ		(1 << 12)
#define	MMC_CMD_MULTI		(1 << 13)
#define	MMC_CMD_SDIO_NO_AUTO_STOP (1 << 14)

#define	MMC_STOP_STOP		(1 << 0)
#define	MMC_STOP_MULTI		(1 << 8)

/* INFO1's */
#define	MMC_INFO_EOC		(1 << 0)
#define	MMC_INFO_RWEND		(1 << 2)
#define	MMC_INFO_CD		(1 << 5)	/* a card is in */
#define	MMC_INFO_WP		(1 << 7)	/* it is write protected */

/* INFO2's (the kernel's MMC_INFO_* in INFO1 and INFO2 read as one) */
#define	MMC_INFO2_CMDERR	(1 << 0)
#define	MMC_INFO2_CRCERR	(1 << 1)
#define	MMC_INFO2_ENDERR	(1 << 2)
#define	MMC_INFO2_DTO		(1 << 3)
#define	MMC_INFO2_ILAW		(1 << 4)
#define	MMC_INFO2_ILAR		(1 << 5)
#define	MMC_INFO2_CTO		(1 << 6)
#define	MMC_INFO2_DAT0		(1 << 7)
#define	MMC_INFO2_BRE		(1 << 8)
#define	MMC_INFO2_BWE		(1 << 9)
#define	MMC_INFO2_CB		(1 << 14)
#define	MMC_INFO2_ILA		(1 << 15)
#define	MMC_INFO2_ALLERR	0x807f

#define	MMC_INFO1_MASK_VAL	0x031d
#define	MMC_INFO2_MASK_VAL	0x837f

#define	MMC_CLOCK_DIV2		(0 << 0)
#define	MMC_CLOCK_DIV4		(1 << 0)
#define	MMC_CLOCK_DIV8		(2 << 0)
#define	MMC_CLOCK_DIV16		(4 << 0)
#define	MMC_CLOCK_DIV32		(8 << 0)
#define	MMC_CLOCK_DIV64		(16 << 0)
#define	MMC_CLOCK_DIV128	(32 << 0)
#define	MMC_CLOCK_DIV256	(64 << 0)
#define	MMC_CLOCK_DIV512	(128 << 0)
#define	MMC_CLOCK_EN		(1 << 8)
#define	MMC_CLOCK_HIGH		(1 << 10)
#define	MMC_CLOCK_CTRL_MASK	0x01ff		/* the divisor and the enable */

#define	MMC_OPTION_WIDTH4	(1 << 15)	/* 0: 4 bits, 1: 1 bit */
#define	MMC_OPTION_VAL		0x80ee

#define	MMC_CC_EXT_MODE_SD_DMA	0x0002

#define	MMC_SOFT_RST_RESET	0x0000
#define	MMC_SOFT_RST_UNRESET	0x0001		/* Sony's: the kernel's is 7 */

#define	SDI_BLK_SIZE		512
#define	SDI_MAX_BLK_COUNT	0x10000
#define	SDI_MAX_DIV		10		/* the clock's divisions: 2 << 0..8 */
#define	SDI_WAIT_USEC		1000000
#define	SDI_DMA_WAIT_USEC	80000000
#define	SDI_DMA_ALIGN		32		/* the cache line */
#define	SDI_DMA_MODE		\
	(MP200_DMAC_AMODE_BIT16 | MP200_DMAC_ENDI_R3210 | MP200_DMAC_ENDI_W3210)

/* the DMA controller's logical channels of the interfaces */
#define	SDIA_DMAC_LCH		3
#define	SDIB_DMAC_LCH		4
#define	SDIC_DMAC_LCH		5

/* a transfer's unaligned ends, and the FIFO's blocks at odd addresses */
static u_char dma_buf[SDI_BLK_SIZE] __attribute__((__aligned__(SDI_DMA_ALIGN)));

/* the channel of the interface's transfers to (`write') or from it */
static int
dmac_init_hndl(hndl, host, write)
	struct em1_dmac_hndl *hndl;
	struct mmc_host *host;
	int write;
{
	u_int pch, lch;

	pch = write ? EM1_DMAC_PCH_M2P : EM1_DMAC_PCH_P2M;
	switch (host->regs) {
	case MP200_SDIA_BASE:
		lch = SDIA_DMAC_LCH;
		break;
	case MP200_SDIB_BASE:
		lch = SDIB_DMAC_LCH;
		break;
	case MP200_SDIC_BASE:
		lch = SDIC_DMAC_LCH;
		break;
	default:
#line 104
		NBL_ERR("Invalid SDI base address(0x%08x)\n", host->regs);
		return (-1);
	}
	return (em1_dmac_init_hndl(hndl, pch, lch, 0));
}

static int
em1sdi_reset(host)
	struct mmc_host *host;
{

	SDI_REG(host, MP200_MMC_SOFT_RST) = MMC_SOFT_RST_RESET;
	SDI_REG(host, MP200_MMC_SOFT_RST) = MMC_SOFT_RST_UNRESET;
	return (0);
}

static int
em1sdi_set_slot(bus)
	struct mmc_bus *bus;
{
	struct mmc_host *host;
	int slot, nslots;

	nslots = (SDI_REG(bus->host, MP200_MMC_PORTSEL) & 0x700) >> 8;
	host = bus->host;
	slot = (bus - ((struct mmc_controller *)host)->bus) / sizeof(struct mmc_bus);
	if (slot >= nslots) {
#line 217
		NBL_ERR("invalid slot, number of supported slot is %d\n", nslots);
		return (-1);
	}
	if (slot != 0) {
#line 223
		NBL_ERR("illegal slot\n");
		return (-1);
	}
	SDI_REG(host, MP200_MMC_PORTSEL) = slot;
	return (0);
}

static int
em1sdi_get_cd(bus)
	struct mmc_bus *bus;
{

	return ((SDI_REG(bus->host, MP200_MMC_INFO1) & MMC_INFO_CD) != 0);
}

static int
em1sdi_get_ro(bus)
	struct mmc_bus *bus;
{

	return ((SDI_REG(bus->host, MP200_MMC_INFO1) & MMC_INFO_WP) != 0);
}

static int
em1sdi_set_power(bus, power)
	struct mmc_bus *bus;
	int power;
{

	target_sdi_set_power();
	return (0);
}

static int
em1sdi_set_vdd(bus, vdd)
	struct mmc_bus *bus;
	int vdd;
{

	target_sdi_set_vdd();
	return (0);
}

/* the bus clock divided from twice the interface's f_max, at most `clock' */
static int
em1sdi_set_bus_clock(host, clock)
	struct mmc_host *host;
	int clock;
{
	u_int32_t ctrl, div;
	int base, i;

	base = host->f_max * 2;
	ctrl = SDI_REG(host, MP200_MMC_CLK_CTRL);
	SDI_REG(host, MP200_MMC_CLK_CTRL) = 0;
	if (clock <= 0)
		div = 0;
	else {
		i = 1;
		while (clock < base >> i) {
			if (++i == SDI_MAX_DIV)
				break;
		}
		switch (i) {
		case 1:
			div = MMC_CLOCK_DIV2;
			break;
		case 2:
			div = MMC_CLOCK_DIV4;
			break;
		case 3:
			div = MMC_CLOCK_DIV8;
			break;
		case 4:
			div = MMC_CLOCK_DIV16;
			break;
		case 5:
			div = MMC_CLOCK_DIV32;
			break;
		case 6:
			div = MMC_CLOCK_DIV64;
			break;
		case 7:
			div = MMC_CLOCK_DIV128;
			break;
		case 8:
			div = MMC_CLOCK_DIV256;
			break;
		case 9:
			div = MMC_CLOCK_DIV512;
			break;
		default:
#line 303
			NBL_ERR("too low clock speed %dHz", clock);
			return (-1);
		}
		div |= MMC_CLOCK_EN;
	}
	SDI_REG(host, MP200_MMC_CLK_CTRL) = div | (ctrl & ~MMC_CLOCK_CTRL_MASK);
	return (0);
}

static int
em1sdi_set_bus_width(host, width)
	struct mmc_host *host;
	int width;
{
	u_int32_t option, bit;

	option = SDI_REG(host, MP200_MMC_OPTION);
	switch (width) {
	case MMC_BUS_WIDTH_1:
		bit = MMC_OPTION_WIDTH4;
		break;
	case MMC_BUS_WIDTH_4:
		bit = 0;
		break;
	default:
#line 326
		NBL_ERR("invalid bus width %d\n", width);
		return (-1);
	}
	SDI_REG(host, MP200_MMC_OPTION) = bit | (option & ~MMC_OPTION_WIDTH4);
	return (0);
}

static int
em1sdi_set_bus_mode(host, mode)
	struct mmc_host *host;
	int mode;
{

	return (0);
}

static int
em1sdi_set_timing(host, timing)
	struct mmc_host *host;
	int timing;
{
	u_int32_t ctrl, bit;

	ctrl = SDI_REG(host, MP200_MMC_CLK_CTRL);
	switch (timing) {
	case MMC_TIMING_LEGACY:
		bit = 0;
		break;
	case MMC_TIMING_HS:
		bit = MMC_CLOCK_HIGH;
		break;
	default:
#line 354
		NBL_ERR("invalid bus timing %d\n", timing);
		return (-1);
	}
	SDI_REG(host, MP200_MMC_CLK_CTRL) = bit | (ctrl & ~MMC_CLOCK_HIGH);
	return (0);
}

static int
em1sdi_lock(bus, lock)
	struct mmc_bus *bus;
	int lock;
{

	target_sdi_lock();
	return (0);
}

/* `len' bytes at `buf' (32-byte aligned) to (`write') or from the FIFO */
static int
em1sdi_aligned_dma(hndl, host, write, buf, len)
	struct em1_dmac_hndl *hndl;
	struct mmc_host *host;
	int write;
	u_long buf;
	int len;
{
	u_long src, dst;
	int done, n, ret;

	dcache_wbinv_range(buf, len);
	for (done = 0; done < len; done += n) {
		n = MIN(len - done, DMAC_LENG_MAX);
		if (write) {
			src = VIRT_TO_PHYS(buf) + done;
			dst = IO_ADDRESS(host->regs) + MP200_MMC_DMASD;
		} else {
			src = IO_ADDRESS(host->regs) + MP200_MMC_DMASD;
			dst = VIRT_TO_PHYS(buf) + done;
		}
		if ((ret = em1_dmac_enable_dma(hndl, src, dst, n, SDI_DMA_MODE)) < 0)
			return (ret);
		if ((ret = em1_dmac_wait_complete(hndl, SDI_DMA_WAIT_USEC)) < 0) {
#line 461
			NBL_ERR("dma timeout\n");
			em1_dmac_disable_dma(hndl);
			return (ret);
		}
	}
	return (0);
}

/* `len' bytes at `buf', at any address, through dma_buf */
static int
em1sdi_dma(hndl, host, write, buf, len)
	struct em1_dmac_hndl *hndl;
	struct mmc_host *host;
	int write;
	u_long buf;
	int len;
{
	int done, n, ret;

	for (done = 0; done < len; done += n) {
		n = MIN(len - done, SDI_DMA_ALIGN);
		if (write)
			memcpy(dma_buf, (void *)(buf + done), n);
		if ((ret = em1sdi_aligned_dma(hndl, host, write, (u_long)dma_buf, n)) < 0)
			return (ret);
		if (!write)
			memcpy((void *)(buf + done), dma_buf, n);
	}
	return (0);
}

/*
 * Waits for `bits' of the register `reg' to be set (or, unless `set', cleared), or an error:
 * `ret' 0, or -1
 */
#define	SDI_WAIT(host, reg, bits, set, ret) do {				\
	int timeout = SDI_WAIT_USEC;						\
										\
	while (((SDI_REG(host, reg) & (bits)) != 0) != (set)) {			\
		if (SDI_REG(host, MP200_MMC_INFO2) & MMC_INFO2_ALLERR)		\
			break;							\
		if (timeout-- == 0)						\
			break;							\
		udelay(1);							\
	}									\
	(ret) = timeout < 0 ||							\
	    (SDI_REG(host, MP200_MMC_INFO2) & MMC_INFO2_ALLERR) ? -1 : 0;	\
} while (0)

/*
 * The command's data: halfword-aligned by DMA (its unaligned ends through dma_buf), else
 * through the FIFO a block at a time
 */
static int
em1sdi_rw_fifo(host, data)
	struct mmc_host *host;
	struct mmc_data *data;
{
	struct em1_dmac_hndl hndl;
	u_long buf;
	u_int32_t ready;
	u_int flags;
	int len, write, head, tail, middle;
	int blksz, nblocks, n, nhalfwords, i, j, ret;

	len = data->len;
	flags = data->flags;
	buf = (u_long)data->buf;
	if ((len >= SDI_BLK_SIZE && len % SDI_BLK_SIZE != 0) ||
	    (len < SDI_BLK_SIZE && len % 2 != 0)) {
#line 611
		NBL_ERR("len = %d is not supported\n", len);
		return (-1);
	}
	write = flags & MMC_DATA_WRITE;
	if (buf & 1) {
		ready = write ? MMC_INFO2_BWE : MMC_INFO2_BRE;
		blksz = host->max_blk_size;
		nblocks = (len + blksz - 1) / blksz;
		n = MIN(len, blksz);
		nhalfwords = n / 2;
		for (i = 0; i < nblocks; i++) {
			SDI_WAIT(host, MP200_MMC_INFO2, ready, 1, ret);
			if (ret < 0)
				return (-1);
			SDI_REG(host, MP200_MMC_INFO2) &= ~ready;
			if (buf & 1) {
				if (write) {
					memcpy(dma_buf, (void *)buf, n);
					for (j = 0; j < nhalfwords; j++)
						SDI_REG(host, MP200_MMC_BUF0) =
						    ((u_int16_t *)dma_buf)[j];
				} else {
					for (j = 0; j < nhalfwords; j++)
						((u_int16_t *)dma_buf)[j] =
						    SDI_REG(host, MP200_MMC_BUF0);
					memcpy((void *)buf, dma_buf, n);
				}
				buf += nhalfwords * 2;
			} else if (write) {
				for (j = 0; j < nhalfwords; j++) {
					SDI_REG(host, MP200_MMC_BUF0) = *(u_int16_t *)buf;
					buf += 2;
				}
			} else {
				for (j = 0; j < nhalfwords; j++) {
					*(u_int16_t *)buf = SDI_REG(host, MP200_MMC_BUF0);
					buf += 2;
				}
			}
		}
	} else {
		tail = ((buf + len) & ~(SDI_DMA_ALIGN - 1)) > buf ?
		    (buf + len) & (SDI_DMA_ALIGN - 1) : 0;
		if (dmac_init_hndl(&hndl, host, write) < 0)
			return (-1);
		head = MIN((u_int)len, roundup(buf, SDI_DMA_ALIGN) - buf);
		if (head > 0 && em1sdi_dma(&hndl, host, write, buf, head) < 0)
			return (-1);
		middle = len - head - tail;
		if (middle > 0 &&
		    em1sdi_aligned_dma(&hndl, host, write, buf + head, middle) < 0)
			return (-1);
		if (tail > 0 && em1sdi_dma(&hndl, host, write, buf + head + middle, tail) < 0)
			return (-1);
	}
	SDI_WAIT(host, MP200_MMC_INFO1, MMC_INFO_RWEND, 1, ret);
	if (ret < 0)
		return (-1);
	SDI_REG(host, MP200_MMC_STOP) = MMC_STOP_STOP;
	return (0);
}

/* the request's command, and its data, retried cmd->retries times: 0, or -1 */
static int
em1sdi_do_command(host, mrq)
	struct mmc_host *host;
	struct mmc_request *mrq;
{
	struct mmc_command *cmd;
	u_int32_t rsp[8];
	u_int32_t acmd, rd, multi, noautostop, dat, resp;
	u_int retry, info, len, blksz;
	int nblocks, ret;

	for (retry = 0; retry <= mrq->cmd->retries; retry++) {
		cmd = mrq->cmd;
		acmd = (cmd->flags & MMC_CMD_APP) ? MMC_CMD_ACMD : 0;
		cmd->error = MMC_ERR_NONE;
		if (cmd->data != NULL && (len = cmd->data->len) != 0) {
			blksz = host->max_blk_size;
			if (cmd->data->flags & MMC_DATA_WRITE)
				rd = 0;
			else if (cmd->data->flags & MMC_DATA_READ)
				rd = MMC_CMD_READ;
			else
				continue;
			if (cmd->data->flags & MMC_DATA_MULTI) {
				multi = MMC_CMD_MULTI;
				noautostop = 0;
			} else {
				multi = 0;
				noautostop = MMC_CMD_SDIO_NO_AUTO_STOP;
			}
			SDI_REG(host, MP200_MMC_SIZE) = MIN(cmd->data->len, SDI_BLK_SIZE);
			nblocks = howmany(len, blksz);
			SDI_REG(host, MP200_MMC_SECCNT) = nblocks % 0x10000;
			dat = MMC_CMD_DATA;
			SDI_REG(host, MP200_MMC_STOP) = noautostop ? 0 : MMC_STOP_MULTI;
		} else {
			rd = 0;
			multi = 0;
			noautostop = MMC_CMD_SDIO_NO_AUTO_STOP;
			dat = 0;
		}
		SDI_REG(host, MP200_MMC_STOP) = SDI_REG(host, MP200_MMC_STOP) & ~MMC_STOP_STOP;
		SDI_REG(host, MP200_MMC_ARG0) = cmd->arg & 0xffff;
		SDI_REG(host, MP200_MMC_ARG1) = cmd->arg >> 16;
		SDI_REG(host, MP200_MMC_INFO1) = 0;
		SDI_REG(host, MP200_MMC_INFO2) = 0;
		switch (mmc_resp_type(cmd)) {
		case MMC_RSP_NONE:
			resp = MMC_CMD_RSP_NONE;
			break;
		case MMC_RSP_R1:
		case MMC_RSP_R6:
			resp = MMC_CMD_RSP_R1;
			break;
		case MMC_RSP_R1B:
			resp = MMC_CMD_RSP_R1B;
			break;
		case MMC_RSP_R2:
			resp = MMC_CMD_RSP_R2;
			break;
		case MMC_RSP_R3:
			resp = MMC_CMD_RSP_R3;
			break;
		default:
#line 728
			NBL_ERR("invalid cmd->flags = %d\n", mmc_resp_type(cmd));
			resp = 0;
			break;
		}
		SDI_REG(host, MP200_MMC_CMD) = acmd | multi | resp |
		    (dat | noautostop | rd | (cmd->opcode & 0x3f));

		if (mmc_resp_type(cmd) == MMC_RSP_NONE) {
			SDI_WAIT(host, MP200_MMC_INFO2, MMC_INFO2_CB, 0, ret);
			if (ret < 0) {
				printf("command time-out\n");
				cmd->error = MMC_ERR_TIMEOUT;
			}
		}
		if (cmd->flags & MMC_RSP_PRESENT) {
			SDI_WAIT(host, MP200_MMC_INFO1, MMC_INFO_EOC, 1, ret);
			if (ret < 0)
				cmd->error = MMC_ERR_TIMEOUT;
		}
		if (cmd->flags & MMC_RSP_BUSY) {
			SDI_WAIT(host, MP200_MMC_INFO2, MMC_INFO2_DAT0, 1, ret);
			if (ret < 0) {
				printf("busy time-out\n");
				cmd->error = MMC_ERR_TIMEOUT;
			}
		}

		info = SDI_REG(host, MP200_MMC_INFO2);
		if (info & MMC_INFO2_ILA)
			cmd->error = MMC_ERR_FAILED;
		else if (info & MMC_INFO2_CTO)
			cmd->error = MMC_ERR_TIMEOUT;
		else if (info & MMC_INFO2_ILAR)
			cmd->error = MMC_ERR_FIFO;
		else if (info & MMC_INFO2_ILAW)
			cmd->error = MMC_ERR_FIFO;
		else if (info & MMC_INFO2_DTO)
			cmd->error = MMC_ERR_TIMEOUT;
		else if (info & MMC_INFO2_ENDERR)
			cmd->error = MMC_ERR_FAILED;
		else if (info & MMC_INFO2_CRCERR)
			cmd->error = MMC_ERR_BADCRC;
		else if (info & MMC_INFO2_CMDERR)
			cmd->error = MMC_ERR_FAILED;

		if (cmd->error == MMC_ERR_NONE) {
			if (resp == MMC_CMD_RSP_R2) {
				/* 120 bits in 16-bit registers, least significant first */
				rsp[0] = SDI_REG(host, MP200_MMC_RSP0);
				rsp[1] = SDI_REG(host, MP200_MMC_RSP1);
				rsp[2] = SDI_REG(host, MP200_MMC_RSP2);
				rsp[3] = SDI_REG(host, MP200_MMC_RSP3);
				rsp[4] = SDI_REG(host, MP200_MMC_RSP4);
				rsp[5] = SDI_REG(host, MP200_MMC_RSP5);
				rsp[6] = SDI_REG(host, MP200_MMC_RSP6);
				rsp[7] = SDI_REG(host, MP200_MMC_RSP7);
				cmd->resp[0] = rsp[7] << 24 | rsp[6] << 8 |
				    (rsp[5] & 0xff00) >> 8;
				cmd->resp[1] = rsp[5] << 24 | rsp[4] << 8 |
				    (rsp[3] & 0xff00) >> 8;
				cmd->resp[2] = rsp[3] << 24 | rsp[2] << 8 |
				    (rsp[1] & 0xff00) >> 8;
				cmd->resp[3] = rsp[1] << 24 | rsp[0] << 8;
			} else
				cmd->resp[0] = SDI_REG(host, MP200_MMC_RSP0) |
				    SDI_REG(host, MP200_MMC_RSP1) << 16;
		}
		if (cmd->error == MMC_ERR_NONE && dat != 0 &&
		    em1sdi_rw_fifo(host, cmd->data) < 0)
			cmd->error = MMC_ERR_FIFO;
		SDI_REG(host, MP200_MMC_INFO1) =
		    SDI_REG(host, MP200_MMC_INFO1) & ~(MMC_INFO_EOC | MMC_INFO_RWEND);
		if (cmd->error == MMC_ERR_NONE)
			return (0);
	}
	return (-1);
}

struct mmc_host_ops em1sdi_ops = {
	em1sdi_reset,
	em1sdi_set_slot,
	em1sdi_get_cd,
	em1sdi_get_ro,
	em1sdi_set_power,
	em1sdi_set_vdd,
	em1sdi_set_bus_clock,
	em1sdi_set_bus_width,
	em1sdi_set_bus_mode,
	em1sdi_set_timing,
	em1sdi_lock,
	em1sdi_do_command
};

int
em1sdi_init()
{
	struct mmc_controller *c;
	struct mmc_host *host;
	int rate, i, j;

	if ((rate = em1_clock_get_rate(EM1_CLOCK_SDI)) == 0)
		return (-1);
	for (i = 0; i < mmc_ncontrollers; i++) {
		c = &mmc_controllers[i];
		host = &c->host;
		host->max_blk_size = SDI_BLK_SIZE;
		host->max_blk_count = SDI_MAX_BLK_COUNT;
		host->cur_bus = NULL;
		host->f_min = rate / SDI_BLK_SIZE;
		host->f_max = rate / 2;
		for (j = 0; j < host->nslots; j++) {
			c->bus[j].host = host;
			c->bus[j].refcount = 0;
			c->bus[j].rca = 0;
			c->bus[j].power_mode = MMC_POWER_OFF;
		}
		SDI_REG(host, MP200_MMC_SOFT_RST) = MMC_SOFT_RST_RESET;
		SDI_REG(host, MP200_MMC_SOFT_RST) = MMC_SOFT_RST_UNRESET;
		SDI_REG(host, MP200_MMC_INFO1_MASK) = MMC_INFO1_MASK_VAL;
		SDI_REG(host, MP200_MMC_INFO2_MASK) = MMC_INFO2_MASK_VAL;
		SDI_REG(host, MP200_MMC_CC_EXT_MODE) = MMC_CC_EXT_MODE_SD_DMA;
		SDI_REG(host, MP200_MMC_CLK_CTRL) = 0;
		SDI_REG(host, MP200_MMC_STOP) = MMC_STOP_STOP;
		SDI_REG(host, MP200_MMC_OPTION) = MMC_OPTION_VAL;
	}
	return (0);
}
