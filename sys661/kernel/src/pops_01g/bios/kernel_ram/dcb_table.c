/*
 * PlayStation 1 System ROM (Kernel RAM .data 0x00006EE0..0x00007210)
 * Device Control Block table (10 slots) and count
 * (compiled with cc2.11 -EL -O2 -G 0).
 */

extern int null_stub();

struct dcb {
	char *name;
	unsigned int flags;
	unsigned int block_size;
	char *desc;
	int (*init)();
	int (*open)();
	int (*action)();
	int (*close)();
	int (*ioctl)();
	int (*read)();
	int (*write)();
	int (*erase)();
	int (*undelete)();
	int (*firstfile)();
	int (*nextfile)();
	int (*format)();
	int (*chdir)();
	int (*rename)();
	int (*deinit)();
	int (*check)();
};

#define DCB_EMPTY { \
	0, 0, 0, 0, \
	null_stub, null_stub, null_stub, null_stub, \
	null_stub, null_stub, null_stub, null_stub, \
	null_stub, null_stub, null_stub, null_stub, \
	null_stub, null_stub, null_stub, null_stub \
}

struct dcb g_dcbs[10] = {
	DCB_EMPTY, DCB_EMPTY, DCB_EMPTY, DCB_EMPTY, DCB_EMPTY,
	DCB_EMPTY, DCB_EMPTY, DCB_EMPTY, DCB_EMPTY, DCB_EMPTY,
};

int g_numDcbs = 10;
