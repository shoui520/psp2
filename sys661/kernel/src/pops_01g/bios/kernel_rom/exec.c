/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC039B0..0xBFC03CF0)
 * Executable loader: LoadTest, Load, LoadExec, read_exe_header
 * (compiled with cc2.11 -EL -O2 -G 0).
 */

extern int open();
extern int close();
extern int read();
extern void ExitCriticalSection();
extern void FlushCache();
extern int toupper();
extern char *strcat();
extern void *memcpy();
extern int printf();
extern int Exec();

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
	unsigned int saved_sp;
	unsigned int saved_fp;
	unsigned int saved_gp;
	unsigned int saved_ra;
	unsigned int saved_s0;
};

static unsigned int g_execPad;
static unsigned int g_savedStackBase;
static unsigned int g_savedStackSize;

extern char g_cnfBuf[2048];
extern struct ExeHeader g_bootHeader;
extern char *g_bootFile;

static int read_exe_header();

int
LoadTest(name, hdr)
	char *name;
	struct ExeHeader *hdr;
{
	int fd;

	if ((fd = open(name, 1)) < 0)
		return 0;
	if (read_exe_header(fd, hdr) == 0) {
		close(fd);
		return 0;
	}
	close(fd);
	return 1;
}

int
Load(name, hdr)
	char *name;
	struct ExeHeader *hdr;
{
	int unused_a;
	int unused_b;
	int fd;

	if ((fd = open(name, 1)) < 0)
		return 0;
	if (read_exe_header(fd, hdr) == 0) {
		close(fd);
		return 0;
	}
	read(fd, hdr->t_addr, hdr->t_size);
	close(fd);
	FlushCache();
	return 1;
}

void
LoadExec(name, stack_base, stack_offset)
	char *name;
	unsigned int stack_base;
	unsigned int stack_offset;
{
	register char *dst;
	register char *src;
	char path[20];

	src = name;
	dst = path;
	while (*src != 0 && *src != ':')
		*dst++ = *src++;
	while ((*dst = toupper(*src)) != 0) {
		src++;
		dst++;
	}
	for (src = path; *src != 0; src++) {
		if (*src == ';')
			break;
	}
	if (*src == 0)
		strcat(path, ";1");

	g_savedStackBase = g_bootHeader.s_addr;
	g_savedStackSize = g_bootHeader.s_size;
	ExitCriticalSection();
	if (Load(path, &g_bootHeader) == 1) {
		g_bootHeader.s_addr = stack_base;
		g_bootHeader.s_size = stack_offset;
		Exec(&g_bootHeader, 1, 0);
	} else {
		printf("No EXE-file !\n");
	}

	printf("Execute the boot file %s.\n", g_bootFile);
	ExitCriticalSection();
	if (Load(g_bootFile, &g_bootHeader) == 1) {
		g_bootHeader.s_addr = g_savedStackBase;
		g_bootHeader.s_size = g_savedStackSize;
		Exec(&g_bootHeader, 1, 0);
	}
	dst = path;
	src = path;
	printf("No boot file !\n");
	while (1)
		;
}

static int
read_exe_header(fd, hdr)
	int fd;
	struct ExeHeader *hdr;
{
	if (read(fd, g_cnfBuf, 2048) < 2048)
		return 0;
	memcpy(hdr, g_cnfBuf + 16, 60);
	return 1;
}
