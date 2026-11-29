/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC0C890..0xBFC0D4F0)
 * Signetics SCN2681 DUART serial TTY device driver ("tty").
 */

struct s2681_chan {
	unsigned char mr;
	unsigned char sr_csr;
	unsigned char cr;
	unsigned char rhr_thr;
};

struct s2681 {
	struct s2681_chan ch_a;
	unsigned char acr;
	unsigned char imr;
	unsigned char ctur;
	unsigned char ctlr;
	struct s2681_chan ch_b;
	unsigned char pad12;
	unsigned char opcr;
	unsigned char sopbc;
	unsigned char ropbc;
};

struct CircBuf {
	int flags;
	char *in_ptr;
	char *out_ptr;
	char buf[256];
};

struct FCB {
	unsigned int flags;
	unsigned int disk_id;
	char *buf;
	int count;
	int offset;
	void *dcb;
	int err;
};

struct DCB {
	char *name;
	int flags;
	int block_size;
	char *desc;
	void *init;
	void *open;
	void *in_out;
	void *close;
	void *ioctl;
	void *read;
	void *write;
	void *erase;
	void *undelete;
	void *firstfile;
	void *nextfile;
	void *format;
	void *chdir;
	void *rename;
	void *deinit;
	void *check;
};

extern void wbflush(void);
extern void bzero(void *dst, int len);
extern void post_led(int code);
extern int printf(char *fmt, ...);
extern void _c0_15(struct CircBuf *cb, int ch);
extern void _c0_16(void);
extern int _c0_17(struct CircBuf *cb);
extern int _c0_19(char *msg);
extern int AddDevice(struct DCB *dcb);
extern int null_dev_op(void);

extern int g_tty_baud[2];
extern volatile struct s2681_chan *g_tty_chan[2];
extern int g_tty_active;
extern struct CircBuf g_tty_buf[2];

volatile struct s2681 *g_duart_base = (volatile struct s2681 *)0x1f802020;

static void tty_set_baud(int unit);
static int tty_baud_code(int baud);
static int tty_next_baud(int baud);
static int tty_getc_poll(int unit);
static void tty_putc(char c, int unit);

#define DELAY(n) do { volatile int _d = (n); while (--_d > 0); } while (0)

void dev_tty_init(void)
{
	volatile struct s2681_chan *ch;

	g_duart_base->acr = 0x80;
	wbflush();
	g_duart_base->opcr = 0;
	wbflush();
	g_duart_base->imr = 0;
	wbflush();

	ch = g_tty_chan[0] = &g_duart_base->ch_a;
	ch->cr = 0x0a;
	wbflush();
	ch->cr = 0x20;
	wbflush();
	ch->cr = 0x30;
	wbflush();
	ch->cr = 0x40;
	wbflush();
	ch->cr = 0x50;
	wbflush();

	ch = g_tty_chan[1] = &g_duart_base->ch_b;
	ch->cr = 0x0a;
	wbflush();
	ch->cr = 0x20;
	wbflush();
	ch->cr = 0x30;
	wbflush();
	ch->cr = 0x40;
	wbflush();
	ch->cr = 0x50;
	wbflush();

	g_tty_buf[0].out_ptr = 0;
	g_tty_buf[0].in_ptr = 0;
	bzero(g_tty_buf[0].buf, 256);

	g_tty_buf[1].out_ptr = 0;
	g_tty_buf[1].in_ptr = 0;
	bzero(g_tty_buf[1].buf, 256);

	g_tty_active = 0;
}

int dev_tty_open(struct FCB *fcb)
{
	int pad;
	unsigned int unit;
	volatile struct s2681_chan *ch;

	unit = fcb->disk_id;
	post_led(12);
	if (unit >= 2) {
		fcb->err = 6;
		return -1;
	}
	fcb->flags |= 0x1000;
	ch = g_tty_chan[unit];
	ch->cr = 0x0a;
	wbflush();
	ch->cr = 0x20;
	wbflush();
	ch->cr = 0x30;
	wbflush();
	ch->cr = 0x40;
	wbflush();
	ch->cr = 0x50;
	wbflush();
	ch->cr = 0x05;
	wbflush();
	g_tty_baud[unit] = 9600;
	tty_set_baud(unit);
	g_tty_active = 1;
	return 0;
}

int dev_tty_in_out(struct FCB *fcb, int mode)
{
	struct CircBuf *cb;
	int c;
	int count;

	count = fcb->count;
	if (mode == 1) {
		cb = &g_tty_buf[fcb->disk_id];
		while (fcb->count != 0) {
			while ((c = tty_getc_poll(fcb->disk_id)) != 0)
				_c0_15(cb, c);
			if (!(fcb->flags & 4)) {
				while (cb->in_ptr == cb->out_ptr)
					_c0_16();
			}
			if (cb->in_ptr == cb->out_ptr)
				return count - fcb->count;
			*fcb->buf = _c0_17(cb);
			fcb->buf++;
			fcb->count--;
		}
		return count;
	}
	if (mode == 2 && (fcb->flags & 2)) {
		while (fcb->count-- != 0)
			tty_putc(*fcb->buf++, fcb->disk_id);
		return count;
	}
	return _c0_19("tty(s2681) bad function");
}

int dev_tty_ioctl(struct FCB *fcb, int cmd, int arg)
{
	int pad;
	struct CircBuf *cb;
	int ret;
	int c;

	cb = &g_tty_buf[fcb->disk_id];
	ret = 0;
	switch (cmd) {
	case 0x6602:
		while ((c = tty_getc_poll(fcb->disk_id)) != 0)
			_c0_15(cb, c);
		break;
	case 0x7401:
		if (arg != 0)
			cb->flags |= 1;
		else
			cb->flags &= ~1;
		break;
	case 0x7402:
		cb->in_ptr = cb->out_ptr = cb->buf;
		break;
	case 0x7403:
		ret = dev_tty_open(fcb);
		break;
	default:
		fcb->err = 22;
		return -1;
	}
	return ret;
}

static void tty_set_baud(int unit)
{
	int *bp;
	int code;
	volatile struct s2681_chan *ch;
	int cnt;
	int pad;
	volatile unsigned char mr1;
	volatile unsigned char mr2;

	bp = &g_tty_baud[unit];
	code = tty_baud_code(*bp);
	if (code < 0)
		return;
	ch = g_tty_chan[unit];
	code |= code << 4;
	if (*bp == 110)
		mr2 = 0x0f;
	else
		mr2 = 0x07;
	mr1 = 0x93;
	ch->sr_csr = code;
	wbflush();
	ch->cr = 0x10;
	wbflush();
	ch->mr = mr1;
	wbflush();
	ch->mr = mr2;
	wbflush();
	g_duart_base->sopbc = 1;
	wbflush();
	post_led(unit + 10);
	DELAY(30000);
	cnt = 999;
	while (ch->sr_csr & 1) {
		DELAY(300);
		(void)ch->rhr_thr;
		if (--cnt <= 0)
			break;
	}
	ch->cr = 0x50;
	wbflush();
	ch->cr = 0x40;
	wbflush();
	g_tty_buf[unit].in_ptr = g_tty_buf[unit].out_ptr = g_tty_buf[unit].buf;
	post_led(11);
}

static int tty_baud_code(int baud)
{
	int code;

	switch (baud) {
	case 75:    code = 0;  break;
	case 110:   code = 1;  break;
	case 134:   code = 2;  break;
	case 150:   code = 3;  break;
	case 300:   code = 4;  break;
	case 600:   code = 5;  break;
	case 1200:  code = 6;  break;
	case 2400:  code = 8;  break;
	case 4800:  code = 9;  break;
	case 1800:  code = 10; break;
	case 9600:  code = 11; break;
	case 19200: code = 12; break;
	default:    code = -1; break;
	}
	return code;
}

static int baud_table[] = {
	110, 300, 1200, 2400, 4800, 9600, 19200
};

static int tty_next_baud(int baud)
{
	int i;

	for (i = 1; i < 7; i++) {
		if (baud == baud_table[i])
			return baud_table[i - 1];
	}
	return baud_table[6];
}

static int tty_getc_poll(int unit)
{
	volatile struct s2681_chan *ch;
	unsigned char sr;
	int cnt;
	unsigned char c;

	ch = g_tty_chan[unit];
	sr = ch->sr_csr;
	if (!(sr & 1))
		return 0;
	if (sr & 0x10) {
		cnt = 9999;
		while (ch->sr_csr & 1) {
			DELAY(30);
			(void)ch->rhr_thr;
			DELAY(30);
			if (--cnt <= 0)
				break;
		}
		ch->cr = 0x40;
		wbflush();
		return 0;
	}
	if (sr & 0xc0) {
		int *bp;
		ch->cr = 0x50;
		wbflush();
		ch->cr = 0x40;
		wbflush();
		bp = &g_tty_baud[unit];
		*bp = tty_next_baud(*bp);
		wbflush();
		g_tty_active = 1;
		tty_set_baud(unit);
		printf(" \n\n%s baud rate set to %d\n\n",
		       (bp != &g_tty_baud[0]) ? "s2681(1)" : "s2681(0)",
		       *bp);
		return 0;
	}
	c = ch->rhr_thr;
	DELAY(30);
	return c | 0x100;
}

static void tty_putc(char c, int unit)
{
	struct CircBuf *cb;
	volatile struct s2681_chan *ch;
	int tries;

	cb = &g_tty_buf[unit];
	tries = 1000;
	while (cb->flags & 2)
		_c0_16();
	ch = g_tty_chan[unit];
	while (--tries > 0 && !(ch->sr_csr & 4))
		_c0_16();
	if (tries <= 0)
		return;
	DELAY(30);
	ch->rhr_thr = c;
	wbflush();
	DELAY(30);
}

static struct DCB tty_dcb = {
	"tty",
	3,
	1,
	"CONSOLE",
	dev_tty_init,
	dev_tty_open,
	dev_tty_in_out,
	null_dev_op,
	dev_tty_ioctl,
	null_dev_op,
	null_dev_op,
	null_dev_op,
	null_dev_op,
	null_dev_op,
	null_dev_op,
	null_dev_op,
	null_dev_op,
	null_dev_op,
	null_dev_op,
	null_dev_op,
};

void AddDuartTtyDevice(void)
{
	AddDevice(&tty_dcb);
}
