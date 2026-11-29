/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC01A60..0xBFC01A90)
 * POST diagnostic LED write helper (compiled with cc2.11 -EL -O2 -G 0).
 */

extern void wbflush();

void
post_status(code)
	unsigned char code;
{
	*(volatile unsigned char *)0x1f802041 = code;
	wbflush();
}
