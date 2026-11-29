/*
 * PlayStation 1 System ROM (NTSC Shell 0x80039D80..0x8003D570)
 * PS-X SDK libgpu core system ($Id: sys.c,v 1.140 1998/01/12 07:52:27 noda Exp yos $).
 */

#include "psx_shell.h"

extern int ResetCallback(void);
extern int DMACallback(int ch, void (*fn)(void));
extern u_long SetIntrMask(u_long mask);
extern int VSync(int mode);
extern long GetVideoMode(void);
extern void GPU_cw(u_long cmd);
extern int printf(const char *fmt, ...);

typedef void (*gpu_fn)(void *, int);

struct gpu_vtable {
	const char *version;
	int (*add_queue2)(gpu_fn fn, void *arg1, int arg2);
	int (*add_queue)(gpu_fn fn, void *arg1, int copy_len, int arg2);
	int (*clear_image)(RECT *rect, u_long rgb);
	void (*cwc)(u_long cmd);
	int (*cwp)(u_long *p, int n);
	void (*otc)(void *ot);
	int (*store_image)(RECT *rect, u_long *p);
	int (*load_image)(RECT *rect, u_long *p);
	int (*exe_queue)(void);
	void (*nop)(void);
	int (*clear_otag_r)(u_long *ot, int n);
	u_long (*get_info)(int id);
	int (*reset)(int mode);
	u_long (*status)(void);
	int (*sync)(int mode);
};

struct gpu_env {
	u_char version;
	u_char que_mode;
	u_char debug;
	u_char reverse;
	short max_w;
	short max_h;
	int draw_busy;
	void (*sync_cb)(void);
	DRAWENV draw_env;
	DISPENV disp_env;
};

struct gpu_qentry {
	gpu_fn fn;
	void *arg1;
	int arg2;
	u_long data[21];
};

struct disp_range {
	u_short x0;
	u_short x1;
};

typedef struct {
	unsigned addr : 24;
	unsigned len : 8;
} P_TAG;

typedef struct {
	u_long tag;
	u_long code[2];
} DR_AREA;

typedef struct {
	u_long tag;
	u_long code[2];
} DR_OFFSET;

static int gpu_clear_image(RECT *rect, u_long rgb);
static int gpu_load_image(RECT *rect, u_long *p);
static int gpu_store_image(RECT *rect, u_long *p);
static void gpu_otc(void *ot);
static u_long gpu_get_info(int id);
static int gpu_add_queue(gpu_fn fn, void *arg1, int copy_len, int arg2);
static int gpu_exe_queue(void);
static void gpu_set_timeout(void);
static int gpu_check_timeout(void);
static int gpu_get_type(int mode);
static void gpu_bset(void *dst, int val, int n);
static void gpu_dma_restore_cb(void);
static int gpu_add_queue2(gpu_fn fn, void *arg1, int arg2);
static void gpu_cwc(u_long cmd);
static int gpu_cwp(u_long *p, int n);
static void gpu_nop(void);
static int gpu_clear_otag_r(u_long *ot, int n);
static int gpu_reset(int mode);
static u_long gpu_status(void);
static int gpu_sync(int mode);
static int gpu_set_draw_env_bg(DR_ENV *dr_env, DRAWENV *env);

static struct gpu_vtable g_gpuVtable = {
	"$Id: sys.c,v 1.140 1998/01/12 07:52:27 noda Exp yos $",
	gpu_add_queue2,
	gpu_add_queue,
	gpu_clear_image,
	gpu_cwc,
	gpu_cwp,
	gpu_otc,
	gpu_store_image,
	gpu_load_image,
	gpu_exe_queue,
	gpu_nop,
	gpu_clear_otag_r,
	gpu_get_info,
	gpu_reset,
	gpu_status,
	gpu_sync,
};

static struct gpu_vtable *g_gpu = &g_gpuVtable;
static int (*g_gpuPrintf)(const char *, ...) = printf;
static struct gpu_env g_gpuEnv = { 0 };

static u_long g_movePkt[5] = { 0x04ffffff, 0x80000000, 0, 0, 0 };
static u_long g_otTerm[5] = { 0x04ffffff, 0, 0, 0, 0 };
static u_long g_otDummy[5] = { 0, 0x80000000, 0, 0, 0x00010002 };

static struct disp_range g_dispRange[2][5] = {
	{
		{ 0x024e, 0x0c4e }, { 0x0258, 0x0c58 }, { 0x021b, 0x0c9b },
		{ 0x0267, 0x0c67 }, { 0x026c, 0x0c6c },
	},
	{
		{ 0x0262, 0x0c62 }, { 0x0270, 0x0c70 }, { 0x0230, 0x0cb0 },
		{ 0x027b, 0x0c7b }, { 0x0280, 0x0c80 },
	},
};

static u_char g_dispDot[5] = { 10, 8, 7, 5, 4 };

static volatile u_long *g_gpuData = (volatile u_long *)0x1f801810;
static volatile u_long *g_gpuStat = (volatile u_long *)0x1f801814;
static volatile u_long *g_dma2Madr = (volatile u_long *)0x1f8010a0;
static volatile u_long *g_dma2Bcr = (volatile u_long *)0x1f8010a4;
static volatile u_long *g_dma2Chcr = (volatile u_long *)0x1f8010a8;
static volatile u_long *g_dma6Madr = (volatile u_long *)0x1f8010e0;
static volatile u_long *g_dma6Bcr = (volatile u_long *)0x1f8010e4;
static volatile u_long *g_dma6Chcr = (volatile u_long *)0x1f8010e8;
static volatile u_long *g_dmaDpcr = (volatile u_long *)0x1f8010f0;

static volatile int g_qHead = 0;
static volatile int g_qTail = 0;
static volatile u_long g_imaskAdd = 0;
static volatile u_long g_imaskExe = 0;
static volatile int g_timeoutVsync = 0;
static volatile int g_timeoutCnt = 0;
static volatile u_long g_imaskReset = 0;

static int g_maxW[3] = { 1024, 1024, 1024 };
static int g_maxH[3] = { 512, 512, 1024 };

static u_long g_clearPkt[14];
static struct gpu_qentry g_gpuQueue[64];

static inline void
check_rect(const char *name, RECT *rect)
{
	if (g_gpuEnv.debug == 1) {
		if (rect->w > g_gpuEnv.max_w ||
		    rect->x + rect->w > g_gpuEnv.max_w ||
		    rect->y > g_gpuEnv.max_h ||
		    rect->y + rect->h > g_gpuEnv.max_h ||
		    rect->w <= 0 || rect->x < 0 || rect->y < 0 || rect->h <= 0) {
			g_gpuPrintf("%s:bad RECT", name);
			g_gpuPrintf("(%d,%d)-(%d,%d)\n",
				rect->x, rect->y, rect->w, rect->h);
		}
	} else if (g_gpuEnv.debug == 2) {
		g_gpuPrintf("%s:", name);
		g_gpuPrintf("(%d,%d)-(%d,%d)\n",
			rect->x, rect->y, rect->w, rect->h);
	}
}

/* 0x80039D80 */
DISPENV *
PutDispEnv(DISPENV *env)
{
	u_long mode = 0x08000000;

	if (g_gpuEnv.debug >= 2)
		g_gpuPrintf("PutDispEnv(%08x)...\n", env);

	g_gpu->cwc(0x05000000 | ((env->disp.y & 0x3ff) << 10) | (env->disp.x & 0x3ff));

	if (*(u_long *)&g_gpuEnv.disp_env.isinter != *(u_long *)&env->isinter ||
	    g_gpuEnv.disp_env.disp.x != env->disp.x ||
	    g_gpuEnv.disp_env.disp.y != env->disp.y ||
	    g_gpuEnv.disp_env.disp.w != env->disp.w ||
	    g_gpuEnv.disp_env.disp.h != env->disp.h) {
		env->pad0 = (u_char)GetVideoMode();
		if (env->pad0 == 1)
			mode |= 0x08;
		if (env->isrgb24)
			mode |= 0x10;
		if (env->isinter)
			mode |= 0x20;
		if (g_gpuEnv.reverse)
			mode |= 0x80;

		if (env->disp.w >= 561)
			mode |= 3;
		else if (env->disp.w >= 401)
			mode |= 2;
		else if (env->disp.w >= 353)
			mode |= 0x40;
		else if (env->disp.w >= 281)
			mode |= 1;

		if (env->pad0 == 0 ? (env->disp.h >= 257) : (env->disp.h >= 289))
			mode |= 0x24;

		g_gpu->cwc(mode);
		env->pad0 = 8;
	}

	if (g_gpuEnv.disp_env.screen.x != env->screen.x ||
	    g_gpuEnv.disp_env.screen.y != env->screen.y ||
	    g_gpuEnv.disp_env.screen.w != env->screen.w ||
	    g_gpuEnv.disp_env.screen.h != env->screen.h ||
	    env->pad0 == 8) {
		int y0, y1, x0, x1;
		int idx, base_x, span;
		short cx0, cx1, cy0, cy1;

		env->pad0 = (u_char)GetVideoMode();
		y0 = env->screen.y + (env->pad0 == 0 ? 16 : 19);
		y1 = y0 + (env->screen.h == 0 ? 240 : env->screen.h);

		if (env->disp.w >= 561)
			idx = 4;
		else if (env->disp.w >= 401)
			idx = 3;
		else if (env->disp.w >= 353)
			idx = 2;
		else if (env->disp.w >= 281)
			idx = 1;
		else
			idx = 0;

		base_x = g_dispRange[env->pad0][idx].x0;
		span = g_dispRange[env->pad0][idx].x1 - base_x;
		x0 = base_x + env->screen.x * g_dispDot[idx];
		if (env->screen.w != 0)
			x1 = x0 + ((span * env->screen.w) >> 8);
		else
			x1 = x0 + span;

		if (env->pad0 != 0) {
			if (x0 < 540)
				cx0 = 540;
			else if (x0 > 3220)
				cx0 = 3220;
			else
				cx0 = x0;

			if (x1 < cx0 + 4 * g_dispDot[idx])
				cx1 = cx0 + 4 * g_dispDot[idx];
			else if (x1 > 3260)
				cx1 = 3260;
			else
				cx1 = x1;

			if (y0 < 19)
				cy0 = 19;
			else if (y0 > 303)
				cy0 = 303;
			else
				cy0 = y0;

			if (y1 < cy0 + 2)
				cy1 = cy0 + 2;
			else if (y1 > 305)
				cy1 = 305;
			else
				cy1 = y1;
		} else {
			if (x0 < 500)
				cx0 = 500;
			else if (x0 > 3250)
				cx0 = 3250;
			else
				cx0 = x0;

			if (x1 < cx0 + 4 * g_dispDot[idx])
				cx1 = cx0 + 4 * g_dispDot[idx];
			else if (x1 > 3290)
				cx1 = 3290;
			else
				cx1 = x1;

			if (y0 < 16)
				cy0 = 16;
			else if (y0 > 257)
				cy0 = 257;
			else
				cy0 = y0;

			if (y1 < cy0 + 2)
				cy1 = cy0 + 2;
			else if (y1 > 258)
				cy1 = 258;
			else
				cy1 = y1;
		}

		g_gpu->cwc(0x06000000 | ((cx1 & 0xfff) << 12) | (cx0 & 0xfff));
		g_gpu->cwc(0x07000000 | ((cy1 & 0x3ff) << 10) | (cy0 & 0x3ff));
	}

	g_gpuEnv.disp_env = *env;
	return env;
}

/* 0x8003A2E0 */
u_long
get_mode(int dfe, int dtd, u_short tpage)
{
	return 0xe1000000 | (tpage & 0x9ff) | (dtd ? 0x200 : 0) | (dfe ? 0x400 : 0);
}

/* 0x8003A30C */
u_long
get_tw_tl(short x, short y)
{
	short cx, cy;

	if (x < 0)
		cx = 0;
	else if (x > g_gpuEnv.max_w - 1)
		cx = g_gpuEnv.max_w - 1;
	else
		cx = x;

	if (y < 0)
		cy = 0;
	else if (y > g_gpuEnv.max_h - 1)
		cy = g_gpuEnv.max_h - 1;
	else
		cy = y;

	return 0xe3000000 | ((cy & 0x3ff) << 10) | (cx & 0x3ff);
}

/* 0x8003A3A0 */
u_long
get_tw_br(short x, short y)
{
	short cx, cy;

	if (x < 0)
		cx = 0;
	else if (x > g_gpuEnv.max_w - 1)
		cx = g_gpuEnv.max_w - 1;
	else
		cx = x;

	if (y < 0)
		cy = 0;
	else if (y > g_gpuEnv.max_h - 1)
		cy = g_gpuEnv.max_h - 1;
	else
		cy = y;

	return 0xe4000000 | ((cy & 0x3ff) << 10) | (cx & 0x3ff);
}

/* 0x8003A434 */
u_long
get_ofs(short x, short y)
{
	return 0xe5000000 | ((y & 0x7ff) << 11) | (x & 0x7ff);
}

/* 0x8003A450 */
u_long
get_tw(RECT *tw)
{
	volatile int t[4];
	int x, y, w, h;

	if (tw == 0)
		return 0;
	x = ((u_char)tw->x) >> 3;
	y = ((u_char)tw->y) >> 3;
	w = ((-tw->w) & 0xff) >> 3;
	h = ((-tw->h) & 0xff) >> 3;
	t[0] = x;
	t[2] = w;
	t[1] = y;
	t[3] = h;
	return 0xe2000000 | (y << 15) | (x << 10) | (h << 5) | w;
}

/* 0x8003A4C8 */
static int
gpu_clear_image(RECT *rect, u_long rgb)
{
	if (rect->w < 0)
		rect->w = 0;
	else if (rect->w > g_gpuEnv.max_w - 1)
		rect->w = g_gpuEnv.max_w - 1;

	if (rect->h < 0)
		rect->h = 0;
	else if (rect->h > g_gpuEnv.max_h - 1)
		rect->h = g_gpuEnv.max_h - 1;

	if ((rect->x & 0x3f) != 0 || (rect->w & 0x3f) != 0) {
		g_clearPkt[0] = ((u_long)&g_clearPkt[10] & 0xffffff) | 0x08000000;
		g_clearPkt[1] = 0xe3000000;
		g_clearPkt[2] = 0xe4ffffff;
		g_clearPkt[3] = 0xe5000000;
		g_clearPkt[4] = 0xe6000000;
		g_clearPkt[5] = 0xe1000000 | (*g_gpuStat & 0x7ff) | ((rgb >> 31) << 10);
		g_clearPkt[6] = 0x60000000 | (rgb & 0xffffff);
		g_clearPkt[7] = *(u_long *)&rect->x;
		g_clearPkt[8] = *(u_long *)&rect->w;
		g_clearPkt[10] = 0x03ffffff;
		g_clearPkt[11] = gpu_get_info(3) | 0xe3000000;
		g_clearPkt[12] = gpu_get_info(4) | 0xe4000000;
		g_clearPkt[13] = gpu_get_info(5) | 0xe5000000;
	} else {
		g_clearPkt[0] = 0x05ffffff;
		g_clearPkt[1] = 0xe6000000;
		g_clearPkt[2] = 0xe1000000 | (*g_gpuStat & 0x7ff) | ((rgb >> 31) << 10);
		g_clearPkt[3] = 0x02000000 | (rgb & 0xffffff);
		g_clearPkt[4] = *(u_long *)&rect->x;
		g_clearPkt[5] = *(u_long *)&rect->w;
	}
	gpu_otc(g_clearPkt);
	return 0;
}

/* 0x8003A6F0 */
static int
gpu_load_image(RECT *rect, u_long *p)
{
	int words, blocks, rem;

	gpu_set_timeout();
	if (rect->w < 0)
		rect->w = 0;
	else if (rect->w > g_gpuEnv.max_w)
		rect->w = g_gpuEnv.max_w;

	if (rect->h < 0)
		rect->h = 0;
	else if (rect->h > g_gpuEnv.max_h)
		rect->h = g_gpuEnv.max_h;

	words = (rect->w * rect->h + 1) / 2;
	if (words <= 0)
		return -1;

	blocks = words / 16;
	rem = words % 16;

	while ((*g_gpuStat & 0x04000000) == 0) {
		if (gpu_check_timeout())
			return -1;
	}

	*g_gpuStat = 0x04000000;
	*g_gpuData = 0x01000000;
	*g_gpuData = 0xa0000000;
	*g_gpuData = *(u_long *)&rect->x;
	*g_gpuData = *(u_long *)&rect->w;

	while (rem--)
		*g_gpuData = *p++;

	if (blocks != 0) {
		*g_gpuStat = 0x04000002;
		*g_dma2Madr = (u_long)p;
		*g_dma2Bcr = (blocks << 16) | 0x10;
		*g_dma2Chcr = 0x01000201;
	}
	return 0;
}

/* 0x8003A8E8 */
static int
gpu_store_image(RECT *rect, u_long *p)
{
	int words, blocks, rem;

	gpu_set_timeout();
	if (rect->w < 0)
		rect->w = 0;
	else if (rect->w > g_gpuEnv.max_w)
		rect->w = g_gpuEnv.max_w;

	if (rect->h < 0)
		rect->h = 0;
	else if (rect->h > g_gpuEnv.max_h)
		rect->h = g_gpuEnv.max_h;

	words = (rect->w * rect->h + 1) / 2;
	if (words <= 0)
		return -1;

	blocks = words / 16;
	rem = words % 16;

	while ((*g_gpuStat & 0x04000000) == 0) {
		if (gpu_check_timeout())
			return -1;
	}

	*g_gpuStat = 0x04000000;
	*g_gpuData = 0x01000000;
	*g_gpuData = 0xc0000000;
	*g_gpuData = *(u_long *)&rect->x;
	*g_gpuData = *(u_long *)&rect->w;

	while ((*g_gpuStat & 0x08000000) == 0) {
		if (gpu_check_timeout())
			return -1;
	}

	while (rem--)
		*p++ = *g_gpuData;

	if (blocks != 0) {
		*g_gpuStat = 0x04000003;
		*g_dma2Madr = (u_long)p;
		*g_dma2Bcr = (blocks << 16) | 0x10;
		*g_dma2Chcr = 0x01000200;
	}
	return 0;
}

/* 0x8003AB34 */
static void
gpu_otc(void *ot)
{
	*g_gpuStat = 0x04000002;
	*g_dma2Madr = (u_long)ot;
	*g_dma2Bcr = 0;
	*g_dma2Chcr = 0x01000401;
}

/* 0x8003AB78 */
static u_long
gpu_get_info(int id)
{
	*g_gpuStat = 0x10000000 | id;
	return *g_gpuData & 0xffffff;
}

/* 0x8003ABA8 */
static int
gpu_add_queue(gpu_fn fn, void *arg1, int copy_len, int arg2)
{
	gpu_set_timeout();
	while (((g_qHead + 1) & 0x3f) == g_qTail) {
		if (gpu_check_timeout())
			return -1;
		gpu_exe_queue();
	}

	g_imaskAdd = SetIntrMask(0);
	g_gpuEnv.draw_busy = 1;

	if (g_gpuEnv.que_mode != 0 &&
	    (g_qHead != g_qTail || (*g_dma2Chcr & 0x01000000) != 0 || g_gpuEnv.sync_cb != 0)) {
		DMACallback(2, (void (*)(void))gpu_exe_queue);
		if (copy_len != 0) {
			u_long *src = (u_long *)arg1;
			int i;

			for (i = 0; i < copy_len / 4; i++)
				g_gpuQueue[g_qHead].data[i] = *src++;
			g_gpuQueue[g_qHead].arg1 = g_gpuQueue[g_qHead].data;
		} else {
			g_gpuQueue[g_qHead].arg1 = arg1;
		}
		g_gpuQueue[g_qHead].arg2 = arg2;
		g_gpuQueue[g_qHead].fn = fn;
		g_qHead = (g_qHead + 1) & 0x3f;
		SetIntrMask(g_imaskAdd);
		gpu_exe_queue();
		return (g_qHead - g_qTail) & 0x3f;
	} else {
		while ((*g_gpuStat & 0x04000000) == 0)
			;
		fn(arg1, arg2);
		SetIntrMask(g_imaskAdd);
		return 0;
	}
}

/* 0x8003AE54 */
static int
gpu_exe_queue(void)
{
	if ((*g_dma2Chcr & 0x01000000) != 0)
		return 1;

	g_imaskExe = SetIntrMask(0);
	while (g_qHead != g_qTail && (*g_dma2Chcr & 0x01000000) == 0) {
		if (((g_qTail + 1) & 0x3f) == g_qHead && g_gpuEnv.sync_cb == 0)
			DMACallback(2, 0);
		while ((*g_gpuStat & 0x04000000) == 0)
			;
		g_gpuQueue[g_qTail].fn(g_gpuQueue[g_qTail].arg1, g_gpuQueue[g_qTail].arg2);
		g_qTail = (g_qTail + 1) & 0x3f;
	}
	SetIntrMask(g_imaskExe);

	if (g_qHead == g_qTail && (*g_dma2Chcr & 0x01000000) == 0 &&
	    g_gpuEnv.draw_busy != 0 && g_gpuEnv.sync_cb != 0) {
		g_gpuEnv.draw_busy = 0;
		g_gpuEnv.sync_cb();
	}
	return (g_qHead - g_qTail) & 0x3f;
}

/* 0x8003B080 */
static void
gpu_set_timeout(void)
{
	g_timeoutVsync = VSync(-1) + 240;
	g_timeoutCnt = 0;
}

/* 0x8003B0B0 */
static int
gpu_check_timeout(void)
{
	if (VSync(-1) > g_timeoutVsync || g_timeoutCnt++ > 983040) {
		(void)*g_gpuStat;
		printf("GPU timeout:que=%d,stat=%08x,chcr=%08x,madr=%08x\n",
			(g_qHead - g_qTail) & 0x3f, *g_gpuStat, *g_dma2Chcr, *g_dma2Madr);
		g_imaskReset = SetIntrMask(0);
		g_qHead = g_qTail = 0;
		*g_dma2Chcr = 0x401;
		*g_dmaDpcr |= 0x800;
		*g_gpuStat = 0x02000000;
		*g_gpuStat = 0x01000000;
		SetIntrMask(g_imaskReset);
		return -1;
	}
	return 0;
}

/* 0x8003B1D8 */
static int
gpu_get_type(int mode)
{
	if (gpu_get_info(7) == 2) {
		if ((mode & 8) != 0) {
			*g_gpuStat = 0x09000001;
			return 2;
		}
		return 1;
	} else {
		*g_gpuData = 0xe1001000 | (*g_gpuStat & 0x2fff);
		return 0;
	}
}

/* 0x8003B264 */
static void
gpu_bset(void *dst, int val, int n)
{
	u_char *p = (u_char *)dst;

	while (n--)
		*p++ = (u_char)val;
}

/* 0x8003B28C */
int
ResetGraph(int mode)
{
	int m = mode & 7;

	switch (m) {
	case 0:
	case 3:
		printf("ResetGraph:jtb=%08x,env=%08x\n", &g_gpuVtable, &g_gpuEnv);
	case 5:
		gpu_bset(&g_gpuEnv, 0, sizeof(g_gpuEnv));
		ResetCallback();
		GPU_cw((u_long)g_gpu & 0xffffff);

		g_imaskReset = SetIntrMask(0);
		g_qHead = g_qTail = 0;
		switch (m) {
		case 0:
		case 5:
			*g_dma2Chcr = 0x401;
			*g_dmaDpcr |= 0x800;
			*g_gpuStat = 0;
			gpu_bset(g_gpuQueue, 0, sizeof(g_gpuQueue));
			break;
		case 1:
		case 3:
			*g_dma2Chcr = 0x401;
			*g_dmaDpcr |= 0x800;
			*g_gpuStat = 0x02000000;
			*g_gpuStat = 0x01000000;
			break;
		}
		SetIntrMask(g_imaskReset);

		g_gpuEnv.version = (m == 0) ? (u_char)gpu_get_type(mode) : 0;
		g_gpuEnv.que_mode = 1;
		g_gpuEnv.max_w = g_maxW[g_gpuEnv.version];
		g_gpuEnv.max_h = g_maxH[g_gpuEnv.version];
		gpu_bset(&g_gpuEnv.draw_env, -1, sizeof(g_gpuEnv.draw_env));
		gpu_bset(&g_gpuEnv.disp_env, -1, sizeof(g_gpuEnv.disp_env));
		return g_gpuEnv.version;
	default:
		if (g_gpuEnv.debug >= 2)
			g_gpuPrintf("ResetGraph(%d)...\n", mode);
		return g_gpu->reset(1);
	}
}

/* 0x8003B518 */
int
SetGraphDebug(int level)
{
	int old = g_gpuEnv.debug;

	g_gpuEnv.debug = level;
	if (level != 0)
		g_gpuPrintf("SetGraphDebug:level:%d,type:%d reverse:%d\n",
			level, g_gpuEnv.version, g_gpuEnv.reverse);
	return old;
}

/* 0x8003B584 */
int
SetGraphQueue(int mode)
{
	int old = g_gpuEnv.que_mode;

	if (g_gpuEnv.debug >= 2)
		g_gpuPrintf("SetGrapQue(%d)...\n", mode);
	if (mode != g_gpuEnv.que_mode) {
		g_gpu->reset(1);
		g_gpuEnv.que_mode = mode;
		DMACallback(2, 0);
	}
	return old;
}

/* 0x8003B638 */
int
GetGraphDebug(void)
{
	return g_gpuEnv.debug;
}

/* 0x8003B648 */
void *
DrawSyncCallback(void (*fn)(void))
{
	void (*old)(void);

	if (g_gpuEnv.debug >= 2)
		g_gpuPrintf("DrawSyncCallback(%08x)...\n", fn);
	old = g_gpuEnv.sync_cb;
	g_gpuEnv.sync_cb = fn;
	return (void *)old;
}

/* 0x8003B6B4 */
void
SetDispMask(int mask)
{
	if (g_gpuEnv.debug >= 2)
		g_gpuPrintf("SetDispMask(%d)...\n", mask);
	if (mask == 0)
		gpu_bset(&g_gpuEnv.disp_env, -1, sizeof(g_gpuEnv.disp_env));
	g_gpu->cwc(0x03000000 | (mask == 0));
}

/* 0x8003B758 */
int
DrawSync(int mode)
{
	if (g_gpuEnv.debug >= 2)
		g_gpuPrintf("DrawSync(%d)...\n", mode);
	return g_gpu->sync(mode);
}

/* 0x8003B7CC */
int
ClearImage(RECT *rect, u_char r, u_char g, u_char b)
{
	check_rect("ClearImage", rect);
	return g_gpu->add_queue((gpu_fn)g_gpu->clear_image, rect, sizeof(RECT),
		((u_long)b << 16) | ((u_long)g << 8) | r);
}

/* 0x8003B93C */
int
ClearImage2(RECT *rect, u_char r, u_char g, u_char b)
{
	check_rect("ClearImage2", rect);
	return g_gpu->add_queue((gpu_fn)g_gpu->clear_image, rect, sizeof(RECT),
		0x80000000 | ((u_long)b << 16) | ((u_long)g << 8) | r);
}

/* 0x8003BAB4 */
int
LoadImage(RECT *rect, u_long *p)
{
	check_rect("LoadImage", rect);
	return g_gpu->add_queue((gpu_fn)g_gpu->load_image, rect, sizeof(RECT), (int)p);
}

/* 0x8003BC00 */
int
StoreImage(RECT *rect, u_long *p)
{
	check_rect("StoreImage", rect);
	return g_gpu->add_queue((gpu_fn)g_gpu->store_image, rect, sizeof(RECT), (int)p);
}

/* 0x8003BD4C */
int
MoveImage(RECT *rect, int x, int y)
{
	check_rect("MoveImage", rect);
	if (rect->w == 0 || rect->h == 0)
		return -1;
	g_movePkt[2] = *(u_long *)&rect->x;
	g_movePkt[3] = ((u_long)y << 16) | (u_short)x;
	g_movePkt[4] = *(u_long *)&rect->w;
	return g_gpu->add_queue((gpu_fn)g_gpu->otc, g_movePkt, sizeof(g_movePkt), 0);
}

/* 0x8003BEF0 */
u_long *
ClearOTag(u_long *ot, int n)
{
	if (g_gpuEnv.debug >= 2)
		g_gpuPrintf("ClearOTag(%08x,%d)...\n", ot, n);
	while (--n) {
		((P_TAG *)ot)->len = 0;
		((P_TAG *)ot)->addr = (u_long)(ot + 1);
		ot++;
	}
	g_otDummy[0] = ((u_long)g_otTerm & 0xffffff) | 0x04000000;
	*ot = (u_long)g_otDummy & 0xffffff;
	return ot;
}

/* 0x8003BFC0 */
u_long *
ClearOTagR(u_long *ot, int n)
{
	if (g_gpuEnv.debug >= 2)
		g_gpuPrintf("ClearOTagR(%08x,%d)...\n", ot, n);
	g_gpu->clear_otag_r(ot, n);
	g_otDummy[0] = ((u_long)g_otTerm & 0xffffff) | 0x04000000;
	*ot = (u_long)g_otDummy & 0xffffff;
	return ot;
}

/* 0x8003C078 */
void
DrawPrim(void *p)
{
	int len = ((P_TAG *)p)->len;

	g_gpu->sync(0);
	g_gpu->cwp((u_long *)p + 1, len);
}

/* 0x8003C0D8 */
void
DrawOTag(u_long *p)
{
	if (g_gpuEnv.debug >= 2)
		g_gpuPrintf("DrawOTag(%08x)...\n", p);
	g_gpu->add_queue((gpu_fn)g_gpu->otc, p, 0, 0);
}

/* 0x8003C150 */
DRAWENV *
PutDrawEnv(DRAWENV *env)
{
	if (g_gpuEnv.debug >= 2)
		g_gpuPrintf("PutDrawEnv(%08x)...\n", env);
	gpu_set_draw_env_bg(&env->dr_env, env);
	((P_TAG *)&env->dr_env)->addr = 0xffffff;
	g_gpu->add_queue((gpu_fn)g_gpu->otc, &env->dr_env, sizeof(DR_ENV), 0);
	g_gpuEnv.draw_env = *env;
	return env;
}

/* 0x8003C24C */
void
DrawOTagEnv(u_long *p, DRAWENV *env)
{
	if (g_gpuEnv.debug >= 2)
		g_gpuPrintf("DrawOTagEnv(%08x,&08x)...\n", p, env);
	gpu_set_draw_env_bg(&env->dr_env, env);
	((P_TAG *)&env->dr_env)->addr = (u_long)p;
	g_gpu->add_queue((gpu_fn)g_gpu->otc, &env->dr_env, sizeof(DR_ENV), 0);
	g_gpuEnv.draw_env = *env;
}

/* 0x8003C360 */
DRAWENV *
GetDrawEnv(DRAWENV *env)
{
	*env = g_gpuEnv.draw_env;
	return env;
}

/* 0x8003C3C0 */
DISPENV *
GetDispEnv(DISPENV *env)
{
	*env = g_gpuEnv.disp_env;
	return env;
}

/* 0x8003C424 */
u_long
GetODE(void)
{
	return g_gpu->status() >> 31;
}

/* 0x8003C454 */
void
SetDrawArea(DR_AREA *p, RECT *r)
{
	((P_TAG *)p)->len = 2;
	p->code[0] = get_tw_tl(r->x, r->y);
	p->code[1] = get_tw_br(r->x + r->w - 1, r->y + r->h - 1);
}

/* 0x8003C4D4 */
void
SetDrawOffset(DR_OFFSET *p, u_short *ofs)
{
	((P_TAG *)p)->len = 2;
	p->code[0] = get_ofs(ofs[0], ofs[1]);
	p->code[1] = 0;
}

/* 0x8003C514 */
void
SetDrawEnv(DR_ENV *dr_env, DRAWENV *env)
{
	int len;

	dr_env->code[0] = get_tw_tl(env->clip.x, env->clip.y);
	dr_env->code[1] = get_tw_br(env->clip.x + env->clip.w - 1,
	                            env->clip.y + env->clip.h - 1);
	dr_env->code[2] = get_ofs(env->ofs[0], env->ofs[1]);
	dr_env->code[3] = get_mode(env->dfe, env->dtd, env->tpage);
	dr_env->code[4] = get_tw(&env->tw);
	dr_env->code[5] = 0xe6000000;
	len = 7;
	if (env->isbg != 0) {
		RECT r;

		r.x = env->clip.x;
		r.y = env->clip.y;
		r.w = env->clip.w;
		r.h = env->clip.h;
		if (r.w < 0)
			r.w = 0;
		else if (r.w > g_gpuEnv.max_w - 1)
			r.w = g_gpuEnv.max_w - 1;
		if (r.h < 0)
			r.h = 0;
		else if (r.h > g_gpuEnv.max_h - 1)
			r.h = g_gpuEnv.max_h - 1;
		r.x -= env->ofs[0];
		r.y -= env->ofs[1];
		dr_env->code[6] = 0x60000000 | ((u_long)env->b0 << 16) |
		                  ((u_long)env->g0 << 8) | env->r0;
		dr_env->code[7] = *(u_long *)&r.x;
		dr_env->code[8] = *(u_long *)&r.w;
		len = 10;
	}
	((P_TAG *)dr_env)->len = len - 1;
}

/* 0x8003C6D4 */
int
LoadImage2(RECT *rect, u_long *p)
{
	check_rect("LoadImage2", rect);
	gpu_set_timeout();
	while ((*g_dma2Chcr & 0x01000000) != 0 || (*g_gpuStat & 0x04000000) == 0) {
		if (gpu_check_timeout())
			return -1;
	}
	DMACallback(2, gpu_dma_restore_cb);
	g_gpu->load_image(rect, p);
	return 0;
}

/* 0x8003C8F4 */
int
StoreImage2(RECT *rect, u_long *p)
{
	check_rect("StoreImage", rect);
	gpu_set_timeout();
	while ((*g_dma2Chcr & 0x01000000) != 0 || (*g_gpuStat & 0x04000000) == 0) {
		if (gpu_check_timeout())
			return -1;
	}
	DMACallback(2, gpu_dma_restore_cb);
	g_gpu->store_image(rect, p);
	return 0;
}

/* 0x8003CB14 */
int
MoveImage2(RECT *rect, int x, int y)
{
	check_rect("MoveImage", rect);
	gpu_set_timeout();
	while ((*g_dma2Chcr & 0x01000000) != 0 || (*g_gpuStat & 0x04000000) == 0) {
		if (gpu_check_timeout())
			return -1;
	}
	DMACallback(2, gpu_dma_restore_cb);
	if (rect->w == 0 || rect->h == 0)
		return -1;
	g_movePkt[2] = *(u_long *)&rect->x;
	g_movePkt[3] = ((u_long)y << 16) | (u_short)x;
	g_movePkt[4] = *(u_long *)&rect->w;
	g_gpu->otc(g_movePkt);
	return 0;
}

/* 0x8003CD78 */
int
DrawOTag2(u_long *p)
{
	if (g_gpuEnv.debug >= 2)
		g_gpuPrintf("DrawOTag(%08x)...\n", p);
	gpu_set_timeout();
	while ((*g_dma2Chcr & 0x01000000) != 0 || (*g_gpuStat & 0x04000000) == 0) {
		if (gpu_check_timeout())
			return -1;
	}
	DMACallback(2, gpu_dma_restore_cb);
	g_gpu->otc(p);
	return 0;
}

/* 0x8003CEC0 */
static void
gpu_dma_restore_cb(void)
{
	DMACallback(2, (void (*)(void))gpu_exe_queue);
}

/* 0x8003CEE8 */
static int
gpu_add_queue2(gpu_fn fn, void *arg1, int arg2)
{
	return gpu_add_queue(fn, arg1, 0, arg2);
}

/* 0x8003CF0C */
static void
gpu_cwc(u_long cmd)
{
	*g_gpuStat = cmd;
}

/* 0x8003CF20 */
static int
gpu_cwp(u_long *p, int n)
{
	*g_gpuStat = 0x04000000;
	while (n--)
		*g_gpuData = *p++;
	return 0;
}

/* 0x8003CF64 */
static void
gpu_nop(void)
{
}

/* 0x8003CF6C */
static int
gpu_clear_otag_r(u_long *ot, int n)
{
	*g_dmaDpcr |= 0x08000000;
	*g_dma6Chcr = 0;
	*g_dma6Madr = (u_long)(ot + n - 1);
	*g_dma6Bcr = n;
	*g_dma6Chcr = 0x11000002;
	gpu_set_timeout();
	while ((*g_dma6Chcr & 0x01000000) != 0) {
		if (gpu_check_timeout())
			return -1;
	}
	return n;
}

/* 0x8003D048 */
static int
gpu_reset(int mode)
{
	g_imaskReset = SetIntrMask(0);
	g_qTail = 0;
	g_qHead = 0;

	switch (mode & 7) {
	case 0:
	case 5:
		*g_dma2Chcr = 0x401;
		*g_dmaDpcr |= 0x800;
		*g_gpuStat = 0;
		gpu_bset(g_gpuQueue, 0, sizeof(g_gpuQueue));
		break;
	case 1:
	case 3:
		*g_dma2Chcr = 0x401;
		*g_dmaDpcr |= 0x800;
		*g_gpuStat = 0x02000000;
		*g_gpuStat = 0x01000000;
		break;
	default:
		break;
	}

	SetIntrMask(g_imaskReset);
	if ((mode & 7) == 0)
		return gpu_get_type(mode);
	return 0;
}

/* 0x8003D184 */
static u_long
gpu_status(void)
{
	return *g_gpuStat;
}

/* 0x8003D19C */
static int
gpu_sync(int mode)
{
	if (mode != 0) {
		int rem = (g_qHead - g_qTail) & 0x3f;

		if (rem != 0)
			gpu_exe_queue();
		if ((*g_dma2Chcr & 0x01000000) != 0 || (*g_gpuStat & 0x04000000) == 0)
			return rem ? rem : 1;
		return rem;
	}

	gpu_set_timeout();
	while (g_qHead != g_qTail) {
		gpu_exe_queue();
		if (gpu_check_timeout())
			return -1;
	}
	while ((*g_dma2Chcr & 0x01000000) != 0 || (*g_gpuStat & 0x04000000) == 0) {
		if (gpu_check_timeout())
			return -1;
	}
	return 0;
}

/* 0x8003D354 */
static int
gpu_set_draw_env_bg(DR_ENV *dr_env, DRAWENV *env)
{
	int len;

	dr_env->code[0] = get_tw_tl(env->clip.x, env->clip.y);
	dr_env->code[1] = get_tw_br(env->clip.x + env->clip.w - 1,
	                            env->clip.y + env->clip.h - 1);
	dr_env->code[2] = get_ofs(env->ofs[0], env->ofs[1]);
	dr_env->code[3] = get_mode(env->dfe, env->dtd, env->tpage);
	dr_env->code[4] = get_tw(&env->tw);
	dr_env->code[5] = 0xe6000000;
	len = 7;
	if (env->isbg != 0) {
		RECT r;

		r.x = env->clip.x;
		r.y = env->clip.y;
		if (env->clip.w < 0)
			r.w = 0;
		else if (env->clip.w > g_gpuEnv.max_w - 1)
			r.w = g_gpuEnv.max_w - 1;
		else
			r.w = env->clip.w;
		if (env->clip.h < 0)
			r.h = 0;
		else if (env->clip.h > g_gpuEnv.max_h - 1)
			r.h = g_gpuEnv.max_h - 1;
		else
			r.h = env->clip.h;

		if ((r.x & 0x3f) != 0 || (r.w & 0x3f) != 0) {
			r.x -= env->ofs[0];
			r.y -= env->ofs[1];
			dr_env->code[6] = 0x60000000 | ((u_long)env->b0 << 16) |
			                  ((u_long)env->g0 << 8) | env->r0;
		} else {
			dr_env->code[6] = 0x02000000 | ((u_long)env->b0 << 16) |
			                  ((u_long)env->g0 << 8) | env->r0;
		}
		dr_env->code[7] = *(u_long *)&r.x;
		dr_env->code[8] = *(u_long *)&r.w;
		len = 10;
	}
	((P_TAG *)dr_env)->len = len - 1;
	return len;
}
