/*
 * PlayStation 1 System ROM (NTSC Shell 0x80036A30..0x80038420)
 * PS-X SDK libspu core hardware driver (_spu_init, _spu_ioctl, _spu_write).
 */

#include "psx_shell.h"

extern int printf(const char *fmt, ...);

struct spu_rev_regs {
	u_long mask;
	u_short reg[32];
};

struct spu_common_attr {
	u_long mask;
	u_short mvol_l, mvol_r;
	u_short rvol_l, rvol_r;
	u_short cd_l, cd_r;
	long cd_reverb;
	long cd_mix;
	u_short ext_l, ext_r;
	long ext_reverb;
	long ext_mix;
	u_short noise_clock;
	u_short rev_enable;
	u_short irq_enable;
	u_short dma_mode;
	u_long endx;
	u_short status;
};

/* .data (0x8004F760..0x8004F78C) */
static volatile u_short *g_spuReg = (volatile u_short *)0x1f801c00;
static volatile u_long *g_dma4Madr = (volatile u_long *)0x1f8010c0;
static volatile u_long *g_dma4Bcr = (volatile u_long *)0x1f8010c4;
static volatile u_long *g_dma4Chcr = (volatile u_long *)0x1f8010c8;
static volatile u_long *g_dmaDpcr = (volatile u_long *)0x1f8010f0;
static volatile u_long *g_dmaDicr = (volatile u_long *)0x1f8010f4;
static volatile u_long *g_spuDelay = (volatile u_long *)0x1f801014;
static u_char g_spuDummyBlock[16] = {
	7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
};

/* .bss (0x800571E0..0x800571F4) */
int g_spuTimeout;
u_short g_spuTsa;
volatile int g_spuTransMode;
int g_spuPad;
volatile int g_spuUnused;

#define SPU_WAIT_DELAY() do { \
	volatile int _i, _d; \
	for (_i = 0; _i < 240; _i++) _d *= 3; \
} while (0)

#define SPU_WAIT_STAT(mask, val, msg) do { \
	g_spuTimeout = 0; \
	while ((g_spuReg[215] & (mask)) != (val)) { \
		if (++g_spuTimeout > 5000) { \
			printf("SPU : Timeout [%s]\n", (msg)); \
			break; \
		} \
	} \
} while (0)

static void _spu_write_pio(u_short *addr, u_long size);
static int _spu_set_rev_regs(struct spu_rev_regs *r);
int _spu_set_common_attr(struct spu_common_attr *a);
static int _spu_get_common_attr(struct spu_common_attr *a);

/* 0x80036A30 */
int
_spu_init(void)
{
	volatile u_short *v;
	int i;
	int unused_buf[8];

	(void)unused_buf;

	g_spuTransMode = 0;
	g_spuUnused = 0;
	*g_dmaDpcr |= 0x000b0000;
	g_spuTsa = 0;
	g_spuReg[213] = 0x8000;
	SPU_WAIT_DELAY();
	SPU_WAIT_STAT(0x7ff, 0, "wait (reset)");

	g_spuReg[192] = 0;
	g_spuReg[193] = 0;
	g_spuReg[194] = 0;
	g_spuReg[195] = 0;
	g_spuReg[198] = 0xffff;
	g_spuReg[199] = 0xffff;
	g_spuReg[200] = 0;
	g_spuReg[201] = 0;
	g_spuReg[202] = 0;
	g_spuReg[203] = 0;
	g_spuReg[204] = 0;
	g_spuReg[205] = 0;
	g_spuReg[216] = 0;
	g_spuReg[217] = 0;
	g_spuReg[218] = 0;
	g_spuReg[219] = 0;
	g_spuReg[214] = 4;

	g_spuTsa = 0x200;
	_spu_write_pio((u_short *)g_spuDummyBlock, 16);
	g_spuUnused = 0;

	v = g_spuReg;
	for (i = 0; i < 24; i++) {
		v[0] = 0;
		v[1] = 0;
		v[2] = 0x3fff;
		v[4] = 0;
		v[5] = 0;
		v[3] = 0x200;
		v += 8;
	}

	g_spuReg[196] |= 0xffff;
	g_spuReg[197] |= 0xff;
	SPU_WAIT_DELAY();
	SPU_WAIT_DELAY();
	SPU_WAIT_DELAY();
	SPU_WAIT_DELAY();

	g_spuReg[198] |= 0xffff;
	g_spuReg[199] |= 0xff;
	SPU_WAIT_DELAY();
	SPU_WAIT_DELAY();
	SPU_WAIT_DELAY();
	SPU_WAIT_DELAY();

	g_spuReg[213] = 0xc000;
	return 0;
}

/* 0x80036EC8 */
static void
_spu_write_pio(u_short *addr, u_long size)
{
	u_short stat;
	u_short tmp;
	u_short *p;

	stat = g_spuReg[215] & 0x7ff;
	g_spuReg[211] = g_spuTsa;
	p = addr;
	SPU_WAIT_DELAY();
	SPU_WAIT_STAT(0x7ff, stat, "wait (tsa/W-I/O)");

	while (size != 0) {
		int chunk = (int)size;
		int i;

		if (size > 64)
			chunk = 64;

		for (i = 0; i < chunk; i += 2)
			g_spuReg[212] = *p++;

		tmp = g_spuReg[213];
		tmp &= 0xffcf;
		tmp |= 0x10;
		g_spuReg[213] = tmp;
		SPU_WAIT_DELAY();
		SPU_WAIT_STAT(0x400, 0, "wait (wrdy H -> L)");
		SPU_WAIT_DELAY();
		SPU_WAIT_DELAY();
		size -= chunk;
	}

	tmp = g_spuReg[213];
	tmp &= 0xffcf;
	g_spuReg[213] = tmp;
	SPU_WAIT_STAT(0x7ff, stat, "wait (dmaf clear/W)");
}

/* 0x8003721C */
long
_spu_ioctl(int mode, int cmd, void *arg)
{
	u_short stat = g_spuReg[215] & 0x7ff;
	int shift = (g_spuReg[214] & 0x0e) >> 1;
	u_short tmp;
	int a;

	(void)mode;
	switch (cmd) {
	case 0:
		_spu_init();
		break;
	case 1:
		if (arg == 0)
			g_spuReg[213] |= 0x4000;
		else
			g_spuReg[213] &= ~0x4000;
		break;
	case 2:
		if ((g_spuReg[213] & 0x4000) == 0)
			*(long *)arg = 1;
		else
			*(long *)arg = 0;
		break;
	case 16:
		if (arg == 0) {
			tmp = g_spuReg[213];
			tmp &= ~0x40;
			g_spuReg[213] = tmp;
		} else {
			tmp = g_spuReg[213];
			tmp |= 0x40;
			g_spuReg[213] = tmp;
		}
		break;
	case 22:
		if ((g_spuReg[213] & 0x40) != 0)
			*(long *)arg = 1;
		else
			*(long *)arg = 0;
		break;
	case 32:
	case 41:
		g_spuTsa = *(u_short *)arg;
		g_spuReg[211] = g_spuTsa;
		SPU_WAIT_DELAY();
		SPU_WAIT_DELAY();
		SPU_WAIT_STAT(0x7ff, stat, "wait (ioctl/tsa-1)");
		break;
	case 40:
	case 42: {
		u_short v;
		a = *(int *)arg;
		if (shift != 0 && (a % shift) != 0)
			a += shift;
		v = (a >> (shift + 1)) & 0xffff;
		g_spuTsa = v;
		g_spuReg[211] = v;
		SPU_WAIT_DELAY();
		SPU_WAIT_DELAY();
		SPU_WAIT_DELAY();
		SPU_WAIT_STAT(0x7ff, stat, "wait (ioctl/tsa-2)");
		break;
	}
	case 43:
		a = *(int *)arg;
		if (shift != 0 && (a % shift) != 0)
			a += shift;
		g_spuTsa = (u_short)(a >> (shift + 1));
		break;
	case 44:
		*(u_short *)arg = g_spuTsa;
		break;
	case 45:
		*(u_long *)arg = (u_long)g_spuTsa << (shift + 1);
		break;
	case 33:
	case 46:
		g_spuTransMode = *(int *)arg;
		break;
	case 47:
		*(int *)arg = g_spuTransMode;
		break;
	case 34:
		g_spuReg[213] &= 0xffcf;
		SPU_WAIT_DELAY();
		break;
	case 36: {
		u_short v = *(u_short *)arg;
		tmp = (g_spuReg[214] & 0x0e) >> 1;
		if (tmp != v) {
			tmp = g_spuReg[214] & 1;
			g_spuReg[214] = (v << 1) | tmp;
		}
		break;
	}
	case 37:
		*(u_short *)arg = (g_spuReg[214] & 0x0e) >> 1;
		break;
	case 96:
		tmp = g_spuReg[213];
		tmp &= 0xff7f;
		tmp |= (*(u_short *)arg & 1) << 7;
		g_spuReg[213] = tmp;
		break;
	case 106:
		tmp = g_spuReg[213];
		if ((tmp & 0x80) != 0)
			*(long *)arg = 1;
		else
			*(long *)arg = 0;
		break;
	case 97:
		g_spuReg[209] = *(u_short *)arg;
		break;
	case 104: {
		u_long v;
		a = *(int *)arg;
		if (shift != 0 && (a % shift) != 0)
			a += shift;
		v = (u_short)(a >> (shift + 1));
		g_spuReg[209] = v;
		break;
	}
	case 98:
		*(u_short *)arg = g_spuReg[209];
		break;
	case 105:
		tmp = g_spuReg[209];
		a = (u_long)tmp << (shift + 1);
		*(u_long *)arg = a;
		break;
	case 99:
		_spu_set_rev_regs((struct spu_rev_regs *)arg);
		break;
	case 101:
		tmp = g_spuReg[204];
		tmp |= *(u_long *)arg & 0xffff;
		g_spuReg[204] = tmp;
		tmp = g_spuReg[205];
		tmp |= (*(u_long *)arg >> 16) & 0xff;
		g_spuReg[205] = tmp;
		break;
	case 102:
		*(u_long *)arg = ((u_long)(g_spuReg[205] & 0xff) << 16) | g_spuReg[204];
		break;
	case 103:
		tmp = g_spuReg[204];
		tmp &= ~(*(u_long *)arg & 0xffff);
		g_spuReg[204] = tmp;
		tmp = g_spuReg[205];
		tmp &= ~((*(u_long *)arg >> 16) & 0xff);
		g_spuReg[205] = tmp;
		break;
	case 256:
		_spu_set_common_attr((struct spu_common_attr *)arg);
		break;
	case 257:
		_spu_get_common_attr((struct spu_common_attr *)arg);
		break;
	default:
		printf("libspu: not supported ioctl (%d)\n", cmd);
		break;
	}
	return 0;
}

/* 0x8003791C */
static int
_spu_set_rev_regs(struct spu_rev_regs *r)
{
	u_long m = r->mask;
	int all = (m == 0);

	if (all || (m & 0x00000001)) g_spuReg[224] = r->reg[0];
	if (all || (m & 0x00000002)) g_spuReg[225] = r->reg[1];
	if (all || (m & 0x00000004)) g_spuReg[226] = r->reg[2];
	if (all || (m & 0x00000008)) g_spuReg[227] = r->reg[3];
	if (all || (m & 0x00000010)) g_spuReg[228] = r->reg[4];
	if (all || (m & 0x00000020)) g_spuReg[229] = r->reg[5];
	if (all || (m & 0x00000040)) g_spuReg[230] = r->reg[6];
	if (all || (m & 0x00000080)) g_spuReg[231] = r->reg[7];
	if (all || (m & 0x00000100)) g_spuReg[232] = r->reg[8];
	if (all || (m & 0x00000200)) g_spuReg[233] = r->reg[9];
	if (all || (m & 0x00000400)) g_spuReg[234] = r->reg[10];
	if (all || (m & 0x00000800)) g_spuReg[235] = r->reg[11];
	if (all || (m & 0x00001000)) g_spuReg[236] = r->reg[12];
	if (all || (m & 0x00002000)) g_spuReg[237] = r->reg[13];
	if (all || (m & 0x00004000)) g_spuReg[238] = r->reg[14];
	if (all || (m & 0x00008000)) g_spuReg[239] = r->reg[15];
	if (all || (m & 0x00010000)) g_spuReg[240] = r->reg[16];
	if (all || (m & 0x00020000)) g_spuReg[241] = r->reg[17];
	if (all || (m & 0x00040000)) g_spuReg[242] = r->reg[18];
	if (all || (m & 0x00080000)) g_spuReg[243] = r->reg[19];
	if (all || (m & 0x00100000)) g_spuReg[244] = r->reg[20];
	if (all || (m & 0x00200000)) g_spuReg[245] = r->reg[21];
	if (all || (m & 0x00400000)) g_spuReg[246] = r->reg[22];
	if (all || (m & 0x00800000)) g_spuReg[247] = r->reg[23];
	if (all || (m & 0x01000000)) g_spuReg[248] = r->reg[24];
	if (all || (m & 0x02000000)) g_spuReg[249] = r->reg[25];
	if (all || (m & 0x04000000)) g_spuReg[250] = r->reg[26];
	if (all || (m & 0x08000000)) g_spuReg[251] = r->reg[27];
	if (all || (m & 0x10000000)) g_spuReg[252] = r->reg[28];
	if (all || (m & 0x20000000)) g_spuReg[253] = r->reg[29];
	if (all || (m & 0x40000000)) g_spuReg[254] = r->reg[30];
	if (all || (m & 0x80000000)) g_spuReg[255] = r->reg[31];
	return 0;
}

/* 0x80037DEC */
int
_spu_set_common_attr(struct spu_common_attr *a)
{
	u_long m = a->mask;
	int all = (m == 0);

	if (all || (m & 0x0001)) g_spuReg[192] = a->mvol_l;
	if (all || (m & 0x0002)) g_spuReg[193] = a->mvol_r;
	if (all || (m & 0x0004)) g_spuReg[194] = a->rvol_l;
	if (all || (m & 0x0008)) g_spuReg[195] = a->rvol_r;
	if (all || (m & 0x0010)) g_spuReg[216] = a->cd_l;
	if (all || (m & 0x0020)) g_spuReg[217] = a->cd_r;
	if (all || (m & 0x0100)) {
		if (a->cd_reverb == 0)
			g_spuReg[213] &= ~4;
		else
			g_spuReg[213] |= 4;
	}
	if (all || (m & 0x0400)) {
		if (a->cd_mix == 0)
			g_spuReg[213] &= ~1;
		else
			g_spuReg[213] |= 1;
	}
	if (all || (m & 0x0040)) g_spuReg[218] = a->ext_l;
	if (all || (m & 0x0080)) g_spuReg[219] = a->ext_r;
	if (all || (m & 0x0200)) {
		if (a->ext_reverb == 0)
			g_spuReg[213] &= ~8;
		else
			g_spuReg[213] |= 8;
	}
	if (all || (m & 0x0800)) {
		if (a->ext_mix == 0)
			g_spuReg[213] &= ~2;
		else
			g_spuReg[213] |= 2;
	}
	if (all || (m & 0x1000)) {
		g_spuReg[213] &= 0xc0ff;
		g_spuReg[213] |= (a->noise_clock & 0x3f) << 8;
	}
	if (all || (m & 0x2000)) {
		g_spuReg[213] &= ~0x80;
		g_spuReg[213] |= (a->rev_enable & 1) << 7;
	}
	if (all || (m & 0x4000)) {
		g_spuReg[214] &= 0xfff1;
		g_spuReg[214] |= (a->irq_enable & 7) << 1;
	}
	if (all || (m & 0x8000)) {
		g_spuReg[214] &= ~1;
		g_spuReg[214] |= a->dma_mode & 1;
	}
	return 0;
}

/* 0x80038170 */
int
_spu_open(void)
{
	return 3;
}

/* 0x80038178 */
u_long
_spu_write(u_char *addr, u_long size)
{
	u_short stat = g_spuReg[215] & 0x7ff;

	g_spuReg[213] &= 0xffcf;
	SPU_WAIT_STAT(0x7ff, stat, "wait (dmaf clear/W [start])");
	_spu_write_pio((u_short *)addr, size);
	return size;
}

/* 0x8003823C */
u_long
_spu_write_vag(int dummy, u_char *addr)
{
	u_char *p = addr;
	u_long size = 0;
	u_short stat;

	(void)dummy;
	do {
		size += 16;
		if (p[1] & 1)
			break;
		p += 16;
	} while (1);

	stat = g_spuReg[215] & 0x7ff;
	g_spuReg[213] &= 0xffcf;
	SPU_WAIT_STAT(0x7ff, stat, "wait (dmaf clear/W [start])");
	_spu_write_pio((u_short *)addr, size);
	return size;
}

/* 0x8003831C */
static int
_spu_get_common_attr(struct spu_common_attr *a)
{
	a->mvol_l = g_spuReg[192];
	a->mvol_r = g_spuReg[193];
	a->rvol_l = g_spuReg[194];
	a->rvol_r = g_spuReg[195];
	a->cd_l = g_spuReg[216];
	a->cd_r = g_spuReg[217];
	a->cd_reverb = (g_spuReg[213] & 4) != 0;
	a->cd_mix = g_spuReg[213] & 1;
	a->ext_l = g_spuReg[218];
	a->ext_r = g_spuReg[219];
	a->ext_reverb = (g_spuReg[213] & 8) != 0;
	a->ext_mix = (g_spuReg[213] & 2) != 0;
	a->noise_clock = (g_spuReg[213] & 0x3f00) >> 8;
	a->rev_enable = (g_spuReg[213] & 0x80) != 0;
	a->irq_enable = (g_spuReg[214] & 0x0e) >> 1;
	a->dma_mode = g_spuReg[214] & 1;
	a->endx = ((u_long)g_spuReg[207] << 16) + g_spuReg[206];
	a->status = g_spuReg[215];
	return 0;
}
