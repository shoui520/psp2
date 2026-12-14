/*
 * if_lan9118.c - the SMSC LAN9118 ethernet controller, as a libsa network interface
 *
 * Polled: a frame is sent through the TX data FIFO and waited for (its completion
 * interrupt status and TX status), a frame is taken from the RX FIFOs when its status
 * arrives. The MAC is reset once and its address read from the EEPROM, which the
 * platform can also rewrite and check; the PHY is reset once and auto-negotiates, and
 * the MAC follows its duplex.
 */
#include <sys/param.h>
#include <lib/libkern/libkern.h>
#include <netinet/in.h>
#include <netinet/in_systm.h>
#include <dev/mii/mii.h>

#include "stand.h"
#include "net.h"
#include "netif.h"
#include "nbl_mach.h"
#include "if_lan9118reg.h"
#include "if_lan9118.h"

#define	LAN9118_MAC_TRIES	40	/* polls of MAC_CSR_CMD */
#define	LAN9118_PHY_TRIES	100	/* polls of MII_ACC */
#define	LAN9118_EEPROM_TRIES	100000	/* polls of E2P_CMD, 1 us apart */
#define	LAN9118_MAC_RESET_TRIES	100	/* polls of the reset, 1 ms apart */
#define	LAN9118_PHY_RESET_TRIES	100	/* polls of BMCR, 50 ms apart */
#define	LAN9118_AN_TRIES	10000	/* polls of BMSR, 1 ms apart */
#define	LAN9118_TX_TRIES	1000000	/* polls of the TX completion, 1 us apart */
#define	LAN9118_RX_FFWD_TRIES	1000000	/* polls of RX_DP_CTRL, 1 us apart */

#define	ETHER_CRC_LEN		4	/* the FCS at a received frame's end */

/* what lan9118_intr_check_status() reports, and what lan9118_init() enables */
#define	LAN9118_INT_ERRORS	(INT_STS_TXSO_ | INT_STS_RWT_ | INT_STS_RXE_ | INT_STS_TXE_ | \
	INT_STS_TDFU_ | INT_STS_TDFO_ | INT_STS_TSFF_ | INT_STS_RXDF_ | INT_STS_RSFF_)

struct lan9118_softc {
	u_int16_t	sc_txtag;	/* the next frame's tag */
	u_int8_t	sc_enaddr[6];	/* the ethernet address */
	int		sc_unit;	/* the hint's number */
};

static struct netif_stats lan9118_stats;
static int lan9118_mac_reset_done;
static int lan9118_phy_reset_done;
static struct lan9118_softc lan9118_softc;

/* MAC register `reg' into *val: 0, or -1 */
static int
lan9118_mac_read(struct netif *nif, int reg, u_int32_t *val)
{
	int i;

	if (LAN9118_REG(MAC_CSR_CMD) & MAC_CSR_CMD_CSR_BUSY_) {
#line 93
		NBL_ERR("MAC CSR busy\n");
		return (-1);
	}
	LAN9118_REG(MAC_CSR_CMD) = reg | MAC_CSR_CMD_CSR_BUSY_ | MAC_CSR_CMD_R_NOT_W_;
	LAN9118_SYNC();
	for (i = 0; i < LAN9118_MAC_TRIES; i++) {
		if ((LAN9118_REG(MAC_CSR_CMD) & MAC_CSR_CMD_CSR_BUSY_) == 0) {
			*val = LAN9118_REG(MAC_CSR_DATA);
			return (0);
		}
		LAN9118_SYNC();
	}
#line 109
	NBL_ERR("MAC CSR timeout\n");
	return (-1);
}

/* MAC register `reg' := val: 0, or -1 */
static int
lan9118_mac_write(struct netif *nif, int reg, u_int32_t val)
{
	int i;

	if (LAN9118_REG(MAC_CSR_CMD) & MAC_CSR_CMD_CSR_BUSY_) {
#line 122
		NBL_ERR("MAC CSR busy\n");
		return (-1);
	}
	LAN9118_REG(MAC_CSR_DATA) = val;
	LAN9118_REG(MAC_CSR_CMD) = reg | MAC_CSR_CMD_CSR_BUSY_;
	LAN9118_SYNC();
	for (i = 0; i < LAN9118_MAC_TRIES; i++) {
		if ((LAN9118_REG(MAC_CSR_CMD) & MAC_CSR_CMD_CSR_BUSY_) == 0)
			return (0);
		LAN9118_SYNC();
	}
#line 138
	NBL_ERR("MAC CSR timeout\n");
	return (-1);
}

/* PHY register `reg' into *val: 0, or -1 */
static int
lan9118_phy_read(struct netif *nif, int reg, u_short *val)
{
	u_int32_t acc, data;
	int i;

	if (lan9118_mac_read(nif, MII_ACC, &acc) < 0)
		return (-1);
	if (acc & MII_ACC_MII_BUSY_) {
#line 153
		NBL_ERR("PHY busy\n");
		return (-1);
	}
	if (lan9118_mac_write(nif, MII_ACC, (LAN9118_PHY_ADDR << MII_ACC_PHY_ADDR_SHIFT) |
	    (reg << MII_ACC_MIIRINDA_SHIFT) | MII_ACC_MII_BUSY_) < 0)
		return (-1);
	for (i = 0; ; ) {
		i++;
		if (lan9118_mac_read(nif, MII_ACC, &acc) < 0)
			return (-1);
		if ((acc & MII_ACC_MII_BUSY_) == 0 &&
		    lan9118_mac_read(nif, MII_DATA, &data) >= 0) {
			*val = data;
			return (0);
		}
		if (i == LAN9118_PHY_TRIES) {
#line 175
			NBL_ERR("PHY timeout\n");
			return (-1);
		}
	}
}

/* PHY register `reg' := val: 0, or -1 */
static int
lan9118_phy_write(struct netif *nif, int reg, u_short val)
{
	u_int32_t acc;
	int i;

	if (lan9118_mac_read(nif, MII_ACC, &acc) < 0)
		return (-1);
	if (acc & MII_ACC_MII_BUSY_) {
#line 189
		NBL_ERR("PHY busy\n");
		return (-1);
	}
	if (lan9118_mac_write(nif, MII_DATA, val) < 0)
		return (-1);
	if (lan9118_mac_write(nif, MII_ACC, (LAN9118_PHY_ADDR << MII_ACC_PHY_ADDR_SHIFT) |
	    (reg << MII_ACC_MIIRINDA_SHIFT) | MII_ACC_MII_WRITE_ | MII_ACC_MII_BUSY_) < 0)
		return (-1);
	for (i = 0; ; ) {
		i++;
		if (lan9118_mac_read(nif, MII_ACC, &acc) < 0)
			return (-1);
		if ((acc & MII_ACC_MII_BUSY_) == 0)
			return (0);
		if (i == LAN9118_PHY_TRIES) {
#line 212
			NBL_ERR("PHY timeout\n");
			return (-1);
		}
	}
}

/* the chip reset, once: the FIFOs, flow control, the LEDs and the EEPROM's pins set up */
static int
lan9118_do_mac_reset(struct netif *nif)
{
	u_int32_t hw_cfg, pmt_ctrl;
	int i;

	if (lan9118_mac_reset_done)
		return (0);
	LAN9118_REG(HW_CFG) = HW_CFG_SRST_;
	LAN9118_SYNC();
	for (i = LAN9118_MAC_RESET_TRIES; ; ) {
		hw_cfg = LAN9118_REG(HW_CFG);
		pmt_ctrl = LAN9118_REG(PMT_CTRL);
		if ((hw_cfg & HW_CFG_SRST_) == 0 && (pmt_ctrl & PMT_CTRL_READY_) != 0)
			break;
		if ((hw_cfg & HW_CFG_SRST_TO_) != 0 || --i == 0) {
			printf("%s():MAC reset failure\n", __func__);
			break;
		}
		udelay(1000);
	}
	LAN9118_REG(AFC_CFG) = AFC_CFG_DEFAULT_;
	LAN9118_SYNC();
	LAN9118_REG(GPIO_CFG) = GPIO_CFG_LED_EEPROM_;
	LAN9118_SYNC();
	lan9118_mac_reset_done = 1;
	return (0);
}

/*
 * the PHY reset, once: everything advertised, auto-negotiation restarted and waited
 * for, the result in BMCR and the MAC's duplex
 */
static void
lan9118_do_phy_reset(struct netif *nif)
{
	u_short bmcr, bmsr, id1, id2, anar, anlpar, media;
	u_int32_t mac_cr;
	int i;

	if (lan9118_phy_reset_done)
		return;
	lan9118_phy_read(nif, MII_PHYIDR1, &id1);
	lan9118_phy_read(nif, MII_PHYIDR2, &id2);
	lan9118_phy_write(nif, MII_BMCR, BMCR_RESET);
	udelay(50000);
	for (i = LAN9118_PHY_RESET_TRIES; ; ) {
		lan9118_phy_read(nif, MII_BMCR, &bmcr);
		if ((bmcr & BMCR_RESET) == 0)
			break;
		if (--i == 0) {
			printf("%s():PHY reset failure\n", __func__);
			return;
		}
		udelay(50000);
	}
	lan9118_phy_read(nif, MII_BMSR, &bmsr);
	lan9118_phy_read(nif, MII_ANAR, &anar);
	anar |= ANAR_PAUSE_TOWARDS | ANAR_TX_FD | ANAR_TX | ANAR_10_FD | ANAR_10;
	lan9118_phy_write(nif, MII_ANAR, anar);
	lan9118_phy_read(nif, MII_BMCR, &bmcr);
	bmcr |= BMCR_AUTOEN | BMCR_STARTNEG;
	lan9118_phy_write(nif, MII_BMCR, bmcr);
	for (i = LAN9118_AN_TRIES; ; ) {
		lan9118_phy_read(nif, MII_BMSR, &bmsr);
		if (bmsr & BMSR_ACOMP)
			break;
		if (--i == 0) {
			printf("%s():PHY auto-negotiation failure\n", __func__);
			return;
		}
		udelay(1000);
	}
	lan9118_phy_read(nif, MII_ANLPAR, &anlpar);
	media = anar & anlpar;
	lan9118_phy_read(nif, MII_BMCR, &bmcr);
	lan9118_mac_read(nif, MAC_CR, &mac_cr);
	printf("Auto-negotiation: ");
	if (media & ANAR_TX_FD) {
		printf("100Base-TX FD\n");
		bmcr |= BMCR_S100 | BMCR_FDX;
		mac_cr |= MAC_CR_FDPX_;
	} else if (media & ANAR_TX) {
		printf("100Base-TX\n");
		bmcr |= BMCR_S100;
		bmcr &= ~BMCR_FDX;
		mac_cr &= ~MAC_CR_FDPX_;
	} else if (media & ANAR_10_FD) {
		printf("10Base-T FD\n");
		bmcr &= ~BMCR_S100;
		bmcr |= BMCR_FDX;
		mac_cr |= MAC_CR_FDPX_;
	} else if (media & ANAR_10) {
		printf("10Base-T\n");
		bmcr &= ~(BMCR_S100 | BMCR_FDX);
		mac_cr &= ~MAC_CR_FDPX_;
	} else
		printf("Auto-negotiation failure: link down\n");
	lan9118_phy_write(nif, MII_BMCR, bmcr);
	lan9118_mac_write(nif, MAC_CR, mac_cr);
	lan9118_phy_reset_done = 1;
}

/* the ethernet address from ADDRH and ADDRL into enaddr: 0, or < 0 */
static int
lan9118_do_mac_read_macaddr(struct netif *nif, u_char *enaddr)
{
	u_int32_t addrh, addrl;
	int ret;

	ret = lan9118_mac_read(nif, ADDRH, &addrh);
	if (ret < 0) {
#line 296
		NBL_ERR("Failed to read MAC_ADDRH\n");
		return (ret);
	}
	ret = lan9118_mac_read(nif, ADDRL, &addrl);
	if (ret < 0) {
#line 302
		NBL_ERR("Failed to read MAC_ADDRL\n");
		return (ret);
	}
	enaddr[0] = addrl;
	enaddr[1] = addrl >> 8;
	enaddr[2] = addrl >> 16;
	enaddr[3] = addrl >> 24;
	enaddr[4] = addrh;
	enaddr[5] = addrh >> 8;
	return (0);
}

/* the interrupts cleared, the MAC's multicast frames taken, the transmitter and receiver on */
static void
lan9118_start(struct netif *nif)
{
	u_int32_t mac_cr;

	LAN9118_REG(INT_EN) = 0;
	LAN9118_SYNC();
	LAN9118_REG(INT_STS) = INT_STS_CLEAR_ALL_;
	lan9118_mac_read(nif, MAC_CR, &mac_cr);
	mac_cr |= MAC_CR_MCPAS_;
	mac_cr &= ~MAC_CR_PRMS_;
	lan9118_mac_write(nif, MAC_CR, mac_cr);
	LAN9118_REG(TX_CFG) = TX_CFG_TXS_DUMP_ | TX_CFG_TXD_DUMP_;
	LAN9118_SYNC();
	lan9118_mac_read(nif, MAC_CR, &mac_cr);
	mac_cr |= MAC_CR_TXEN_;
	lan9118_mac_write(nif, MAC_CR, mac_cr);
	LAN9118_REG(RX_CFG) = RX_CFG_RX_DUMP_;
	LAN9118_SYNC();
	lan9118_mac_read(nif, MAC_CR, &mac_cr);
	mac_cr |= MAC_CR_RXEN_;
	lan9118_mac_write(nif, MAC_CR, mac_cr);
	LAN9118_REG(INT_EN) = INT_EN_TIOC_INT_EN_ | LAN9118_INT_ERRORS;
}

static int
lan9118_match(struct netif *nif, void *machdep_hint)
{

	if (target_get_type() == 0 || target_get_type() == 1)
		return ((LAN9118_REG(ID_REV) >> 16) == LAN9118_CHIP_ID);
	return (0);
}

static int
lan9118_probe(struct netif *nif, void *machdep_hint)
{

	return (0);
}

static void
lan9118_init(struct iodesc *desc, void *machdep_hint)
{
	struct lan9118_softc *sc = &lan9118_softc;
	char *hint = machdep_hint;

	sc->sc_txtag = 0x1234;
	lan9118_do_mac_reset(desc->io_netif);
	if (*hint != '\0')
		sc->sc_unit = atoi(hint);
	else
		sc->sc_unit = 0;
	lan9118_do_mac_read_macaddr(desc->io_netif, sc->sc_enaddr);
	memcpy(desc->myea, sc->sc_enaddr, sizeof(desc->myea));
	lan9118_do_phy_reset(desc->io_netif);
	lan9118_start(desc->io_netif);
}

/* the receiver off and every interrupt off and cleared */
static int
lan9118_stop(struct netif *nif)
{
	u_int32_t mac_cr;

	lan9118_mac_read(nif, MAC_CR, &mac_cr);
	mac_cr &= ~MAC_CR_RXEN_;
	lan9118_mac_write(nif, MAC_CR, mac_cr);
	LAN9118_REG(INT_EN) = 0;
	LAN9118_SYNC();
	LAN9118_REG(INT_STS) = INT_STS_CLEAR_ALL_;
	return (0);
}

static void
lan9118_end(struct netif *nif)
{

	lan9118_stop(nif);
}

/* the transmitter stopped and off, then the receiver */
static int
lan9118_shutdown(struct netif *nif)
{
	u_int32_t mac_cr;

	LAN9118_REG(TX_CFG) = TX_CFG_STOP_TX_;
	LAN9118_SYNC();
	lan9118_mac_read(nif, MAC_CR, &mac_cr);
	mac_cr &= ~MAC_CR_TXEN_;
	lan9118_mac_write(nif, MAC_CR, mac_cr);
	lan9118_stop(nif);
	return (0);
}

/* the sent frames' status out of the TX status FIFO: len, or 0 if one failed */
static __inline size_t
lan9118_tx_check_error(size_t len)
{
	struct lan9118_softc *sc = &lan9118_softc;
	u_int32_t status, tag;

	for (;;) {
		if ((LAN9118_REG(TX_FIFO_INF) & TX_FIFO_INF_TSUSED_) == 0)
			break;
		status = LAN9118_REG(TX_STATUS_FIFO);
		tag = status >> TX_STS_PKT_TAG_SHIFT;
		if (sc->sc_txtag != tag) {
#line 578
			NBL_ERR("TX tag mismatch (0x%04x != 0x%04x)\n", sc->sc_txtag, tag);
			len = 0;
		} else if (status & TX_STS_ES_) {
#line 582
			NBL_ERR("TX error(0x%x): ", status);
			if (status & TX_STS_LOC_)
				printf("(Loss of carrier) ");
			if (status & TX_STS_NO_CARR_)
				printf("(No carrier) ");
			if (status & TX_STS_LATE_COLL_)
				printf("(Late collision) ");
			if (status & TX_STS_EXCESS_COLL_)
				printf("(Excessive collisions (%d)) ",
				    (status & TX_STS_COLL_CNT_) >> TX_STS_COLL_CNT_SHIFT);
			if (status & TX_STS_EXCESS_DEFERRAL)
				printf("(Excessive deferral) ");
			printf("(Underrun error) ");
			printf("\n");
			len = 0;
		}
	}
	return (len);
}

/* a received frame's length from its status, or 0 if it is bad */
static __inline u_int
lan9118_rx_check_error(u_int32_t status)
{
	u_int len;

	if (status & RX_STS_ES_) {
#line 615
		NBL_ERR("RX error(0x%x): ", status);
		if (status & RX_STS_RUNT_ERR_)
			printf("(Runt frame) ");
		if (status & RX_STS_TOO_LONG_)
			printf("(Frame too long) ");
		if (status & RX_STS_COLL_)
			printf("(Collision seen) ");
		if (status & RX_STS_CRC_ERR_)
			printf("(CRC error) ");
		printf("\n");
		len = 0;
	} else
		len = (status & RX_STS_PKT_LEN_) >> RX_STS_PKT_LEN_SHIFT;
	if (status & RX_STS_LEN_ERR_) {
#line 632
		NBL_ERR("RX length error\n");
		len = 0;
	}
	if (status & RX_STS_WDOG_TMT_) {
#line 636
		NBL_ERR("Receive watchdog time-out\n");
		len = 0;
	}
	if (status & RX_STS_MII_ERR_) {
#line 640
		NBL_ERR("MII error\n");
		len = 0;
	}
	if (status & RX_STS_DRIBBLING_) {
#line 644
		NBL_ERR("Dribbling bit\n");
		len = 0;
	}
	return (len);
}

/* INT_STS, its errors reported and cleared */
static u_int32_t
lan9118_intr_check_status(struct netif *nif)
{
	u_int32_t status, clear;

	status = LAN9118_REG(INT_STS);
	clear = 0;
	if (status & INT_STS_TXSO_) {
#line 660
		NBL_ERR("TX status FIFO overflow\n");
		clear = INT_STS_TXSO_;
	}
	if (status & INT_STS_RWT_) {
#line 664
		NBL_ERR("Receive watchdog timeout\n");
		clear |= INT_STS_RWT_;
	}
	if (status & INT_STS_RXE_) {
#line 668
		NBL_ERR("Receiver error\n");
		clear |= INT_STS_RXE_;
	}
	if (status & INT_STS_TXE_) {
#line 672
		NBL_ERR("Transmitter error\n");
		clear |= INT_STS_TXE_;
	}
	if (status & INT_STS_TDFU_) {
#line 676
		NBL_ERR("TX data FIFO Underrun\n");
		clear |= INT_STS_TDFU_;
	}
	if (status & INT_STS_TDFO_) {
#line 680
		NBL_ERR("TX data FIFO Overrun\n");
		clear |= INT_STS_TDFO_;
	}
	if (status & INT_STS_TSFF_) {
#line 684
		NBL_ERR("TX status FIFO Full\n");
		clear |= INT_STS_TSFF_;
	}
	if (status & INT_STS_RXDF_) {
#line 688
		NBL_ERR("RX dropped frame\n");
		clear |= INT_STS_RXDF_;
	}
	if (status & INT_STS_RSFF_) {
#line 692
		NBL_ERR("RX status FIFO full\n");
		clear |= INT_STS_RSFF_;
	}
	if (clear != 0)
		LAN9118_REG(INT_STS) = clear;
	return (status);
}

/* len bytes of the RX data FIFO into buf, then skip more dropped, a word at a time */
static void
lan9118_read_fifo(struct netif *nif, u_char *buf, size_t len, size_t skip)
{
	u_int32_t word;
	u_char *p;
	int i;

	while (len + skip != 0) {
		word = LAN9118_REG(RX_DATA_FIFO);
		p = (u_char *)&word;
		for (i = 0; i < 4 && len + skip != 0; i++) {
			if (len != 0) {
				*buf++ = *p++;
				len--;
			} else if (skip != 0)
				skip--;
		}
	}
}

/* a frame into pkt (at most len bytes), waited for timeout seconds: its length, or 0 */
static int
lan9118_get(struct iodesc *desc, void *pkt, size_t len, time_t timeout)
{
	struct netif *nif;
	u_int32_t status;
	u_int pktlen;
	int i;

	nif = desc->io_netif;
	for (i = timeout * 1000000; ; ) {
		LAN9118_SYNC();
		lan9118_intr_check_status(nif);
		LAN9118_SYNC();
		if (LAN9118_REG(RX_FIFO_INF) & RX_FIFO_INF_RXSUSED_)
			break;
		udelay(1);
		if (--i < 0) {
#line 842
			NBL_ERR("receive timeout\n");
			return (0);
		}
	}
	LAN9118_SYNC();
	status = LAN9118_REG(RX_STATUS_FIFO);
	pktlen = lan9118_rx_check_error(status);
	if (pktlen - ETHER_CRC_LEN <= len) {
		if (pktlen > ETHER_CRC_LEN) {
			lan9118_read_fifo(nif, pkt, pktlen - ETHER_CRC_LEN, ETHER_CRC_LEN);
			return (pktlen - ETHER_CRC_LEN);
		}
	}
	if (pktlen < ETHER_CRC_LEN) {
		lan9118_read_fifo(nif, NULL, 0, pktlen);
		return (0);
	}
	/* too long for pkt: dropped */
	LAN9118_REG(RX_DP_CTRL) = RX_DP_CTRL_RX_FFWD_;
	for (i = LAN9118_RX_FFWD_TRIES; ; ) {
		status = LAN9118_REG(RX_DP_CTRL);
		if ((status & RX_DP_CTRL_RX_FFWD_) == 0)
			return (0);
		udelay(1);
		if (--i == 0) {
#line 879
			NBL_ERR("RX_FFWD timeout(stat=0x%08x)\n", status);
			return (0);
		}
	}
}

/* the frame pkt (len bytes) sent and waited for: len, or 0 */
static int
lan9118_put(struct iodesc *desc, void *pkt, size_t len)
{
	struct lan9118_softc *sc = &lan9118_softc;
	struct netif *nif;
	u_int32_t *words, status, fifo_inf;
	u_int offset;
	int nwords, i;

	nif = desc->io_netif;
	offset = (u_long)pkt & 3;
	nwords = (offset + len + 3) >> 2;
	words = (u_int32_t *)((u_long)pkt & ~3);
	LAN9118_REG(INT_STS) = INT_STS_TX_IOC_;
	LAN9118_REG(TX_DATA_FIFO) = TX_CMD_A_ON_COMP_ | TX_CMD_A_FIRST_SEG_ |
	    TX_CMD_A_LAST_SEG_ | (offset << TX_CMD_A_DATA_OFFSET_SHIFT) | len;
	LAN9118_REG(TX_DATA_FIFO) = (sc->sc_txtag << TX_CMD_B_PKT_TAG_SHIFT) | len;
	while (nwords-- > 0)
		LAN9118_REG(TX_DATA_FIFO) = *words++;
	LAN9118_REG(TX_CFG) = TX_CFG_TX_ON_;
	for (i = LAN9118_TX_TRIES; ; i--) {
		status = lan9118_intr_check_status(nif);
		fifo_inf = LAN9118_REG(TX_FIFO_INF);
		if ((status & INT_STS_TX_IOC_) != 0 && (fifo_inf & TX_FIFO_INF_TSUSED_) != 0) {
			LAN9118_REG(INT_STS) = INT_STS_TX_IOC_;
			break;
		}
		udelay(1);
		if (i == 0) {
#line 916
			NBL_ERR("send timeout\n");
			len = 0;
			break;
		}
	}
	LAN9118_REG(TX_CFG) = 0;
	len = lan9118_tx_check_error(len);
	sc->sc_txtag++;
	return (len);
}

/* the EEPROM command cmd issued and waited for: 0, or -1 */
static int
lan9118_eeprom_issue_cmd(struct netif *nif, u_int32_t cmd)
{
	u_int32_t e2p_cmd;
	int i;

	if (LAN9118_REG(E2P_CMD) & E2P_CMD_EPC_BUSY_) {
#line 977
		NBL_ERR("E2P_CMD busy(cmd=0x%08x)\n", cmd);
		return (-1);
	}
	cmd |= E2P_CMD_EPC_BUSY_;
	LAN9118_REG(E2P_CMD) = cmd;
	for (i = LAN9118_EEPROM_TRIES; ; ) {
		e2p_cmd = LAN9118_REG(E2P_CMD);
		if ((e2p_cmd & E2P_CMD_EPC_BUSY_) == 0)
			break;
		udelay(1);
		if (--i == 0) {
#line 995
			NBL_ERR("E2P_CMD timeout(cmd=0x%08x)\n", cmd);
			return (-1);
		}
	}
	if (e2p_cmd & E2P_CMD_EPC_TIMEOUT_) {
#line 1001
		NBL_ERR("E2P_CMD error(cmd=0x%08x)\n", cmd);
		return (-1);
	}
	return (0);
}

/* the EEPROM's byte at addr := data (erased, then written): 0, or < 0 */
static int
lan9118_eeprom_write(struct netif *nif, u_char addr, u_char data)
{
	int ret;

	ret = lan9118_eeprom_issue_cmd(nif, E2P_CMD_EPC_CMD_ERASE_ | addr);
	if (ret < 0)
		return (ret);
	LAN9118_REG(E2P_DATA) = data;
	ret = lan9118_eeprom_issue_cmd(nif, E2P_CMD_EPC_CMD_WRITE_ | addr);
	if (ret < 0)
		return (ret);
	return (0);
}

int
lan9118_read_macaddr(u_char *enaddr)
{
	int ret;

	lan9118_do_mac_reset(NULL);
	ret = lan9118_do_mac_read_macaddr(NULL, enaddr);
	if (ret < 0) {
#line 1049
		NBL_ERR("Failed to read MAC_ADDRH\n");
		return (ret);
	}
	return (0);
}

/* enaddr into the EEPROM after its signature, and the chip's address reloaded from it */
int
lan9118_write_macaddr(u_char *enaddr)
{
	int ret, i;

	lan9118_do_mac_reset(NULL);
	ret = lan9118_eeprom_issue_cmd(NULL, E2P_CMD_EPC_CMD_EWEN_);
	if (ret < 0)
		return (ret);
	ret = lan9118_eeprom_write(NULL, 0, LAN9118_EEPROM_SIGNATURE);
	if (ret < 0)
		return (ret);
	for (i = 0; i < 6; i++) {
		ret = lan9118_eeprom_write(NULL, i + 1, enaddr[i]);
		if (ret < 0)
			return (ret);
	}
	ret = lan9118_eeprom_issue_cmd(NULL, E2P_CMD_EPC_CMD_EWDS_);
	if (ret < 0)
		return (ret);
	ret = lan9118_eeprom_issue_cmd(NULL, E2P_CMD_EPC_CMD_RELOAD_);
	if (ret < 0)
		return (ret);
	return (0);
}

/* 0 if the chip's address is enaddr, 1 if not, < 0 if it cannot be read */
int
lan9118_verify_macaddr(u_char *enaddr)
{
	u_char addr[6];
	int ret, i;

	lan9118_do_mac_reset(NULL);
	ret = lan9118_do_mac_read_macaddr(NULL, addr);
	if (ret < 0)
		return (ret);
	for (i = 0; i < 6; i++) {
		if (enaddr[i] != addr[i]) {
#line 1127
			NBL_ERR("EEPROM[%d] = 0x%x (should be 0x%x)\n", i, addr[i], enaddr[i]);
			return (1);
		}
	}
	return (0);
}

static struct netif_dif lan9118_ifs[] = {
	{ 0, 1, &lan9118_stats, 0, },
};

struct netif_driver lan9118_driver = {
	"lan9118",
	lan9118_match,
	lan9118_probe,
	lan9118_init,
	lan9118_get,
	lan9118_put,
	lan9118_end,
	lan9118_shutdown,
	NULL,
	NULL,
	lan9118_ifs,
	NENTS(lan9118_ifs),
};
