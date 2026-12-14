/*
 * if_lan9118reg.h - the SMSC LAN9118's registers
 *
 * The chip sits at address 0 (the EMMA Mobile's CS0), its registers 32 bits wide. The
 * names are SMSC's, as the smsc911x driver in Sony's Linux tree gives them; the MAC's
 * own registers are reached through MAC_CSR_CMD and MAC_CSR_DATA, the PHY's (at PHY
 * address 1) through the MAC's MII_ACC and MII_DATA.
 */
#ifndef _NBL_IF_LAN9118REG_H_
#define _NBL_IF_LAN9118REG_H_

#define	LAN9118_BASE		0
#define	LAN9118_REG(off)	(*(volatile u_int32_t *)(LAN9118_BASE + (off)))

/*
 * a read of BYTE_TEST, for the chip's time between a write and the next access
 * (SMSC's "read-after-write restriction")
 */
#define	LAN9118_SYNC()		((void)LAN9118_REG(BYTE_TEST))

#define	LAN9118_CHIP_ID		0x0118	/* ID_REV's chip ID */
#define	LAN9118_PHY_ADDR	1	/* the internal PHY's */

/* the registers, by their offsets */
#define	RX_DATA_FIFO		0x00
#define	TX_DATA_FIFO		0x20
#define	RX_STATUS_FIFO		0x40
#define	TX_STATUS_FIFO		0x48
#define	ID_REV			0x50
#define	INT_STS			0x58
#define	INT_EN			0x5c
#define	BYTE_TEST		0x64
#define	RX_CFG			0x6c
#define	TX_CFG			0x70
#define	HW_CFG			0x74
#define	RX_DP_CTRL		0x78
#define	RX_FIFO_INF		0x7c
#define	TX_FIFO_INF		0x80
#define	PMT_CTRL		0x84
#define	GPIO_CFG		0x88
#define	MAC_CSR_CMD		0xa4
#define	MAC_CSR_DATA		0xa8
#define	AFC_CFG			0xac
#define	E2P_CMD			0xb0
#define	E2P_DATA		0xb4

/* TX_DATA_FIFO's command words */
#define	TX_CMD_A_ON_COMP_		0x80000000
#define	TX_CMD_A_DATA_OFFSET_SHIFT	16
#define	TX_CMD_A_FIRST_SEG_		0x00002000
#define	TX_CMD_A_LAST_SEG_		0x00001000
#define	TX_CMD_B_PKT_TAG_SHIFT		16

/* RX_STATUS_FIFO */
#define	RX_STS_PKT_LEN_		0x3fff0000
#define	RX_STS_PKT_LEN_SHIFT	16
#define	RX_STS_ES_		0x00008000
#define	RX_STS_LEN_ERR_		0x00001000
#define	RX_STS_RUNT_ERR_	0x00000800
#define	RX_STS_TOO_LONG_	0x00000080
#define	RX_STS_COLL_		0x00000040
#define	RX_STS_WDOG_TMT_	0x00000010
#define	RX_STS_MII_ERR_		0x00000008
#define	RX_STS_DRIBBLING_	0x00000004
#define	RX_STS_CRC_ERR_		0x00000002

/*
 * TX_STATUS_FIFO: the tag in the high half; NBL tests "excessive deferral" at bit 16
 * (the chip's is bit 2) and reports an underrun with every error
 */
#define	TX_STS_PKT_TAG_SHIFT	16
#define	TX_STS_ES_		0x00008000
#define	TX_STS_LOC_		0x00000800
#define	TX_STS_NO_CARR_		0x00000400
#define	TX_STS_LATE_COLL_	0x00000200
#define	TX_STS_EXCESS_COLL_	0x00000100
#define	TX_STS_COLL_CNT_	0x00000078
#define	TX_STS_COLL_CNT_SHIFT	3
#define	TX_STS_EXCESS_DEFERRAL	0x00010000

/* INT_STS, INT_EN */
#define	INT_STS_TX_IOC_		0x00200000
#define	INT_STS_TXSO_		0x00010000
#define	INT_STS_RWT_		0x00008000
#define	INT_STS_RXE_		0x00004000
#define	INT_STS_TXE_		0x00002000
#define	INT_STS_TDFU_		0x00000800
#define	INT_STS_TDFO_		0x00000400
#define	INT_STS_TSFF_		0x00000100
#define	INT_STS_RXDF_		0x00000040
#define	INT_STS_RSFF_		0x00000010
#define	INT_STS_CLEAR_ALL_	0xffffffff

#define	INT_EN_TIOC_INT_EN_	0x00200000
#define	INT_EN_TXSO_EN_		0x00010000
#define	INT_EN_RWT_EN_		0x00008000
#define	INT_EN_RXE_EN_		0x00004000
#define	INT_EN_TXE_EN_		0x00002000
#define	INT_EN_TDFU_EN_		0x00000800
#define	INT_EN_TDFO_EN_		0x00000400
#define	INT_EN_TSFF_EN_		0x00000100
#define	INT_EN_RXDF_EN_		0x00000040
#define	INT_EN_RSFF_EN_		0x00000010

#define	RX_CFG_RX_DUMP_		0x00008000

#define	TX_CFG_TXS_DUMP_	0x00008000
#define	TX_CFG_TXD_DUMP_	0x00004000
#define	TX_CFG_TX_ON_		0x00000002
#define	TX_CFG_STOP_TX_		0x00000001

#define	HW_CFG_SRST_		0x00000001
#define	HW_CFG_SRST_TO_		0x00000002

#define	RX_DP_CTRL_RX_FFWD_	0x80000000

#define	RX_FIFO_INF_RXSUSED_	0x00ff0000
#define	TX_FIFO_INF_TSUSED_	0x00ff0000

#define	PMT_CTRL_READY_		0x00000001

/* GPIO_CFG: LED1..3 and the EEPROM's pins on */
#define	GPIO_CFG_LED_EEPROM_	0x70070000

/* AFC_CFG: flow control's high and low levels and back-pressure duration */
#define	AFC_CFG_DEFAULT_	0x006e3740

#define	MAC_CSR_CMD_CSR_BUSY_	0x80000000
#define	MAC_CSR_CMD_R_NOT_W_	0x40000000

#define	E2P_CMD_EPC_BUSY_		0x80000000
#define	E2P_CMD_EPC_CMD_EWDS_		0x10000000
#define	E2P_CMD_EPC_CMD_EWEN_		0x20000000
#define	E2P_CMD_EPC_CMD_WRITE_		0x30000000
#define	E2P_CMD_EPC_CMD_ERASE_		0x50000000
#define	E2P_CMD_EPC_CMD_RELOAD_		0x70000000
#define	E2P_CMD_EPC_TIMEOUT_		0x00000200

/* the EEPROM: a signature at 0, then the ethernet address */
#define	LAN9118_EEPROM_SIGNATURE	0xa5

/* the MAC's registers */
#define	MAC_CR			0x01
#define	ADDRH			0x02
#define	ADDRL			0x03
#define	MII_ACC			0x06
#define	MII_DATA		0x07

#define	MAC_CR_FDPX_		0x00100000
#define	MAC_CR_MCPAS_		0x00080000
#define	MAC_CR_PRMS_		0x00040000
#define	MAC_CR_TXEN_		0x00000008
#define	MAC_CR_RXEN_		0x00000004

#define	MII_ACC_PHY_ADDR_SHIFT	11
#define	MII_ACC_MIIRINDA_SHIFT	6
#define	MII_ACC_MII_WRITE_	0x00000002
#define	MII_ACC_MII_BUSY_	0x00000001

/* the pause abilities' field of MII_ANAR (NetBSD's later mii.h names it) */
#define	ANAR_PAUSE_TOWARDS	0x0c00

#endif /* !_NBL_IF_LAN9118REG_H_ */
