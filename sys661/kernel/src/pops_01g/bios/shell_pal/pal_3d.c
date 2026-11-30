/*
 * PlayStation 1 System ROM (PAL Shell 0x80030310..0x80030BC0)
 * 3D PlayStation diamond TMD logo loader and PAL/NTSC fog-fade animation.
 */

#include "pal_shell.h"

static int load_tmd_model(u_long *tmd);
static void init_diamond_db(SHELL_DB *db);

/* .data (0x800421C8..0x80042254) */
static MATRIX g_lightMat = {
	{ { 0, 0, 4000 }, { 0, -4000, 0 }, { -4000, 0, 0 } },
	{ 0, 0, 0 }
};

static MATRIX g_colorMat = {
	{ { 4000, 3000, 4000 }, { 4000, 3000, 4000 }, { 4000, 3000, 4000 } },
	{ 0, 0, 0 }
};

static MATRIX g_rotMat = {
	{ { 4092, 0, -188 }, { -73, 3775, -1590 }, { 173, 1591, 3771 } },
	{ 0, -340, 5888 }
};

static int g_unusedScale[4] = { 9192, 4096, 4096, 0 };
static int g_logoFrame = 0;
u_long *g_tmdPtr = g_tmdDiamond;
static SVECTOR g_unusedRot = { 260, -30, 0, 0 };
static long g_unusedTrans[3] = { 0, -340, 5888 };

/* .bss */
static POLY_F3 g_polyBuf[2][600];
SHELL_DB g_db[2];
TMD_POLY g_tmdPolys[600];

/* 0x80030310 */
void
draw_3d_diamond(void)
{
	RECT rect;
	long p;
	long otz;
	long flag;
	int npoly;
	int i;
	int db_idx;

	g_logoFrame = 0;
	ResetGraph(0);
	rect.x = 0;
	rect.y = 0;
	rect.w = 640;
	rect.h = (u_short)g_dispH;
	ClearImage(&rect, 0, 0, 0);
	InitGeom();
	npoly = load_tmd_model(g_tmdPtr);

	g_dispH = 480;
	SetDefDrawEnv(&g_db[0].draw, 0, 0, 640, 480);
	SetDefDrawEnv(&g_db[1].draw, 0, 0, 640, g_dispH);
	SetDefDispEnv(&g_db[0].disp, 0, 2, 640, g_dispH - 2);
	SetDefDispEnv(&g_db[1].disp, 0, 2, 640, g_dispH - 2);
	g_db[1].draw.dfe = 0;
	g_db[0].draw.dfe = 0;
	if (g_isPal != 0) {
		g_db[0].disp.screen.x = g_db[1].disp.screen.x = 3;
		g_db[0].disp.screen.y = g_db[1].disp.screen.y = 27;
		g_db[0].disp.screen.w = g_db[1].disp.screen.w = 0;
		g_db[0].disp.pad0 = g_db[1].disp.pad0 = 1;
	}
	g_db[1].disp.screen.h = (g_dispH - 8) / 2;
	g_db[0].disp.screen.h = (g_dispH - 8) / 2;

	SetGeomOffset(320, g_dispH / 2);
	SetGeomScreen(1024);
	SetBackColor(100, 100, 100);
	SetFarColor(0, 0, 0);
	SetFogNear(10000, 1024);

	init_diamond_db(&g_db[0]);
	init_diamond_db(&g_db[1]);
	SetColorMatrix(&g_colorMat);
	SetLightMatrix(&g_lightMat);

	g_logoFrame = 60;
	snd_play_chord1();
	SetRotMatrix(&g_rotMat);
	SetTransMatrix(&g_rotMat);
	SetDispMask(1);

	do {
		g_curDb = (g_curDb == &g_db[0]) ? &g_db[1] : &g_db[0];
		db_idx = (g_curDb == &g_db[0]) ? 0 : 1;
		ClearOTagR(g_curDb->ot, 1024);
		AddPrim(&g_curDb->ot[1023], &g_curDb->bg);

		if (g_logoFrame >= 60) {
			SetFogNear((g_logoFrame - 60) * 133 + 1000, 1024);
			for (i = 0; i < npoly; i++) {
				long isvis = RotAverageNclip3(
					&g_tmdPolys[i].v0, &g_tmdPolys[i].v1, &g_tmdPolys[i].v2,
					(long *)&g_polyBuf[db_idx][i].x0,
					(long *)&g_polyBuf[db_idx][i].x1,
					(long *)&g_polyBuf[db_idx][i].x2,
					&p, &otz, &flag);
				NormalColorDpq(&g_tmdPolys[i].n0, &g_tmdPolys[i].col, p,
					(CVECTOR *)&g_polyBuf[db_idx][i].r0);
				otz >>= 2;
				if (otz > 0 && otz < 1024 && isvis > 0)
					AddPrim(&g_curDb->ot[otz], &g_polyBuf[db_idx][i]);
			}
			DrawSync(0);
			VSync(0);
			PutDrawEnv(&g_curDb->draw);
			PutDispEnv(&g_curDb->disp);
			DrawOTag(&g_curDb->ot[1023]);
		}
		g_logoFrame++;
	} while (g_logoFrame < 91);

	snd_play_chord2();
}

/* 0x80030778 */
static int
load_tmd_model(u_long *tmd)
{
	u_long *verts;
	u_long *norms;
	int nprim;
	int i;

	tmd += 3;
	verts = tmd + (tmd[0] >> 2);
	norms = tmd + (tmd[2] >> 2);
	nprim = tmd[5];
	tmd += 7;

	for (i = 0; i < nprim; i++) {
		switch (*tmd >> 24) {
		case 0x20:
		{
			u_long w1 = tmd[2];
			u_long w2 = tmd[3];
			SVECTOR *v0 = (SVECTOR *)((w1 >> 16) * 8 + (u_long)verts);
			SVECTOR *v1 = (SVECTOR *)((w2 & 0xffff) * 8 + (u_long)verts);
			SVECTOR *v2 = (SVECTOR *)((w2 >> 16) * 8 + (u_long)verts);
			SVECTOR *n0 = (SVECTOR *)((w1 & 0xffff) * 8 + (u_long)norms);
			g_tmdPolys[i].v0.vx = v0->vx;
			g_tmdPolys[i].v0.vy = v0->vy;
			g_tmdPolys[i].v0.vz = v0->vz;
			g_tmdPolys[i].v1.vx = v1->vx;
			g_tmdPolys[i].v1.vy = v1->vy;
			g_tmdPolys[i].v1.vz = v1->vz;
			g_tmdPolys[i].v2.vx = v2->vx;
			g_tmdPolys[i].v2.vy = v2->vy;
			g_tmdPolys[i].v2.vz = v2->vz;
			g_tmdPolys[i].n0.vx = n0->vx;
			g_tmdPolys[i].n0.vy = n0->vy;
			g_tmdPolys[i].n0.vz = n0->vz;
			*(u_long *)&g_tmdPolys[i].col = tmd[1];
			tmd += 4;
			break;
		}
		case 0x30:
		{
			u_long w1 = tmd[2];
			u_long w2 = tmd[3];
			u_long w3 = tmd[4];
			SVECTOR *v0 = (SVECTOR *)((w1 >> 16) * 8 + (u_long)verts);
			SVECTOR *v1 = (SVECTOR *)((w2 >> 16) * 8 + (u_long)verts);
			SVECTOR *v2 = (SVECTOR *)((w3 >> 16) * 8 + (u_long)verts);
			u_long *n0 = (u_long *)((w1 & 0xffff) * 8 + (u_long)norms);
			u_long *n1 = (u_long *)((w2 & 0xffff) * 8 + (u_long)norms);
			u_long *n2 = (u_long *)((w3 & 0xffff) * 8 + (u_long)norms);
			g_tmdPolys[i].v0.vx = v0->vx;
			g_tmdPolys[i].v0.vy = v0->vy;
			g_tmdPolys[i].v0.vz = v0->vz;
			g_tmdPolys[i].v1.vx = v1->vx;
			g_tmdPolys[i].v1.vy = v1->vy;
			g_tmdPolys[i].v1.vz = v1->vz;
			g_tmdPolys[i].v2.vx = v2->vx;
			g_tmdPolys[i].v2.vy = v2->vy;
			g_tmdPolys[i].v2.vz = v2->vz;
			g_tmdPolys[i].n0.vx = ((u_int)((u_short *)n0)[0] + ((u_short *)n1)[0] + ((u_short *)n2)[0]) / 3;
			g_tmdPolys[i].n0.vy = ((u_int)((u_short *)n0)[1] + ((u_short *)n1)[1] + ((u_short *)n2)[1]) / 3;
			g_tmdPolys[i].n0.vz = (n0[1] + n1[1] + n2[1]) / 3;
			*(u_long *)&g_tmdPolys[i].col = tmd[1];
			g_tmdPolys[i].col.cd = 0x20;
			tmd += 5;
			break;
		}
		}
	}
	return nprim;
}

/* 0x80030AC4 */
static void
init_diamond_db(SHELL_DB *db)
{
	int i;

	SetPolyF4(&db->bg);
	db->bg.x0 = db->draw.clip.x;
	db->bg.y0 = db->draw.clip.y;
	db->bg.x1 = db->draw.clip.x + 640;
	db->bg.y1 = db->draw.clip.y;
	db->bg.x2 = db->draw.clip.x;
	db->bg.y2 = db->draw.clip.y + (u_short)g_dispH;
	db->bg.x3 = db->draw.clip.x + 640;
	db->bg.y3 = db->draw.clip.y + (u_short)g_dispH;
	db->bg.r0 = 0;
	db->bg.g0 = 0;
	db->bg.b0 = 0;

	for (i = 0; i < 600; i++)
		SetPolyF3(&g_polyBuf[(db == &g_db[0]) ? 0 : 1][i]);
}
