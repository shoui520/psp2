/*
 * PlayStation 1 System ROM (PAL Shell 0x80031850..0x80031E50)
 * Licensed-by screen fade-in and TIM/Kanji sprite builder (8 sprites).
 */

#include "pal_shell.h"

static void build_license_sprites(void);
static void init_license_prims(void);

/* .data (0x8004EDF0..0x8004EED0) */
static SPRITE_DESC g_licenseSprites[8] = {
	{ g_timScei,          { 640, 480, 16, 1 }, { 640,   0, 50, 40 }, 228, 280, 200, 40 },
	{ g_timTm,            { 640, 481, 16, 1 }, { 640,  40,  5,  8 }, 354, 401,  20,  8 },
	{ (void *)0x801e0000, { 640, 482, 16, 1 }, { 640,  48, 16, 16 }, 288, 396,  64, 16 },
	{ (void *)0x801e0000, { 640, 482, 16, 1 }, { 640,  64, 64, 16 }, 221, 336, 256, 16 },
	{ (void *)0x801e0000, { 640, 482, 16, 1 }, { 640,  80, 64, 16 }, 333, 336, 256, 16 },
	{ (void *)0x801e0000, { 640, 482, 16, 1 }, { 640,  96, 64, 16 }, 118, 356, 256, 16 },
	{ (void *)0x801e0000, { 640, 482, 16, 1 }, { 640, 112, 64, 16 }, 306, 356, 256, 16 },
	{ (void *)0x801e0000, { 640, 482, 16, 1 }, { 640, 128, 64, 16 }, 482, 356,  96, 16 },
};

int g_numLicenseSprites;
static SPRT g_sprt[8];

/* 0x80031850 */
int
draw_license_screen(void)
{
	int frame;
	int i;
	u_char col;

	ResetGraph(3);
	SetDefDrawEnv(&g_db[0].draw, 0, 2, 640, g_dispH - 2);
	SetDefDrawEnv(&g_db[1].draw, 0, 2, 640, g_dispH - 2);
	SetDefDispEnv(&g_db[0].disp, 0, 2, 640, g_dispH - 2);
	SetDefDispEnv(&g_db[1].disp, 0, 2, 640, g_dispH - 2);
	g_db[0].draw.tpage = g_db[1].draw.tpage = GetTPage(0, 0, 640, 0);
	if (g_isPal != 0) {
		g_db[1].disp.screen.x = g_db[0].disp.screen.x = 3;
		g_db[1].disp.screen.y = g_db[0].disp.screen.y = 27;
		g_db[1].disp.screen.w = g_db[0].disp.screen.w = 0;
		g_db[1].disp.pad0 = g_db[0].disp.pad0 = 1;
	}
	g_db[1].disp.screen.h = g_db[0].disp.screen.h = (g_dispH - 2) / 2;

	build_license_sprites();
	init_license_prims();

	col = 0;
	for (frame = 0; frame < 30; frame++) {
		g_curDb = (g_curDb == &g_db[0]) ? &g_db[1] : &g_db[0];
		ClearOTagR(g_curDb->ot, 1024);
		g_sprt[0].r0 = col;
		g_sprt[0].g0 = col;
		g_sprt[0].b0 = col;
		for (i = 0; i < g_numLicenseSprites; i++) {
			if ((i != 1 && i != 2) || g_regionCode[0] != ' ')
				AddPrim(&g_curDb->ot[5], &g_sprt[i]);
		}
		VSync(0);
		PutDispEnv(&g_curDb->disp);
		PutDrawEnv(&g_curDb->draw);
		DrawOTag(&g_curDb->ot[1023]);
		col += 5;
		snd_tick();
	}
	return 0;
}

/* 0x80031AB8 */
static void
build_license_sprites(void)
{
	TIM_IMAGE tim;
	char buf[128];
	int len;
	int i;

	len = strlen(g_licenseStr);
	for (i = 0; i < len; i++)
		buf[i] = g_licenseStr[i];
	for (; i < 128; i++)
		buf[i] = ' ';

	switch (len) {
	case 70:
		g_numLicenseSprites = 8;
		g_licenseSprites[5].x = 118;
		g_licenseSprites[6].x = 306;
		g_licenseSprites[7].x = 482;
		break;
	case 64:
		g_numLicenseSprites = 7;
		g_licenseSprites[5].x = 154;
		g_licenseSprites[6].x = 342;
		break;
	case 67:
		g_numLicenseSprites = 8;
		g_licenseSprites[5].x = 128;
		g_licenseSprites[6].x = 316;
		g_licenseSprites[7].x = 508;
		break;
	default:
		g_numLicenseSprites = 7;
		break;
	}

	for (i = g_numLicenseSprites - 1; i >= 0; i--) {
		if (i >= 2) {
			u_char *str;
			if (i == 2) {
				str = (u_char *)g_regionCode;
			} else {
				str = (u_char *)&buf[(i - 3) * 16];
				buf[(i - 3) * 16 + 16] = '\0';
			}
			Krom2Tim(str, (u_long *)0x801e0000,
				640, 0, 640, 482, 0xdad6, 0, 1);
		}
		OpenTIM((u_long *)g_licenseSprites[i].tim);
		ReadTIM(&tim);
		LoadImage(&g_licenseSprites[i].clut, tim.caddr);
		LoadImage(&g_licenseSprites[i].pix, tim.paddr);
	}
}

/* 0x80031D24 */
static void
init_license_prims(void)
{
	int i;

	for (i = 0; i < 8; i++) {
		((u_char *)&g_sprt[i])[3] = 4;
		g_sprt[i].code = 0x64;
		g_sprt[i].r0 = 0x80;
		g_sprt[i].g0 = 0x80;
		g_sprt[i].b0 = 0x80;
		g_sprt[i].x0 = g_licenseSprites[i].x;
		g_sprt[i].y0 = g_licenseSprites[i].y;
		g_sprt[i].w = g_licenseSprites[i].w;
		g_sprt[i].h = g_licenseSprites[i].h;
		g_sprt[i].u0 = g_licenseSprites[i].pix.x - 640;
		g_sprt[i].v0 = g_licenseSprites[i].pix.y;
		SetShadeTex(&g_sprt[i], 0);
		g_sprt[i].clut = GetClut(g_licenseSprites[i].clut.x, g_licenseSprites[i].clut.y);
	}
}
