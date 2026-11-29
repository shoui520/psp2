/*
 * PlayStation 1 System ROM (NTSC Shell 0x80030580..0x80030C90)
 * 3D PlayStation diamond TMD logo loader and fog-fade animation.
 */

#include "psx_shell.h"

static int load_tmd_model(u_long *tmd);
static void init_diamond_db(SHELL_DB *db);

/* .data */
extern u_long g_tmdDiamond[];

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

static int g_logoFrame = 0;

/* .bss / COMMON */
static POLY_F3 g_polyBuf[2][600];
TMD_POLY g_tmdPolys[600];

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
	rect.h = 480;
	ClearImage(&rect, 0, 0, 0);
	InitGeom();
	npoly = load_tmd_model(g_tmdDiamond);

	SetDefDrawEnv(&g_db[0].draw, 0, 0, 640, 480);
	SetDefDrawEnv(&g_db[1].draw, 0, 0, 640, 480);
	SetDefDispEnv(&g_db[0].disp, 0, 2, 640, 478);
	SetDefDispEnv(&g_db[1].disp, 0, 2, 640, 478);
	g_db[0].disp.screen.h = g_db[1].disp.screen.h = 236;
	g_db[0].draw.dfe = g_db[1].draw.dfe = 0;

	SetGeomOffset(320, 240);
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
			SetFogNear(g_logoFrame * 133 - 6980, 1024);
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

static int
load_tmd_model(u_long *tmd)
{
	u_long verts;
	u_long norms;
	u_long *prim;
	int nprim;
	int i;

	tmd += 3;
	verts = (u_long)(tmd + (tmd[0] >> 2));
	norms = (u_long)(tmd + (tmd[2] >> 2));
	nprim = tmd[5];
	prim = tmd + 7;

	for (i = 0; i < nprim; i++) {
		u_char mode = ((u_char *)prim)[3];
		if (mode == 0x20) {
			SVECTOR *v0 = (SVECTOR *)((((prim[2] >> 16) & 0xffff) << 3) + verts);
			SVECTOR *v1 = (SVECTOR *)(((prim[3] & 0xffff) << 3) + verts);
			SVECTOR *v2 = (SVECTOR *)((((prim[3] >> 16) & 0xffff) << 3) + verts);
			SVECTOR *n0 = (SVECTOR *)(((prim[2] & 0xffff) << 3) + norms);
			u_short v0x = v0->vx, v0y = v0->vy, v0z = v0->vz;
			u_short v1x = v1->vx, v1y = v1->vy, v1z = v1->vz;
			u_short v2x = v2->vx, v2y = v2->vy, v2z = v2->vz;
			u_short n0x = n0->vx, n0y = n0->vy, n0z = n0->vz;
			g_tmdPolys[i].v0.vx = v0x;
			g_tmdPolys[i].v0.vy = v0y;
			g_tmdPolys[i].v0.vz = v0z;
			g_tmdPolys[i].v1.vx = v1x;
			g_tmdPolys[i].v1.vy = v1y;
			g_tmdPolys[i].v1.vz = v1z;
			g_tmdPolys[i].v2.vx = v2x;
			g_tmdPolys[i].v2.vy = v2y;
			g_tmdPolys[i].v2.vz = v2z;
			g_tmdPolys[i].n0.vx = n0x;
			g_tmdPolys[i].n0.vy = n0y;
			g_tmdPolys[i].n0.vz = n0z;
			*(u_long *)&g_tmdPolys[i].col = prim[1];
			prim += 4;
		} else if (mode == 0x30) {
			u_long *n0 = (u_long *)(((prim[2] & 0xffff) << 3) + norms);
			u_long *n1 = (u_long *)(((prim[3] & 0xffff) << 3) + norms);
			u_long *n2 = (u_long *)(((prim[4] & 0xffff) << 3) + norms);
			SVECTOR *v0 = (SVECTOR *)((((prim[2] >> 16) & 0xffff) << 3) + verts);
			SVECTOR *v1 = (SVECTOR *)((((prim[3] >> 16) & 0xffff) << 3) + verts);
			SVECTOR *v2 = (SVECTOR *)((((prim[4] >> 16) & 0xffff) << 3) + verts);
			u_long w0 = n0[0], w1 = n1[0], w2 = n2[0];
			u_int nx = (w0 & 0xffff) + (w1 & 0xffff) + (w2 & 0xffff);
			u_int ny = (w0 >> 16) + (w1 >> 16) + (w2 >> 16);
			u_int nz = n0[1] + n1[1] + n2[1];
			u_short v0x = v0->vx, v0y = v0->vy, v0z = v0->vz;
			u_short v1x = v1->vx, v1y = v1->vy, v1z = v1->vz;
			u_short v2x = v2->vx, v2y = v2->vy, v2z = v2->vz;
			*(u_long *)&g_tmdPolys[i].col = prim[1];
			g_tmdPolys[i].v0.vx = v0x;
			g_tmdPolys[i].v0.vy = v0y;
			g_tmdPolys[i].v0.vz = v0z;
			g_tmdPolys[i].v1.vx = v1x;
			g_tmdPolys[i].v1.vy = v1y;
			g_tmdPolys[i].v1.vz = v1z;
			g_tmdPolys[i].v2.vx = v2x;
			g_tmdPolys[i].v2.vy = v2y;
			g_tmdPolys[i].v2.vz = v2z;
			g_tmdPolys[i].n0.vx = nx / 3;
			g_tmdPolys[i].n0.vy = ny / 3;
			g_tmdPolys[i].n0.vz = nz / 3;
			g_tmdPolys[i].col.cd = 0x20;
			prim += 5;
		}
	}
	return nprim;
}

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
	db->bg.y2 = db->draw.clip.y + 480;
	db->bg.x3 = db->draw.clip.x + 640;
	db->bg.y3 = db->draw.clip.y + 480;
	db->bg.r0 = 0;
	db->bg.g0 = 0;
	db->bg.b0 = 0;

	for (i = 0; i < 600; i++)
		SetPolyF3(&g_polyBuf[(db == &g_db[0]) ? 0 : 1][i]);
}
