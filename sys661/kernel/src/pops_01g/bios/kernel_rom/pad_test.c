/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC0C580..0xBFC0C830)
 * 6-button controller diagnostic test routines.
 */

extern int printf(char *fmt, ...);
extern void EnterCriticalSection(void);
extern void ExitCriticalSection(void);
extern void InitPad2(unsigned char *buf_a, int len_a, unsigned char *buf_b, int len_b);
extern void StartPad2(void);
extern int _b0_15(unsigned int mode, int *stock);
extern int _b0_16(void);

void test_pad_quick(int unused)
{
	int pad0, pad1;
	volatile int i;
	unsigned char buf_a[10];
	unsigned char buf_b[10];

	printf("test 6 button PAD (QUICK TYPE)\n");
	InitPad2(buf_a, 10, buf_b, 10);
	StartPad2();
	for (;;) {
		for (i = 0; i < 10000; i++)
			i = i;
		EnterCriticalSection();
		printf("A: ");
		for (i = 0; i < 10; i++)
			printf("%02x ", buf_a[i]);
		printf("\nB: ");
		for (i = 0; i < 10; i++)
			printf("%02x ", buf_b[i]);
		printf("\n");
		ExitCriticalSection();
	}
}

void test_pad_new(int unused)
{
	int unused_local;
	int stock;
	volatile int i;
	int ret;

	printf("test 6 button PAD (NEW)\n");
	stock = -1;
	if (!_b0_15(0x20000001, &stock))
		return;
	for (;;) {
		for (i = 0; i < 100000; i++)
			i = i;
		ret = _b0_16();
		EnterCriticalSection();
		printf("ret:%08x     stock:", ret);
		printf("  %08x", stock);
		printf("\n");
		ExitCriticalSection();
	}
}
