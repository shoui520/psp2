/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC02F20..0xBFC03190)
 * Quicksort implementation: qsort (compiled with cc2.11 -EL -O2 -G 0).
 */

extern unsigned char *malloc();
extern void free();
extern unsigned char *memcpy();

static unsigned char *g_qsortBase;
static unsigned char *g_qsortTemp;

static void qsort_swap();

static void
qsort_partition(left, right, width, cmp)
	int left;
	int right;
	int width;
	int (*cmp)();
{
	register int i;
	register int j;
	int pivot = right;

	if (left < right) {
		qsort_swap((left + right) / 2, right, width);
		i = left - 1;
		j = right;
		while (i < j) {
			do {
				i++;
			} while ((*cmp)(g_qsortBase + width * i, g_qsortBase + width * pivot) < 0 && i < j);
			do {
				j--;
			} while (i < j && (*cmp)(g_qsortBase + width * j, g_qsortBase + width * pivot) > 0);
			if (i < j)
				qsort_swap(i, j, width);
		}
		qsort_swap(right, i, width);
		qsort_partition(left, i - 1, width, cmp);
		qsort_partition(i + 1, right, width, cmp);
	}
}

void
qsort(base, count, width, cmp)
	unsigned char *base;
	int count;
	int width;
	int (*cmp)();
{
	g_qsortBase = base;
	g_qsortTemp = malloc(width);
	if (g_qsortTemp == 0)
		return;
	qsort_partition(0, count - 1, width, cmp);
	free(g_qsortTemp);
}

static void
qsort_swap(idx_a, idx_b, width)
	int idx_a;
	int idx_b;
	int width;
{
	unsigned char *ptr_a;
	unsigned char *ptr_b;

	ptr_a = g_qsortBase + width * idx_a;
	ptr_b = g_qsortBase + width * idx_b;
	memcpy(g_qsortTemp, ptr_a, width);
	memcpy(ptr_a, ptr_b, width);
	memcpy(ptr_b, g_qsortTemp, width);
}
