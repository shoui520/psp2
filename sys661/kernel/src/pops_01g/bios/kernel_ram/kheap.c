/*
 * PlayStation 1 System ROM (Kernel RAM 0x00001030..0x00001420)
 * Kernel heap allocator: SysInitMemory, alloc_kernel_memory, free_kernel_memory
 * (compiled with cc2.11 -EL -O2 -G 0).
 */

static unsigned int *g_kheapCur;
static unsigned int g_kheapSize;
static unsigned int *g_kheapEnd;
static int g_kheapInited = 0;
extern unsigned int *g_kheapHead;
extern unsigned int *g_kheapRover;

#define HEAP_END_MARK ((unsigned int)-2)
#define HEAP_FREE_BIT 1

static int
kheap_grow(size)
	unsigned int size;
{
	unsigned int hi;
	unsigned int lo;
	int chunk;
	unsigned int avail;

	if (size != 0) {
		if (g_kheapSize >= size) {
			hi = g_kheapSize;
			lo = size;
		} else {
			hi = size;
			lo = g_kheapSize;
		}
		avail = (g_kheapEnd - g_kheapCur) * 4 - 4;
		if (avail >= hi) {
			chunk = hi;
		} else if (avail >= lo) {
			chunk = lo;
		} else {
			return -1;
		}
	} else {
		if (g_kheapCur >= g_kheapEnd)
			return -1;
		chunk = 0;
	}
	g_kheapCur[chunk / 4] = HEAP_END_MARK;
	g_kheapCur[-1] = chunk | HEAP_FREE_BIT;
	g_kheapCur += (chunk + 4) / 4;
	return 0;
}

void
SysInitMemory(addr, size)
	unsigned int *addr;
	unsigned int size;
{
	g_kheapCur = addr;
	*addr = 0;
	g_kheapEnd = addr + (size >> 2) + 1;
	g_kheapSize = size;
	g_kheapInited = 0;
}

unsigned int *
alloc_kernel_memory(size)
	int size;
{
	int wraps;
	unsigned int *next;
	int rc;

	wraps = 2;
	size++;
	size++;
	size++;
	size &= ~3;
	if (!g_kheapInited) {
		if (g_kheapCur >= g_kheapEnd)
			return 0;
		*g_kheapCur = HEAP_END_MARK;
		g_kheapRover = g_kheapCur;
		g_kheapCur++;
		if (kheap_grow(size) != 0)
			return 0;
		g_kheapHead = g_kheapRover;
		g_kheapInited = 1;
	}
	while (1) {
		if (*g_kheapRover & HEAP_FREE_BIT) {
			if (*g_kheapRover == (size | HEAP_FREE_BIT)) {
				*g_kheapRover &= ~HEAP_FREE_BIT;
				break;
			}
			if (*g_kheapRover > (size | HEAP_FREE_BIT)) {
				g_kheapRover[size / 4 + 1] = *g_kheapRover - size - 4;
				*g_kheapRover = size;
				break;
			}
			if (*g_kheapRover < size) {
				next = g_kheapRover + (*g_kheapRover >> 2) + 1;
				if (*next == HEAP_END_MARK) {
					if (--wraps <= 0) {
						if (kheap_grow(size) != 0)
							return 0;
					} else {
						g_kheapRover = g_kheapHead;
					}
				} else if (*next & HEAP_FREE_BIT) {
					*g_kheapRover += (*next & ~HEAP_FREE_BIT) + 4;
				} else {
					g_kheapRover = next;
				}
			}
		} else if (*g_kheapRover != HEAP_END_MARK) {
			g_kheapRover = g_kheapRover + (*g_kheapRover >> 2) + 1;
		} else {
			if (--wraps <= 0) {
				rc = kheap_grow(size);
				if (rc != 0)
					return (unsigned int *)rc;
			} else {
				g_kheapRover = g_kheapHead;
			}
		}
	}
	return g_kheapRover + 1;
}

void
free_kernel_memory(ptr)
	unsigned int *ptr;
{
	ptr[-1] |= HEAP_FREE_BIT;
}
