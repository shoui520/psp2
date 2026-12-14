/*
 * mmc.c - the MMC and SD cards: their identification, registers and bus settings
 *
 * Sony's port of Linux 2.6's drivers/mmc/mmc.c (see mmc.h). A bus is set up when it is
 * first opened (mmc_rescan): powered up, its card identified (SD first, then MMC), its
 * registers read and decoded, and the bus clock and timing raised to what the card and
 * the controller can both do.
 */
#include <sys/types.h>
#include <sys/bswap.h>
#include <lib/libkern/libkern.h>

#include "stand.h"
#include "dkio.h"
#include "nbl_mach.h"
#include "mmc.h"

/* a field of a card's register: its first bit and its bits */
#define	CID_BITS(card, start, size) \
	mmc_unstuff_bits((card)->raw_cid, 128, (start), (size))
#define	CSD_BITS(card, start, size) \
	mmc_unstuff_bits((card)->raw_csd, 128, (start), (size))
#define	SCR_BITS(card, start, size) \
	mmc_unstuff_bits((card)->raw_scr, 64, (start), (size))
#define	SSR_BITS(card, start, size) \
	mmc_unstuff_bits((card)->raw_ssr, 512, (start), (size))

/* the CSD's time units, and their multipliers in tenths (TAAC and TRAN_SPEED) */
static const u_int32_t mmc_csd_exp[8] = {
	1, 10, 100, 1000, 10000, 100000, 1000000, 10000000
};

static const u_int32_t mmc_csd_mant[16] = {
	10, 12, 13, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60, 70, 80, 0
};

/* the CSD's supply currents, uA: at the lowest and at the highest voltage */
static const u_int32_t mmc_csd_curr_min[8] = {
	500, 1000, 5000, 10000, 25000, 35000, 60000, 100000
};

static const u_int32_t mmc_csd_curr_max[8] = {
	1000, 5000, 10000, 25000, 35000, 45000, 800000, 200000
};

/* bits start..start + size - 1 of a register of len bits, its most significant word first */
static u_int32_t
mmc_unstuff_bits(const u_int32_t *resp, int len, int start, int size)
{
	const int i = len / 32 - start / 32 - 1;
	const int shift = start & 31;
	u_int32_t value;

	value = resp[i] >> shift;
	if (size + shift > 32)
		value |= resp[i - 1] << (32 - shift);
	return (value & ~(~0U << size));
}

struct mmc_bus *
mmc_card_get_bus(struct mmc_card *card)
{

	return (card->bus);
}

struct mmc_host *
mmc_card_get_host(struct mmc_card *card)
{

	return (card->bus->host);
}

int
mmc_card_blockaddr(struct mmc_card *card)
{

	return (card->blockaddr);
}

u_int32_t
mmc_card_get_capacity(struct mmc_card *card)
{

	return (card->capacity);
}

u_int
mmc_card_get_rca(struct mmc_card *card)
{

	return (card->rca);
}

int
mmc_card_get_type(struct mmc_card *card)
{

	return (card->type);
}

int
mmc_get_ext_csd(struct mmc_card *card, u_int8_t *ext_csd)
{

	if (card->type == MMC_TYPE_SD || card->csd.mmca_vsn < 4) {
#line 1385
		NBL_ERR("Extended CSD is not supported.\n");
		return (-ENODEV);
	}
	memcpy(ext_csd, card->ext_csd, sizeof(card->ext_csd));
	return (0);
}

int
mmc_get_csd(struct mmc_card *card, u_int32_t *csd)
{

	memcpy(csd, card->raw_csd, sizeof(card->raw_csd));
	return (0);
}

int
mmc_get_cid(struct mmc_card *card, u_int32_t *cid)
{

	memcpy(cid, card->raw_cid, sizeof(card->raw_cid));
	return (0);
}

/* the largest block the card's controller moves: 512 bytes at most */
u_int
mmc_card_get_max_blk_size(struct mmc_card *card)
{
	u_int size;

	size = mmc_host_get_max_blk_size(card->bus->host);
	if (size >= 512)
		return (512);
	return (size);
}

static void
mmc_delay(u_int ms)
{

	udelay(ms * 1000);
}

void
mmc_decode_cid_sd(const u_int32_t *resp, struct mmc_cid *cid)
{
	int i;

	memset(cid, 0, sizeof(*cid));
	cid->manfid = mmc_unstuff_bits(resp, 128, 120, 8);
	cid->oemid = mmc_unstuff_bits(resp, 128, 104, 16);
	for (i = 0; i < 5; i++)
		cid->prod_name[i] = mmc_unstuff_bits(resp, 128, 96 - i * 8, 8);
	cid->prod_name[5] = '\0';
	cid->prv = mmc_unstuff_bits(resp, 128, 56, 8);
	cid->serial = mmc_unstuff_bits(resp, 128, 24, 32);
	cid->year = mmc_unstuff_bits(resp, 128, 12, 8) + 2000;
	cid->month = mmc_unstuff_bits(resp, 128, 8, 4);
}

int
mmc_wait_for_cmd(struct mmc_host *host, struct mmc_command *cmd, int retries)
{
	struct mmc_request mrq;

	memset(&mrq, 0, sizeof(mrq));
	memset(cmd->resp, 0, sizeof(cmd->resp));
	cmd->retries = retries;
	mrq.cmd = cmd;
	mmc_host_request(host, &mrq);
	return (cmd->error);
}

int
mmc_send_ext_csd(struct mmc_host *host, u_int8_t *ext_csd)
{
	struct mmc_command cmd;
	struct mmc_data data;

	memset(&cmd, 0, sizeof(cmd));
	memset(&data, 0, sizeof(data));
	memset(ext_csd, 0, MMC_EXT_CSD_LEN);
	cmd.opcode = MMC_SEND_EXT_CSD;
	cmd.flags = MMC_RSP_R1 | MMC_CMD_ADTC;
	cmd.arg = 0;
	cmd.data = &data;
	data.buf = ext_csd;
	data.len = MMC_EXT_CSD_LEN;
	data.flags = MMC_DATA_READ;
	return (mmc_wait_for_cmd(host, &cmd, CMD_RETRIES));
}

static int
mmc_send_csd(struct mmc_host *host, u_int rca, u_int32_t *csd)
{
	struct mmc_command cmd;
	int err;

	cmd.opcode = MMC_SEND_CSD;
	cmd.arg = rca << 16;
	cmd.flags = MMC_RSP_R2 | MMC_CMD_AC;
	cmd.data = NULL;
	err = mmc_wait_for_cmd(host, &cmd, 0);
	memcpy(csd, cmd.resp, sizeof(cmd.resp));
	return (err);
}

static int
mmc_sd_switch(struct mmc_host *host, int mode, int group, u_int8_t value, u_int8_t *resp)
{
	struct mmc_command cmd;
	struct mmc_data data;

	memset(&cmd, 0, sizeof(cmd));
	memset(&data, 0, sizeof(data));
	memset(resp, 0, SD_SWITCH_STATUS_LEN);
	cmd.arg = mode << 31 | 0x00ffffff;
	cmd.arg &= ~(0xf << (group * 4));
	cmd.arg |= value << (group * 4);
	cmd.opcode = SD_SWITCH;
	data.buf = resp;
	cmd.flags = MMC_RSP_R1 | MMC_CMD_ADTC;
	cmd.data = &data;
	data.len = SD_SWITCH_STATUS_LEN;
	data.flags = MMC_DATA_READ;
	return (mmc_wait_for_cmd(host, &cmd, CMD_RETRIES));
}

static int
mmc_switch(struct mmc_host *host, u_int8_t set, u_int8_t index, u_int8_t value)
{
	struct mmc_command cmd;

	cmd.opcode = MMC_SWITCH;
	cmd.arg = (MMC_SWITCH_MODE_WRITE_BYTE << 24) | (index << 16) | (value << 8) | set;
	cmd.flags = MMC_RSP_R1B | MMC_CMD_AC;
	cmd.data = NULL;
	return (mmc_wait_for_cmd(host, &cmd, 0));
}

static int
mmc_send_if_cond(struct mmc_host *host, u_int vhs)
{
	struct mmc_command cmd;

	memset(&cmd, 0, sizeof(cmd));
	cmd.opcode = SD_SEND_IF_COND;
	cmd.arg = (vhs << 8) + SD_IF_COND_PATTERN;
	cmd.flags = MMC_RSP_R7 | MMC_CMD_BCR;
	cmd.data = NULL;
	return (mmc_wait_for_cmd(host, &cmd, CMD_RETRIES));
}

static int
mmc_send_op_cond(struct mmc_host *host, u_int32_t ocr, u_int32_t *rocr)
{
	struct mmc_command cmd;
	int i, err;

	memset(&cmd, 0, sizeof(cmd));
	cmd.opcode = MMC_SEND_OP_COND;
	cmd.arg = ocr;
	cmd.flags = MMC_RSP_R3 | MMC_CMD_BCR;
	cmd.data = NULL;
	i = 0;
	do {
		err = mmc_wait_for_cmd(host, &cmd, CMD_RETRIES);
		i++;
		if (err != MMC_ERR_NONE)
			return (err);
		if ((cmd.resp[0] & MMC_CARD_BUSY) || (ocr & MMC_OCR_VDD_MASK) == 0) {
			if (rocr != NULL)
				*rocr = cmd.resp[0];
			return (err);
		}
		mmc_delay(10);
	} while (i != 100);
	return (MMC_ERR_TIMEOUT);
}

static void
mmc_idle_cards(struct mmc_bus *bus)
{
	struct mmc_command cmd;

	mmc_bus_set_chip_select(bus, MMC_CS_HIGH);
	mmc_delay(1);
	memset(&cmd, 0, sizeof(cmd));
	cmd.opcode = MMC_GO_IDLE_STATE;
	cmd.arg = 0;
	cmd.flags = MMC_RSP_NONE | MMC_CMD_BC;
	cmd.data = NULL;
	mmc_wait_for_cmd(bus->host, &cmd, 0);
	mmc_delay(1);
	mmc_bus_set_chip_select(bus, MMC_CS_DONTCARE);
	mmc_delay(1);
}

/* the bus powered off, its cards forgotten */
int
mmc_power_off(struct mmc_bus *bus)
{
	int i;

	mmc_idle_cards(bus);
	for (i = 0; i < bus->ncards; i++) {
		free(bus->cards[i], sizeof(struct mmc_card));
		bus->cards[i] = NULL;
	}
	bus->ncards = 0;
	mmc_host_set_bus_mode(bus->host, MMC_BUSMODE_OPENDRAIN);
	mmc_bus_set_chip_select(bus, MMC_CS_DONTCARE);
	mmc_host_set_bus_width(bus->host, MMC_BUS_WIDTH_1);
	mmc_bus_set_power_mode(bus, MMC_POWER_OFF);
	mmc_bus_set_clock(bus, 0);
	mmc_bus_set_timing(bus, MMC_TIMING_LEGACY);
	return (0);
}

/* a command without data; its response, all of it for a long one */
static int
mmc_send_cmd(struct mmc_host *host, u_int32_t opcode, u_int32_t arg, u_int flags,
    u_int32_t *resp, int retries)
{
	struct mmc_command cmd;
	int err;

	memset(&cmd, 0, sizeof(cmd));
	cmd.opcode = opcode;
	cmd.arg = arg;
	cmd.data = NULL;
	cmd.flags = flags;
	err = mmc_wait_for_cmd(host, &cmd, retries);
	if (err == MMC_ERR_NONE) {
		if (cmd.error != MMC_ERR_NONE)
			return (cmd.error);
		if (resp != NULL) {
			if (flags & MMC_RSP_136)
				memcpy(resp, cmd.resp, sizeof(cmd.resp));
			else
				resp[0] = cmd.resp[0];
		}
	}
	return (err);
}

int
mmc_set_blocklen(struct mmc_host *host, u_int len)
{

	return (mmc_send_cmd(host, MMC_SET_BLOCKLEN, len, MMC_RSP_R1B | MMC_CMD_AC, NULL,
	    CMD_RETRIES));
}

/* the card at rca selected, or none for 0 */
static int
mmc_select_card(struct mmc_bus *bus, u_int16_t rca)
{
	u_int flags;

	if (rca != 0)
		flags = MMC_RSP_R1 | MMC_CMD_AC;
	else
		flags = MMC_RSP_NONE | MMC_CMD_AC;
	return (mmc_send_cmd(bus->host, MMC_SELECT_CARD, rca << 16, flags, NULL, CMD_RETRIES));
}

static int
mmc_wait_for_app_cmd(struct mmc_host *host, u_int16_t rca, struct mmc_command *cmd,
    int retries)
{
	struct mmc_command appcmd;
	int i, err;

	err = MMC_ERR_NONE;
	for (i = 0; i <= retries; i++) {
		appcmd.opcode = MMC_APP_CMD;
		appcmd.arg = rca << 16;
		appcmd.flags = MMC_RSP_R1 | MMC_CMD_AC;
		appcmd.data = NULL;
		mmc_wait_for_cmd(host, &appcmd, 0);
		err = appcmd.error;
		if (err != MMC_ERR_NONE)
			continue;
		/* the card takes application commands */
		if (!(appcmd.resp[0] & R1_APP_CMD))
			return (MMC_ERR_FAILED);
		cmd->flags |= MMC_CMD_APP;
		mmc_wait_for_cmd(host, cmd, 0);
		err = cmd->error;
		if (err == MMC_ERR_NONE)
			break;
	}
	return (err);
}

int
mmc_app_sd_status(struct mmc_host *host, u_int16_t rca, u_int32_t *ssr)
{
	struct mmc_command cmd;
	struct mmc_data data;
	int i, err;

	memset(&cmd, 0, sizeof(cmd));
	memset(&data, 0, sizeof(data));
	memset(ssr, 0, SD_STATUS_LEN);
	cmd.opcode = SD_APP_SD_STATUS;
	cmd.arg = 0;
	cmd.flags = MMC_RSP_R1 | MMC_CMD_ADTC;
	cmd.data = &data;
	data.len = SD_STATUS_LEN;
	data.buf = ssr;
	data.flags = MMC_DATA_READ;
	err = mmc_wait_for_app_cmd(host, rca, &cmd, CMD_RETRIES);
	for (i = 0; i < SD_STATUS_LEN / 4; i++)
		ssr[i] = (bswap32)(ssr[i]);
	return (err);
}

int
mmc_app_send_scr(struct mmc_host *host, u_int16_t rca, u_int32_t *scr)
{
	struct mmc_command cmd;
	struct mmc_data data;
	int err;

	memset(&cmd, 0, sizeof(cmd));
	memset(&data, 0, sizeof(data));
	scr[0] = 0;
	scr[1] = 0;
	cmd.opcode = SD_APP_SEND_SCR;
	cmd.arg = 0;
	cmd.flags = MMC_RSP_R1 | MMC_CMD_ADTC;
	cmd.data = &data;
	data.len = 8;
	data.buf = scr;
	data.flags = MMC_DATA_READ;
	err = mmc_wait_for_app_cmd(host, rca, &cmd, CMD_RETRIES);
	scr[0] = (bswap32)(scr[0]);
	scr[1] = (bswap32)(scr[1]);
	return (err);
}

static struct mmc_card *
mmc_find_card(struct mmc_bus *bus, const u_int32_t *raw_cid)
{
	int i;

	for (i = 0; i < bus->ncards; i++)
		if (memcmp(bus->cards[i]->raw_cid, raw_cid,
		    sizeof(bus->cards[i]->raw_cid)) == 0)
			return (bus->cards[i]);
	return (NULL);
}

static void
mmc_decode_cid_mmc(struct mmc_card *card)
{
	struct mmc_cid *cid = &card->cid;
	int i;

	memset(cid, 0, sizeof(*cid));
	cid->manfid = CID_BITS(card, 120, 8);
	cid->oemid = CID_BITS(card, 104, 8);
	for (i = 0; i < 6; i++)
		cid->prod_name[i] = CID_BITS(card, 96 - i * 8, 8);
	cid->prod_name[6] = '\0';
	cid->prv = CID_BITS(card, 48, 8);
	cid->serial = CID_BITS(card, 16, 32);
	cid->month = CID_BITS(card, 12, 4);
	cid->year = CID_BITS(card, 8, 4) + 1997;
}

static void
mmc_decode_csd_mmc(struct mmc_card *card)
{
	struct mmc_csd *csd = &card->csd;
	u_int e, m;

	memset(csd, 0, sizeof(*csd));
	csd->structure = CSD_BITS(card, 126, 2);
	csd->mmca_vsn = CSD_BITS(card, 122, 4);
	e = CSD_BITS(card, 112, 3);
	csd->tacc_ns = mmc_csd_exp[e] * mmc_csd_mant[CSD_BITS(card, 115, 4)];
	csd->tacc_clks = CSD_BITS(card, 104, 8) * 100;
	m = CSD_BITS(card, 99, 4);
	csd->max_dtr = mmc_csd_mant[m] * 10000 * mmc_csd_exp[CSD_BITS(card, 96, 3)];
	csd->cmdclass = CSD_BITS(card, 84, 12);
	csd->read_bl_len = 1 << CSD_BITS(card, 80, 4);
	csd->read_partial = CSD_BITS(card, 79, 1);
	csd->write_misalign = CSD_BITS(card, 78, 1);
	csd->read_misalign = CSD_BITS(card, 77, 1);
	csd->dsr_imp = CSD_BITS(card, 76, 1);
	csd->vdd_r_curr_min = mmc_csd_curr_min[CSD_BITS(card, 59, 3)];
	csd->vdd_r_curr_max = mmc_csd_curr_max[CSD_BITS(card, 56, 3)];
	csd->vdd_w_curr_min = mmc_csd_curr_min[CSD_BITS(card, 53, 3)];
	csd->vdd_w_curr_max = mmc_csd_curr_max[CSD_BITS(card, 50, 3)];
	m = CSD_BITS(card, 62, 12) + 1;
	e = CSD_BITS(card, 47, 3);
	csd->erase_blk_en = 0;
	csd->capacity = csd->read_bl_len * (m << (e + 2));
	m = CSD_BITS(card, 42, 5) + 1;
	csd->erase_size = m * (CSD_BITS(card, 37, 5) + 1);
	csd->wp_grp_size = CSD_BITS(card, 32, 5);
	csd->wp_grp_enable = CSD_BITS(card, 31, 1);
	csd->r2w_factor = 1 << CSD_BITS(card, 26, 3);
	csd->write_bl_len = 1 << CSD_BITS(card, 22, 4);
	csd->write_partial = CSD_BITS(card, 21, 1);
}

static void
mmc_decode_csd_sd(struct mmc_card *card)
{
	struct mmc_csd *csd = &card->csd;
	u_int e, m;

	memset(csd, 0, sizeof(*csd));
	csd->structure = CSD_BITS(card, 126, 2);
	switch (csd->structure) {
	case 0:
		e = CSD_BITS(card, 112, 3);
		csd->tacc_ns = mmc_csd_exp[e] * mmc_csd_mant[CSD_BITS(card, 115, 4)];
		csd->tacc_clks = CSD_BITS(card, 104, 8) * 100;
		m = CSD_BITS(card, 99, 4);
		csd->max_dtr = mmc_csd_mant[m] * 10000 * mmc_csd_exp[CSD_BITS(card, 96, 3)];
		csd->cmdclass = CSD_BITS(card, 84, 12);
		csd->read_bl_len = 1 << CSD_BITS(card, 80, 4);
		csd->read_partial = CSD_BITS(card, 79, 1);
		csd->write_misalign = CSD_BITS(card, 78, 1);
		csd->read_misalign = CSD_BITS(card, 77, 1);
		csd->dsr_imp = CSD_BITS(card, 76, 1);
		csd->vdd_r_curr_min = mmc_csd_curr_min[CSD_BITS(card, 59, 3)];
		csd->vdd_r_curr_max = mmc_csd_curr_max[CSD_BITS(card, 56, 3)];
		csd->vdd_w_curr_min = mmc_csd_curr_min[CSD_BITS(card, 53, 3)];
		csd->vdd_w_curr_max = mmc_csd_curr_max[CSD_BITS(card, 50, 3)];
		m = CSD_BITS(card, 62, 12) + 1;
		csd->capacity = csd->read_bl_len * (m << (CSD_BITS(card, 47, 3) + 2));
		csd->erase_blk_en = CSD_BITS(card, 46, 1);
		csd->erase_size = CSD_BITS(card, 39, 7) + 1;
		csd->wp_grp_size = CSD_BITS(card, 32, 7);
		csd->wp_grp_enable = CSD_BITS(card, 31, 1);
		csd->r2w_factor = 1 << CSD_BITS(card, 26, 3);
		csd->write_bl_len = 1 << CSD_BITS(card, 22, 4);
		csd->write_partial = CSD_BITS(card, 21, 1);
		break;
	case 1:
		/* high capacity: the size in 512 KB units, the rest fixed */
		e = CSD_BITS(card, 112, 3);
		csd->tacc_ns = mmc_csd_exp[e] * mmc_csd_mant[CSD_BITS(card, 115, 4)];
		csd->tacc_clks = CSD_BITS(card, 104, 8) * 100;
		m = CSD_BITS(card, 99, 4);
		csd->max_dtr = mmc_csd_mant[m] * 10000 * mmc_csd_exp[CSD_BITS(card, 96, 3)];
		csd->cmdclass = CSD_BITS(card, 84, 12);
		csd->read_bl_len = 1 << CSD_BITS(card, 80, 4);
		csd->read_partial = CSD_BITS(card, 79, 1);
		csd->write_misalign = CSD_BITS(card, 78, 1);
		csd->read_misalign = CSD_BITS(card, 77, 1);
		csd->dsr_imp = CSD_BITS(card, 76, 1);
		csd->capacity = ((u_int64_t)CSD_BITS(card, 48, 22) + 1) << 19;
		csd->erase_blk_en = CSD_BITS(card, 46, 1);
		csd->erase_size = CSD_BITS(card, 39, 7) + 1;
		csd->wp_grp_size = CSD_BITS(card, 32, 7);
		csd->wp_grp_enable = CSD_BITS(card, 31, 1);
		csd->r2w_factor = 1 << CSD_BITS(card, 26, 3);
		csd->write_bl_len = 1 << CSD_BITS(card, 22, 4);
		csd->write_partial = CSD_BITS(card, 21, 1);
		break;
	default:
#line 672
		NBL_ERR("unknown SD CSD version");
		break;
	}
}

static void
mmc_decode_scr(struct mmc_card *card)
{
	struct sd_scr *scr = &card->scr;
	u_int scr_struct;

	scr->bus_widths = 0;
	scr->sda_vsn = 0;
	scr_struct = SCR_BITS(card, 60, 4);
	if (scr_struct != 0) {
		printf("Unrecognised SCR structure version %d\n", scr_struct);
		return;
	}
	scr->sda_vsn = SCR_BITS(card, 56, 4);
	scr->bus_widths = SCR_BITS(card, 48, 4);
}

static void
mmc_decode_ssr(struct mmc_card *card)
{
	struct sd_ssr *ssr = &card->ssr;

	memset(ssr, 0, sizeof(*ssr));
	ssr->bus_width = SSR_BITS(card, 510, 2);
	ssr->secured_mode = SSR_BITS(card, 509, 1);
	ssr->card_type = SSR_BITS(card, 480, 16);
	ssr->protected_area = SSR_BITS(card, 448, 12);
	ssr->speed_class = SSR_BITS(card, 440, 8);
	ssr->performance_move = SSR_BITS(card, 432, 8);
	ssr->au_size = SSR_BITS(card, 428, 4);
	ssr->erase_size = SSR_BITS(card, 408, 16);
	ssr->erase_timeout = SSR_BITS(card, 402, 6);
	ssr->erase_offset = SSR_BITS(card, 400, 2);
	if (ssr->au_size != 0)
		card->erase_sectors = 16 << ssr->au_size;
}

/* an SD card's registers: the CSD, the SCR, the switch functions and the SD status */
static void
mmc_read_sd(struct mmc_bus *bus, struct mmc_card *card)
{
	u_int8_t status[SD_SWITCH_STATUS_LEN];

	mmc_send_csd(bus->host, card->rca, card->raw_csd);
	mmc_decode_csd_sd(card);
	if (card->csd.structure != 0)
		card->blockaddr = 1;
	card->capacity = card->csd.capacity >> 9;
	card->erase_sectors = card->csd.erase_size * card->csd.write_bl_len >> 9;
	card->max_dtr = card->csd.max_dtr;

	mmc_select_card(bus, card->rca);
	mmc_app_send_scr(bus->host, card->rca, card->raw_scr);
	mmc_decode_scr(card);
	if (card->scr.sda_vsn != 0 && (card->csd.cmdclass & CCC_SWITCH)) {
		mmc_sd_switch(bus->host, SD_SWITCH_CHECK, SD_SWITCH_GRP_ACCESS,
		    SD_SWITCH_ALL_DEF, status);
		if (status[13] & 0x02) {
			card->highspeed = 1;
			card->hs_max_dtr = SD_HS_MAX_DTR;
		}
	}
	mmc_app_sd_status(bus->host, card->rca, card->raw_ssr);
	mmc_decode_ssr(card);
	mmc_select_card(bus, 0);
	if ((mmc_host_get_caps(bus->host) & MMC_CAP_4_BIT_DATA) &&
	    (card->scr.bus_widths & SD_SCR_BUS_WIDTH_4))
		card->bus_width = MMC_BUS_WIDTH_4;
}

/* an MMC's registers: the CSD, and the EXT_CSD of a 4.x card */
static void
mmc_read_mmc(struct mmc_bus *bus, struct mmc_card *card)
{
	u_int32_t sectors;
	u_int8_t type;

	mmc_send_csd(bus->host, card->rca, card->raw_csd);
	mmc_decode_csd_mmc(card);
	card->capacity = card->csd.capacity >> 9;
	card->max_dtr = card->csd.max_dtr;
	card->erase_sectors = card->csd.write_bl_len * card->csd.erase_size >> 9;
	if (card->csd.mmca_vsn < 4) {
		card->highspeed = 0;
		card->bus_width = MMC_BUS_WIDTH_1;
		return;
	}

	mmc_select_card(bus, card->rca);
	mmc_send_ext_csd(bus->host, card->ext_csd);
	sectors = card->ext_csd[EXT_CSD_SEC_CNT] +
	    (card->ext_csd[EXT_CSD_SEC_CNT + 1] << 8) +
	    (card->ext_csd[EXT_CSD_SEC_CNT + 2] << 16) +
	    (card->ext_csd[EXT_CSD_SEC_CNT + 3] << 24);
	if (sectors > MMC_HS_SECTORS) {
		card->capacity = sectors;
		card->blockaddr = 1;
	}
	card->highspeed = 1;
	type = card->ext_csd[EXT_CSD_CARD_TYPE];
	if (type & EXT_CSD_CARD_TYPE_52)
		card->hs_max_dtr = MMC_HS_MAX_DTR_52;
	else if (type & EXT_CSD_CARD_TYPE_26)
		card->hs_max_dtr = MMC_HS_MAX_DTR_26;
	else
		card->hs_max_dtr = card->max_dtr;
	card->bus_width = MMC_BUS_WIDTH_4;
	if (card->ext_csd[EXT_CSD_HC_ERASE_GRP_SIZE] != 0) {
		card->erase_sectors = card->ext_csd[EXT_CSD_HC_ERASE_GRP_SIZE] << 10;
		mmc_switch(bus->host, EXT_CSD_CMD_SET_NORMAL, EXT_CSD_ERASE_GROUP_DEF, 1);
	}
	mmc_select_card(bus, 0);
}

/* the bus's card identified, given its address and read */
static void
mmc_discover_cards(struct mmc_bus *bus)
{
	struct mmc_command cmd;
	struct mmc_card *card;
	u_int32_t raw_cid[4];
	u_int16_t first_rca = 1;
	int i, err;

	bus->ncards = 0;
	while (bus->ncards < MMC_MAX_CARDS) {
		cmd.opcode = MMC_ALL_SEND_CID;
		cmd.arg = 0;
		cmd.flags = MMC_RSP_R2 | MMC_CMD_BCR;
		cmd.data = NULL;
		err = mmc_wait_for_cmd(bus->host, &cmd, 0);
		memcpy(raw_cid, cmd.resp, sizeof(raw_cid));
		if (err != MMC_ERR_NONE)
			break;
		if (mmc_find_card(bus, raw_cid) != NULL)
			continue;

		card = alloc(sizeof(*card));
		if (card == NULL) {
#line 956
			NBL_ERR("no mem\n");
			return;
		}
		memset(card, 0, sizeof(*card));
		card->bus = bus;
		memcpy(card->raw_cid, raw_cid, sizeof(card->raw_cid));
		bus->cards[bus->ncards++] = card;
		i = mmc_bus_get_ro(bus);
		card->bus_width = MMC_BUS_WIDTH_1;
		card->highspeed = 0;
		if (i)
			card->readonly = 1;
		card->type = mmc_bus_get_mode(bus);
		if (card->type == MMC_TYPE_SD) {
			mmc_decode_cid_sd(card->raw_cid, &card->cid);
			cmd.opcode = SD_SEND_RELATIVE_ADDR;
			cmd.arg = 0;
			cmd.flags = MMC_RSP_R6 | MMC_CMD_BCR;
			cmd.data = NULL;
			mmc_wait_for_cmd(bus->host, &cmd, 0);
			card->rca = cmd.resp[0] >> 16;
			break;
		}
		mmc_decode_cid_mmc(card);
		card->rca = first_rca++;
		cmd.opcode = MMC_SET_RELATIVE_ADDR;
		cmd.arg = card->rca << 16;
		cmd.flags = MMC_RSP_R1 | MMC_CMD_AC;
		cmd.data = NULL;
		mmc_wait_for_cmd(bus->host, &cmd, 0);
	}

	bus->rca = 0;
	for (i = 0; i < bus->ncards; i++) {
		card = bus->cards[i];
		if (card->type == MMC_TYPE_SD) {
			mmc_read_sd(bus, card);
			break;
		}
		mmc_read_mmc(bus, card);
	}
}

static int
mmc_send_app_op_cond(struct mmc_host *host, u_int32_t ocr, u_int32_t *rocr)
{
	struct mmc_command cmd;
	int i, err;

	memset(&cmd, 0, sizeof(cmd));
	cmd.opcode = SD_APP_OP_COND;
	cmd.arg = ocr;
	cmd.flags = MMC_RSP_R3 | MMC_CMD_BCR;
	cmd.data = NULL;
	i = 0;
	do {
		err = mmc_wait_for_app_cmd(host, 0, &cmd, CMD_RETRIES);
		i++;
		if (err != MMC_ERR_NONE)
			return (err);
		if ((cmd.resp[0] & MMC_CARD_BUSY) || (ocr & MMC_OCR_VDD_MASK) == 0) {
			if (rocr != NULL)
				*rocr = cmd.resp[0];
			return (err);
		}
		mmc_delay(10);
	} while (i != 100);
	return (MMC_ERR_TIMEOUT);
}

int
mmc_release_host(struct mmc_bus *bus)
{

	return (mmc_bus_unlock(bus));
}

/* an SD card's bus width set */
static void
mmc_app_set_bus_width(struct mmc_bus *bus, u_int16_t rca, int width)
{
	struct mmc_command cmd;

	memset(&cmd, 0, sizeof(cmd));
	cmd.opcode = SD_APP_SET_BUS_WIDTH;
	cmd.flags = MMC_RSP_R1 | MMC_CMD_AC;
	switch (width) {
	case MMC_BUS_WIDTH_1:
		cmd.arg = SD_BUS_WIDTH_1;
		break;
	case MMC_BUS_WIDTH_4:
		cmd.arg = SD_BUS_WIDTH_4;
		break;
	default:
		return;
	}
	mmc_wait_for_app_cmd(bus->host, rca, &cmd, CMD_RETRIES);
}

/* an MMC's bus width set */
static void
mmc_switch_bus_width(struct mmc_bus *bus, int width)
{
	u_int8_t value;

	switch (width) {
	case MMC_BUS_WIDTH_1:
		value = EXT_CSD_BUS_WIDTH_1;
		break;
	case MMC_BUS_WIDTH_4:
		value = EXT_CSD_BUS_WIDTH_4;
		break;
	case MMC_BUS_WIDTH_8:
		value = EXT_CSD_BUS_WIDTH_8;
		break;
	default:
		return;
	}
	mmc_switch(bus->host, EXT_CSD_CMD_SET_NORMAL, EXT_CSD_BUS_WIDTH, value);
}

/*
 * The bus taken, set up on its controller, and the card (if one is given) selected with
 * its bus width; without a card, none is selected
 */
int
__mmc_claim_host(struct mmc_bus *bus, struct mmc_card *card)
{
	u_int rca;
	int width, err;

	err = mmc_bus_lock(bus);
	if (err != 0)
		return (err);
	if (card != NULL) {
		if (bus->host->cur_bus != bus) {
			mmc_bus_set_clock(bus, 0);
			mmc_bus_set_slot(bus);
			mmc_bus_set_timing(bus, mmc_bus_get_timing(bus));
			mmc_bus_set_clock(bus, bus->clock);
			bus->host->cur_bus = bus;
		}
		rca = card->rca;
		if (bus->rca == rca)
			return (err);
		mmc_select_card(bus, rca);
		bus->rca = rca;
		width = card->bus_width;
		if (mmc_bus_get_mode(bus) == MMC_TYPE_SD)
			mmc_app_set_bus_width(bus, rca, width);
		else
			mmc_switch_bus_width(bus, width);
		mmc_host_set_bus_width(bus->host, card->bus_width);
	} else {
		if (bus->host->cur_bus != bus) {
			mmc_bus_set_clock(bus, 0);
			mmc_bus_set_slot(bus);
			mmc_bus_set_clock(bus, bus->clock);
			bus->host->cur_bus = bus;
		}
		if (mmc_bus_get_power_mode(bus) == MMC_POWER_ON && bus->rca != 0) {
			mmc_select_card(bus, 0);
			bus->rca = 0;
		}
	}
	return (err);
}

/*
 * The bus set up: powered up and its card found (SD, then MMC), or, already on, its card
 * found again; then run as fast as the card and the controller both can
 */
int
mmc_rescan(struct mmc_bus *bus)
{
	u_int8_t status[SD_SWITCH_STATUS_LEN];
	struct mmc_card *card;
	u_int32_t ocr, ocr_avail, hcs;
	u_int max_dtr, hs_max_dtr, timing;
	int vdd, err, i, n;

	bus->host->cur_bus = NULL;
	__mmc_claim_host(bus, NULL);
	if (mmc_bus_get_power_mode(bus) != MMC_POWER_ON) {
		ocr = 0;
		bus->host->cur_bus = bus;
		bus->rca = 0;
		ocr_avail = mmc_host_get_ocr_avail(bus->host);
		for (vdd = 30; vdd >= 0; vdd--)
			if (ocr_avail & (1 << vdd))
				break;
		mmc_bus_set_vdd(bus, vdd);
		mmc_host_set_bus_mode(bus->host, MMC_BUSMODE_OPENDRAIN);
		mmc_bus_set_chip_select(bus, MMC_CS_DONTCARE);
		mmc_host_set_bus_width(bus->host, MMC_BUS_WIDTH_1);
		mmc_bus_set_power_mode(bus, MMC_POWER_UP);
		mmc_bus_set_clock(bus, 0);
		mmc_delay(1);
		mmc_bus_set_clock(bus, MMC_INIT_CLOCK);
		mmc_bus_set_timing(bus, MMC_TIMING_LEGACY);
		mmc_bus_set_power_mode(bus, MMC_POWER_ON);
		mmc_delay(2);
		mmc_host_set_bus_mode(bus->host, MMC_BUSMODE_PUSHPULL);
		mmc_idle_cards(bus);

		err = -1;
		if (bus->types & MMC_BUS_SD) {
			mmc_bus_set_mode(bus, MMC_TYPE_SD);
			if (mmc_send_if_cond(bus->host, SD_IF_COND_VHS_27_36) == MMC_ERR_NONE)
				hcs = SD_OCR_HCS;
			else
				hcs = 0;
			err = mmc_send_app_op_cond(bus->host, hcs, &ocr);
			if (err != MMC_ERR_NONE) {
				mmc_bus_set_mode(bus, 0);
				err = -1;
			}
		}
		if ((bus->types & MMC_BUS_MMC) && err < 0) {
			mmc_bus_set_mode(bus, MMC_TYPE_MMC);
			if (mmc_send_op_cond(bus->host, 0, &ocr) != MMC_ERR_NONE)
				mmc_bus_set_mode(bus, 0);
		}
		mmc_bus_set_ocr(bus, ocr & MMC_OCR_VDD_MASK);
		if (mmc_bus_get_ocr(bus) != 0)
			mmc_idle_cards(bus);
	} else {
		mmc_host_set_bus_mode(bus->host, MMC_BUSMODE_OPENDRAIN);
		mmc_bus_set_clock(bus, mmc_host_get_f_min(bus->host));
	}

	if (mmc_bus_get_ocr(bus) == 0) {
		mmc_power_off(bus);
		return (mmc_release_host(bus));
	}
	if (mmc_bus_get_mode(bus) == MMC_TYPE_SD) {
		if (mmc_send_if_cond(bus->host, SD_IF_COND_VHS_27_36) == MMC_ERR_NONE)
			hcs = SD_OCR_HCS;
		else
			hcs = 0;
		mmc_send_app_op_cond(bus->host, hcs | mmc_bus_get_ocr(bus), NULL);
	} else
		mmc_send_op_cond(bus->host, mmc_bus_get_ocr(bus), NULL);
	mmc_discover_cards(bus);

	/* the cards that do not answer forgotten */
	for (i = 0; i < bus->ncards; i++) {
		if (mmc_select_card(bus, bus->cards[i]->rca) != MMC_ERR_NONE) {
			free(bus->cards[i], sizeof(struct mmc_card));
			n = bus->ncards;
			bus->ncards = n - 1;
			bus->cards[i] = bus->cards[n - 1];
			bus->cards[n - 1] = NULL;
			i--;
		}
	}
	mmc_select_card(bus, 0);
	mmc_host_set_bus_mode(bus->host, MMC_BUSMODE_PUSHPULL);
	if (bus->ncards == 0)
		return (mmc_release_host(bus));

	hs_max_dtr = max_dtr = mmc_host_get_f_max(bus->host);
	timing = (mmc_host_get_caps(bus->host) & MMC_CAP_HS) != 0;
	for (i = 0; i < bus->ncards; i++) {
		card = bus->cards[i];
		if (hs_max_dtr >= card->hs_max_dtr)
			hs_max_dtr = card->hs_max_dtr;
		if (max_dtr >= card->max_dtr)
			max_dtr = card->max_dtr;
		if (timing >= card->highspeed)
			timing = card->highspeed;
	}
	for (i = 0; i < bus->ncards; i++) {
		card = bus->cards[i];
		if (!card->highspeed)
			continue;
		mmc_select_card(bus, card->rca);
		if (timing == MMC_TIMING_LEGACY || timing == MMC_TIMING_HS) {
			if (mmc_bus_get_mode(bus) == MMC_TYPE_SD)
				mmc_sd_switch(bus->host, SD_SWITCH_SET,
				    SD_SWITCH_GRP_ACCESS, timing, status);
			else
				mmc_switch(bus->host, EXT_CSD_CMD_SET_NORMAL, EXT_CSD_HS_TIMING,
				    timing);
		}
	}
	mmc_select_card(bus, 0);
	if (timing != MMC_TIMING_HS)
		hs_max_dtr = max_dtr;
	mmc_bus_set_timing(bus, timing);
	bus->clock = hs_max_dtr;
	mmc_bus_set_clock(bus, hs_max_dtr);
	return (mmc_release_host(bus));
}

/* the most blocks the card's controller moves in one request: 65536 at most */
u_int
mmc_card_get_max_blk_count(struct mmc_card *card)
{
	u_int count;

	count = mmc_host_get_max_blk_count(card->bus->host);
	if (count >= 0x10000)
		return (0x10000);
	return (count);
}
