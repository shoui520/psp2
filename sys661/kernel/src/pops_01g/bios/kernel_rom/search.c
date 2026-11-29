/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC02D20..0xBFC02EA0)
 * Search routines: lsearch, bsearch (compiled with cc2.11 -EL -O2 -G 0).
 */

unsigned char *
lsearch(key, base, count, width, cmp)
	unsigned char *key;
	register unsigned char *base;
	register int count;
	int width;
	int (*cmp)();
{
	while (count >= 0) {
		if ((*cmp)(key, base) == 0)
			return base;
		base += width;
		count--;
	}
	return 0;
}

unsigned char *
bsearch(key, base, count, width, cmp)
	unsigned char *key;
	unsigned char *base;
	int count;
	int width;
	int (*cmp)();
{
	register int lo = 0;
	register int hi = count;
	register int mid;
	unsigned char *elem;

	while (lo < hi) {
		mid = (lo + hi) / 2;
		if ((*cmp)(base + width * lo, key) < 0)
			lo = mid + 1;
		else
			hi = mid;
	}
	elem = base + width * lo;
	if ((*cmp)(elem, key) == 0)
		return elem;
	return 0;
}
