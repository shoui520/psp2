/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC04610..0xBFC04850)
 * Kernel control-block table allocators: ExCB, EvCB, PCB/TCB
 * (compiled with cc2.11 -EL -O2 -G 0).
 */

extern void *sys_alloc_kernel_mem();
extern void bzero();
extern int printf();

struct SysTableDesc {
	void *base;
	unsigned int size;
};

struct EvCB {
	unsigned int desc;
	unsigned int status;
	unsigned int spec;
	unsigned int mode;
	void (*handler)();
	unsigned int fhandler[2];
};

struct TCB {
	unsigned int status;
	unsigned int pad[47];
};

extern struct SysTableDesc g_excbDesc;
extern struct SysTableDesc g_pcbDesc;
extern struct SysTableDesc g_tcbDesc;
extern struct SysTableDesc g_evcbDesc;

unsigned int
sys_init_excb(count)
	unsigned int count;
{
	void *buf;

	count *= 8;
	buf = sys_alloc_kernel_mem(count);
	if (buf == 0)
		return 0;
	bzero(buf, count);
	g_excbDesc.base = buf;
	g_excbDesc.size = count;
	return count;
}

unsigned int
sys_init_evcb(count)
	unsigned int count;
{
	unsigned int n;
	struct EvCB *base;
	struct EvCB *p;
	struct EvCB *end;

	printf("\nConfiguration : EvCB\t0x%02x\t\t", count);
	n = count;
	count *= sizeof(struct EvCB);
	base = (struct EvCB *)sys_alloc_kernel_mem(count);
	if (base == 0)
		return 0;
	g_evcbDesc.size = count;
	g_evcbDesc.base = base;
	end = base + n;
	for (p = base; p < end; p++)
		p->status = 0;
	return count;
}

unsigned int
sys_init_tcb(processes, threads)
	unsigned int processes;
	unsigned int threads;
{
	unsigned int n_proc;
	unsigned int n_tcb;
	struct TCB **pcb_base;
	struct TCB *tcb_base;
	struct TCB **pp;
	struct TCB *tp;
	struct TCB *tcb_end;

	printf("TCB\t0x%02x\n", threads);
	n_proc = processes;
	processes *= sizeof(struct TCB *);
	g_pcbDesc.size = processes;
	n_tcb = threads;
	threads *= sizeof(struct TCB);
	g_tcbDesc.size = threads;
	pcb_base = (struct TCB **)sys_alloc_kernel_mem(processes);
	if (pcb_base == 0)
		return 0;
	tcb_base = (struct TCB *)sys_alloc_kernel_mem(threads);
	if (tcb_base == 0)
		return 0;
	for (pp = pcb_base; pp < pcb_base + n_proc; pp++)
		*pp = 0;
	tcb_end = tcb_base + n_tcb;
	for (tp = tcb_base; tp < tcb_end; tp++)
		tp->status = 0x1000;
	tcb_base[0].status = 0x4000;
	pcb_base[0] = tcb_base;
	g_pcbDesc.base = pcb_base;
	g_tcbDesc.base = tcb_base;
	return processes + threads;
}
