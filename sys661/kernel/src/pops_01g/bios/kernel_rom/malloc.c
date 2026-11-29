/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC01B80..0xBFC02200)
 * Dynamic heap allocator: InitHeap, malloc, free, realloc, calloc
 * (compiled with cc2.11 -EL -O2 -G 0).
 */

extern void bcopy();
extern void bzero();

static unsigned int *g_heapCur;
static unsigned int g_heapSize;
static unsigned int *g_heapEnd;
static int g_heapInited;
unsigned int *g_heapHead;
unsigned int *g_heapRover;

#define HEAP_END_MARK ((unsigned int)-2)
#define HEAP_FREE_BIT 1

static int
heap_grow(size)
	unsigned int size;
{
	unsigned int hi;
	unsigned int lo;
	int chunk;
	unsigned int avail;

	if (size != 0) {
		if (g_heapSize >= size) {
			hi = g_heapSize;
			lo = size;
		} else {
			hi = size;
			lo = g_heapSize;
		}
		avail = (g_heapEnd - g_heapCur) * 4 - 4;
		if (avail >= hi) {
			chunk = hi;
		} else if (avail >= lo) {
			chunk = lo;
		} else {
			return -1;
		}
	} else {
		if (g_heapCur >= g_heapEnd)
			return -1;
		chunk = 0;
	}
	g_heapCur[chunk / 4] = HEAP_END_MARK;
	g_heapCur[-1] = chunk | HEAP_FREE_BIT;
	g_heapCur += (chunk + 4) / 4;
	return 0;
}

static unsigned int *
heap_resize_in_place(ptr, size)
	unsigned int *ptr;
	int size;
{
	unsigned int *hdr;
	unsigned int *next;
	unsigned int cur_size;
	unsigned int need;
	unsigned int *ret;

	size++;
	size++;
	size++;
	size &= ~3;
	hdr = ptr - 1;
	if (*hdr == HEAP_END_MARK)
		return 0;
	ret = ptr;
	if ((*hdr & ~HEAP_FREE_BIT) < size) {
		next = hdr;
		cur_size = *hdr & ~HEAP_FREE_BIT;
		do {
			next = next + (*next >> 2) + 1;
			if (*next != HEAP_END_MARK && (*next & HEAP_FREE_BIT) == 0)
				break;
			if (*next == HEAP_END_MARK) {
				need = size - cur_size;
				if ((unsigned int)((g_heapEnd - next) - 4) < need)
					break;
				next[need >> 2] = HEAP_END_MARK;
				*next = need | HEAP_FREE_BIT;
			}
			*hdr += *next & ~HEAP_FREE_BIT;
			cur_size += *next & ~HEAP_FREE_BIT;
		} while (cur_size < size);
	}
	if (size < (*hdr & ~3)) {
		next = hdr + (size / 4);
		next[1] = (*hdr & ~HEAP_FREE_BIT) - size - 4;
		next[1] |= HEAP_FREE_BIT;
		*hdr = size | (*hdr & HEAP_FREE_BIT);
	} else if ((*hdr & ~HEAP_FREE_BIT) < size) {
		ret = 0;
	}
	return ret;
}

void
InitHeap(addr, size)
	unsigned int *addr;
	unsigned int size;
{
	g_heapCur = addr;
	*addr = 0;
	g_heapEnd = addr + (size >> 2) + 1;
	g_heapSize = size;
	g_heapInited = 0;
}

unsigned int *
malloc(size)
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
	if (!g_heapInited) {
		if (g_heapCur >= g_heapEnd)
			return 0;
		*g_heapCur = HEAP_END_MARK;
		g_heapRover = g_heapCur;
		g_heapCur++;
		if (heap_grow(size) != 0)
			return 0;
		g_heapHead = g_heapRover;
		g_heapInited = 1;
	}
	while (1) {
		if (*g_heapRover & HEAP_FREE_BIT) {
			if (*g_heapRover == (size | HEAP_FREE_BIT)) {
				*g_heapRover &= ~HEAP_FREE_BIT;
				break;
			}
			if (*g_heapRover > (size | HEAP_FREE_BIT)) {
				g_heapRover[size / 4 + 1] = *g_heapRover - size - 4;
				*g_heapRover = size;
				break;
			}
			if (*g_heapRover < size) {
				next = g_heapRover + (*g_heapRover >> 2) + 1;
				if (*next == HEAP_END_MARK) {
					if (--wraps <= 0) {
						if (heap_grow(size) != 0)
							return 0;
					} else {
						g_heapRover = g_heapHead;
					}
				} else if (*next & HEAP_FREE_BIT) {
					*g_heapRover = *g_heapRover + (*next & ~HEAP_FREE_BIT) + 4;
				} else {
					g_heapRover = next;
				}
			}
		} else {
			if (*g_heapRover != HEAP_END_MARK) {
				g_heapRover += (*g_heapRover >> 2) + 1;
			} else {
				if (--wraps <= 0) {
					rc = heap_grow(size);
					if (rc != 0)
						return (unsigned int *)rc;
				} else {
					g_heapRover = g_heapHead;
				}
			}
		}
	}
	return g_heapRover + 1;
}

void
free(ptr)
	unsigned int *ptr;
{
	ptr[-1] |= HEAP_FREE_BIT;
}

unsigned int *
realloc(ptr, size)
	unsigned int *ptr;
	unsigned int size;
{
	unsigned int *new_ptr;

	if (ptr == 0) {
		new_ptr = malloc(size);
	} else if (size == 0) {
		free(ptr);
	} else {
		new_ptr = heap_resize_in_place(ptr, size);
		if (new_ptr == 0) {
			new_ptr = malloc(size);
			if (new_ptr != 0) {
				bcopy(ptr, new_ptr, size);
				free(ptr);
			}
		}
	}
	return new_ptr;
}

unsigned int *
calloc(nmemb, size)
	unsigned int nmemb;
	unsigned int size;
{
	unsigned int *ptr;

	ptr = malloc(size * nmemb);
	if (ptr == 0)
		return 0;
	bzero(ptr, size * nmemb);
	return ptr;
}
