/*
 * PlayStation 1 System ROM (NTSC Shell)
 * Internal shared types and declarations for the PlayStation Boot Logo shell.
 */

#ifndef PSX_SHELL_H
#define PSX_SHELL_H

typedef unsigned char u_char;
typedef unsigned short u_short;
typedef unsigned int u_int;
typedef unsigned long u_long;

typedef struct {
	short x, y;
	short w, h;
} RECT;

typedef struct {
	short vx, vy, vz, pad;
} SVECTOR;

typedef struct {
	u_char r, g, b, cd;
} CVECTOR;

typedef struct {
	short m[3][3];
	long t[3];
} MATRIX;

typedef struct {
	u_long tag;
	u_long code[15];
} DR_ENV;

typedef struct {
	RECT clip;
	short ofs[2];
	RECT tw;
	u_short tpage;
	u_char dtd;
	u_char dfe;
	u_char isbg;
	u_char r0, g0, b0;
	DR_ENV dr_env;
} DRAWENV;

typedef struct {
	RECT disp;
	RECT screen;
	u_char isinter;
	u_char isrgb24;
	u_char pad0, pad1;
} DISPENV;

typedef struct {
	u_long tag;
	u_char r0, g0, b0, code;
	short x0, y0;
	u_char u0, v0;
	u_short clut;
	short w, h;
} SPRT;

typedef struct {
	u_long tag;
	u_char r0, g0, b0, code;
	short x0, y0;
	short x1, y1;
	short x2, y2;
} POLY_F3;

typedef struct {
	u_long tag;
	u_char r0, g0, b0, code;
	short x0, y0;
	short x1, y1;
	short x2, y2;
	short x3, y3;
} POLY_F4;

typedef struct {
	u_long mode;
	RECT *crect;
	u_long *caddr;
	RECT *prect;
	u_long *paddr;
} TIM_IMAGE;

typedef struct {
	DRAWENV draw;
	DISPENV disp;
	u_long ot[1024];
	POLY_F4 bg;
} SHELL_DB;

typedef struct {
	SVECTOR v0, v1, v2;
	SVECTOR n0;
	CVECTOR col;
} TMD_POLY;

typedef struct {
	void *tim;
	RECT clut;
	RECT pix;
	short x, y, w, h;
} SPRITE_DESC;

typedef struct intrp {
	struct intrp *next;
	void (*handler)();
	int (*verifier)();
	int pad;
} INTRP;

/* libapi */
extern void __main(void);
extern int TestEvent(u_long ev);
extern void SysEnqIntRP(int pri, INTRP *rp);
extern void SysDeqIntRP(int pri, INTRP *rp);
extern u_long OpenEvent(u_long desc, long spec, long mode, long (*func)());
extern long EnableEvent(u_long ev);
extern int strlen(const char *s);

/* libetc */
extern int ResetCallback(void);
extern int VSync(int mode);

/* libgpu */
extern int ResetGraph(int mode);
extern void SetDispMask(int mask);
extern int DrawSync(int mode);
extern int ClearImage(RECT *rect, u_char r, u_char g, u_char b);
extern int LoadImage(RECT *rect, u_long *p);
extern u_long *ClearOTagR(u_long *ot, int n);
extern void DrawOTag(u_long *p);
extern DRAWENV *PutDrawEnv(DRAWENV *env);
extern DISPENV *PutDispEnv(DISPENV *env);
extern DRAWENV *SetDefDrawEnv(DRAWENV *env, int x, int y, int w, int h);
extern DISPENV *SetDefDispEnv(DISPENV *env, int x, int y, int w, int h);
extern u_short GetTPage(int tp, int abr, int x, int y);
extern void AddPrim(void *ot, void *p);
extern int OpenTIM(u_long *addr);
extern TIM_IMAGE *ReadTIM(TIM_IMAGE *timimg);
extern void SetSemiTrans(void *p, int abe);
extern void SetShadeTex(void *p, int tge);
extern u_short GetClut(int x, int y);
extern void SetPolyF4(POLY_F4 *p);
extern void SetPolyF3(POLY_F3 *p);

/* libgte */
extern void InitGeom(void);
extern void SetGeomOffset(long ofx, long ofy);
extern void SetGeomScreen(long h);
extern void SetBackColor(long rbk, long gbk, long bbk);
extern void SetFarColor(long rfc, long gfc, long bfc);
extern void SetFogNear(long a, long h);
extern void SetColorMatrix(MATRIX *m);
extern void SetLightMatrix(MATRIX *m);
extern void SetRotMatrix(MATRIX *m);
extern void SetTransMatrix(MATRIX *m);
extern long RotAverageNclip3(SVECTOR *v0, SVECTOR *v1, SVECTOR *v2,
	long *sxy0, long *sxy1, long *sxy2, long *p, long *otz, long *flag);
extern void NormalColorDpq(SVECTOR *v0, CVECTOR *v1, long p, CVECTOR *v2);

/* krom2tim */
extern int Krom2Tim(u_char *sjis, u_long *taddr, int dx, int dy,
	int cdx, int cdy, u_int fg, u_int bg, int mode);

/* libcd */
extern int cd_cmd_seekl(u_char *loc);
extern void cd_low_init(void);
extern void cd_irq_handler1(void);
extern int cd_irq_verifier1(void);
extern void cd_irq_handler2(void);
extern int cd_irq_verifier2(void);

/* libsnd / libspu */
extern short SsUtSetReverbType(short type);
extern long SsUtReverbOn(void);
extern void SsUtSetReverbDepth(short ldepth, short rdepth);
extern void SsSetMVol(short voll, short volr);
extern void SsSetSerialVol(char s_num, short voll, short volr);
extern void SsSetSerialAttr(char s_num, char attr, char mode);
extern void SsSetMute(char mode);
extern void SpuInit(void);
extern short SsVabOpen(u_char *addr, void *buf);
#ifndef SND_VM_IMPL
extern int SsVmInit(char voices);
extern int SsVmKeyOn(short seq, short vabid, short prog, short note, short vol, char pan);
#endif
extern void SsVmFlush(void);
extern long _spu_ioctl(int mode, int cmd, void *arg);
extern u_long _spu_write(u_char *addr, u_long size);

/* Boot app cross-TU symbols */
extern SHELL_DB g_db[2];
extern SHELL_DB *g_curDb;
extern char g_licenseStr[];

extern void draw_3d_diamond(void);
#ifndef PAL_SHELL
extern int cd_read_license(void);
#endif
extern void cd_init(void);
extern void cd_deinit();
extern void snd_init(int reset);
extern void snd_load_vab(void);
extern void snd_set_reverb_depth(short depth);
extern int snd_tick(void);
extern void snd_play_chord1(void);
extern void snd_play_chord2(void);

#endif
