/*
 * PlayStation 1 System ROM (NTSC Shell 0x80030000..0x80030580)
 * Boot Logo main entry, license text rendering, and fade-in screen.
 */

#include "psx_shell.h"

static void wait_vblanks(int n);
static int logo_sequence(void);
static void draw_license_screen(void);
static void build_license_sprites(void);
static void init_license_prims(void);

/* .data */
SHELL_DB *g_curDb __attribute__((section(".data.curdb"))) = &g_db[0];

extern u_long g_timScei[];

static SPRITE_DESC g_licenseSprites[6] = {
	{ g_timScei,      { 640, 480, 16, 1 }, { 640,   0, 50, 40 }, 228, 280, 200, 40 },
	{ (void *)0x801e0000, { 640, 482, 16, 1 }, { 640,  64, 64, 16 }, 221, 336, 256, 16 },
	{ (void *)0x801e0000, { 640, 482, 16, 1 }, { 640,  80, 64, 16 }, 333, 336, 256, 16 },
	{ (void *)0x801e0000, { 640, 482, 16, 1 }, { 640,  96, 64, 16 }, 118, 356, 256, 16 },
	{ (void *)0x801e0000, { 640, 482, 16, 1 }, { 640, 112, 64, 16 }, 306, 356, 256, 16 },
	{ (void *)0x801e0000, { 640, 482, 16, 1 }, { 640, 128, 64, 16 }, 482, 356,  96, 16 },
};

/* .bss / COMMON */
static int g_numLicenseSprites;
SHELL_DB g_db[2];
static SPRT g_sprt[6];

int
main(void)
{
	__main();
	ResetCallback();
	snd_init(1);
	snd_load_vab();
	cd_init();
	while (logo_sequence() != 0)
		;
	cd_deinit();
	wait_vblanks(120);
	return 0;
}

static void
wait_vblanks(int n)
{
	int i;

	for (i = 0; i < n; i++)
		VSync(0);
}

static int
logo_sequence(void)
{
	if (cd_read_license() < 0)
		return -1;
	snd_set_reverb_depth(94);
	draw_3d_diamond();
	draw_license_screen();
	while (snd_tick() == 1)
		VSync(0);
	VSync(0);
	ResetGraph(3);
	return 0;
}

static void
draw_license_screen(void)
{
	int frame;
	int i;
	int col;

	ResetGraph(3);
	SetDefDrawEnv(&g_db[0].draw, 0, 2, 640, 478);
	SetDefDrawEnv(&g_db[1].draw, 0, 2, 640, 478);
	SetDefDispEnv(&g_db[0].disp, 0, 2, 640, 478);
	SetDefDispEnv(&g_db[1].disp, 0, 2, 640, 478);
	g_db[0].draw.tpage = g_db[1].draw.tpage = GetTPage(0, 0, 640, 0);
	g_db[0].disp.screen.h = g_db[1].disp.screen.h = 239;
	build_license_sprites();
	init_license_prims();

	col = 0;
	for (frame = 0; frame < 30; frame++) {
		g_curDb = (g_curDb == &g_db[0]) ? &g_db[1] : &g_db[0];
		ClearOTagR(g_curDb->ot, 1024);
		g_sprt[0].r0 = col;
		g_sprt[0].g0 = col;
		g_sprt[0].b0 = col;
		for (i = 0; i < g_numLicenseSprites; i++)
			AddPrim(&g_curDb->ot[5], &g_sprt[i]);
		VSync(0);
		PutDispEnv(&g_curDb->disp);
		PutDrawEnv(&g_curDb->draw);
		DrawOTag(&g_curDb->ot[1023]);
		col += 5;
		snd_tick();
	}
}

static void
build_license_sprites(void)
{
	TIM_IMAGE tim;
	char buf[128];
	char *p;
	int len;
	int i;

	len = strlen(g_licenseStr);
	for (i = 0; i < len; i++)
		buf[i] = g_licenseStr[i];
	for (; i < 128; i++)
		buf[i] = ' ';

	switch (len) {
	case 70:
		g_numLicenseSprites = 6;
		g_licenseSprites[3].x = 118;
		g_licenseSprites[4].x = 306;
		g_licenseSprites[5].x = 482;
		break;
	case 64:
		g_numLicenseSprites = 5;
		g_licenseSprites[3].x = 154;
		g_licenseSprites[4].x = 342;
		break;
	default:
		g_numLicenseSprites = 5;
		break;
	}

	i = g_numLicenseSprites - 1;
	p = &buf[(i - 1) * 16];
	for (; i >= 0; i--, p -= 16) {
		if (i > 0) {
			p[16] = '\0';
			Krom2Tim((u_char *)p, (u_long *)0x801e0000,
				640, 0, 640, 482, 0xdad6, 0, 1);
		}
		OpenTIM((u_long *)g_licenseSprites[i].tim);
		ReadTIM(&tim);
		LoadImage(&g_licenseSprites[i].clut, tim.caddr);
		LoadImage(&g_licenseSprites[i].pix, tim.paddr);
	}
}

static void
init_license_prims(void)
{
	int i;
	SPRITE_DESC *d;
	SPRT *s;

	d = g_licenseSprites;
	s = g_sprt;
	for (i = 0; i < 6; i++, s++, d++) {
		((u_char *)s)[3] = 4;
		s->code = 0x64;
		s->r0 = 0x80;
		s->g0 = 0x80;
		s->b0 = 0x80;
		s->x0 = d->x;
		s->y0 = d->y;
		s->w = d->w;
		s->h = d->h;
		s->u0 = d->pix.x - 640;
		s->v0 = d->pix.y;
		SetShadeTex(s, 0);
		s->clut = GetClut(d->clut.x, d->clut.y);
	}
}
