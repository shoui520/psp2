/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC04850..0xBFC06680)
 * Low-level CD-ROM controller interrupt and asynchronous command driver
 * (compiled with cc2.11 -EL -O2 -G 0).
 */

extern void EnterCriticalSection();
extern void ExitCriticalSection();
extern void DeliverEvent();
extern void ReturnFromException();
extern void UnDeliverEvent();
extern void SysEnqIntRP();
extern void SysDeqIntRP();

struct SysIntChain {
	struct SysIntChain *next;
	void (*func2)();
	int (*func1)();
	int pad;
};

#define EVENT_CDROM 0xf0000003

static volatile unsigned int *cd_com_delay = (volatile unsigned int *)0x1f801018;
static volatile unsigned int *cd_com_delay2 = (volatile unsigned int *)0x1f801020;
static volatile unsigned char *cd_reg0 = (volatile unsigned char *)0x1f801800;
static volatile unsigned char *cd_reg1 = (volatile unsigned char *)0x1f801801;
static volatile unsigned char *cd_reg2 = (volatile unsigned char *)0x1f801802;
static volatile unsigned char *cd_reg3 = (volatile unsigned char *)0x1f801803;
static volatile unsigned int *cd_dpcr = (volatile unsigned int *)0x1f8010f0;
static volatile unsigned int *cd_dicr = (volatile unsigned int *)0x1f8010f4;
static volatile unsigned int *cd_dma3 = (volatile unsigned int *)0x1f8010b0;
static volatile unsigned int *cd_istat = (volatile unsigned int *)0x1f801070;

static unsigned int cd_month_secs[12] = {
	0x0051bd00, 0x0049d400, 0x0051bd00, 0x004f1a00,
	0x0051bd00, 0x004f1a00, 0x0051bd00, 0x0051bd00,
	0x004f1a00, 0x0051bd00, 0x004f1a00, 0x0051bd00,
};

static unsigned int cd_irq_status;
static int cd_cur_cmd;
static int cd_next_cmd;
static int cd_cmd_busy;
static int cd_dma_busy;
static unsigned char *cd_stat_buf;
static unsigned char *cd_param_buf;
static int cd_unused_916c;
static int cd_unused_9170;
static unsigned char *cd_test_buf;
static int cd_unused_9178;
static int cd_read_sectors_left;
static int cd_dma_sectors_left;
static int cd_unused_9184;
static unsigned int *cd_read_dst;
static unsigned int *cd_read_cur;
static unsigned int cd_read_mode;
static int cd_unused_9194;
static int cd_sector_words;
static int cd_unused_919c;
static unsigned char *cd_loc_buf;
static unsigned char *cd_toc_buf;
static int cd_unused_91a8;
static unsigned char *cd_id_buf;
static unsigned char *cd_err_id_buf;
static unsigned char cd_int5_stat;
static unsigned char cd_int5_code;
static unsigned char cd_toc_first;
static unsigned char cd_toc_last;
static unsigned char cd_toc_cur;
static int cd_unused_91bc;
static int cd_unused_91c0;
static volatile int cd_init_done;
static int cd_reset_retry;
static int cd_unused_flag;
static struct SysIntChain cd_intr_chain[2];

unsigned char g_cdPlayReport[8];
int g_cdIrqAutoAbort[2];

int CdromIoIrqFunc1();
int CdromDmaIrqFunc1();
void CdromIoIrqFunc2();
void CdromDmaIrqFunc2();
static void cd_enable_all_irq();
static void cd_ack_all_irq();
static void cd_irq_int3();
static void cd_irq_int2();
static void cd_irq_int5();
static void cd_irq_int1();
static void cd_irq_int4();
static void cd_issue_seek();
static void cd_int3_getlocl();
static void cd_int3_getlocp();
static void cd_int3_getstat();
static void cd_int3_getparam();
static void cd_int3_start_read();
static void cd_int1_read();
static void cd_int1_ack_event();
static void cd_int1_play();
static void cd_int3_test();
static void cd_int3_restore_next();
static void cd_int3_done_idle();
static void cd_int3_restore_next2();
static void cd_int2_getid_next();
static void cd_int3_gettn_start();
static void cd_int3_gettn();
static void cd_int3_gettd();
static void cd_clear_seek_events();
static void cd_clear_all_events();
static void cd_start_dma();
static void cd_abort_reset();

void
EnqueueCdIntr()
{
	struct SysIntChain *p;

	p = &cd_intr_chain[0];
	p->next = 0;
	p->func2 = CdromIoIrqFunc2;
	p->func1 = CdromIoIrqFunc1;
	SysEnqIntRP(0, p);

	p++;
	p->next = 0;
	p->func2 = CdromDmaIrqFunc2;
	p->func1 = CdromDmaIrqFunc1;
	SysEnqIntRP(0, p);
}

void
DequeueCdIntr()
{
	struct SysIntChain *p;

	p = &cd_intr_chain[0];
	SysDeqIntRP(0, p);

	p++;
	SysDeqIntRP(0, p);
}

int
CdInitSubFunc()
{
	unsigned int val;
	int timeout;

	cd_init_done = 0;
	cd_reset_retry = 0;
	cd_unused_flag = 0;
	EnterCriticalSection();
	cd_istat[1] &= ~4;
	cd_istat[1] &= ~8;
	cd_istat[0] = ~4;
	cd_istat[0] = ~8;
	g_cdIrqAutoAbort[1] = 1;
	g_cdIrqAutoAbort[0] = 1;
	*cd_dpcr = 0x9099;
	val = *cd_dicr;
	val &= 0x00ffffff;
	val |= 0x88000000;
	*cd_dicr = val;
	cd_next_cmd = 0xffff;
	cd_cur_cmd = 0x0ccc;
	cd_dma_busy = 0;
	cd_cmd_busy = 0;
	cd_ack_all_irq();
	cd_enable_all_irq();
	cd_istat[0] = ~4;
	cd_istat[1] |= 4;
	cd_istat[1] |= 8;
	ExitCriticalSection();
	*cd_reg0 = 0;
	*cd_reg1 = 0x0a;
	timeout = 30000;
	while (1) {
		if (cd_init_done == 1)
			return 1;
		if (timeout == 0 || cd_init_done == 2)
			return 0;
		timeout--;
	}
}

void
CdromGetInt5errCode(stat_out, err_out)
	unsigned char *stat_out;
	unsigned char *err_out;
{
	*stat_out = cd_int5_stat;
	*err_out = cd_int5_code;
}

int
CdAsyncSeekL(msf)
	unsigned char *msf;
{
	unsigned char st;

	switch (cd_cur_cmd) {
	case 0xffff:
		break;
	case 0xe6:
	case 0xeb:
		if (cd_cmd_busy)
			break;
		return 0;
	default:
		return 0;
	}
	st = *cd_reg0;
	if ((st & 0x10) != 0x10)
		return 0;
	cd_clear_seek_events();
	if (cd_cur_cmd == 0xe6 || cd_cur_cmd == 0xeb)
		cd_next_cmd = cd_cur_cmd;
	*cd_reg0 = 0;
	*cd_reg2 = msf[0];
	*cd_reg2 = msf[1];
	*cd_reg2 = msf[2];
	*cd_reg1 = 0x02;
	cd_cur_cmd = 0xf2;
	return 1;
}

int
CdAsyncGetStatus(dst)
	unsigned char *dst;
{
	if (cd_cur_cmd != 0xffff)
		return 0;
	cd_clear_all_events();
	cd_stat_buf = dst;
	*cd_reg0 = 0;
	cd_cur_cmd = 0x01;
	*cd_reg1 = 0x01;
	return 1;
}

int
CdAsyncReadSector(count, dst, mode)
	int count;
	unsigned int *dst;
	unsigned int mode;
{
	unsigned char st;

	if (cd_cur_cmd != 0xffff || count <= 0)
		return 0;
	cd_clear_all_events();
	cd_dma_sectors_left = count;
	cd_read_sectors_left = count;
	cd_read_dst = dst;
	cd_read_mode = mode;
	cd_cmd_busy = 0;
	if (mode & 0x10)
		cd_sector_words = 582;
	else if (mode & 0x20)
		cd_sector_words = 585;
	else
		cd_sector_words = 512;
	st = *cd_reg0;
	if ((st & 0x10) != 0x10)
		return 0;
	*cd_reg0 = 0;
	*cd_reg2 = mode & 0xff;
	cd_cur_cmd = 0xfe;
	*cd_reg1 = 0x0e;
	return 1;
}

int
CdAsyncSetMode(mode)
	unsigned int mode;
{
	unsigned char st;

	if (cd_cur_cmd != 0xffff)
		return 0;
	cd_clear_all_events();
	cd_read_mode = mode;
	st = *cd_reg0;
	if ((st & 0x10) != 0x10)
		return 0;
	*cd_reg0 = 0;
	*cd_reg2 = mode & 0xff;
	cd_cur_cmd = 0x0e;
	*cd_reg1 = 0x0e;
	return 1;
}

int
CdromIoIrqFunc1()
{
	unsigned char irq_flags;
	unsigned char int_type;
	unsigned char extra_flags;
	int unused1, unused2, unused3, unused4;
	volatile int i;

	if ((cd_istat[1] & 4) == 0)
		return 0;
	cd_irq_status = cd_istat[0];
	if ((cd_irq_status & 4) == 0)
		return 0;
	*cd_reg0 = 1;
	irq_flags = *cd_reg3;
	int_type = irq_flags & 7;
	if (int_type != 0) {
		*cd_reg0 = 1;
		*cd_reg3 = 7;
		for (i = 0; i < 4; i++)
			*(volatile int *)0 = i;
	}
	extra_flags = irq_flags & 0x18;
	if (extra_flags != 0) {
		*cd_reg0 = 1;
		*cd_reg3 = extra_flags;
		for (i = 0; i < 4; i++)
			*(volatile int *)0 = i;
	}
	switch (int_type) {
	case 1:
		cd_irq_int1();
		return 1;
	case 2:
		cd_irq_int2();
		return 1;
	case 3:
		cd_irq_int3();
		return 1;
	case 4:
		cd_irq_int4();
		return 1;
	case 5:
		cd_irq_int5();
		return 1;
	default:
		if (extra_flags)
			break;
		return 1;
	}
	return 1;
}

int
CdromDmaIrqFunc1()
{
	unsigned int val;

	if ((cd_istat[1] & 8) == 0)
		return 0;
	cd_irq_status = cd_istat[0];
	if ((cd_irq_status & 8) == 0)
		return 0;
	val = *cd_dicr;
	val &= 0x00ffffff;
	val |= 0x88000000;
	*cd_dicr = val;
	if (--cd_dma_sectors_left == 0)
		DeliverEvent(EVENT_CDROM, 0x10);
	cd_dma_busy = 0;
	return 1;
}

void
CdromIoIrqFunc2()
{
	if (g_cdIrqAutoAbort[0]) {
		cd_istat[0] = ~4;
		ReturnFromException();
	}
}

void
CdromDmaIrqFunc2()
{
	if (g_cdIrqAutoAbort[1]) {
		cd_istat[0] = ~8;
		ReturnFromException();
	}
}

int
SetCdromIrqAutoAbort(type, flag)
	int type;
	int flag;
{
	int old;

	old = g_cdIrqAutoAbort[type];
	g_cdIrqAutoAbort[type] = flag;
	return old;
}

static void
cd_enable_all_irq()
{
	*cd_reg0 = 1;
	*cd_reg2 = 0x1f;
}

static void
cd_ack_all_irq()
{
	int unused;
	volatile int i;

	*cd_reg0 = 1;
	*cd_reg3 = 0x1f;
	for (i = 0; i < 4; i++)
		*(volatile int *)0 = i;
}

static void
cd_irq_int3()
{
	unsigned char status;

	if (cd_cur_cmd == 0x10) {
		cd_int3_getlocl();
		return;
	}
	if (cd_cur_cmd == 0x11) {
		cd_int3_getlocp();
		return;
	}
	status = *cd_reg1;
	switch (cd_cur_cmd) {
	case 0xf2:
		cd_issue_seek(0);
		break;
	case 0xe2:
		cd_issue_seek(1);
		break;
	case 0xe6:
	case 0xeb:
	case 0xf6:
	case 0xfb:
		cd_cmd_busy = 1;
		break;
	case 0x03:
	case 0x04:
	case 0x05:
		cd_cmd_busy = 1;
		DeliverEvent(EVENT_CDROM, 0x20);
		break;
	case 0x01:
		cd_int3_getstat(status);
		break;
	case 0x0f:
		cd_int3_getparam();
		break;
	case 0xee:
	case 0xfe:
		cd_int3_start_read();
		break;
	case 0x50:
		cd_int3_restore_next2();
		break;
	case 0x0b:
	case 0x0c:
		cd_int3_restore_next();
		break;
	case 0x0f14:
		cd_int3_gettn_start();
		break;
	case 0x14:
		cd_int3_gettd();
		break;
	case 0x0e:
	case 0x17:
		cd_int3_done_idle();
		break;
	case 0x13:
		cd_int3_gettn();
		break;
	case 0x19:
		cd_int3_test(status);
		break;
	case 0x07:
	case 0x08:
	case 0x09:
	case 0x12:
	case 0x15:
	case 0x16:
	case 0x1a:
	case 0x0ccc:
	case 0x0ddd:
	case 0x0fff:
		break;
	case 0xffff:
		DeliverEvent(EVENT_CDROM, 0x200);
		break;
	}
}

static void
cd_irq_int2()
{
	int i;

	(void)*cd_reg1;
	if (cd_cur_cmd == 0x12) {
		cd_int2_getid_next();
		return;
	}
	switch (cd_cur_cmd) {
	case 0x08:
	case 0x09:
	case 0x15:
	case 0x16:
		if (cd_next_cmd == 0xe6 || cd_next_cmd == 0xeb ||
		    cd_next_cmd == 0x03 || cd_next_cmd == 0x04 ||
		    cd_next_cmd == 0x05)
			cd_next_cmd = 0xffff;
		cd_cur_cmd = 0xffff;
		DeliverEvent(EVENT_CDROM, 0x20);
		break;
	case 0x0fff:
		cd_cur_cmd = 0xffff;
		DeliverEvent(EVENT_CDROM, 0x20);
		break;
	case 0x0ddd:
		cd_reset_retry = 0;
		cd_cur_cmd = 0xffff;
		DeliverEvent(EVENT_CDROM, 0x8000);
		break;
	case 0x0ccc:
		cd_init_done = 1;
		cd_cur_cmd = 0xffff;
		break;
	case 0x1a:
		for (i = 0; i < 4; i++)
			cd_id_buf[i] = *cd_reg1;
		cd_cur_cmd = 0xffff;
		DeliverEvent(EVENT_CDROM, 0x20);
		break;
	case 0xffff:
		DeliverEvent(EVENT_CDROM, 0x200);
		break;
	default:
		cd_cur_cmd = 0xffff;
		DeliverEvent(EVENT_CDROM, 0x20);
		break;
	}
}

static void
cd_irq_int5()
{
	int unused1;
	int unused2;
	volatile int i;

	cd_int5_stat = *cd_reg1;
	cd_int5_code = *cd_reg1;
	if (cd_cur_cmd == 0x1a) {
		cd_err_id_buf[0] = cd_int5_stat;
		cd_err_id_buf[1] = cd_int5_code;
		for (i = 2; i < 4; i++)
			cd_err_id_buf[i] = *cd_reg1;
		cd_next_cmd = 0xffff;
		cd_cur_cmd = 0xffff;
		DeliverEvent(EVENT_CDROM, 0x8000);
		return;
	}
	if (cd_cur_cmd == 0x0ccc) {
		cd_init_done = 2;
		return;
	}
	if (cd_reset_retry) {
		cd_reset_retry = 0;
		cd_next_cmd = 0xffff;
		cd_cur_cmd = 0xffff;
		DeliverEvent(EVENT_CDROM, 0x8000);
	} else {
		cd_reset_retry = 1;
		cd_next_cmd = 0xffff;
		*cd_reg0 = 0;
		cd_cur_cmd = 0x0ddd;
		*cd_reg1 = 0x0a;
	}
}

static void
cd_irq_int1()
{
	unsigned char status;

	status = *cd_reg1;
	if (cd_cur_cmd == 0xf6 || cd_cur_cmd == 0xfb ||
	    cd_next_cmd == 0xf6 || cd_next_cmd == 0xfb) {
		cd_int1_read();
	} else if (cd_cur_cmd == 0xe6 || cd_cur_cmd == 0xeb ||
	           cd_next_cmd == 0xe6 || cd_next_cmd == 0xeb) {
		cd_int1_ack_event();
	} else if (cd_cur_cmd == 0x03 || cd_cur_cmd == 0x04 || cd_cur_cmd == 0x05) {
		cd_int1_play(status);
	} else if (cd_cur_cmd == 0xffff) {
		DeliverEvent(EVENT_CDROM, 0x200);
	} else {
		DeliverEvent(EVENT_CDROM, 0x200);
	}
}

static void
cd_irq_int4()
{
	if (cd_cur_cmd == 0xf6 || cd_cur_cmd == 0xfb ||
	    cd_next_cmd == 0xf6 || cd_next_cmd == 0xfb) {
		if (cd_dma_sectors_left > 0)
			DeliverEvent(EVENT_CDROM, 0x80);
		if (cd_cur_cmd == 0xf6 || cd_cur_cmd == 0xfb)
			cd_cur_cmd = 0xffff;
		else
			cd_next_cmd = 0xffff;
	}
	if (cd_cur_cmd == 0xe6 || cd_cur_cmd == 0xeb ||
	    cd_next_cmd == 0xe6 || cd_next_cmd == 0xeb) {
		DeliverEvent(EVENT_CDROM, 0x80);
		if (cd_cur_cmd == 0xe6 || cd_cur_cmd == 0xeb)
			cd_cur_cmd = 0xffff;
		else
			cd_next_cmd = 0xffff;
	}
	if (cd_cur_cmd == 0x03 || cd_cur_cmd == 0x04 || cd_cur_cmd == 0x05) {
		DeliverEvent(EVENT_CDROM, 0x80);
		cd_cur_cmd = 0xffff;
	} else if (cd_cur_cmd == 0xffff) {
		DeliverEvent(EVENT_CDROM, 0x200);
	} else {
		DeliverEvent(EVENT_CDROM, 0x200);
	}
}

static void
cd_issue_seek(is_seekp)
	int is_seekp;
{
	int cmd;

	cmd = (is_seekp == 0) ? 0x15 : 0x16;
	*cd_reg0 = 0;
	*cd_reg1 = cmd;
	cd_cur_cmd = cmd;
}

static void
cd_int3_getlocl()
{
	int i;

	cd_loc_buf[0] = *cd_reg1;
	cd_loc_buf[1] = *cd_reg1;
	cd_loc_buf[2] = *cd_reg1;
	for (i = 0; i < 5; i++)
		(void)*cd_reg1;
	if (cd_next_cmd != 0xffff) {
		cd_cur_cmd = cd_next_cmd;
		cd_next_cmd = 0xffff;
	} else {
		cd_cur_cmd = 0xffff;
	}
	DeliverEvent(EVENT_CDROM, 0x20);
}

static void
cd_int3_getlocp()
{
	int i;

	for (i = 0; i < 5; i++)
		(void)*cd_reg1;
	cd_loc_buf[0] = *cd_reg1;
	cd_loc_buf[1] = *cd_reg1;
	cd_loc_buf[2] = *cd_reg1;
	if (cd_next_cmd != 0xffff) {
		cd_cur_cmd = cd_next_cmd;
		cd_next_cmd = 0xffff;
	} else {
		cd_cur_cmd = 0xffff;
	}
	DeliverEvent(EVENT_CDROM, 0x20);
}

static void
cd_int3_getstat(status)
	unsigned char status;
{
	*cd_stat_buf = status;
	cd_cur_cmd = 0xffff;
	DeliverEvent(EVENT_CDROM, 0x20);
}

static void
cd_int3_getparam()
{
	int i;

	*cd_param_buf = *cd_reg1;
	for (i = 0; i < 3; i++)
		(void)*cd_reg1;
	cd_cur_cmd = 0xffff;
	DeliverEvent(EVENT_CDROM, 0x20);
}

static void
cd_int3_start_read()
{
	*cd_reg0 = 0;
	if ((cd_read_mode & 0x100) == 0) {
		if (cd_cur_cmd == 0xfe)
			cd_cur_cmd = 0xf6;
		else
			cd_cur_cmd = 0xe6;
		*cd_reg1 = 0x06;
	} else {
		if (cd_cur_cmd == 0xfe)
			cd_cur_cmd = 0xfb;
		else
			cd_cur_cmd = 0xeb;
		*cd_reg1 = 0x1b;
	}
}

static void
cd_int1_read()
{
	if (cd_read_sectors_left > 0) {
		cd_read_cur = cd_read_dst;
		*cd_reg0 = 0;
		(void)*cd_reg0;
		*cd_reg3 = 0;
		(void)*cd_reg3;
		*cd_reg0 = 0;
		*cd_reg3 = 0x80;
		*cd_com_delay = 0x00020943;
		*cd_com_delay2 = 0x132c;
		cd_read_sectors_left--;
		cd_start_dma(cd_read_cur, cd_sector_words);
		cd_read_dst += cd_sector_words;
		if (cd_read_sectors_left == 0) {
			*cd_reg0 = 0;
			cd_cur_cmd = 0x0fff;
			*cd_reg1 = 0x09;
		}
	} else if (cd_read_sectors_left == 0) {
		cd_read_sectors_left--;
	}
}

static void
cd_int1_ack_event()
{
	DeliverEvent(EVENT_CDROM, 0x40);
}

static void
cd_int1_play(status)
	unsigned char status;
{
	register int i;

	g_cdPlayReport[0] = status;
	g_cdPlayReport[1] = *cd_reg1;
	g_cdPlayReport[2] = *cd_reg1;
	g_cdPlayReport[3] = *cd_reg1;
	for (i = 4; i < 8; i++)
		g_cdPlayReport[i] = *cd_reg1;
	DeliverEvent(EVENT_CDROM, 0x40);
}

static void
cd_int3_test(status)
	unsigned char status;
{
	unsigned char n;
	int i;

	cd_test_buf[0] = status;
	n = cd_test_buf[1] - 1;
	for (i = 0; ; i++) {
		if (n == 0)
			break;
		cd_test_buf[i + 2] = *cd_reg1;
		n--;
	}
	cd_cur_cmd = 0xffff;
	DeliverEvent(EVENT_CDROM, 0x20);
}

static void
cd_int3_restore_next()
{
	cd_cur_cmd = cd_next_cmd;
	cd_next_cmd = 0xffff;
	DeliverEvent(EVENT_CDROM, 0x20);
}

static void
cd_int3_done_idle()
{
	cd_cur_cmd = 0xffff;
	DeliverEvent(EVENT_CDROM, 0x20);
}

static void
cd_int3_restore_next2()
{
	cd_cur_cmd = cd_next_cmd;
	cd_next_cmd = 0xffff;
	DeliverEvent(EVENT_CDROM, 0x20);
}

static void
cd_int2_getid_next()
{
	unsigned char st;

	st = *cd_reg0;
	if ((st & 0x10) != 0x10) {
		cd_abort_reset();
		return;
	}
	cd_cur_cmd = 0x0f14;
	*cd_reg0 = 0;
	*cd_reg2 = 0;
	*cd_reg1 = 0x14;
}

static void
cd_int3_gettn_start()
{
	cd_toc_buf[0] = *cd_reg1;
	cd_toc_buf[1] = *cd_reg1;
	*cd_reg0 = 0;
	cd_cur_cmd = 0x13;
	*cd_reg1 = 0x13;
}

static void
cd_int3_gettn()
{
	unsigned char bcd1;
	unsigned char bcd2;
	register int first;
	register int last;
	unsigned char st;

	bcd1 = *cd_reg1;
	first = bcd1 >> 4;
	first = (first * 10) & 0xff;
	first = (first + (bcd1 & 0xf)) & 0xff;
	cd_toc_first = first;
	bcd2 = *cd_reg1;
	last = bcd2 >> 4;
	last = (last * 10) & 0xff;
	last = (last + (bcd2 & 0xf)) & 0xff;
	cd_toc_last = last;
	st = *cd_reg0;
	if ((st & 0x10) != 0x10) {
		cd_toc_cur = first;
		cd_abort_reset();
		return;
	}
	*cd_reg0 = 0;
	*cd_reg2 = ((((unsigned char)first / 10) << 4) & 0xff) + ((unsigned char)first % 10);
	cd_cur_cmd = 0x14;
	*cd_reg1 = 0x14;
	first = (first + 1) & 0xff;
	cd_toc_cur = first;
}

static void
cd_int3_gettd()
{
	unsigned char st;
	unsigned char bcd;

	cd_toc_buf[cd_toc_cur * 3 - 3] = *cd_reg1;
	cd_toc_buf[cd_toc_cur * 3 - 2] = *cd_reg1;
	if (cd_toc_cur > cd_toc_last) {
		cd_cur_cmd = 0xffff;
		DeliverEvent(EVENT_CDROM, 0x20);
		return;
	}
	st = *cd_reg0;
	if ((st & 0x10) != 0x10) {
		cd_abort_reset();
		return;
	}
	*cd_reg0 = 0;
	bcd = ((((cd_toc_cur / 10) << 4) & 0xff) + (cd_toc_cur % 10)) & 0xff;
	*cd_reg2 = bcd;
	cd_cur_cmd = 0x14;
	*cd_reg1 = 0x14;
	cd_toc_cur++;
}

static void
cd_clear_seek_events()
{
	UnDeliverEvent(EVENT_CDROM, 0x20);
	UnDeliverEvent(EVENT_CDROM, 0x80);
	UnDeliverEvent(EVENT_CDROM, 0x8000);
	UnDeliverEvent(EVENT_CDROM, 0x100);
	UnDeliverEvent(EVENT_CDROM, 0x200);
}

static void
cd_unused_nop()
{
}

static void
cd_clear_all_events()
{
	UnDeliverEvent(EVENT_CDROM, 0x40);
	UnDeliverEvent(EVENT_CDROM, 0x10);
	UnDeliverEvent(EVENT_CDROM, 0x20);
	UnDeliverEvent(EVENT_CDROM, 0x80);
	UnDeliverEvent(EVENT_CDROM, 0x8000);
	UnDeliverEvent(EVENT_CDROM, 0x100);
	UnDeliverEvent(EVENT_CDROM, 0x200);
}

static void
cd_start_dma(addr, words)
	unsigned int *addr;
	unsigned int words;
{
	unsigned int val;

	val = *cd_dicr;
	val &= 0x00ffffff;
	val |= 0x00880000;
	*cd_dicr = val;
	val = *cd_dpcr;
	val |= 0x8000;
	*cd_dpcr = val;
	cd_dma3[0] = (unsigned int)addr;
	cd_dma3[1] = words | 0x00010000;
	cd_dma3[2] = 0x11000000;
}

static void
cd_abort_reset()
{
	cd_reset_retry = 1;
	cd_int5_stat = 1;
	cd_int5_code = 0x80;
	cd_next_cmd = 0xffff;
	cd_cur_cmd = 0x0ddd;
	*cd_reg0 = 0;
	*cd_reg1 = 0x0a;
}
