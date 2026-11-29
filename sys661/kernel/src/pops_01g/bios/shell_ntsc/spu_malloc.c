/*
 * PlayStation 1 System ROM (NTSC Shell 0x800385D0..0x800392C0)
 * PS-X SDK libspu SPU RAM allocator (SpuMalloc / SpuFree / SpuInitMalloc).
 */

#include "psx_shell.h"

extern int printf(const char *fmt, ...);

struct spu_rev_attr {
	u_long mask;
	long mode;
	short depth_l;
	short depth_r;
	long delay;
	long feedback;
};

extern int g_spuRevReserved;
extern struct spu_rev_attr g_spuRevAttr;
extern u_long g_spuRevWorkAddr[10];

#define SPU_MALLOC_FREE		0x80000000UL
#define SPU_MALLOC_TOP		0x40000000UL
#define SPU_MALLOC_GARBAGE	0x2fffffffUL
#define SPU_MALLOC_ADDR_MASK	0x0fffffffUL

struct spu_mblock {
	u_long addr;
	u_long size;
};

/* .data (0x8004F7A0..0x8004F7AC) */
static volatile u_short *g_spuReg = (volatile u_short *)0x1f801c00;
int g_spuMallocMax = 0;
int g_spuMallocTop = 0;

/* .bss */
int g_spuAddrShift;
struct spu_mblock *g_spuMallocTbl;

static void _spu_gc_spu(void);
static long _spu_split_block(int idx, u_long addr, u_long size);

/* 0x800385D0 */
long
SpuMalloc(long size)
{
	int i;
	int found = -1;
	u_long rev_size = 0;
	u_long align_mask;
	u_long req;

	if (g_spuRevReserved != 0)
		rev_size = (0x10000UL - g_spuRevWorkAddr[g_spuRevAttr.mode]) << g_spuAddrShift;

	align_mask = (1UL << g_spuAddrShift) - 1;
	if ((size & ~align_mask) != 0)
		size += align_mask;
	req = (u_long)((size >> g_spuAddrShift) << g_spuAddrShift);

	if ((g_spuMallocTbl[0].addr & SPU_MALLOC_TOP) != 0) {
		found = 0;
	} else {
		_spu_gc_spu();
		for (i = 0; i < g_spuMallocMax; i++) {
			if ((g_spuMallocTbl[i].addr & SPU_MALLOC_TOP) != 0) {
				found = i;
				break;
			}
			if ((g_spuMallocTbl[i].addr & SPU_MALLOC_FREE) != 0 &&
			    g_spuMallocTbl[i].size >= req) {
				found = i;
				break;
			}
		}
	}

	if (found == -1)
		return -1;

	if ((g_spuMallocTbl[found].addr & SPU_MALLOC_TOP) != 0) {
		if (found < g_spuMallocMax) {
			u_long avail = g_spuMallocTbl[found].size;
			if (avail - rev_size >= req) {
				u_long base = g_spuMallocTbl[found].addr & SPU_MALLOC_ADDR_MASK;
				g_spuMallocTop = found + 1;
				g_spuMallocTbl[found + 1].addr = (base + req) | SPU_MALLOC_TOP;
				g_spuMallocTbl[found + 1].size = avail - req;
				g_spuMallocTbl[found].addr = base;
				g_spuMallocTbl[found].size = req;
				return (long)base;
			}
		}
		return -1;
	} else {
		u_long blk_size = g_spuMallocTbl[found].size;
		if (req < blk_size && g_spuMallocTop < g_spuMallocMax) {
			g_spuMallocTbl[g_spuMallocTop + 1].addr = g_spuMallocTbl[g_spuMallocTop].addr;
			g_spuMallocTbl[g_spuMallocTop + 1].size = g_spuMallocTbl[g_spuMallocTop].size;
			g_spuMallocTbl[g_spuMallocTop].addr = (g_spuMallocTbl[found].addr + req) | SPU_MALLOC_FREE;
			g_spuMallocTbl[g_spuMallocTop].size = blk_size - req;
			g_spuMallocTop++;
		}
		g_spuMallocTbl[found].addr &= SPU_MALLOC_ADDR_MASK;
		g_spuMallocTbl[found].size = req;
		return (long)g_spuMallocTbl[found].addr;
	}
}

/* 0x8003885C */
long
SpuMallocWithStartAddr(u_long addr, long size)
{
	u_long rev_size = 0;
	u_long align_mask;
	u_long req, start, end;
	int i;

	if (g_spuRevReserved != 0)
		rev_size = (0x10000UL - g_spuRevWorkAddr[g_spuRevAttr.mode]) << g_spuAddrShift;

	align_mask = (1UL << g_spuAddrShift) - 1;
	if ((size & ~align_mask) != 0)
		size += align_mask;
	req = (u_long)((size >> g_spuAddrShift) << g_spuAddrShift);

	if ((addr & ~align_mask) != 0)
		addr += align_mask;
	start = (addr >> g_spuAddrShift) << g_spuAddrShift;

	if ((long)start < 0x1000)
		return -1;

	end = start + req;
	if ((long)end > (long)((0x10000UL << g_spuAddrShift) - rev_size))
		return -1;

	if ((g_spuMallocTbl[0].addr & SPU_MALLOC_TOP) != 0) {
		long gap = (long)start - 0x1000;
		long rem = (long)g_spuMallocTbl[0].size - (long)start - (long)req + 0x1000;

		if (gap <= 0) {
			if (g_spuMallocTop > g_spuMallocMax - 1)
				return -1;
			g_spuMallocTbl[1].size = rem;
			g_spuMallocTbl[0].size = req;
			g_spuMallocTbl[1].addr = end | SPU_MALLOC_TOP;
			g_spuMallocTbl[0].addr = start;
			g_spuMallocTop = 1;
		} else {
			if (g_spuMallocTop > g_spuMallocMax - 2)
				return -1;
			g_spuMallocTbl[1].size = req;
			g_spuMallocTbl[2].size = rem;
			g_spuMallocTbl[0].addr = SPU_MALLOC_FREE | 0x1000;
			g_spuMallocTbl[0].size = gap;
			g_spuMallocTbl[2].addr = end | SPU_MALLOC_TOP;
			g_spuMallocTbl[1].addr = start;
			g_spuMallocTop = 2;
		}
		return (long)start;
	}

	_spu_gc_spu();
	for (i = 0; ; i++) {
		u_long a = g_spuMallocTbl[i].addr;
		if ((a & SPU_MALLOC_FREE) != 0) {
			u_long base = a & SPU_MALLOC_ADDR_MASK;
			if (start >= base) {
				if (start < base + g_spuMallocTbl[i].size ||
				    (g_spuMallocTbl[i + 1].addr & SPU_MALLOC_TOP) != 0) {
					if ((long)(g_spuMallocTbl[i].size - (start - base)) >= (long)req)
						return _spu_split_block(i, start, req);
				}
			} else {
				if (g_spuMallocTbl[i].size >= req)
					return _spu_split_block(i, base, req);
			}
		} else if ((a & SPU_MALLOC_TOP) != 0) {
			if (g_spuMallocTbl[i].size - rev_size < req)
				return -1;
			return _spu_split_block(i, a & SPU_MALLOC_ADDR_MASK, req);
		}
	}
}

/* 0x80038B1C */
int
_spu_is_in_malloc(u_long addr)
{
	struct spu_mblock *p;
	int ret = 1;

	for (p = g_spuMallocTbl; ; p++) {
		u_long a = p->addr;
		u_long base = a & SPU_MALLOC_ADDR_MASK;
		if ((a & SPU_MALLOC_FREE) != 0)
			continue;
		if ((a & SPU_MALLOC_TOP) != 0) {
			ret = 0;
			break;
		}
		if (base >= addr)
			break;
		if (addr < base + p->size)
			break;
	}
	return ret;
}

/* 0x80038B90 */
long
SpuInitMalloc(long num, char *top)
{
	long ret = num;

	if (num > 0) {
		int shift = ((g_spuReg[214] & 0x0e) >> 1) + 1;
		g_spuMallocTop = 0;
		g_spuMallocTbl = (struct spu_mblock *)top;
		g_spuMallocTbl[0].addr = SPU_MALLOC_TOP | 0x1000;
		g_spuMallocMax = num;
		g_spuAddrShift = shift;
		g_spuMallocTbl[0].size = (0x10000UL << shift) - 0x1000;
	} else {
		ret = 0;
	}
	return ret;
}

/* 0x80038C04 */
void
SpuFree(u_long addr)
{
	int i;

	for (i = 0; i < g_spuMallocMax; i++) {
		if ((g_spuMallocTbl[i].addr & SPU_MALLOC_TOP) != 0)
			break;
		if (g_spuMallocTbl[i].addr == addr) {
			g_spuMallocTbl[i].addr = addr | SPU_MALLOC_FREE;
			break;
		}
	}
	_spu_gc_spu();
}

/* 0x80038C78 */
void
_spu_dump_malloc(void)
{
	int i;

	_spu_gc_spu();
	for (i = 0; i <= g_spuMallocMax; i++) {
		printf("[%d] %08x / %08x\n", i,
			g_spuMallocTbl[i].addr, g_spuMallocTbl[i].size);
		if ((g_spuMallocTbl[i].addr & SPU_MALLOC_TOP) != 0)
			break;
	}
}

/* 0x80038D38 */
static void
_spu_gc_spu(void)
{
	int i, j;

	for (i = 0; i < g_spuMallocMax; i++) {
		if ((g_spuMallocTbl[i].addr & SPU_MALLOC_FREE) != 0) {
			j = i;
			do {
				j++;
			} while (g_spuMallocTbl[j].addr == SPU_MALLOC_GARBAGE);
			if ((g_spuMallocTbl[j].addr & SPU_MALLOC_FREE) != 0) {
				if ((g_spuMallocTbl[j].addr & SPU_MALLOC_ADDR_MASK) ==
				    (g_spuMallocTbl[i].addr & SPU_MALLOC_ADDR_MASK) + g_spuMallocTbl[i].size) {
					g_spuMallocTbl[i].size += g_spuMallocTbl[j].size;
					g_spuMallocTbl[j].addr = SPU_MALLOC_GARBAGE;
					i--;
				}
			}
		}
	}

	for (i = 0; i < g_spuMallocMax; i++) {
		if ((g_spuMallocTbl[i].addr & SPU_MALLOC_TOP) != 0)
			break;
		for (j = i + 1; j < g_spuMallocMax; j++) {
			if ((g_spuMallocTbl[j].addr & SPU_MALLOC_TOP) != 0)
				break;
			if ((g_spuMallocTbl[j].addr & SPU_MALLOC_ADDR_MASK) <
			    (g_spuMallocTbl[i].addr & SPU_MALLOC_ADDR_MASK)) {
				u_long ta = g_spuMallocTbl[i].addr;
				u_long ts = g_spuMallocTbl[i].size;
				g_spuMallocTbl[i].addr = g_spuMallocTbl[j].addr;
				g_spuMallocTbl[i].size = g_spuMallocTbl[j].size;
				g_spuMallocTbl[j].addr = ta;
				g_spuMallocTbl[j].size = ts;
			}
		}
	}

	for (i = 0; i < g_spuMallocMax; i++) {
		if ((g_spuMallocTbl[i].addr & SPU_MALLOC_TOP) != 0)
			break;
		if (g_spuMallocTbl[i].addr == SPU_MALLOC_GARBAGE) {
			g_spuMallocTbl[i].addr = g_spuMallocTbl[g_spuMallocTop].addr;
			g_spuMallocTbl[i].size = g_spuMallocTbl[g_spuMallocTop].size;
			g_spuMallocTop = i;
			break;
		}
	}
}

/* 0x80038F98 */
static long
_spu_split_block(int idx, u_long addr, u_long size)
{
	u_long orig_addr = g_spuMallocTbl[idx].addr;
	u_long orig_size = g_spuMallocTbl[idx].size;
	long gap = (long)(addr - (orig_addr & SPU_MALLOC_ADDR_MASK));
	u_long rev_size = 0;
	long avail;

	if (g_spuRevReserved != 0)
		rev_size = (0x10000UL - g_spuRevWorkAddr[g_spuRevAttr.mode]) << g_spuAddrShift;

	avail = (long)(orig_size - gap);
	if ((orig_addr & SPU_MALLOC_TOP) != 0)
		avail -= (long)rev_size;

	if (avail < (long)size)
		return -1;

	if ((orig_addr & SPU_MALLOC_TOP) != 0) {
		if (gap > 0) {
			if (g_spuMallocTop > g_spuMallocMax - 2)
				return -1;
			g_spuMallocTbl[g_spuMallocTop].addr =
				(g_spuMallocTbl[g_spuMallocTop].addr & SPU_MALLOC_ADDR_MASK) | SPU_MALLOC_FREE;
			g_spuMallocTbl[g_spuMallocTop].size = gap;
			g_spuMallocTop++;
			g_spuMallocTbl[g_spuMallocTop].addr = addr;
			g_spuMallocTbl[g_spuMallocTop].size = size;
		} else {
			if (g_spuMallocTop > g_spuMallocMax - 1)
				return -1;
			g_spuMallocTbl[g_spuMallocTop].addr &= SPU_MALLOC_ADDR_MASK;
			g_spuMallocTbl[g_spuMallocTop].size = size;
		}
		g_spuMallocTop++;
		g_spuMallocTbl[g_spuMallocTop].addr = ((orig_addr & SPU_MALLOC_ADDR_MASK) + gap + size) | SPU_MALLOC_TOP;
		g_spuMallocTbl[g_spuMallocTop].size = orig_size - gap - size;
		return (long)addr;
	} else if (gap <= 0) {
		if ((long)size < avail && g_spuMallocTop > g_spuMallocMax - 1)
			return -1;
		g_spuMallocTbl[idx].addr &= SPU_MALLOC_ADDR_MASK;
		g_spuMallocTbl[idx].size = size;
		if ((long)size < avail) {
			g_spuMallocTbl[g_spuMallocTop + 1].addr = g_spuMallocTbl[g_spuMallocTop].addr;
			g_spuMallocTbl[g_spuMallocTop + 1].size = g_spuMallocTbl[g_spuMallocTop].size;
			g_spuMallocTbl[g_spuMallocTop].addr = ((orig_addr & SPU_MALLOC_ADDR_MASK) + size) | SPU_MALLOC_FREE;
			g_spuMallocTbl[g_spuMallocTop].size = avail - size;
			g_spuMallocTop++;
		}
		return (long)addr;
	} else {
		int lim = (avail == (long)size) ? g_spuMallocMax - 2 : g_spuMallocMax - 1;

		if (g_spuMallocTop > lim)
			return -1;
		g_spuMallocTbl[idx].size = gap;
		g_spuMallocTbl[g_spuMallocTop + 1].addr = g_spuMallocTbl[g_spuMallocTop].addr;
		g_spuMallocTbl[g_spuMallocTop + 1].size = g_spuMallocTbl[g_spuMallocTop].size;
		g_spuMallocTbl[g_spuMallocTop].addr = addr;
		g_spuMallocTbl[g_spuMallocTop].size = size;
		g_spuMallocTop++;
		if (avail >= (long)size) {
			g_spuMallocTbl[g_spuMallocTop + 1].addr = g_spuMallocTbl[g_spuMallocTop].addr;
			g_spuMallocTbl[g_spuMallocTop + 1].size = g_spuMallocTbl[g_spuMallocTop].size;
			g_spuMallocTbl[g_spuMallocTop].addr =
				((orig_addr & SPU_MALLOC_ADDR_MASK) + gap + size) | SPU_MALLOC_FREE;
			g_spuMallocTbl[g_spuMallocTop].size = avail - size;
			g_spuMallocTop++;
		}
		return (long)addr;
	}
}
