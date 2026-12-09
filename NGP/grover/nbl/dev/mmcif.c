/*
 * mmcif.c - the buses' interface: their settings, the controllers' methods, the cards'
 * reads and writes, and the buses' opens
 */
#include <sys/types.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "dkio.h"
#include "mmc.h"

u_int32_t
mmc_host_get_ocr_avail(struct mmc_host *host)
{

	return (host->ocr_avail);
}

u_int
mmc_host_get_f_min(struct mmc_host *host)
{

	return (host->f_min);
}

u_int
mmc_host_get_f_max(struct mmc_host *host)
{

	return (host->f_max);
}

int
mmc_bus_set_slot(struct mmc_bus *bus)
{

	return ((*bus->host->ops->set_slot)(bus));
}

int
mmc_bus_lock(struct mmc_bus *bus)
{

	return ((*bus->host->ops->lock)(bus, 1));
}

int
mmc_bus_unlock(struct mmc_bus *bus)
{

	return ((*bus->host->ops->lock)(bus, 0));
}

int
mmc_host_set_bus_width(struct mmc_host *host, int width)
{

	return ((*host->ops->set_bus_width)(host, width));
}

/* the controllers have no chip select */
int
mmc_bus_set_chip_select(struct mmc_bus *bus, int cs)
{

	return (0);
}

int
mmc_host_set_bus_mode(struct mmc_host *host, int mode)
{

	return ((*host->ops->set_bus_mode)(host, mode));
}

u_int
mmc_host_get_max_blk_count(struct mmc_host *host)
{

	return (host->max_blk_count);
}

u_int
mmc_host_get_max_blk_size(struct mmc_host *host)
{

	return (host->max_blk_size);
}

int
mmc_bus_set_vdd(struct mmc_bus *bus, int vdd)
{

	bus->vdd = vdd;
	return ((*bus->host->ops->set_vdd)(bus, vdd));
}

int
mmc_bus_set_power_mode(struct mmc_bus *bus, int mode)
{

	bus->power_mode = mode;
	return ((*bus->host->ops->set_power)(bus, mode));
}

u_int
mmc_bus_get_power_mode(struct mmc_bus *bus)
{

	return (bus->power_mode);
}

int
mmc_bus_set_clock(struct mmc_bus *bus, u_int clock)
{

	bus->clock_error = (*bus->host->ops->set_bus_clock)(bus->host, clock);
	return (0);
}

int
mmc_bus_get_clock_error(struct mmc_bus *bus)
{

	return (bus->clock_error);
}

int
mmc_bus_set_timing(struct mmc_bus *bus, int timing)
{

	bus->timing = timing;
	(*bus->host->ops->set_timing)(bus->host, timing);
	return (0);
}

u_int
mmc_bus_get_timing(struct mmc_bus *bus)
{

	return (bus->timing);
}

int
mmc_bus_get_mode(struct mmc_bus *bus)
{

	return (bus->mode);
}

int
mmc_bus_set_mode(struct mmc_bus *bus, int mode)
{

	bus->mode = mode;
	return (0);
}

u_int
mmc_host_get_caps(struct mmc_host *host)
{

	return (host->caps);
}

int
mmc_bus_set_ocr(struct mmc_bus *bus, u_int32_t ocr)
{

	bus->host->ocr = ocr;
	return (0);
}

int
mmc_bus_get_ro(struct mmc_bus *bus)
{

	return ((*bus->host->ops->get_ro)(bus));
}

int
mmc_host_request(struct mmc_host *host, struct mmc_request *mrq)
{

	return ((*host->ops->request)(host, mrq));
}

/* the controller's voltages, not the card's: mmc_rescan's test for a card always passes */
u_int32_t
mmc_bus_get_ocr(struct mmc_bus *bus)
{

	return (bus->host->ocr_avail);
}

int
mmc_bus_get_ncards(struct mmc_bus *bus)
{

	return (bus->ncards);
}

/*
 * len bytes read from or written to the card at sector, in requests as large as the
 * controller takes; *done counts the bytes moved. 0, or -1 if a command fails
 */
int
mmc_rw(struct mmc_card *card, int write, void *buf, u_int32_t sector, u_int len, u_int *done)
{
	struct mmc_command cmd;
	struct mmc_data data;
	struct mmc_host *host;
	struct mmc_bus *bus;
	u_int blksz, max, n;
	int blockaddr;

	*done = 0;
	host = mmc_card_get_host(card);
	bus = mmc_card_get_bus(card);
	blksz = mmc_card_get_max_blk_size(card);
	max = blksz * mmc_card_get_max_blk_count(card);
	blockaddr = mmc_card_blockaddr(card);
	__mmc_claim_host(bus, card);
	mmc_set_blocklen(host, blksz);
	while ((n = len) != 0) {
		cmd.flags = MMC_RSP_R1 | MMC_CMD_ADTC;
		cmd.data = &data;
		cmd.arg = sector << (blockaddr ? 0 : 9);
		data.flags = 0;
		if (len > blksz && (n = blksz * ((max >= len ? len : max) / blksz)) > blksz) {
			cmd.opcode = write ? MMC_WRITE_MULTIPLE_BLOCK : MMC_READ_MULTIPLE_BLOCK;
			data.flags = MMC_DATA_MULTI;
		} else {
			cmd.opcode = write ? MMC_WRITE_BLOCK : MMC_READ_SINGLE_BLOCK;
			if (n < blksz)
				mmc_set_blocklen(host, n);
		}
		data.flags |= write ? MMC_DATA_WRITE : MMC_DATA_READ;
		data.buf = buf;
		data.len = n;
		len -= n;
		sector += n >> 9;
		buf = (u_int8_t *)buf + n;
		if (mmc_wait_for_cmd(host, &cmd, 0) != MMC_ERR_NONE) {
#line 149
			NBL_ERR("command %d failed, arg=0x%08x, datalen=%d\n", cmd.opcode,
			    cmd.arg, data.len);
			n = -1;
			break;
		}
		*done += n;
	}
	mmc_release_host(bus);
	return (n);
}

/* the bus's card with the address rca (an SD bus's only card) */
struct mmc_card *
mmc_get_handle(struct mmc_bus *bus, u_int rca)
{
	int mode, i;

	mode = mmc_bus_get_mode(bus);
	if (mode == MMC_TYPE_SD) {
		if (bus->ncards == 1 && mmc_card_get_type(bus->cards[0]) == MMC_TYPE_SD)
			return (bus->cards[0]);
	} else if (mode == MMC_TYPE_MMC) {
		for (i = 0; i < bus->ncards; i++)
			if (mmc_card_get_rca(bus->cards[i]) == rca)
				return (bus->cards[i]);
	}
	return (NULL);
}

int
mmc_bus_close(struct mmc_bus *bus)
{

	if (--bus->refcount == 0)
		mmc_power_off(bus);
	return (0);
}

/* the bus set up on its first open; *ncards its cards */
int
mmc_bus_open(struct mmc_bus *bus, int *ncards)
{

	if (bus->refcount == 0)
		mmc_rescan(bus);
	bus->refcount++;
	if (ncards != NULL)
		*ncards = bus->ncards;
	return (0);
}
