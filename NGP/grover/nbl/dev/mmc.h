/*
 * mmc.h - the MMC and SD cards (mmc.c) on the host controllers' buses (mmcif.c)
 *
 * Sony's port of Linux 2.6's drivers/mmc/mmc.c: the commands, the cards' registers and
 * their fields keep Linux's names (include/linux/mmc/{protocol,card,host,mmc}.h), with
 * Sony's values where they differ. A controller (struct mmc_host) has one bus, a bus at
 * most one card; mmc.c reaches the controller only through mmcif.c's functions, mmcif.c
 * through the controller's methods (sdi.c's).
 */
#ifndef _NBL_MMC_H_
#define _NBL_MMC_H_

#define	MMC_MAX_CARDS		1	/* on a bus */
#define	MMC_MAX_SLOTS		1	/* buses on a controller */

/* the commands */
#define	MMC_GO_IDLE_STATE	0
#define	MMC_SEND_OP_COND	1
#define	MMC_ALL_SEND_CID	2
#define	MMC_SET_RELATIVE_ADDR	3
#define	MMC_SWITCH		6
#define	MMC_SELECT_CARD		7
#define	MMC_SEND_EXT_CSD	8
#define	MMC_SEND_CSD		9
#define	MMC_SET_BLOCKLEN	16
#define	MMC_READ_SINGLE_BLOCK	17
#define	MMC_READ_MULTIPLE_BLOCK	18
#define	MMC_WRITE_BLOCK		24
#define	MMC_WRITE_MULTIPLE_BLOCK 25
#define	MMC_APP_CMD		55

#define	SD_SEND_RELATIVE_ADDR	3
#define	SD_SWITCH		6
#define	SD_SEND_IF_COND		8

/* after MMC_APP_CMD */
#define	SD_APP_SET_BUS_WIDTH	6
#define	SD_APP_SD_STATUS	13
#define	SD_APP_OP_COND		41
#define	SD_APP_SEND_SCR		51

/* a command's flags: its response and its type */
#define	MMC_RSP_PRESENT		0x00000001
#define	MMC_RSP_136		0x00000002	/* 136 bits */
#define	MMC_RSP_CRC		0x00000004
#define	MMC_RSP_BUSY		0x00000008	/* the card may signal busy */
#define	MMC_RSP_OPCODE		0x00000010	/* the response holds the opcode */
#define	MMC_CMD_AC		0x00000000
#define	MMC_CMD_ADTC		0x00000020
#define	MMC_CMD_BC		0x00000040
#define	MMC_CMD_BCR		0x00000060
#define	MMC_CMD_APP		0x00100000	/* sent after MMC_APP_CMD (Sony's) */

#define	MMC_RSP_NONE		0
#define	MMC_RSP_R1		(MMC_RSP_PRESENT | MMC_RSP_CRC | MMC_RSP_OPCODE)
#define	MMC_RSP_R1B		(MMC_RSP_PRESENT | MMC_RSP_CRC | MMC_RSP_OPCODE | MMC_RSP_BUSY)
#define	MMC_RSP_R2		(MMC_RSP_PRESENT | MMC_RSP_136 | MMC_RSP_CRC)
#define	MMC_RSP_R3		(MMC_RSP_PRESENT)
#define	MMC_RSP_R6		(MMC_RSP_PRESENT | MMC_RSP_CRC)	/* without the opcode */
#define	MMC_RSP_R7		(MMC_RSP_PRESENT | MMC_RSP_CRC)

#define	mmc_resp_type(cmd)	((cmd)->flags & \
	(MMC_RSP_PRESENT | MMC_RSP_136 | MMC_RSP_CRC | MMC_RSP_BUSY | MMC_RSP_OPCODE))

/* a command's error */
#define	MMC_ERR_NONE		0
#define	MMC_ERR_TIMEOUT		1
#define	MMC_ERR_BADCRC		2
#define	MMC_ERR_FIFO		3
#define	MMC_ERR_FAILED		4
#define	MMC_ERR_INVALID		5

#define	CMD_RETRIES		3

/* the card status (an R1 response) */
#define	R1_APP_CMD		(1 << 5)

/* the operating conditions register */
#define	MMC_CARD_BUSY		0x80000000	/* the card has powered up */
#define	SD_OCR_HCS		0x40000000	/* the host supports high capacity cards */
#define	MMC_VDD_30_31		0x00040000	/* 3.0 to 3.1 V */
#define	MMC_OCR_VDD_MASK	0x3fffffff

#define	SD_IF_COND_VHS_27_36	1	/* SD_SEND_IF_COND's voltage: 2.7 to 3.6 V */
#define	SD_IF_COND_PATTERN	0xaa

/* the card command classes, CSD's cmdclass */
#define	CCC_SWITCH		(1 << 10)

/* MMC_SWITCH's argument, and the EXT_CSD's fields */
#define	MMC_SWITCH_MODE_WRITE_BYTE 0x03
#define	EXT_CSD_CMD_SET_NORMAL	(1 << 0)

#define	EXT_CSD_ERASE_GROUP_DEF	175
#define	EXT_CSD_BUS_WIDTH	183
#define	EXT_CSD_HS_TIMING	185
#define	EXT_CSD_CARD_TYPE	196
#define	EXT_CSD_SEC_CNT		212	/* 4 bytes, little endian */
#define	EXT_CSD_HC_ERASE_GRP_SIZE 224

#define	EXT_CSD_CARD_TYPE_26	(1 << 0)	/* 26 MHz */
#define	EXT_CSD_CARD_TYPE_52	(1 << 1)	/* 52 MHz */

#define	EXT_CSD_BUS_WIDTH_1	0
#define	EXT_CSD_BUS_WIDTH_4	1
#define	EXT_CSD_BUS_WIDTH_8	2

#define	MMC_EXT_CSD_LEN		512
#define	MMC_HS_SECTORS		0x400000	/* more sectors: addressed by sector (2 GB) */

/* SD_SWITCH */
#define	SD_SWITCH_CHECK		0
#define	SD_SWITCH_SET		1
#define	SD_SWITCH_GRP_ACCESS	0
#define	SD_SWITCH_ACCESS_DEF	0
#define	SD_SWITCH_ACCESS_HS	1
#define	SD_SWITCH_ALL_DEF	0xf	/* a group's "no change" */
#define	SD_SWITCH_STATUS_LEN	64

#define	SD_BUS_WIDTH_1		0
#define	SD_BUS_WIDTH_4		2

#define	SD_SCR_BUS_WIDTH_4	(1 << 2)	/* the SCR's bus_widths */
#define	SD_STATUS_LEN		64

/* the bus speeds */
#define	MMC_HS_MAX_DTR_26	26000000
#define	MMC_HS_MAX_DTR_52	52000000
#define	SD_HS_MAX_DTR		50000000
#define	MMC_INIT_CLOCK		400000	/* identification */

/* a bus's settings: Linux's ios values */
#define	MMC_BUSMODE_OPENDRAIN	1
#define	MMC_BUSMODE_PUSHPULL	2

#define	MMC_CS_DONTCARE		0
#define	MMC_CS_HIGH		1

#define	MMC_POWER_OFF		0
#define	MMC_POWER_UP		1
#define	MMC_POWER_ON		2

#define	MMC_BUS_WIDTH_1		0
#define	MMC_BUS_WIDTH_4		2
#define	MMC_BUS_WIDTH_8		3

#define	MMC_TIMING_LEGACY	0
#define	MMC_TIMING_HS		1

/* a bus's card types to look for */
#define	MMC_BUS_SD		(1 << 0)
#define	MMC_BUS_MMC		(1 << 1)

/* a controller's capabilities */
#define	MMC_CAP_4_BIT_DATA	(1 << 0)
#define	MMC_CAP_HS		(1 << 2)

struct mmc_bus;
struct mmc_card;
struct mmc_request;

/* a command, and the data it moves */
struct mmc_data {
	u_int	len;			/* bytes */
	void	*buf;
	u_int	flags;			/* MMC_DATA_* */
};

#define	MMC_DATA_WRITE		(1 << 0)
#define	MMC_DATA_READ		(1 << 1)
#define	MMC_DATA_MULTI		(1 << 3)

struct mmc_command {
	u_int32_t opcode;
	u_int32_t arg;
	u_int32_t resp[4];
	u_int	flags;			/* MMC_RSP_*, MMC_CMD_* */
	u_int	retries;
	u_int	error;			/* MMC_ERR_* */
	struct mmc_data *data;
	struct mmc_request *mrq;
};

struct mmc_request {
	struct mmc_command *cmd;
	struct mmc_data *data;
};

/* a controller, and its methods */
struct mmc_host;

struct mmc_host_ops {
	int	(*reset) __P((struct mmc_host *));
	int	(*set_slot) __P((struct mmc_bus *));
	int	(*get_cd) __P((struct mmc_bus *));		/* a card is in */
	int	(*get_ro) __P((struct mmc_bus *));		/* it is write protected */
	int	(*set_power) __P((struct mmc_bus *, int));	/* MMC_POWER_* */
	int	(*set_vdd) __P((struct mmc_bus *, int));	/* an OCR bit */
	int	(*set_bus_clock) __P((struct mmc_host *, int));		/* Hz */
	int	(*set_bus_width) __P((struct mmc_host *, int));	/* MMC_BUS_WIDTH_* */
	int	(*set_bus_mode) __P((struct mmc_host *, int));	/* MMC_BUSMODE_* */
	int	(*set_timing) __P((struct mmc_host *, int));	/* MMC_TIMING_* */
	int	(*lock) __P((struct mmc_bus *, int));		/* 1 to take it, 0 to give it */
	int	(*request) __P((struct mmc_host *, struct mmc_request *));
};

struct mmc_host {
	u_int32_t regs;			/* the controller's registers */
	const struct mmc_host_ops *ops;
	u_int	f_min;			/* its clocks, Hz */
	u_int	f_max;
	u_int32_t ocr_avail;		/* the voltages it supplies */
	u_int32_t ocr;			/* the voltages the card took */
	u_int	caps;			/* MMC_CAP_* */
	u_int	max_blk_count;		/* in one request */
	u_int	max_blk_size;
	int	nslots;
	struct mmc_bus *cur_bus;	/* the bus last set up on it */
};

/* a controller's bus (Linux's host with its ios) */
struct mmc_bus {
	struct mmc_host *host;
	u_int	rca;			/* the card selected, 0 for none */
	u_int	clock;			/* Hz */
	int	clock_error;		/* the controller's answer to it */
	u_int	vdd;
	u_int32_t reserved[3];
	u_int	power_mode;		/* MMC_POWER_* */
	u_int	timing;			/* MMC_TIMING_* */
	int	mode;			/* the cards' MMC_TYPE_*, 0 for none */
	int	ncards;
	struct mmc_card *cards[MMC_MAX_CARDS];
	int	refcount;		/* its opens */
	u_int	types;			/* MMC_BUS_*: the cards to look for */
};

/* a controller and its slots' buses */
struct mmc_controller {
	struct mmc_host	host;
	struct mmc_bus	bus[MMC_MAX_SLOTS];
};

/* a unit of a device ("mmc", "emmc"): its controller, slot and card */
struct mmc_unit {
	int	controller;		/* in mmc_controllers */
	int	slot;
	u_int	rca;
};

/* the board's (target.c) */
extern struct mmc_controller *mmc_controllers;
extern const int mmc_ncontrollers;
extern const struct mmc_unit mmc_units[];	/* "mmc" */
extern const int mmc_nunits;
extern const struct mmc_unit emmc_units[];	/* "emmc" */
extern const int emmc_nunits;

/* a card's registers, decoded */
struct mmc_cid {
	u_int32_t manfid;
	char	prod_name[8];
	u_int32_t serial;
	u_int16_t oemid;
	u_int16_t year;
	u_int8_t month;
	u_int8_t prv;			/* the product revision */
};

struct mmc_csd {
	u_int8_t structure;
	u_int8_t mmca_vsn;		/* the MMC's spec version (4: EXT_CSD) */
	u_int16_t cmdclass;		/* CCC_* */
	u_int16_t tacc_ns;		/* TAAC, in tenths of ns */
	u_int32_t tacc_clks;
	u_int32_t r2w_factor;
	u_int32_t max_dtr;		/* Hz */
	u_int32_t read_bl_len;		/* bytes */
	u_int32_t write_bl_len;
	u_int32_t vdd_r_curr_min;	/* uA */
	u_int32_t vdd_r_curr_max;
	u_int32_t vdd_w_curr_min;
	u_int32_t vdd_w_curr_max;
	u_int32_t wp_grp_size;
	u_int32_t erase_size;		/* write blocks */
	u_int64_t capacity;		/* bytes */
	u_int	read_partial:1,
		read_misalign:1,
		write_partial:1,
		write_misalign:1,
		dsr_imp:1,
		erase_blk_en:1,
		wp_grp_enable:1;
};

struct sd_scr {
	u_int8_t sda_vsn;
	u_int8_t bus_widths;		/* SD_SCR_BUS_WIDTH_* */
};

struct sd_ssr {
	u_int8_t bus_width;
	u_int8_t secured_mode;
	u_int16_t card_type;
	u_int16_t protected_area;
	u_int8_t speed_class;
	u_int8_t performance_move;
	u_int8_t au_size;
	u_int16_t erase_size;
	u_int8_t erase_timeout;
	u_int8_t erase_offset;
};

struct mmc_card {
	u_int32_t raw_cid[4];		/* the registers, most significant word first */
	u_int32_t raw_csd[4];
	u_int32_t raw_scr[2];
	u_int8_t ext_csd[MMC_EXT_CSD_LEN];
	u_int32_t raw_ssr[SD_STATUS_LEN / 4];
	u_int16_t rca;
	int	type;			/* MMC_TYPE_* */
	struct mmc_cid cid;
	struct mmc_csd csd;
	struct sd_scr scr;
	struct sd_ssr ssr;
	u_int8_t readonly;
	u_int8_t bus_width;		/* MMC_BUS_WIDTH_* */
	u_int8_t highspeed;
	u_int8_t blockaddr;		/* addressed by sector */
	u_int32_t capacity;		/* sectors */
	u_int32_t max_dtr;		/* Hz */
	u_int32_t hs_max_dtr;
	u_int32_t erase_sectors;
	u_int32_t reserved;
	struct mmc_bus *bus;
};

/* mmc.c's */
struct mmc_bus *mmc_card_get_bus __P((struct mmc_card *));
struct mmc_host *mmc_card_get_host __P((struct mmc_card *));
int	mmc_card_blockaddr __P((struct mmc_card *));
u_int32_t mmc_card_get_capacity __P((struct mmc_card *));
u_int	mmc_card_get_rca __P((struct mmc_card *));
int	mmc_card_get_type __P((struct mmc_card *));
int	mmc_get_ext_csd __P((struct mmc_card *, u_int8_t *));
int	mmc_get_csd __P((struct mmc_card *, u_int32_t *));
int	mmc_get_cid __P((struct mmc_card *, u_int32_t *));
u_int	mmc_card_get_max_blk_size __P((struct mmc_card *));
u_int	mmc_card_get_max_blk_count __P((struct mmc_card *));
int	mmc_wait_for_cmd __P((struct mmc_host *, struct mmc_command *, int));
int	mmc_set_blocklen __P((struct mmc_host *, u_int));
int	mmc_power_off __P((struct mmc_bus *));
int	__mmc_claim_host __P((struct mmc_bus *, struct mmc_card *));
int	mmc_release_host __P((struct mmc_bus *));
int	mmc_rescan __P((struct mmc_bus *));

/* mmcif.c's */
u_int32_t mmc_host_get_ocr_avail __P((struct mmc_host *));
u_int	mmc_host_get_f_min __P((struct mmc_host *));
u_int	mmc_host_get_f_max __P((struct mmc_host *));
int	mmc_bus_set_slot __P((struct mmc_bus *));
int	mmc_bus_lock __P((struct mmc_bus *));
int	mmc_bus_unlock __P((struct mmc_bus *));
int	mmc_host_set_bus_width __P((struct mmc_host *, int));
int	mmc_bus_set_chip_select __P((struct mmc_bus *, int));
int	mmc_host_set_bus_mode __P((struct mmc_host *, int));
u_int	mmc_host_get_max_blk_count __P((struct mmc_host *));
u_int	mmc_host_get_max_blk_size __P((struct mmc_host *));
int	mmc_bus_set_vdd __P((struct mmc_bus *, int));
int	mmc_bus_set_power_mode __P((struct mmc_bus *, int));
u_int	mmc_bus_get_power_mode __P((struct mmc_bus *));
int	mmc_bus_set_clock __P((struct mmc_bus *, u_int));
int	mmc_bus_get_clock_error __P((struct mmc_bus *));
int	mmc_bus_set_timing __P((struct mmc_bus *, int));
u_int	mmc_bus_get_timing __P((struct mmc_bus *));
int	mmc_bus_get_mode __P((struct mmc_bus *));
int	mmc_bus_set_mode __P((struct mmc_bus *, int));
u_int	mmc_host_get_caps __P((struct mmc_host *));
int	mmc_bus_set_ocr __P((struct mmc_bus *, u_int32_t));
int	mmc_bus_get_ro __P((struct mmc_bus *));
int	mmc_host_request __P((struct mmc_host *, struct mmc_request *));
u_int32_t mmc_bus_get_ocr __P((struct mmc_bus *));
int	mmc_bus_get_ncards __P((struct mmc_bus *));
int	mmc_rw __P((struct mmc_card *, int, void *, u_int32_t, u_int, u_int *));
struct mmc_card *mmc_get_handle __P((struct mmc_bus *, u_int));
int	mmc_bus_close __P((struct mmc_bus *));
int	mmc_bus_open __P((struct mmc_bus *, int *));

#endif /* !_NBL_MMC_H_ */
