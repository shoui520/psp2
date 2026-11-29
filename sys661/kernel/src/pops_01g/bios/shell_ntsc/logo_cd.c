/*
 * PlayStation 1 System ROM (NTSC Shell 0x80030C90..0x800311C0)
 * Disc license sector reader and CD interrupt event setup.
 */

#include "psx_shell.h"

extern int cd_cmd_seekp(u_char *loc);
extern int cd_cmd_read(int count, void *buf, int mode);

static u_long g_cdEvAck;
static u_long g_cdEvComp;
static u_long g_cdEvReady;
static u_long g_cdEvEnd;
static u_long g_cdEvErr;
static u_long g_cdEvData;

INTRP g_cdIntRP[2];
char g_licenseStr[76];

int
cd_read_sector(int count, int lba, void *buf)
{
	u_char pad[8];
	u_char loc[8];
	volatile int tmp;
	int rem;
	int retry;
	int r;
	int done;

	(void)pad;
	lba += 150;
	tmp = lba / 4500;
	loc[0] = (tmp % 10) + ((tmp / 10) << 4);
	rem = lba - tmp * 4500;
	tmp = rem / 75;
	loc[1] = (tmp % 10) + ((tmp / 10) << 4);
	tmp = rem - tmp * 75;
	loc[2] = (tmp % 10) + ((tmp / 10) << 4);

	while ((r = cd_cmd_seekp(loc)) == 0)
		;
	while (TestEvent(g_cdEvComp) != 1) {
		if (TestEvent(g_cdEvErr) == 1)
			return -1;
	}

	retry = 100000;
	r = 0;
	while (r == 0) {
		if (--retry <= 0)
			break;
		r = cd_cmd_read(count, buf, 0x80);
	}

	done = 0;
	while (retry > 0) {
		if (TestEvent(g_cdEvComp) == 1) {
			if (++done > 0) {
				r = count;
				break;
			}
		}
		if (TestEvent(g_cdEvErr) == 1 || TestEvent(g_cdEvEnd) == 1)
			return -1;
	}
	return r;
}

int
cd_read_license(void)
{
	u_char pad[16];
	int i;
	char *src = (char *)0xa0010000;

	(void)pad;
	if (cd_read_sector(1, 4, src) <= 0)
		return -1;
	for (i = 0; i < 72; i++) {
		if (src[i] == '\n' || src[i] == '\0')
			break;
		g_licenseStr[i] = src[i];
	}
	g_licenseStr[i] = '\0';
	return 1;
}

void
cd_init(void)
{
	INTRP *rp;

	rp = &g_cdIntRP[0];
	rp->handler = cd_irq_handler1;
	rp->verifier = cd_irq_verifier1;
	rp->next = 0;
	SysEnqIntRP(0, rp);

	rp++;
	rp->handler = cd_irq_handler2;
	rp->verifier = cd_irq_verifier2;
	rp->next = 0;
	SysEnqIntRP(0, rp);

	g_cdEvAck   = OpenEvent(0xf0000003, 0x0010, 0x2000, 0);
	g_cdEvComp  = OpenEvent(0xf0000003, 0x0020, 0x2000, 0);
	g_cdEvReady = OpenEvent(0xf0000003, 0x0040, 0x2000, 0);
	g_cdEvEnd   = OpenEvent(0xf0000003, 0x0080, 0x2000, 0);
	g_cdEvErr   = OpenEvent(0xf0000003, 0x8000, 0x2000, 0);
	g_cdEvData  = OpenEvent(0xf0000003, 0x0200, 0x2000, 0);

	EnableEvent(g_cdEvAck);
	EnableEvent(g_cdEvComp);
	EnableEvent(g_cdEvReady);
	EnableEvent(g_cdEvEnd);
	EnableEvent(g_cdEvErr);
	EnableEvent(g_cdEvData);

	cd_low_init();
}

void
cd_deinit(INTRP *rp)
{
	SysDeqIntRP(0, rp + 1);
	SysDeqIntRP(0, rp);
}
