/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC06680..0xBFC071A0)
 * Bootstrap loader, kernel setup, ROM shell launcher, and PIO expansion check
 * (compiled with cc2.11 -EL -O2 -G 0).
 */

extern int printf();
extern void longjmp();
extern int setjmp();
extern char *strcpy();
extern char *strcat();
extern void *memcpy();
extern void post_status();
extern unsigned int GetSr();
extern void SetSr();
extern void copy_and_start_kernel_ram();
extern void install_a0_table();
extern void install_a0_stub();
extern void AdjustA0Table();
extern void InstallExceptionHandlers();
extern void SetDefaultExitFromException();
extern void InstallDevices();
extern void SysInitMemory();
extern void sys_init_excb();
extern void EnqueueTimerAndVblankIrqs();
extern void InitDefInt();
extern void sys_init_evcb();
extern void sys_init_tcb();
extern void EnqueueSyscallHandler();
extern void CdInit();
extern int open();
extern int read();
extern int close();
extern void parse_system_cnf();
extern void FlushCache();
extern void clear_user_ram();
extern int Load();
extern void EnterCriticalSection();
extern void cd_exec();
extern void _a0_a1();
extern void cd_fs_init();

struct SysConf {
	unsigned int tcb;
	unsigned int evcb;
	unsigned int stack;
};

struct ExeHeader {
	unsigned int pc0;
	unsigned int gp0;
	unsigned int t_addr;
	unsigned int t_size;
	unsigned int d_addr;
	unsigned int d_size;
	unsigned int b_addr;
	unsigned int b_size;
	unsigned int s_addr;
	unsigned int s_size;
	unsigned int sp;
	unsigned int fp;
	unsigned int gp;
	unsigned int ret;
	unsigned int base;
};

static char s_kernelBanner[] =
	"\nPS-X Realtime Kernel Ver.2.5\nCopyright 1993,1994 (C) Sony Computer Entertainment Inc. \n";
static char s_monitorBanner[] =
	"\nPS-X ROM monitor Ver.2.3\nCopyright 1993,1994 (C) Sony Computer Entertainment Inc. \n";
static char s_setupFileFmt[] = "setup file    : %s\n";
static char s_kernelSetupMsg[] = "KERNEL SETUP!\n";
static char s_bootFileFmt[] = "boot file     : %s\n";
static char s_bootAddrFmt[] = "boot address  : %08x %08x\nExecute !\n\n";
static char s_bootstrapBanner[] =
	"\nBOOTSTRAP LOADER Type C Ver 2.1   03-JUL-1994\nCopyright 1993,1994 (C) Sony Computer Entertainment Inc.\n";
static char s_systemCnf[] = "SYSTEM.CNF;1";
static char s_psxExe[] = "PSX.EXE;1";
static struct SysConf s_defaultConf = { 4, 0x10, 0x801fff00 };

char g_cnfBuf[2048];
struct ExeHeader g_bootHeader;
char g_bootFile[128];
struct SysConf g_sysConf;
int g_bootJmpBuf[12];
int g_ttyFlag;

void boot_main();
void kernel_setup();
void boot_error();
void run_rom_shell();
int check_pio_preboot();
int check_pio_postcd();
void run_pio_preboot();
void run_pio_shell();

#define MUTE_SPU() do { \
	volatile unsigned short *spu = (volatile unsigned short *)0x1f801c00; \
	spu[0x186 / 2] = 0; \
	spu[0x184 / 2] = 0; \
	spu[0x182 / 2] = 0; \
	spu[0x180 / 2] = 0; \
} while (0)

void
SetMem(mb)
	int mb;
{
	volatile unsigned int *ram_size = (volatile unsigned int *)0x1f801060;
	unsigned int val;

	val = *ram_size & ~0x700;
	switch (mb) {
	case 2:
		*ram_size = val;
		break;
	case 8:
		*ram_size = val | 0x300;
		break;
	default:
		goto invalid;
	}
	*(volatile int *)0x60 = mb;
	printf("Change effective memory : %d MBytes\n", mb);
	return;
invalid:
	printf("Effective memory must be 2/8 MBytes\n");
}

void
ioabort_raw(code)
	int code;
{
	longjmp(g_bootJmpBuf, code);
}

void
GetConf(evcb_out, tcb_out, stack_out)
	unsigned int *evcb_out;
	unsigned int *tcb_out;
	unsigned int *stack_out;
{
	*stack_out = g_sysConf.stack;
	*evcb_out = g_sysConf.evcb;
	*tcb_out = g_sysConf.tcb;
}

void
SetConf(evcb, tcb, stack)
	unsigned int evcb;
	unsigned int tcb;
	unsigned int stack;
{
	g_sysConf.stack = stack;
	g_sysConf.evcb = evcb;
	g_sysConf.tcb = tcb;
	kernel_setup();
}

void
boot_cdrom()
{
	char cnf_path[80];
	char exe_path[80];

	strcpy(cnf_path, "cdrom:");
	strcat(cnf_path, s_systemCnf);
	strcpy(exe_path, "cdrom:");
	strcat(exe_path, s_psxExe);
	boot_main(cnf_path, exe_path);
}

void
boot_main(cnf_path, exe_path)
	char *cnf_path;
	char *exe_path;
{
	int fd;
	int n;
	unsigned int *istat;

	post_status(1);
	SetSr(GetSr() & ~0x0401);
	MUTE_SPU();
	post_status(2);
	copy_and_start_kernel_ram();
	post_status(3);
	install_a0_table();
	install_a0_stub();
	AdjustA0Table();
	InstallExceptionHandlers();
	SetDefaultExitFromException();
	post_status(4);
	{
		volatile unsigned short *spu = (volatile unsigned short *)0x1f801c00;
		spu[0x186 / 2] = 0;
		spu[0x184 / 2] = 0;
		spu[0x182 / 2] = 0;
		spu[0x180 / 2] = 0;
	}
	istat = (unsigned int *)0x1f801070;
	istat[1] = 0;
	istat[0] = 0;
	InstallDevices(g_ttyFlag);
	post_status(5);
	printf(s_kernelBanner);
	post_status(6);
	MUTE_SPU();
	memcpy(&g_sysConf, &s_defaultConf, sizeof(struct SysConf));
	printf(s_kernelSetupMsg);
	SysInitMemory((void *)0xa000e000, 0x2000);
	sys_init_excb(4);
	EnqueueTimerAndVblankIrqs(0);
	InitDefInt(3);
	sys_init_evcb(g_sysConf.evcb);
	sys_init_tcb(1, g_sysConf.tcb);
	EnqueueSyscallHandler(1);
	MUTE_SPU();
	if (setjmp(g_bootJmpBuf) != 0)
		boot_error(901);
	post_status(7);
	run_rom_shell();
	post_status(8);
	istat = (unsigned int *)0x1f801070;
	istat[1] = 0;
	istat[0] = 0;
	CdInit();
	if (setjmp(g_bootJmpBuf) != 0)
		boot_error(921);
	if (check_pio_postcd() == 1)
		run_pio_shell();
	printf(s_bootstrapBanner);
	if (setjmp(g_bootJmpBuf) != 0)
		boot_error(902);
	post_status(9);
	if (setjmp(g_bootJmpBuf) != 0)
		boot_error(903);
	fd = open(cnf_path, 1);
	if (fd >= 0) {
		printf(s_setupFileFmt, cnf_path);
		if (setjmp(g_bootJmpBuf) != 0)
			boot_error(911);
		n = read(fd, g_cnfBuf, 2048);
		if (n == 0) {
			memcpy(&g_sysConf, &s_defaultConf, sizeof(struct SysConf));
			strcpy(g_bootFile, exe_path);
		} else {
			g_cnfBuf[n] = '\0';
			close(fd);
			if (setjmp(g_bootJmpBuf) != 0)
				boot_error(912);
			parse_system_cnf(g_cnfBuf, &g_sysConf, g_bootFile);
		}
	} else {
		if (setjmp(g_bootJmpBuf) != 0)
			boot_error(913);
		*(volatile char *)0x180 = '\0';
		memcpy(&g_sysConf, &s_defaultConf, sizeof(struct SysConf));
		strcpy(g_bootFile, exe_path);
	}
	if (setjmp(g_bootJmpBuf) != 0)
		boot_error(904);
	kernel_setup();
	printf(s_bootFileFmt, g_bootFile);
	if (setjmp(g_bootJmpBuf) != 0)
		boot_error(905);
	clear_user_ram();
	if (Load(g_bootFile, &g_bootHeader) == 0)
		boot_error(906);
	printf("EXEC:PC0(%08x)  T_ADDR(%08x)  T_SIZE(%08x)\n",
	       g_bootHeader.pc0, g_bootHeader.t_addr, g_bootHeader.t_size);
	printf(s_bootAddrFmt, g_bootHeader.pc0, g_sysConf.stack);
	g_bootHeader.s_addr = g_sysConf.stack;
	g_bootHeader.s_size = 0;
	printf("                S_ADDR(%08x)  S_SIZE(%08)\n",
	       g_bootHeader.s_addr, 0);
	EnterCriticalSection();
	if (setjmp(g_bootJmpBuf) != 0)
		boot_error(907);
	cd_exec(&g_bootHeader, 1, 0);
	printf("End of Main\n");
	boot_error(908);
}

void
_boot()
{
	volatile unsigned int *istat;

	MUTE_SPU();
	SetSr(GetSr() & ~0x0401);
	copy_and_start_kernel_ram();
	install_a0_table();
	install_a0_stub();
	AdjustA0Table();
	InstallExceptionHandlers();
	istat = (volatile unsigned int *)0x1f801070;
	istat[1] = 0;
	istat[0] = 0;
	InstallDevices(g_ttyFlag);
	printf(s_kernelBanner);
	post_status(6);
	SysInitMemory((void *)0xa000e000, 0x2000);
	sys_init_excb(4);
	EnqueueTimerAndVblankIrqs(0);
	InitDefInt(3);
	sys_init_evcb(g_sysConf.evcb);
	sys_init_tcb(1, g_sysConf.tcb);
	EnqueueSyscallHandler(1);
	printf(s_bootFileFmt, g_bootFile);
	if (setjmp(g_bootJmpBuf) != 0)
		boot_error(902);
	CdInit();
	if (setjmp(g_bootJmpBuf) != 0)
		boot_error(905);
	clear_user_ram();
	if (Load(g_bootFile, &g_bootHeader) == 0)
		boot_error(906);
	printf("EXEC:PC0(%08x)  T_ADDR(%08x)  T_SIZE(%08x)\n",
	       g_bootHeader.pc0, g_bootHeader.t_addr, g_bootHeader.t_size);
	printf(s_bootAddrFmt, g_bootHeader.pc0, g_sysConf.stack);
	g_bootHeader.s_addr = g_sysConf.stack;
	g_bootHeader.s_size = 0;
	printf("                S_ADDR(%08x)  S_SIZE(%08)\n",
	       g_bootHeader.s_addr, 0);
	EnterCriticalSection();
	if (setjmp(g_bootJmpBuf) != 0)
		boot_error(907);
	cd_exec(&g_bootHeader, 1, 0);
	printf("End of Main\n");
	boot_error(908);
}

void
rom_main()
{
	post_status(15);
	MUTE_SPU();
	if (check_pio_preboot() == 1)
		run_pio_preboot();
	post_status(14);
	g_ttyFlag = 0;
	boot_cdrom();
}

void
kernel_setup()
{
	printf(s_kernelSetupMsg);
	SysInitMemory((void *)0xa000e000, 0x2000);
	sys_init_excb(4);
	EnqueueTimerAndVblankIrqs(0);
	InitDefInt(3);
	sys_init_evcb(g_sysConf.evcb);
	sys_init_tcb(1, g_sysConf.tcb);
	EnqueueSyscallHandler(1);
	cd_fs_init();
}

void
boot_error(code)
	int code;
{
	post_status(15);
	_a0_a1(0x42, code);
}

int
rom_ret_neg1()
{
	return -1;
}

int
rom_nop()
{
	return 0;
}

void
set_tty_flag(flag)
	int flag;
{
	g_ttyFlag = flag;
}

void
run_rom_shell(arg)
	int arg;
{
	memcpy((void *)0x80030000, (void *)0xbfc18000, 0x67ff0);
	FlushCache();
	((void (*)())0x80030000)(arg);
}

static char s_licenseStr[] = "Licensed by Sony Computer Entertainment Inc.";

int
check_pio_preboot()
{
	char *p;
	char *sig;

	p = (char *)0x1f000084;
	sig = s_licenseStr;
	while (*sig != '\0') {
		if (*sig++ != *p++)
			break;
	}
	if (*sig == '\0')
		return 1;
	return 0;
}

int
check_pio_postcd()
{
	char *p;
	char *sig;

	p = (char *)0x1f000004;
	sig = s_licenseStr;
	while (*sig != '\0') {
		if (*sig++ != *p++)
			break;
	}
	if (*sig == '\0')
		return 1;
	return 0;
}

void
run_pio_preboot()
{
	void (*entry)();

	entry = *(void (**)())0x1f000080;
	(*entry)();
}

void
run_pio_shell()
{
	void (*entry)();

	printf("PIO SHELL for PlayStation(tm)\n");
	printf("%s\n", (char *)0x1f000004);
	entry = *(void (**)())0x1f000000;
	(*entry)();
}
