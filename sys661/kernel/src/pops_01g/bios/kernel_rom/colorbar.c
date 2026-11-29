/*
 * PlayStation 1 System ROM (Kernel ROM 0xBFC00460..0xBFC008A0)
 * Boot GPU diagnostics: color bars, blue/green error screens, VRAM clear,
 * and shaded quad draw helper (compiled with cc2.11 -EL -O2 -G 0).
 */

extern void SendGP1Command();
extern void GPU_cw();
extern void GPU_cwp();
extern void wbflush();
extern void wait_vblank();

static volatile unsigned int *g_cbGpuData = (volatile unsigned int *)0x1f801810;
static volatile unsigned int *g_cbGpuStat = (volatile unsigned int *)0x1f801814;

void fill_screen_rgb();
void clear_vram();
void draw_rect();

int
draw_colorbars()
{
	SendGP1Command(0x00000000);
	wbflush();
	SendGP1Command(0x03000000);
	wbflush();
	SendGP1Command(0x06c60260);
	wbflush();
	SendGP1Command(0x07040010);
	wbflush();
	GPU_cw(0xe1000400);
	wbflush();
	GPU_cw(0xe3000000);
	wbflush();
	GPU_cw(0xe407ffff);
	wbflush();
	GPU_cw(0xe5000000);
	wbflush();
	SendGP1Command(0x08000000);
	wbflush();
	SendGP1Command(0x08000000);
	wbflush();
	clear_vram();
	SendGP1Command(0x08000000);
	wbflush();
	clear_vram();

	draw_rect(0,   0, 32, 241, 255, 255, 255);
	draw_rect(32,  0, 32, 241, 255, 255, 0);
	draw_rect(64,  0, 32, 241, 0,   255, 255);
	draw_rect(96,  0, 32, 241, 0,   255, 0);
	draw_rect(128, 0, 32, 241, 255, 0,   255);
	draw_rect(160, 0, 32, 241, 255, 0,   0);
	draw_rect(192, 0, 32, 241, 0,   0,   255);
	draw_rect(224, 0, 32, 241, 0,   0,   0);
	return 0;
}

void
show_blue_screen()
{
	wait_vblank();
	fill_screen_rgb(0, 0, 0x45);
}

void
show_green_screen()
{
	wait_vblank();
	fill_screen_rgb(0, 0x45, 0);
}

void
fill_screen_rgb(r, g, b)
	int r;
	int g;
	int b;
{
	SendGP1Command(0x00000000);
	SendGP1Command(0x03000000);
	SendGP1Command(0x06c40240);
	GPU_cw(0xe1000400);
	GPU_cw(0xe3000000);
	GPU_cw(0xe407ffff);
	GPU_cw(0xe5000000);
	SendGP1Command(0x08000023);
	draw_rect(0, 0, 640, 240, r, g, b);
}

void
clear_vram()
{
	draw_rect(0,   0,   513, 257, 0, 0, 0);
	draw_rect(0,   256, 513, 257, 0, 0, 0);
	draw_rect(512, 0,   513, 257, 0, 0, 0);
	draw_rect(512, 256, 513, 257, 0, 0, 0);
}

void
draw_rect(x, y, w, h, r, g, b)
	int x;
	int y;
	int w;
	int h;
	int r;
	int g;
	int b;
{
	unsigned int pkt[5];

	pkt[0] = 0x28000000 | ((b & 0xff) << 16) | ((g & 0xff) << 8) | (r & 0xff);
	pkt[1] = (y << 16) | x;
	pkt[2] = (y << 16) | (x + w);
	pkt[3] = ((y + h) << 16) | x;
	pkt[4] = ((y + h) << 16) | (x + w);
	GPU_cwp(pkt, 5);
}
