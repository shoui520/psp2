/*
 * PlayStation 1 System ROM (Kernel RAM 0x000043D0..0x00006380)
 * PS-X Control PAD Driver Ver 3.0 & Memory Card low-level SIO0 driver
 * (compiled with cc2.11 -EL -O2 -G 0).
 */

extern void kram_bzero();
extern void EnterCriticalSection();
extern void ExitCriticalSection();
extern int SysEnqIntRP();
extern void *SysDeqIntRP();
extern int ChangeClearRCnt();
extern void DeliverEvent();
extern void UnDeliverEvent();
extern int printf();
extern void bufs_cb_0();
extern void bufs_cb_1();
extern void bufs_cb_2();
extern void bufs_cb_3();
extern void bufs_cb_4();
extern void card_fast_irq_enable();
extern void card_fast_irq_setup();
extern void card_fast_irq_install();
extern int card_fast_irq_is_active();

struct intrp {
	struct intrp *next;
	int (*handler)();
	int (*verifier)();
	int pad;
};

struct sio0_regs {
	volatile unsigned char data;
	unsigned char pad0[3];
	volatile unsigned short stat;
	unsigned short pad1;
	volatile unsigned short mode;
	volatile unsigned short ctrl;
	unsigned short pad2;
	volatile unsigned short baud;
};

struct irq_regs {
	volatile unsigned int stat;
	volatile unsigned int mask;
};

extern int g_padAutoClear;

/* .data (0x7230..0x7268) */
static char *g_padBanner = "PS-X Control PAD Driver  Ver 3.0";
static struct sio0_regs *g_sio0 = (struct sio0_regs *)0x1f801040;
static struct irq_regs *g_irqRegs = (struct irq_regs *)0x1f801070;

/* .bss (0x74a0..0x75c0) */
static int g_sioPortMask;
static int g_cardReserved1;
static struct intrp g_padIntRP;
static int g_padActive;
static int g_cardActive;
static int g_newCardFlag;
static unsigned int *g_oldPadOut;
static unsigned char *g_padRxBuf[2];
static char *g_padTxBuf[2];
static int g_padRxLen[2];
static int g_padTxLen[2];
static int g_padUnused[4];
static unsigned int g_cardFlagByte[2];
static int g_cardChan[2];
static int g_cardSector[2];
static int g_cardPad1;
static int g_cardStep;
static int g_cardPad2;
static int g_cardEventPort;
static int g_cardEventSent;
static int g_cardPad3;
static int (*g_cardHandler[2])();
static int g_cardPad4[4];
static struct intrp g_cardIntRP;
static unsigned char *g_cardBuf[2];
static unsigned char g_cardDummy[2];
static unsigned char g_cardInProgress;
static unsigned int g_cardXor[2];
static volatile unsigned char g_cardStatus[2];
static int g_cardClearFlag;
static unsigned char g_oldPadBuf1[34];
static unsigned char g_oldPadBuf2[34];

static void sio0_delay();
static int pad_poll_port();
static int pad_vblank_handler();
static int pad_vblank_verifier();
static void pad_setup_intrp();
int pad_set_tx_bufs();
static void pad_enable();
static void pad_disable();
static int card_set_clear();
static int card_irq_handler();
static int card_irq_verifier();
static int card_vblank_tick();
static int card_write_sm();
static int card_read_sm();
static int card_info_sm();
int PAD_dr();

int
ChangeClearPAD(flag)
	int flag;
{
	int old;

	old = g_padAutoClear;
	g_padAutoClear = flag;
	return old;
}

static void
sio0_reset()
{
	struct sio0_regs *sio;

	sio = g_sio0;
	sio->ctrl = 0x40;
	sio->baud = 0x88;
	sio->mode = 0x0d;
	sio->ctrl = 0;
	sio0_delay(10);
	sio->ctrl = 0x02;
	sio0_delay(10);
	sio->ctrl = 0x2002;
	sio0_delay(10);
	sio->ctrl = 0;
	g_newCardFlag = 0;
}

static void
sio0_delay(count)
	volatile int count;
{
	while (count--)
		;
}

static int
pad_poll_port(port)
	int port;
{
	struct sio0_regs *sio;
	unsigned short port_sel;
	char halfwords;
	unsigned char *rx;
	char *tx;
	int tx_en;
	char byte;
	volatile int timeout;

	timeout = 0;
	g_padRxBuf[port][0] = 0xff;
	tx_en = 0;
	port_sel = (port == 0) ? 0 : 0x2000;
	sio = g_sio0;
	sio->ctrl = port_sel | 0x02;
	tx = g_padTxBuf[port];
	rx = g_padRxBuf[port] + 1;
	if (*tx != 0 && tx != 0)
		tx_en = -1;
	(void)sio->data;
	tx++;
	sio0_delay(40);
	sio->ctrl = port_sel | 0x1003;
	g_sioPortMask = port_sel;
	while ((sio->stat & 0x01) == 0)
		;
	sio->data = 0x01;
	sio0_delay(20);
	sio->ctrl |= 0x10;
	g_irqRegs->stat = ~0x80;
	timeout = 0;
	while ((sio->stat & 0x02) == 0)
		;
	(void)sio->data;
	sio0_delay(40);
	while ((g_irqRegs->stat & 0x80) == 0) {
		if (timeout++ > 80)
			goto fail;
	}
	sio->data = 0x42;
	sio0_delay(25);
	sio->ctrl |= 0x10;
	g_irqRegs->stat = ~0x80;
	timeout = 0;
	while ((sio->stat & 0x02) == 0)
		;
	byte = sio->data;
	*rx++ = byte;
	halfwords = byte & 0x0f;
	if (halfwords == 0)
		halfwords = 16;
	while ((g_irqRegs->stat & 0x80) == 0) {
		if (timeout++ > 80)
			goto fail;
	}
	sio->data = 0;
	sio0_delay(20);
	sio->ctrl |= 0x10;
	g_irqRegs->stat = ~0x80;
	timeout = 0;
	while ((sio->stat & 0x02) == 0)
		;
	byte = sio->data;
	if (byte != 0x5a)
		goto fail;
	while (halfwords > 0) {
		while ((g_irqRegs->stat & 0x80) == 0) {
			if (timeout++ > 80)
				goto fail;
		}
		sio->data = (*tx++ && tx_en);
		sio0_delay(10);
		sio->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		timeout = 0;
		while ((sio->stat & 0x02) == 0) {
			if (g_irqRegs->stat & 0x80) {
				while ((sio->stat & 0x02) == 0)
					;
				(void)sio->data;
				goto fail;
			}
		}
		byte = sio->data;
		*rx++ = byte;
		while ((g_irqRegs->stat & 0x80) == 0) {
			if (timeout++ > 80)
				goto fail;
		}
		sio->data = (*tx++ && tx_en);
		sio0_delay(10);
		sio->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		timeout = 0;
		while ((sio->stat & 0x02) == 0)
			;
		byte = sio->data;
		*rx++ = byte;
		halfwords--;
	}
	g_padRxBuf[port][0] = 0;
	sio->ctrl = 0;
	return 0;

fail:
	g_padRxBuf[port][0] = 0xff;
	if (port != 0)
		sio->ctrl = 0x0002;
	else
		sio->ctrl = 0x2002;
	sio0_delay(10);
	sio->ctrl = 0;
	return 0xffff;
}

static int
pad_vblank_handler()
{
	if (g_padActive) {
		pad_poll_port(0);
		pad_poll_port(1);
		if (g_oldPadOut != 0)
			PAD_dr();
	}
	if (g_padAutoClear)
		g_irqRegs->stat = ~0x01;
	if (g_cardActive)
		card_vblank_tick();
	return 0;
}

static int
pad_vblank_verifier()
{
	if ((g_irqRegs->mask & 0x01) == 0 || (g_irqRegs->stat & 0x01) == 0)
		return 0;
	return 1;
}

static void
pad_setup_intrp()
{
	g_padIntRP.handler = pad_vblank_handler;
	g_padIntRP.verifier = pad_vblank_verifier;
	g_padIntRP.next = 0;
	g_padIntRP.pad = 0;
}

int
InitPAD2(buf1, siz1, buf2, siz2)
	unsigned char *buf1;
	int siz1;
	unsigned char *buf2;
	int siz2;
{
	printf("%s\n", g_padBanner);
	g_oldPadOut = 0;
	pad_disable();
	pad_set_tx_bufs(0, 0, 0, 0);
	g_padRxBuf[0] = buf1;
	g_padRxBuf[1] = buf2;
	g_padRxLen[0] = siz1;
	g_padRxLen[1] = siz2;
	kram_bzero(buf1, siz1);
	kram_bzero(buf2, siz2);
	pad_setup_intrp();
	pad_enable();
	return 1;
}

int
pad_set_tx_bufs(tx1, len1, tx2, len2)
	char *tx1;
	int len1;
	char *tx2;
	int len2;
{
	g_padTxBuf[0] = tx1;
	g_padTxBuf[1] = tx2;
	g_padTxLen[0] = len1;
	g_padTxLen[1] = len2;
	return 1;
}

int
StartPAD2()
{
	sio0_reset();
	EnterCriticalSection();
	SysDeqIntRP(2, &g_padIntRP);
	SysEnqIntRP(2, &g_padIntRP);
	g_irqRegs->stat = ~0x01;
	g_irqRegs->mask |= 0x01;
	ChangeClearPAD(1);
	ChangeClearRCnt(3, 0);
	ExitCriticalSection();
	return 1;
}

void
StopPAD2()
{
	EnterCriticalSection();
	ChangeClearRCnt(3, 1);
	SysDeqIntRP(2, &g_padIntRP);
	ExitCriticalSection();
}

static void
pad_enable()
{
	g_padActive = 1;
}

static void
pad_disable()
{
	g_padActive = 0;
}

int
StartCARD2()
{
	sio0_reset();
	EnterCriticalSection();
	SysDeqIntRP(2, &g_padIntRP);
	SysEnqIntRP(2, &g_padIntRP);
	g_irqRegs->mask |= 0x01;
	ChangeClearPAD(1);
	ChangeClearRCnt(3, 0);
	g_cardActive = 1;
	ExitCriticalSection();
	return 1;
}

int
StopCARD2()
{
	EnterCriticalSection();
	ChangeClearRCnt(3, 1);
	SysDeqIntRP(2, &g_padIntRP);
	g_cardActive = 0;
	ExitCriticalSection();
	return 1;
}

void
_new_card()
{
	g_newCardFlag = 1;
}

static int
card_set_clear(flag)
	int flag;
{
	int old;

	old = g_cardClearFlag;
	g_cardClearFlag = flag;
	return old;
}

void
card_noop()
{
}

static volatile unsigned char g_cardCurPort = 0;

static int
card_irq_handler()
{
	unsigned short port_sel;
	unsigned int ret;

	port_sel = (g_cardCurPort == 0) ? 0 : 0x2000;
	g_sio0->ctrl |= port_sel | 0x12;
	g_cardStep++;
	g_sioPortMask = port_sel;
	ret = g_cardHandler[g_cardCurPort]();
	switch (ret) {
	case 1:
		g_cardReserved1 = 0;
		goto done;
	case 0:
		goto cont;
	case -1:
	default:
		goto err;
	}
cont:
	g_irqRegs->stat = ~0x80;
	g_irqRegs->mask |= 0x80;
	return 0;
err:
	g_cardInProgress = 0;
	g_sio0->ctrl = 0;
	if (g_cardEventSent == 0) {
		g_newCardFlag = 0;
		g_cardStatus[g_cardCurPort] = 0x21;
		g_cardEventPort = g_cardCurPort;
		bufs_cb_1();
		DeliverEvent(0xf0000011, 0x8000);
	}
	g_cardStep = 0;
	g_cardEventSent = 0;
	SysDeqIntRP(1, &g_cardIntRP);
	g_irqRegs->stat = ~0x80;
	g_irqRegs->mask &= ~0x80;
	return 0;
done:
	g_cardInProgress = 0;
	g_sio0->ctrl = 0;
	g_cardStep = 0;
	SysDeqIntRP(1, &g_cardIntRP);
	g_irqRegs->stat = ~0x80;
	g_irqRegs->mask &= ~0x80;
	if (g_cardEventSent == 0) {
		g_newCardFlag = 0;
		g_cardStatus[g_cardCurPort] = 0x01;
		g_cardEventPort = g_cardCurPort;
		bufs_cb_0();
		DeliverEvent(0xf0000011, 0x0004);
	}
	return 0;
}

static int
card_irq_verifier()
{
	if ((g_irqRegs->mask & 0x80) == 0 || (g_irqRegs->stat & 0x80) == 0)
		return 0;
	if (card_fast_irq_is_active() & 1)
		return 0;
	return 1;
}

static int
card_vblank_tick()
{
	UnDeliverEvent(0xf0000011, 0x0004);
	UnDeliverEvent(0xf0000011, 0x8000);
	UnDeliverEvent(0xf0000011, 0x0100);
	UnDeliverEvent(0xf0000011, 0x0200);
	UnDeliverEvent(0xf0000011, 0x2000);
	if (g_cardInProgress) {
		g_cardInProgress = 0;
		g_cardReserved1 = 0;
		g_cardStep = 0;
		g_irqRegs->stat = ~0x80;
		g_irqRegs->mask &= ~0x80;
		g_sio0->ctrl = 0;
		g_newCardFlag = 0;
		g_cardStatus[g_cardCurPort] = 0x11;
		g_cardEventPort = g_cardCurPort;
		bufs_cb_2();
		DeliverEvent(0xf0000011, 0x0100);
		SysDeqIntRP(1, &g_cardIntRP);
		g_sio0->ctrl = 0x40;
		g_sio0->baud = 0x88;
		g_sio0->mode = 0x0d;
		g_sio0->ctrl = 0;
		return;
	}
	g_cardCurPort = 1 - g_cardCurPort;
	if (g_cardStatus[g_cardCurPort] & 0x01)
		return 0;
	card_fast_irq_setup(g_cardBuf[g_cardCurPort], &g_cardStatus[g_cardCurPort],
	                    &g_cardXor[g_cardCurPort]);
	SysDeqIntRP(1, &g_cardIntRP);
	SysEnqIntRP(1, &g_cardIntRP);
	g_cardStep = 0;
	g_cardEventSent = 0;
	card_irq_handler();
}

static int
card_write_sm()
{
	int port;
	unsigned char rx;
	unsigned char flag;
	int port_sel;
	unsigned short sec;

	port = g_cardCurPort;
	sec = g_cardSector[port];
	switch (g_cardStep) {
	case 1:
		port_sel = (port == 0) ? 0 : 0x2000;
		g_sio0->ctrl = port_sel | 0x1003;
		(void)g_sio0->data;
		g_cardInProgress = 1;
		g_sio0->data = (char)(g_cardChan[port] & 0x0f) + 0x81;
		g_sio0->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		g_sioPortMask = port_sel;
		break;
	case 2:
		(void)g_sio0->data;
		g_sio0->data = 'W';
		g_sio0->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		break;
	case 3:
		rx = g_sio0->data;
		g_sio0->data = 0;
		g_sio0->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		g_cardFlagByte[port] = rx;
		if (g_newCardFlag == 0 && (rx & 0x08)) {
			g_newCardFlag = 0;
			g_cardStatus[port] = 0x01;
			g_cardEventPort = g_cardCurPort;
			bufs_cb_3();
			DeliverEvent(0xf0000011, 0x2000);
			g_cardEventSent = 1;
			return -1;
		}
		break;
	case 4:
		rx = g_sio0->data;
		g_sio0->data = 0;
		g_sio0->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		if (rx != 0x5a)
			return -1;
		break;
	case 5:
		rx = g_sio0->data;
		g_sio0->data = (sec >> 8) & 0xff;
		g_sio0->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		if (rx != 0x5d)
			return -1;
		g_cardXor[port] = (sec >> 8) & 0xff;
		break;
	case 6:
		(void)g_sio0->data;
		g_sio0->data = sec & 0xff;
		g_sio0->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		g_cardXor[port] ^= sec & 0xff;
		card_fast_irq_enable();
		return 0;
	case 7:
		(void)g_sio0->data;
		(void)g_sio0->data;
		g_sio0->data = g_cardXor[port];
		g_sio0->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		break;
	case 8:
		(void)g_sio0->data;
		g_sio0->data = 0;
		g_sio0->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		break;
	case 9:
		rx = g_sio0->data;
		g_sio0->data = 0;
		g_sio0->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		if (rx != 0x5c)
			return -1;
		break;
	case 10:
		rx = g_sio0->data;
		g_sio0->data = 0;
		g_sio0->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		if (rx != 0x5d)
			return -1;
		while ((g_sio0->stat & 0x02) == 0)
			;
		rx = g_sio0->data;
		if (g_newCardFlag == 0) {
			flag = g_cardFlagByte[port];
			if (flag & 0x04) {
				g_newCardFlag = 0;
				g_cardEventPort = g_cardCurPort;
				g_cardStatus[g_cardCurPort] = 0x01;
				bufs_cb_4();
				DeliverEvent(0xf0000011, 0x8001);
				g_cardEventSent = 1;
			}
		}
		switch (rx) {
		case 'G':
			return 1;
		case 'N':
			return -1;
		case 0xff:
			return -1;
		default:
			return -1;
		}
	default:
		return -1;
	}
	return 0;
}

static int
card_read_sm()
{
	int port;
	unsigned short sec;
	unsigned char *buf;
	unsigned char rx;
	int port_sel;
	struct sio0_regs *sio;

	port = g_cardCurPort;
	sec = g_cardSector[port];
	buf = g_cardBuf[port];
	switch (g_cardStep) {
	case 1:
		port_sel = (port == 0) ? 0 : 0x2000;
		sio = g_sio0;
		sio->ctrl = port_sel | 0x1003;
		(void)sio->data;
		sio->data = (char)(g_cardChan[port] & 0x0f) + 0x81;
		sio->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		g_cardInProgress = 1;
		g_sioPortMask = port_sel;
		break;
	case 2:
		sio = g_sio0;
		(void)sio->data;
		sio->data = 'R';
		sio->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		break;
	case 3:
		sio = g_sio0;
		rx = sio->data;
		sio->data = 0;
		sio->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		if (g_newCardFlag == 0) {
			if (rx & 0x08) {
				g_newCardFlag = 0;
				g_cardStatus[port] = 0x01;
				g_cardEventPort = g_cardCurPort;
				bufs_cb_3();
				DeliverEvent(0xf0000011, 0x2000);
				g_cardEventSent = 1;
				return -1;
			}
		}
		break;
	case 4:
		sio = g_sio0;
		rx = sio->data;
		sio->data = 0;
		sio->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		if (rx != 0x5a)
			return -1;
		break;
	case 5:
		sio = g_sio0;
		rx = sio->data;
		sio->data = (sec >> 8) & 0xff;
		sio->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		if (rx != 0x5d)
			return -1;
		break;
	case 6:
		sio = g_sio0;
		(void)sio->data;
		sio->data = sec & 0xff;
		sio->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		break;
	case 7:
		sio = g_sio0;
		(void)sio->data;
		sio->data = 0;
		sio->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		break;
	case 8:
		sio = g_sio0;
		rx = sio->data;
		sio->data = 0;
		sio->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		if (rx != 0x5c)
			return -1;
		break;
	case 9:
		sio = g_sio0;
		rx = sio->data;
		sio->data = 0;
		sio->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		if (rx != 0x5d)
			return -1;
		break;
	case 10:
		sio = g_sio0;
		rx = sio->data;
		sio->data = 0;
		sio->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		if (rx != ((sec >> 8) & 0xff))
			return -1;
		g_cardXor[port] = (unsigned char)(sec & 0xff) ^ (unsigned char)((sec >> 8) & 0xff);
		g_cardDummy[port] = 0;
		break;
	case 11:
		sio = g_sio0;
		rx = sio->data;
		sio->data = g_cardDummy[port];
		sio->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		if (rx != (sec & 0xff))
			return -1;
		card_fast_irq_enable();
		return 0;
	case 12:
		sio = g_sio0;
		rx = sio->data;
		sio->data = 0;
		sio->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		buf[127] = rx;
		g_cardXor[port] ^= buf[127];
		break;
	case 13:
		sio = g_sio0;
		rx = sio->data;
		sio->data = 0;
		sio->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		if (rx != g_cardXor[port])
			return -1;
		while ((sio->stat & 0x02) == 0)
			;
		rx = sio->data;
		if (rx != 'G')
			return -1;
		return 1;
	default:
		return -1;
	}
	return 0;
}

static int
card_info_sm()
{
	int port;
	unsigned char rx;
	int port_sel;
	struct sio0_regs *sio;

	port = g_cardCurPort;
	switch (g_cardStep) {
	case 1:
		port_sel = (port == 0) ? 0 : 0x2000;
		sio = g_sio0;
		sio->ctrl = port_sel | 0x1003;
		(void)sio->data;
		sio->data = (char)(g_cardChan[port] & 0x0f) + 0x81;
		sio->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		g_cardInProgress = 1;
		g_sioPortMask = port_sel;
		break;
	case 2:
		sio = g_sio0;
		(void)sio->data;
		sio->data = 'R';
		sio->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		break;
	case 3:
		sio = g_sio0;
		rx = sio->data;
		sio->data = 0;
		sio->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		if (g_newCardFlag == 0) {
			if (rx & 0x04) {
				g_newCardFlag = 0;
				g_cardStatus[port] = 0x01;
				g_cardEventPort = g_cardCurPort;
				bufs_cb_1();
				DeliverEvent(0xf0000011, 0x8000);
				g_cardEventSent = 1;
				return -1;
			}
			if (rx & 0x08) {
				g_newCardFlag = 0;
				g_cardStatus[port] = 0x01;
				g_cardEventPort = g_cardCurPort;
				bufs_cb_3();
				DeliverEvent(0xf0000011, 0x2000);
				g_cardEventSent = 1;
				return -1;
			}
		}
		break;
	case 4:
		sio = g_sio0;
		rx = sio->data;
		sio->data = 0;
		sio->ctrl |= 0x10;
		g_irqRegs->stat = ~0x80;
		if (rx != 0x5a)
			return -1;
		return 1;
	default:
		return -1;
	}
	return 0;
}

void
InitCARD2(pad_enable_flag)
	int pad_enable_flag;
{
	pad_setup_intrp();
	g_cardInProgress = 0;
	g_cardCurPort = 0;
	g_cardStatus[0] = 0x01;
	g_cardStatus[1] = 0x01;
	g_cardIntRP.handler = card_irq_handler;
	g_cardIntRP.verifier = card_irq_verifier;
	g_cardIntRP.next = 0;
	g_cardIntRP.pad = 0;
	card_fast_irq_install();
	card_set_clear(1);
	g_padActive = pad_enable_flag;
}

int
_card_chan()
{
	return g_cardChan[g_cardEventPort];
}

int
_card_read(chan, block, dst)
	int chan;
	int block;
	unsigned char *dst;
{
	int port;
	unsigned char st;

	port = chan / 16;
	st = g_cardStatus[port];
	if ((st & 0x01) == 0 || block < 0 || block >= 1025)
		return 0;
	g_cardStep = 0;
	g_cardReserved1 = 0;
	g_cardChan[port] = chan;
	g_cardBuf[port] = dst;
	g_cardHandler[port] = card_read_sm;
	g_cardSector[port] = block;
	g_cardStatus[port] = 0x02;
	return 1;
}

int
_card_write(chan, block, src)
	int chan;
	int block;
	unsigned char *src;
{
	int port;
	unsigned char st;

	port = chan / 16;
	st = g_cardStatus[port];
	if ((st & 0x01) == 0 || block < 0 || block >= 1025)
		return 0;
	g_cardStep = 0;
	g_cardReserved1 = 0;
	g_cardChan[port] = chan;
	g_cardBuf[port] = src;
	g_cardHandler[port] = card_write_sm;
	g_cardSector[port] = block;
	g_cardStatus[port] = 0x04;
	return 1;
}

int
_card_info_subfunc(chan)
	int chan;
{
	int port;
	unsigned char st;

	port = chan / 16;
	st = g_cardStatus[port];
	if ((st & 0x01) == 0)
		return 0;
	g_cardStep = 0;
	g_cardReserved1 = 0;
	g_cardChan[port] = chan;
	g_cardBuf[port] = 0;
	g_cardHandler[port] = card_info_sm;
	g_cardSector[port] = 0;
	g_cardStatus[port] = 0x08;
	return 1;
}

int
_card_status(port)
	int port;
{
	return g_cardStatus[port];
}

int
_card_wait(port)
	int port;
{
	volatile unsigned char *p;
	unsigned char st;

	p = &g_cardStatus[port];
	do {
		st = *p;
	} while ((st & 0x01) == 0);
	return *p;
}

int
PAD_init2(type, button_dest, unused2, unused3)
	int type;
	unsigned int *button_dest;
	int unused2;
	int unused3;
{
	int i;

	if (type == 0x10000001) {
		printf("TYPE : Dual cross key  ->  not supported!\n");
		return 0;
	}
	if (type == 0x20000000 || type == 0x20000001) {
		printf("TYPE : 6 free button or flying-V form\n");
		for (i = 0; i < 34; i++) {
			g_oldPadBuf2[i] = 0xff;
			g_oldPadBuf1[i] = 0xff;
		}
		InitPAD2(g_oldPadBuf1, 34, g_oldPadBuf2, 34);
		g_oldPadOut = button_dest;
		StartPAD2();
		return 2;
	}
	printf("TYPE : Unknown (%d)  ->  not supported!\n");
	return 0;
}

int
PAD_dr()
{
	unsigned int *out;

	out = g_oldPadOut;
	*out = 0xffffffff;
	if (g_oldPadBuf1[0] == 0) {
		if (g_oldPadBuf1[1] == 0x41 || g_oldPadBuf1[1] == 0x23) {
			((unsigned short *)out)[0] =
				(g_oldPadBuf1[2] << 8) | (g_oldPadBuf1[3] & 0xff);
			if (g_oldPadBuf1[1] == 0x23) {
				((unsigned short *)out)[0] |= 0x07c7;
				if (g_oldPadBuf1[5] >= 17)
					((unsigned short *)out)[0] &= ~0x0040;
				if (g_oldPadBuf1[6] >= 17)
					((unsigned short *)out)[0] &= ~0x0080;
			}
		}
	}
	if (g_oldPadBuf2[0] == 0) {
		if (g_oldPadBuf2[1] == 0x41 || g_oldPadBuf2[1] == 0x23) {
			((unsigned short *)out)[1] =
				(g_oldPadBuf2[2] << 8) | (g_oldPadBuf2[3] & 0xff);
			if (g_oldPadBuf2[1] == 0x23) {
				((unsigned short *)out)[1] |= 0x07c7;
				if (g_oldPadBuf2[5] >= 17)
					((unsigned short *)out)[1] &= ~0x0040;
				if (g_oldPadBuf2[6] >= 17)
					((unsigned short *)out)[1] &= ~0x0080;
			}
		}
	}
	return *out;
}
