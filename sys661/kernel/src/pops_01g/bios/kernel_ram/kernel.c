/*
 * PlayStation 1 System ROM (Kernel RAM 0x00001420..0x000027C0)
 * Interrupt chains, root counters, syscall exception dispatch, events,
 * threads, internal bcopy/bzero, default IRQ handler, and write-buffer flush
 * (compiled with cc2.11 -EL -O2 -G 0).
 */

extern void ReturnFromException();
extern void SystemErrorUnresolvedException();
extern void do_syscall();

struct sys_desc {
	void *base;
	unsigned int size;
};

struct intrp {
	struct intrp *next;
	int (*handler)();
	int (*verifier)();
	int pad;
};

struct irq_regs {
	volatile unsigned int stat;
	volatile unsigned int mask;
};

struct rcnt_reg {
	volatile unsigned short count;
	unsigned short pad0;
	volatile unsigned short mode;
	unsigned short pad1;
	volatile unsigned short target;
	unsigned short pad2;
	unsigned int pad3;
};

struct evcb {
	unsigned int class_id;
	unsigned int status;
	unsigned int spec;
	unsigned int mode;
	void (*func)();
	int pad[2];
};

struct tcb {
	int status;
	int reserved;
	unsigned int regs[32];
	unsigned int epc;
	unsigned int hi;
	unsigned int lo;
	unsigned int sr;
	unsigned int cause;
	unsigned int pad[9];
};

extern struct sys_desc g_excbDesc;
extern struct sys_desc g_pcbDesc;
extern struct sys_desc g_tcbDesc;
extern struct sys_desc g_evcbDesc;

#define EXCB_DESC (&g_excbDesc)
#define PCB_DESC  (&g_pcbDesc)
#define TCB_DESC  (&g_tcbDesc)
#define EVCB_DESC (&g_evcbDesc)

static int rcnt0_verifier();
static int rcnt1_verifier();
static int rcnt2_verifier();
static int vblank_verifier();
static int rcnt0_handler();
static int rcnt1_handler();
static int rcnt2_handler();
static int vblank_handler();
static int syscall_verifier();
static int def_int_handler();
void kram_wbflush();
void DeliverEvent();

/* .data (0x6d40..0x6dc0) */
static struct irq_regs *g_irqRegs = (struct irq_regs *)0x1f801070;
static struct rcnt_reg *g_rcntRegs = (struct rcnt_reg *)0x1f801100;
static unsigned int g_rcntIrqBits[4] = { 0x10, 0x20, 0x40, 0x01 };

static struct intrp g_rcntIntRP[4] = {
	{ 0, rcnt0_handler, rcnt0_verifier, 0 },
	{ 0, rcnt1_handler, rcnt1_verifier, 0 },
	{ 0, rcnt2_handler, rcnt2_verifier, 0 },
	{ 0, vblank_handler, vblank_verifier, 0 },
};

static struct intrp g_defIntRP = { 0, 0, def_int_handler, 0 };
static struct intrp g_syscallIntRP = { 0, 0, syscall_verifier, 0 };

/* COMMON (0x8600..0x8640) */
extern int g_rcntAutoClear[4];
extern int g_irqAutoAck[11];
extern volatile int g_wbflushDummy;

int
SysEnqIntRP(prio, rp)
	int prio;
	struct intrp *rp;
{
	struct intrp **head;
	struct intrp *old;

	head = (struct intrp **)((char *)EXCB_DESC->base + prio * 8);
	old = *head;
	*head = rp;
	rp->next = old;
	return 0;
}

struct intrp *
SysDeqIntRP(prio, rp)
	int prio;
	struct intrp *rp;
{
	struct intrp *cur;
	struct intrp *prev;

	{
		struct intrp **head;

		head = (struct intrp **)((char *)EXCB_DESC->base + prio * 8);
		cur = *head;
		if (cur == 0)
			return 0;
		if (cur == rp) {
			*head = cur->next;
			return cur;
		}
	}
	if (cur->next == 0)
		return 0;
	while (cur != rp && cur->next != 0) {
		prev = cur;
		cur = cur->next;
	}
	if (cur == rp) {
		prev->next = cur->next;
		return cur;
	}
	return 0;
}

void
EnqueueTimerAndVblankIrqs(prio)
	int prio;
{
	int i;
	struct rcnt_reg *reg;

	reg = g_rcntRegs;
	g_irqRegs->mask &= ~0x71;
	kram_wbflush();
	for (i = 0; i < 4; i++) {
		g_rcntAutoClear[i] = 1;
		SysEnqIntRP(prio, &g_rcntIntRP[i]);
	}
	for (i = 0; i < 3; i++) {
		reg->mode = 0;
		kram_wbflush();
		reg->target = 0;
		reg->count = 0;
		kram_wbflush();
		reg++;
	}
}

int
ChangeClearRCnt(t, flag)
	int t;
	int flag;
{
	int old;

	old = g_rcntAutoClear[t];
	g_rcntAutoClear[t] = flag;
	return old;
}

int
SetRCnt(spec, target, mode)
	int spec;
	unsigned short target;
	int mode;
{
	struct rcnt_reg *reg;
	int hw_mode;

	spec &= 0xffff;
	if (spec >= 3)
		return 0;
	reg = &g_rcntRegs[spec];
	reg->mode = 0;
	reg->target = target;
	hw_mode = 0x48;
	if (spec == 0xf2000000 || (spec == 0xf2000000 | 1)) {
		if (mode & 0x10)
			hw_mode = 0x49;
		if (!(mode & 0x01))
			hw_mode |= 0x100;
	} else if (spec == 0xf2000000 | 2) {
		if (!(mode & 0x01))
			hw_mode = 0x248;
	}
	if (mode & 0x1000)
		hw_mode |= 0x10;
	reg->mode = hw_mode;
	return 1;
}

int
GetRCnt(spec)
	int spec;
{
	spec &= 0xffff;
	if (spec >= 3)
		return 0;
	return g_rcntRegs[spec].count;
}

int
StartRCnt(spec)
	int spec;
{
	spec &= 0xffff;
	g_irqRegs->mask |= g_rcntIrqBits[spec];
	if (spec >= 3)
		return 0;
	return 1;
}

int
StopRCnt(spec)
	int spec;
{
	spec &= 0xffff;
	g_irqRegs->mask &= ~g_rcntIrqBits[spec];
	return 1;
}

int
ResetRCnt(spec)
	int spec;
{
	spec &= 0xffff;
	if (spec >= 3)
		return 0;
	g_rcntRegs[spec].count = 0;
	return 1;
}

static int
rcnt0_verifier()
{
	if ((g_irqRegs->mask & 0x10) == 0 || (g_irqRegs->stat & 0x10) == 0)
		return 0;
	DeliverEvent(0xf2000000, 0x0002);
	return 1;
}

static int
rcnt1_verifier()
{
	if ((g_irqRegs->mask & 0x20) == 0 || (g_irqRegs->stat & 0x20) == 0)
		return 0;
	DeliverEvent(0xf2000001, 0x0002);
	return 1;
}

static int
rcnt2_verifier()
{
	if ((g_irqRegs->mask & 0x40) == 0 || (g_irqRegs->stat & 0x40) == 0)
		return 0;
	DeliverEvent(0xf2000002, 0x0002);
	return 1;
}

static int
vblank_verifier()
{
	if ((g_irqRegs->mask & 0x01) == 0 || (g_irqRegs->stat & 0x01) == 0)
		return 0;
	DeliverEvent(0xf2000003, 0x0002);
	return 1;
}

static int
rcnt0_handler()
{
	if (g_rcntAutoClear[0]) {
		g_irqRegs->stat = ~0x10;
		ReturnFromException();
	}
}

static int
rcnt1_handler()
{
	if (g_rcntAutoClear[1]) {
		g_irqRegs->stat = ~0x20;
		ReturnFromException();
	}
}

static int
rcnt2_handler()
{
	if (g_rcntAutoClear[2]) {
		g_irqRegs->stat = ~0x40;
		ReturnFromException();
	}
}

static int
vblank_handler()
{
	if (g_rcntAutoClear[3]) {
		g_irqRegs->stat = ~0x01;
		ReturnFromException();
	}
}

static int
syscall_verifier()
{
	struct tcb **pcb;
	struct tcb *tcb;

	pcb = (struct tcb **)PCB_DESC->base;
	tcb = *pcb;
	switch (tcb->cause & 0x3c) {
	case 0:
		return 0;
	case 0x20:
		tcb->epc += 4;
		switch (tcb->regs[4]) {
		case 0:
			break;
		case 1:
			if ((tcb->sr & 0x404) == 0x404)
				tcb->regs[2] = 1;
			else
				tcb->regs[2] = 0;
			tcb->sr &= ~0x404;
			break;
		case 2:
			tcb->sr |= 0x404;
			break;
		case 3:
			*pcb = (struct tcb *)tcb->regs[5];
			tcb->regs[2] = 1;
			break;
		default:
			DeliverEvent(0xf0000010, 0x4000);
			break;
		}
		ReturnFromException();
	}
	DeliverEvent(0xf0000010, 0x1000);
	SystemErrorUnresolvedException();
}

void
EnqueueSyscallHandler(prio)
	int prio;
{
	SysEnqIntRP(prio, &g_syscallIntRP);
}

void
DeliverEvent(class_id, spec)
	unsigned int class_id;
	unsigned int spec;
{
	struct evcb *ev;
	struct evcb *end;

	end = (struct evcb *)EVCB_DESC->base + (EVCB_DESC->size / sizeof(struct evcb));
	for (ev = (struct evcb *)EVCB_DESC->base; ev < end; ev++) {
		if (ev->status == 0x2000 && ev->class_id == class_id && ev->spec == spec) {
			if (ev->mode == 0x2000) {
				ev->status = 0x4000;
			} else if (ev->mode == 0x1000 && ev->func != 0) {
				ev->func();
			}
		}
	}
}

void
UnDeliverEvent(class_id, spec)
	unsigned int class_id;
	unsigned int spec;
{
	struct evcb *end;
	struct evcb *ev;

	ev = (struct evcb *)EVCB_DESC->base;
	end = ev + (EVCB_DESC->size / sizeof(struct evcb));
	for (; ev < end; ev++) {
		if (ev->status == 0x4000 && ev->class_id == class_id && ev->spec == spec
		    && ev->mode == 0x2000) {
			ev->status = 0x2000;
		}
	}
}

int
get_free_EvCB_slot()
{
	struct evcb *ev;
	struct evcb *end;

	end = (struct evcb *)EVCB_DESC->base + (EVCB_DESC->size / sizeof(struct evcb));
	for (ev = (struct evcb *)EVCB_DESC->base; ev < end; ev++) {
		if (ev->status == 0)
			return ev - (struct evcb *)EVCB_DESC->base;
	}
	return -1;
}

int
OpenEvent(class_id, spec, mode, func)
	unsigned int class_id;
	unsigned int spec;
	unsigned int mode;
	void (*func)();
{
	struct evcb *ev;
	int slot;

	ev = (struct evcb *)EVCB_DESC->base;
	slot = get_free_EvCB_slot();
	if (slot == -1)
		return -1;
	ev += slot;
	ev->class_id = class_id;
	ev->spec = spec;
	ev->mode = mode;
	ev->func = func;
	ev->status = 0x1000;
	return slot | 0xf1000000;
}

int
CloseEvent(event)
	int event;
{
	struct evcb *base;

	event &= 0xffff;
	base = (struct evcb *)EVCB_DESC->base;
	base[event].status = 0;
	return 1;
}

int
WaitEvent(event)
	int event;
{
	volatile struct evcb *ev;

	event &= 0xffff;
	ev = (volatile struct evcb *)EVCB_DESC->base + event;
	if (ev->status == 0x4000) {
		ev->status = 0x2000;
		return 1;
	}
	if (ev->status != 0x2000)
		return 0;
	while (ev->status != 0x4000)
		;
	ev->status = 0x2000;
	return 1;
}

int
TestEvent(event)
	int event;
{
	struct evcb *ev;

	event &= 0xffff;
	ev = (struct evcb *)EVCB_DESC->base + event;
	if (ev->status == 0x4000) {
		ev->status = 0x2000;
		return 1;
	}
	return 0;
}

int
EnableEvent(event)
	int event;
{
	struct evcb *ev;

	event &= 0xffff;
	ev = (struct evcb *)EVCB_DESC->base + event;
	if (ev->status != 0)
		ev->status = 0x2000;
	return 1;
}

int
DisableEvent(event)
	int event;
{
	struct evcb *ev;

	event &= 0xffff;
	ev = (struct evcb *)EVCB_DESC->base + event;
	if (ev->status != 0)
		ev->status = 0x1000;
	return 1;
}

int
get_free_TCB_slot()
{
	struct tcb *tcb;
	struct tcb *end;

	end = (struct tcb *)TCB_DESC->base + (TCB_DESC->size / sizeof(struct tcb));
	for (tcb = (struct tcb *)TCB_DESC->base; tcb < end; tcb++) {
		if (tcb->status == 0x1000)
			return tcb - (struct tcb *)TCB_DESC->base;
	}
	return -1;
}

int
OpenTh(pc, sp, gp)
	unsigned int pc;
	unsigned int sp;
	unsigned int gp;
{
	int slot;
	struct tcb *tcb;

	tcb = (struct tcb *)TCB_DESC->base;
	slot = get_free_TCB_slot();
	if (slot == -1)
		return -1;
	tcb += slot;
	tcb->status = 0x4000;
	tcb->reserved = 0x1000;
	tcb->epc = pc;
	tcb->regs[29] = sp;
	tcb->regs[30] = sp;
	tcb->regs[28] = gp;
	return slot | 0xff000000;
}

int
CloseTh(th)
	int th;
{
	struct tcb *base;

	th &= 0xffff;
	base = (struct tcb *)TCB_DESC->base;
	base[th].status = 0x1000;
	return 1;
}

void
ChangeTh(th)
	int th;
{
	struct tcb *tcb;

	th &= 0xffff;
	tcb = (struct tcb *)TCB_DESC->base + th;
	do_syscall(3, tcb);
}

unsigned char *
kram_bcopy(src, dst, len)
	unsigned char *src;
	unsigned char *dst;
	int len;
{
	unsigned char *orig;

	if (src == 0)
		return 0;
	orig = src;
	while (len > 0) {
		*dst++ = *src++;
		len--;
	}
	return orig;
}

char *
kram_bzero(dst, len)
	char *dst;
	int len;
{
	char *orig;

	if (dst == 0 || len <= 0)
		return 0;
	orig = dst;
	while (len > 0) {
		*dst++ = 0;
		len--;
	}
	return orig;
}

int
def_int_handler_unused()
{
	int i;
	unsigned int ack;

	if (g_irqRegs->mask & g_irqRegs->stat & 0x004)
		DeliverEvent(0xf0000003, 0x1000);
	if (g_irqRegs->mask & g_irqRegs->stat & 0x200)
		DeliverEvent(0xf0000009, 0x1000);
	if (g_irqRegs->mask & g_irqRegs->stat & 0x002)
		DeliverEvent(0xf0000002, 0x1000);
	if (g_irqRegs->mask & g_irqRegs->stat & 0x400)
		DeliverEvent(0xf000000a, 0x1000);
	if (g_irqRegs->mask & g_irqRegs->stat & 0x100)
		DeliverEvent(0xf000000b, 0x1000);
	if (g_irqRegs->mask & g_irqRegs->stat & 0x001)
		DeliverEvent(0xf0000001, 0x1000);
	if (g_irqRegs->mask & g_irqRegs->stat & 0x010)
		DeliverEvent(0xf0000005, 0x1000);
	if (g_irqRegs->mask & g_irqRegs->stat & 0x020)
		DeliverEvent(0xf0000006, 0x1000);
	if (g_irqRegs->mask & g_irqRegs->stat & 0x040)
		DeliverEvent(0xf0000006, 0x1000);
	if (g_irqRegs->mask & g_irqRegs->stat & 0x080)
		DeliverEvent(0xf0000008, 0x1000);
	if (g_irqRegs->mask & g_irqRegs->stat & 0x008)
		DeliverEvent(0xf0000004, 0x1000);
	ack = 0;
	for (i = 0; i < 11; i++) {
		if (g_irqAutoAck[i])
			ack |= 1 << i;
	}
	g_irqRegs->stat = ~ack;
	return 0;
}

static int
def_int_handler()
{
	int i;
	unsigned int ack;

	if (g_irqRegs->mask & g_irqRegs->stat & 0x004)
		DeliverEvent(0xf0000003, 0x1000);
	if (g_irqRegs->mask & g_irqRegs->stat & 0x200)
		DeliverEvent(0xf0000009, 0x1000);
	if (g_irqRegs->mask & g_irqRegs->stat & 0x002)
		DeliverEvent(0xf0000002, 0x1000);
	if (g_irqRegs->mask & g_irqRegs->stat & 0x400)
		DeliverEvent(0xf000000a, 0x1000);
	if (g_irqRegs->mask & g_irqRegs->stat & 0x100)
		DeliverEvent(0xf000000b, 0x1000);
	if (g_irqRegs->mask & g_irqRegs->stat & 0x001)
		DeliverEvent(0xf0000001, 0x1000);
	if (g_irqRegs->mask & g_irqRegs->stat & 0x010)
		DeliverEvent(0xf0000005, 0x1000);
	if (g_irqRegs->mask & g_irqRegs->stat & 0x020)
		DeliverEvent(0xf0000006, 0x1000);
	if (g_irqRegs->mask & g_irqRegs->stat & 0x040)
		DeliverEvent(0xf0000006, 0x1000);
	if (g_irqRegs->mask & g_irqRegs->stat & 0x080)
		DeliverEvent(0xf0000008, 0x1000);
	if (g_irqRegs->mask & g_irqRegs->stat & 0x008)
		DeliverEvent(0xf0000004, 0x1000);
	ack = 0;
	for (i = 0; i < 11; i++) {
		if (g_irqAutoAck[i])
			ack |= 1 << i;
	}
	g_irqRegs->stat = ~ack;
	return 0;
}

void
InitDefInt(prio)
	int prio;
{
	int i;

	for (i = 0; i < 11; i++)
		g_irqAutoAck[i] = 0;
	SysEnqIntRP(prio, &g_defIntRP);
}

void
SetIrqAutoAck(irq, flag)
	int irq;
	int flag;
{
	g_irqAutoAck[irq] = flag;
}

void
kram_wbflush()
{
	volatile int *p;

	p = &g_wbflushDummy;
	*p = 0;
	*p = 0;
	*p = 0;
	*p = 0;
}
