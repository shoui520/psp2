/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC03910..0xBFC03950)
 * VBlank polling wait helper (compiled with cc2.11 -EL -O2 -G 0).
 */

static volatile unsigned int *g_istatReg = (volatile unsigned int *)0x1f801070;

void
wait_vblank()
{
	volatile unsigned int *reg = g_istatReg;

	while ((*reg & 1) == 0)
		;
	*reg = ~1;
}
