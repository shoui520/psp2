/*
 * PlayStation 1 System ROM (PAL Shell 0x80030BC0..0x800312D0)
 * Disc license, TMD verification, GetID check, and sector reader.
 */

#include "pal_shell.h"

static u_long g_cdEvAck;
static u_long g_cdEvComp;
static u_long g_cdEvReady;
static u_long g_cdEvEnd;
static u_long g_cdEvErr;
static u_long g_cdEvData;

static INTRP g_cdIntRP[2];
char g_licenseStr[76];

/* 0x80030BC0 */
int
cd_read_license(int *disc_type)
{
	u_char result[8];
	u_char stat[8];
	int i;
	int ret;
	char *src;
	char *ref;
	char *p0;
	u_char *p;
	char *reg;

	g_tmdPtr = (u_long *)0xa0010000;
	if (cd_read_sector(1, 4, g_tmdPtr) <= 0)
		return -1;

	p0 = (char *)g_tmdPtr;
	for (i = 0; i < 72; i++) {
		if (p0[i] == '\n' || p0[i] == '\0')
			break;
		g_licenseStr[i] = ((u_char *)p0)[i];
	}
	g_licenseStr[i] = '\0';

	if (cd_read_sector(7, 5, g_tmdPtr) <= 0)
		return -1;
	if (g_checkLicense != 0) {
		src = (char *)g_tmdPtr;
		ref = (char *)g_tmdDiamond;
		for (i = 0; i < 12920; i++) {
			if (*src++ != *ref++)
				SystemError(66, 909);
		}
	}
	printf("Polygon Data is O.K.\n");

	p = &result[7];
	for (i = 7; i >= 0; i--)
		*p-- = 0;

	ret = cd_get_id(result, stat);
	if (ret < 0) {
		if ((result[0] & 0x80) != 0) {
			if ((stat[0] & 0x80) != 0)
				printf("!!!WARNING!!! : Not PS Disk \n");
			else if ((stat[0] & 0x10) != 0)
				printf("Audio Disk !!\n");
		}
		if ((result[0] & 0x10) != 0)
			printf("Shell Opened !!\n");
		return ret;
	}
	reg = g_regionCode;
	reg[4] = '\0';
	reg[0] = result[4];
	reg[1] = result[5];
	reg[2] = result[6];
	reg[3] = result[7];
	if (result[4] == '\0')
		reg[0] = ' ';
	printf("Wiz Charcter is O.K.\n");
	return 1;
}

/* 0x80030DD4 */
int
cd_get_id(u_char *stat, u_char *result)
{
	while (cd_cmd_getid(stat, result) == 0)
		;
	while (1) {
		if (TestEvent(g_cdEvComp) == 1)
			return;
		if (TestEvent(g_cdEvErr) == 1)
			return -1;
	}
}

/* 0x80030E48 */
int
cd_read_sector(int count, int lba, void *buf)
{
	u_char res[8];
	u_char loc[8];
	volatile int tmp;
	int retry;
	int r;
	int done;

	lba += 150;
	tmp = lba / 4500;
	loc[0] = (tmp % 10) + ((tmp / 10) << 4);
	lba -= tmp * 4500;
	tmp = lba / 75;
	loc[1] = (tmp % 10) + ((tmp / 10) << 4);
	lba -= tmp * 75;
	tmp = lba;
	loc[2] = (tmp % 10) + ((tmp / 10) << 4);

	while ((r = cd_cmd_seekl(loc)) == 0)
		;
	while (1) {
		if (TestEvent(g_cdEvComp) == 1)
			break;
		if (TestEvent(g_cdEvErr) == 1)
			return -1;
	}

	retry = 99999;
	do {
		r = cd_cmd_read(count, buf, 0x80);
		if (r != 0)
			break;
		retry--;
	} while (retry > 0);

	done = 0;
	while (retry > 0) {
		if (TestEvent(g_cdEvComp) == 1) {
			if (++done > 0) {
				r = count;
				break;
			}
		}
		if (TestEvent(g_cdEvErr) == 1)
			return -1;
		if (TestEvent(g_cdEvEnd) == 1)
			return -1;
	}
	return r;
}

/* 0x800310F0 */
void
cd_init(void)
{
	INTRP *rp;

	rp = &g_cdIntRP[0];
	rp->handler = cd_irq_handler1;
	rp->next = 0;
	rp->verifier = cd_irq_verifier1;
	SysEnqIntRP(0, rp);

	rp++;
	rp->handler = cd_irq_handler2;
	rp->next = 0;
	rp->verifier = cd_irq_verifier2;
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

/* 0x8003128C */
void
cd_deinit(void *rp)
{
	SysDeqIntRP(0, (INTRP *)((char *)rp + 16));
	SysDeqIntRP(0, (INTRP *)rp);
}
