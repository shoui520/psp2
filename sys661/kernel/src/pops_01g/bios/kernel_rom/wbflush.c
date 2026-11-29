/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC03990..0xBFC039B0)
 * Write-buffer flush helper: wbflush (compiled with cc2.11 -EL -O2 -G 0).
 */

extern unsigned int g_wbflushWord;

void
wbflush()
{
	volatile unsigned int *p = &g_wbflushWord;

	*p = 0;
	*p = 0;
	*p = 0;
	*p = 0;
}
