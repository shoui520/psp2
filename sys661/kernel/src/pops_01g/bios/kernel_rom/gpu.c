/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC03D80..0xBFC042A0)
 * Low-level GPU command, DMA, and sync routines (compiled with cc2.11 -EL -O2 -G 0).
 */

extern int printf();

static volatile unsigned int *g_gpuData  = (volatile unsigned int *)0x1f801810;
static volatile unsigned int *g_gpuStat  = (volatile unsigned int *)0x1f801814;
static volatile unsigned int *g_dma2Madr = (volatile unsigned int *)0x1f8010a0;
static volatile unsigned int *g_dma2Bcr  = (volatile unsigned int *)0x1f8010a4;
static volatile unsigned int *g_dma2Chcr = (volatile unsigned int *)0x1f8010a8;
static volatile unsigned int *g_dmaDpcr  = (volatile unsigned int *)0x1f8010f0;
static volatile unsigned int *g_dmaDicr  = (volatile unsigned int *)0x1f8010f4;

int gpu_sync();
static void gpu_timeout();
void gpu_abort_dma();

void
GPU_dw(x, y, w, h, src)
	int x;
	int y;
	int w;
	int h;
	unsigned int *src;
{
	int count;
	int timeout;

	timeout = 0x100000;
	while ((*g_gpuStat & 0x04000000) == 0) {
		if (timeout-- == 0)
			gpu_timeout("GPU_dw");
	}
	*g_gpuData = 0xa0000000;
	*g_gpuData = (y << 16) | (x & 0xffff);
	*g_gpuData = (h << 16) | (w & 0xffff);
	count = (unsigned int)(w * h) >> 1;
	while (count--) {
		*g_gpuData = *src;
		src++;
	}
}

void
gpu_send_dma(x, y, w, h, src)
	int x;
	int y;
	int w;
	int h;
	unsigned int src;
{
	int words;

	gpu_sync();
	*g_gpuData = 0xa0000000;
	*g_gpuData = (y << 16) | (x & 0xffff);
	*g_gpuData = (w & 0xffff) | (h << 16);
	*g_gpuStat = 0x04000002;
	*g_dmaDpcr |= 0x0800;
	*g_dma2Madr = src;
	words = (unsigned int)(w * h) >> 1;
	*g_dma2Bcr = ((words / 16) << 16) | 0x10;
	*g_dma2Chcr = 0x01000201;
}

void
SendGP1Command(cmd)
	unsigned int cmd;
{
	*g_gpuStat = cmd;
}

void
SendGP1Command_b(cmd)
	unsigned int cmd;
{
	*g_gpuStat = cmd;
}

void
GPU_cw(cmd)
	unsigned int cmd;
{
	gpu_sync();
	*g_gpuData = cmd;
}

void
GPU_cwp(src, count)
	unsigned int *src;
	int count;
{
	gpu_sync();
	while (count--) {
		*g_gpuData = *src;
		src++;
	}
}

void
send_gpu_linked_list(ot)
	unsigned int ot;
{
	printf("0x01(%08x)\n", ot);
	gpu_sync();
	*g_gpuStat = 0x04000002;
	*g_dmaDicr = 0;
	*g_dmaDpcr |= 0x0800;
	*g_dma2Madr = ot;
	*g_dma2Bcr = 0;
	printf("0x02\n");
	*g_dma2Chcr = 0x01000401;
	printf("0x03\n");
}

void
gpu_abort_dma()
{
	*g_dma2Chcr = 0x0401;
	*g_gpuStat = 0x04000000;
	*g_gpuStat = 0x02000000;
	*g_gpuStat = 0x01000000;
}

unsigned int
GetGPUStatus()
{
	return *g_gpuStat;
}

int
gpu_sync()
{
	int timeout;

	timeout = 0x10000000;
	if ((*g_gpuStat & 0x60000000) == 0) {
		while ((*g_gpuStat & 0x10000000) == 0) {
			if (timeout-- == 0) {
				gpu_timeout("GPU_sync(FG)");
				return -1;
			}
		}
		return 0;
	}
	while (*g_dma2Chcr & 0x01000000) {
		if (timeout-- == 0) {
			gpu_timeout("GPU_sync(BG)");
			return -1;
		}
	}
	timeout = 0x100000;
	while ((*g_gpuStat & 0x04000000) == 0)
		;
	if (timeout-- == 0) {
		gpu_timeout("GPU_sync(BG2)");
		return -1;
	}
	*g_gpuStat = 0x04000000;
	return 0;
}

static void
gpu_timeout(label)
	char *label;
{
	printf("%s timeout: gp1=%08x\n", label, *g_gpuStat);
	gpu_abort_dma();
}
