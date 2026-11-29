/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC018E0..0xBFC01920)
 * Console printf wrapper (compiled with cc2.11 -EL -O2 -G 0).
 */

extern int doprnt();

int
printf(fmt, a1, a2, a3)
	char *fmt;
	int a1;
	int a2;
	int a3;
{
	int *ap = (int *)&fmt + 1;

	ap[0] = a1;
	ap[1] = a2;
	ap[2] = a3;
	return doprnt(1, fmt, ap);
}
