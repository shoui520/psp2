/*
 * PlayStation 1 System ROM (PAL Shell 0x80039110..0x80039E80)
 * PS-X SDK libspu SPU RAM allocator (SpuMalloc / SpuFree / SpuInitMalloc).
 * Compiled with MIPS cc2.11 (-EL -O2 -G 0).
 */

#include "psx_shell.h"

extern int printf(char *fmt, ...);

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

#define SPU_MALLOC_FREE		0x80000000
#define SPU_MALLOC_TOP		0x40000000
#define SPU_MALLOC_GARBAGE	0x2fffffff
#define SPU_MALLOC_ADDR_MASK	0x0fffffff

struct spu_mblock {
	u_long addr;
	u_long size;
};

/* .data (0x8004F600..0x8004F60C) */
static volatile u_short *g_spuReg = (volatile u_short *)0x1f801c00;
static long g_spuMallocMax = 0;
static long g_spuMallocTop = 0;

/* .bss */
static long g_spuAddrShift;
static struct spu_mblock *g_spuMallocTbl;

/* 0x80039110 */
static void
_spu_gc_spu(void)
{
	int i, j;

	for (i = 0; i < g_spuMallocMax; ) {
		if ((g_spuMallocTbl[i].addr & SPU_MALLOC_FREE) != 0) {
			for (j = i + 1; ; j++) {
				if (g_spuMallocTbl[j].addr != SPU_MALLOC_GARBAGE)
					break;
			}
			if ((g_spuMallocTbl[j].addr & SPU_MALLOC_FREE) != 0) {
				if ((g_spuMallocTbl[j].addr & SPU_MALLOC_ADDR_MASK) ==
				    (g_spuMallocTbl[i].addr & SPU_MALLOC_ADDR_MASK) + g_spuMallocTbl[i].size) {
					g_spuMallocTbl[j].addr = SPU_MALLOC_GARBAGE;
					g_spuMallocTbl[i].size += g_spuMallocTbl[j].size;
					continue;
				}
			}
		}
		i++;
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

/* 0x80039324 */
long
SpuInitMalloc(long num, char *top)
{
	if (num > 0) {
		g_spuMallocTbl = (struct spu_mblock *)top;
		g_spuMallocTop = 0;
		g_spuMallocTbl[0].addr = SPU_MALLOC_TOP | 0x1000;
		g_spuMallocMax = num;
		g_spuAddrShift = ((g_spuReg[214] & 0x0e) >> 1) + 1;
		g_spuMallocTbl[0].size = (0x10000UL << g_spuAddrShift) - 0x1000;
		return num;
	}
	return 0;
}

/* 0x80039390 */
long
SpuMalloc(long size)
{
	int i = 0;
	int found = -1;
	long align_mask;
	u_long ns, na;
	long rev_size;

	align_mask = 1L << g_spuAddrShift;
	if (g_spuRevReserved == 0)
		rev_size = 0;
	else
		rev_size = (0x10000L - g_spuRevWorkAddr[g_spuRevAttr.mode]) << g_spuAddrShift;

	align_mask--;
	size += ((size & ~align_mask) ? align_mask : 0);
	size >>= g_spuAddrShift;
	size <<= g_spuAddrShift;

	if ((g_spuMallocTbl[0].addr & SPU_MALLOC_TOP) != 0) {
		found = 0;
	} else {
		_spu_gc_spu();
		for (; i < g_spuMallocMax; i++) {
			if ((g_spuMallocTbl[i].addr & SPU_MALLOC_TOP) == 0) {
				if (((long)g_spuMallocTbl[i].addr & (long)SPU_MALLOC_FREE) != 0 &&
				    g_spuMallocTbl[i].size >= (u_long)size) {
					found = i;
					break;
				}
			} else {
				found = i;
				break;
			}
		}
	}

	if (found == -1)
		return -1;

	if ((g_spuMallocTbl[found].addr & SPU_MALLOC_TOP) != 0) {
		if (found < g_spuMallocMax) {
			if (g_spuMallocTbl[found].size - rev_size >= (u_long)size) {
				g_spuMallocTop = found + 1;
				g_spuMallocTbl[g_spuMallocTop].addr =
					((g_spuMallocTbl[found].addr & SPU_MALLOC_ADDR_MASK) + (u_long)size) | SPU_MALLOC_TOP;
				g_spuMallocTbl[g_spuMallocTop].size = g_spuMallocTbl[found].size - (u_long)size;
				g_spuMallocTbl[found].addr &= SPU_MALLOC_ADDR_MASK;
				g_spuMallocTbl[found].size = (u_long)size;
				return (long)g_spuMallocTbl[found].addr;
			} else {
				return -1;
			}
		} else {
			return -1;
		}
	} else {
		if ((u_long)size < g_spuMallocTbl[found].size && g_spuMallocTop < g_spuMallocMax) {
			ns = g_spuMallocTbl[found].size - (u_long)size;
			na = g_spuMallocTbl[found].addr + (u_long)size;
			g_spuMallocTbl[g_spuMallocTop + 1].addr = g_spuMallocTbl[g_spuMallocTop].addr;
			g_spuMallocTbl[g_spuMallocTop + 1].size = g_spuMallocTbl[g_spuMallocTop].size;
			g_spuMallocTbl[g_spuMallocTop].addr = na | SPU_MALLOC_FREE;
			g_spuMallocTbl[g_spuMallocTop].size = ns;
			g_spuMallocTop++;
		}
		g_spuMallocTbl[found].addr &= SPU_MALLOC_ADDR_MASK;
		g_spuMallocTbl[found].size = (u_long)size;
		return (long)g_spuMallocTbl[found].addr;
	}
}

/* 0x80039634 */
static long
_spu_split_block(int idx, long addr, long size)
{
	long gap;
	long rev_size;
	long rem, avail;
	u_long orig_addr = g_spuMallocTbl[idx].addr;
	u_long orig_size = g_spuMallocTbl[idx].size;

	gap = addr - (long)(orig_addr & SPU_MALLOC_ADDR_MASK);

	if (g_spuRevReserved == 0)
		rev_size = 0;
	else
		rev_size = (0x10000L - g_spuRevWorkAddr[g_spuRevAttr.mode]) << g_spuAddrShift;

	if ((orig_addr & SPU_MALLOC_TOP) != 0) {
		rem = (long)(orig_size - gap);
		avail = rem - rev_size;
	} else {
		rem = (long)(orig_size - gap);
		avail = rem;
	}

	if (avail < size)
		return -1;

	if ((orig_addr & SPU_MALLOC_TOP) != 0) {
		if (gap > 0) {
			if (g_spuMallocTop > g_spuMallocMax - 2)
				return -1;
			g_spuMallocTbl[g_spuMallocTop].addr &= SPU_MALLOC_ADDR_MASK;
			g_spuMallocTbl[g_spuMallocTop].addr |= SPU_MALLOC_FREE;
			g_spuMallocTbl[g_spuMallocTop].size = gap;
			g_spuMallocTop++;
			g_spuMallocTbl[g_spuMallocTop].addr = addr;
			g_spuMallocTbl[g_spuMallocTop].size = size;
		} else {
			if (g_spuMallocTop >= g_spuMallocMax)
				return -1;
			g_spuMallocTbl[g_spuMallocTop].addr &= SPU_MALLOC_ADDR_MASK;
			g_spuMallocTbl[g_spuMallocTop].size = size;
		}
		g_spuMallocTop++;
		g_spuMallocTbl[g_spuMallocTop].addr = ((orig_addr & SPU_MALLOC_ADDR_MASK) + gap + size) | SPU_MALLOC_TOP;
		g_spuMallocTbl[g_spuMallocTop].size = rem - size;
	} else if (gap > 0) {
		if (avail == size) {
			if (g_spuMallocTop > g_spuMallocMax - 2)
				return -1;
		} else {
			if (g_spuMallocTop >= g_spuMallocMax)
				return -1;
		}
		g_spuMallocTbl[idx].size = gap;
		g_spuMallocTbl[g_spuMallocTop + 1].addr = g_spuMallocTbl[g_spuMallocTop].addr;
		g_spuMallocTbl[g_spuMallocTop + 1].size = g_spuMallocTbl[g_spuMallocTop].size;
		g_spuMallocTbl[g_spuMallocTop].addr = addr;
		g_spuMallocTbl[g_spuMallocTop].size = size;
		g_spuMallocTop++;
		if (avail >= size) {
			g_spuMallocTbl[g_spuMallocTop + 1].addr = g_spuMallocTbl[g_spuMallocTop].addr;
			g_spuMallocTbl[g_spuMallocTop + 1].size = g_spuMallocTbl[g_spuMallocTop].size;
			g_spuMallocTbl[g_spuMallocTop].addr =
				((orig_addr & SPU_MALLOC_ADDR_MASK) + gap + size) | SPU_MALLOC_FREE;
			g_spuMallocTbl[g_spuMallocTop].size = avail - size;
			g_spuMallocTop++;
		}
	} else {
		if (size < avail) {
			if (g_spuMallocTop >= g_spuMallocMax)
				return -1;
		}
		g_spuMallocTbl[idx].addr &= SPU_MALLOC_ADDR_MASK;
		g_spuMallocTbl[idx].size = size;
		if (size < avail) {
			g_spuMallocTbl[g_spuMallocTop + 1].addr = g_spuMallocTbl[g_spuMallocTop].addr;
			g_spuMallocTbl[g_spuMallocTop + 1].size = g_spuMallocTbl[g_spuMallocTop].size;
			g_spuMallocTbl[g_spuMallocTop].addr = ((orig_addr & SPU_MALLOC_ADDR_MASK) + size) | SPU_MALLOC_FREE;
			g_spuMallocTbl[g_spuMallocTop].size = avail - size;
			g_spuMallocTop++;
		}
	}
	return addr;
}

/* 0x80039980 */
long
SpuMallocWithStartAddr(long addr, long size)
{
	int i;
	long rem;
	long ret;
	long a;
	long align_mask;
	long end;
	long pad2;
	long rev_size;

	align_mask = 1L << g_spuAddrShift;
	if (g_spuRevReserved == 0)
		rev_size = 0;
	else
		rev_size = (0x10000L - g_spuRevWorkAddr[g_spuRevAttr.mode]) << g_spuAddrShift;

	align_mask--;
	size += ((size & ~align_mask) ? align_mask : 0);
	size >>= g_spuAddrShift;
	size <<= g_spuAddrShift;

	a = addr;
	a += ((addr & ~align_mask) ? align_mask : 0);
	a >>= g_spuAddrShift;
	a <<= g_spuAddrShift;

	if (a < 0x1000)
		return -1;

	end = a + size;
	if (end > (long)(0x10000L << g_spuAddrShift) - rev_size)
		return -1;

	if ((g_spuMallocTbl[0].addr & SPU_MALLOC_TOP) != 0) {
		rem = (long)g_spuMallocTbl[0].size - a - size + 0x1000;
		if (a > 0x1000) {
			if (g_spuMallocTop > g_spuMallocMax - 2)
				return -1;
			g_spuMallocTbl[1].addr = a;
			g_spuMallocTbl[1].size = size;
			g_spuMallocTbl[0].addr = SPU_MALLOC_FREE | 0x1000;
			g_spuMallocTbl[0].size = a - 0x1000;
			g_spuMallocTbl[2].addr = end | SPU_MALLOC_TOP;
			g_spuMallocTbl[2].size = rem;
			g_spuMallocTop = 2;
		} else {
			if (g_spuMallocTop >= g_spuMallocMax)
				return -1;
			g_spuMallocTbl[0].addr = a;
			g_spuMallocTbl[0].size = size;
			g_spuMallocTbl[1].addr = end | SPU_MALLOC_TOP;
			g_spuMallocTbl[1].size = rem;
			g_spuMallocTop = 1;
		}
		return a;
	}

	_spu_gc_spu();

	i = 0;
	for (;;) {
		if ((g_spuMallocTbl[i].addr & SPU_MALLOC_FREE) != 0) {
			if ((u_long)a >= (g_spuMallocTbl[i].addr & SPU_MALLOC_ADDR_MASK)) {
				if ((u_long)a >= (g_spuMallocTbl[i].addr & SPU_MALLOC_ADDR_MASK) + g_spuMallocTbl[i].size &&
				    (g_spuMallocTbl[i + 1].addr & SPU_MALLOC_TOP) == 0) {
					i++;
					continue;
				}
				rem = (long)(g_spuMallocTbl[i].size - (a - (g_spuMallocTbl[i].addr & SPU_MALLOC_ADDR_MASK)));
				if (rem < size) {
					i++;
					continue;
				}
				ret = _spu_split_block(i, a, size);
				break;
			} else {
				rem = (long)g_spuMallocTbl[i].size;
				if (rem < size) {
					i++;
					continue;
				}
				ret = _spu_split_block(i, g_spuMallocTbl[i].addr & SPU_MALLOC_ADDR_MASK, size);
				break;
			}
		} else if ((g_spuMallocTbl[i].addr & SPU_MALLOC_TOP) == 0) {
			i++;
			continue;
		} else {
			rem = (long)(g_spuMallocTbl[i].size - rev_size);
			if (rem < size)
				return -1;
			ret = _spu_split_block(i, g_spuMallocTbl[i].addr & SPU_MALLOC_ADDR_MASK, size);
			break;
		}
	}
	return ret;
}

/* 0x80039CB8 */
int
_spu_is_in_malloc(u_long addr)
{
	int i;

	for (i = 0; ; i++) {
		if ((g_spuMallocTbl[i].addr & SPU_MALLOC_FREE) != 0)
			continue;
		if ((g_spuMallocTbl[i].addr & SPU_MALLOC_TOP) != 0)
			break;
		if (addr <= (g_spuMallocTbl[i].addr & SPU_MALLOC_ADDR_MASK))
			return 1;
		if (addr < (g_spuMallocTbl[i].addr & SPU_MALLOC_ADDR_MASK) + g_spuMallocTbl[i].size)
			return 1;
	}
	return 0;
}

/* 0x80039D40 */
void
SpuFree(u_long addr)
{
	int i;
	u_long a = addr;

	for (i = 0; i < g_spuMallocMax; i++) {
		if ((g_spuMallocTbl[i].addr & SPU_MALLOC_TOP) != 0)
			break;
		if (a == g_spuMallocTbl[i].addr) {
			g_spuMallocTbl[i].addr |= SPU_MALLOC_FREE;
			break;
		}
	}
	_spu_gc_spu();
}

/* 0x80039DB4 */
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
