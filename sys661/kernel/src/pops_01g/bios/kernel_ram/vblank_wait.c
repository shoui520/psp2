/*
 * PlayStation 1 System ROM (Kernel RAM 0x00004390..0x000043D0)
 * Busy-wait for VBlank interrupt flag (compiled with cc2.11 -EL -O2 -G 0).
 */

struct irq_regs {
	volatile unsigned int stat;
	volatile unsigned int mask;
};

static struct irq_regs *g_vblankIrq = (struct irq_regs *)0x1f801070;

void
wait_vblank_irq()
{
	while ((g_vblankIrq->stat & 1) == 0)
		;
	g_vblankIrq->stat = ~1;
}
