/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC0D570..0xBFC0D850)
 * Exec() wrapper with pre-boot CD-ROM ReadTOC/GetID verification.
 */

struct EXEC;

extern void ExitCriticalSection(void);
extern void EnterCriticalSection(void);
extern void _a0_a1(int type, int code);
extern int exec_go(struct EXEC *header, int argc, char **argv);

static volatile unsigned char *cd_reg0 = (volatile unsigned char *)0x1f801800;
static volatile unsigned char *cd_reg1 = (volatile unsigned char *)0x1f801801;
static volatile unsigned char *cd_reg2 = (volatile unsigned char *)0x1f801802;
static volatile unsigned char *cd_reg3 = (volatile unsigned char *)0x1f801803;

static int cd_exec_readtoc(void);
static int cd_exec_getid(void);

int Exec(struct EXEC *header, int argc, char **argv)
{
	ExitCriticalSection();
	if (*(volatile int *)0xa000dffc != 0) {
		if (cd_exec_readtoc() < 0)
			_a0_a1(0x44, 0x38b);
		if (cd_exec_getid() < 0)
			_a0_a1(0x44, 0x38b);
	}
	EnterCriticalSection();
	return exec_go(header, argc, argv);
}

static void cd_exec_ack(void)
{
	int i;

	*cd_reg0 = 1;
	*cd_reg3 = 0x1f;
	for (i = 0; i < 4; i++)
		*(int *)0 = i;
}

static void cd_exec_int_enable(void)
{
	*cd_reg0 = 1;
	*cd_reg2 = 0x1f;
}

static void cd_exec_int_disable(void)
{
	*cd_reg0 = 1;
	*cd_reg2 = 0x18;
}

static int cd_exec_wait_int(void)
{
	int total;
	int st;
	unsigned char resp;
	unsigned char raw;

	total = 0;
	do {
		*cd_reg0 = 1;
		raw = *cd_reg3;
		st = raw & 7;
		if (st != 0) {
			total += st;
			cd_exec_ack();
			resp = *cd_reg1;
		}
	} while (total < 5);

	if (st == 5)
		return -1;
	return resp;
}

static int cd_exec_readtoc(void)
{
	int res;

	cd_exec_ack();
	cd_exec_int_disable();
	*cd_reg0 = 0;
	*cd_reg1 = 0x1e;
	res = cd_exec_wait_int();
	if (res < 0) {
		cd_exec_int_enable();
		return -1;
	}
	if (res & 0x1d) {
		cd_exec_int_enable();
		return -1;
	}
	cd_exec_ack();
	cd_exec_int_enable();
	return 0;
}

static int cd_exec_getid(void)
{
	int res;

	cd_exec_ack();
	cd_exec_int_disable();
	*cd_reg0 = 0;
	*cd_reg1 = 0x1a;
	res = cd_exec_wait_int();
	if (res < 0) {
		cd_exec_int_enable();
		return -1;
	}
	if (res & 0x1d) {
		cd_exec_int_enable();
		return -1;
	}
	cd_exec_ack();
	cd_exec_int_enable();
	return 0;
}
