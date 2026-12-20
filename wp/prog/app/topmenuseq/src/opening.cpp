#include <gxm.h>
#include <kernel.h>
#include <new>
#include <stdint.h>
#include <string.h>

#include "chara.h"
#include "clear_obj.h"
#include "display_buffers_psp2.h"
#include "render_queue.h"
#include "sh_heap.h"
#include "sh_log.h"
#include "shd_patcher.h"
#include "snd_sys.h"
#include "surface_psp2.h"
#include "touch_sys.h"
#include "wp_camera.h"
#include "wp_math.h"

extern TouchSys g_touchSys;
extern SndSys g_charaSndSysStorage;
extern CharaInputState g_charaInputStateStorage;
extern unsigned char g_charaDisplayStorage[];
extern unsigned int g_reflectVprogId;
extern unsigned int g_shadowFprogId;
extern unsigned int g_reflectFprogId;

extern void wpCharaSetupResourceDir(const char *name);
extern void wpCharaReleaseResourceDir(const char *name);
extern void wpCharaApplyCameraLighting(WpCamera *camera, GxmCmdBuffer *cmd, int mode);
extern int wpCharaPlayNarration(int id, unsigned char loop);
extern int wpCharaPlayNarrationForce(int id);
extern int wpCharaMotPlayById(void *motCtrl, unsigned int index, int loop);
struct WpMenuTouchMeView;
extern void wpMenuTouchMeInit(WpMenuTouchMeView *obj, WpCamera *camera);

struct OpeningObjDef {
	int m_slot;
	const char *m_model;
	const char *m_skel;
	const char *m_anims[16];
};

struct OpeningEvent {
	int m_frame;
	int m_opcode;
	uintptr_t m_args[8];
};

struct OpeningSlot {
	uint8_t m_hidden;
	uint8_t m_pad[3];
	CharaObject *m_obj;
};

struct OpeningLoopAnim {
	int m_slot;
	int m_animA;
	int m_animB;
	int m_delay;
	int m_pad;
	const char *m_seName;
	int m_timer;
	int m_toggle;
};

struct CharaOpeningState {
	enum {
		SLOT_NUM = 59,
		LOOP_NUM = 3,
	};

	WpCamera m_camera;
	WpCamera m_surfaceCamera;
	OpeningSlot m_slots[SLOT_NUM];
	CharaObject m_objects[SLOT_NUM];
	CharaObject m_touchMe;
	WpVec4 m_camTarget __attribute__((aligned(16)));
	int m_waitNarrationTimer;
	const OpeningEvent *m_events;
	int m_waitNarrationId;
	int m_waitNarrationFrame;
	uint8_t m_targetBack;
	uint8_t m_targetBackPad[3];
	int m_useScrScale;
	int m_frame;
	int m_eventIndex;
	uint8_t m_waitingTouch;
	uint8_t m_waitingTouchPad[3];
	int m_touchMinX;
	int m_touchMinY;
	int m_touchMaxX;
	int m_touchMaxY;
	int m_waitFrame;
	int m_waitDuration;
	uint8_t m_skipEnabled;
	uint8_t m_finished;
	uint8_t m_active;
	uint8_t m_activePad;
	int m_scrScaleMode;
	WpSndxMtState m_random;
	OpeningLoopAnim m_loopAnims[LOOP_NUM];
	int m_narrationHandle;
	int m_seHandle;
	uint8_t m_flushMode;
	uint8_t m_flushPad[3];
};

static const int s_openingWidth = 128;
static const int s_openingHeight = 200;

static SceGxmVertexProgram *s_openingReflectVprog = NULL;
static SceGxmFragmentProgram *s_openingReflectFprog = NULL;
static SceGxmVertexProgram *s_openingShadowVprog = NULL;
static SceGxmFragmentProgram *s_openingShadowFprog = NULL;
static const SceGxmProgramParameter *s_openingMvpParam = NULL;
static inline WpVertexBuffer &wpOpeningShadowMesh()
{
	static WpVertexBuffer s_mesh;
	return s_mesh;
}

static inline WpVertexBuffer &wpOpeningReflectMesh()
{
	static WpVertexBuffer s_mesh;
	return s_mesh;
}

static inline ColorSurfacePsp2 &wpOpeningSurface()
{
	static ColorSurfacePsp2 s_surface;
	return s_surface;
}

static const OpeningObjDef s_openingMode0Objs[] = {
	{ 0, NULL, "cam_pos", { "cam_pos", "cam_move" } },
	{ 1, NULL, "cam_scr", { "cam_scr", "cam_scr" } },
	{ 4, "tmp_title", "tmp_title", { "tmp_title_pos1", "title_pos1" } },
	{ 5, "md001_pict_base", "md001_pict_base", { "mm001_pict_A", "in_tchmis", "mm001_pict_D", "for_top", "mm001_pict_E", "urouro_away", "mm001_pict_G", "tap_wait", "mm001_pict_H", "welcome2top" } },
	{ 6, "md005_door", "md005_door", { "mm005_door_A", "openclose", "mm005_door_C", "door_down", "mm005_door_E", "door_open", "mm005_door_G", "door_knock", "mm005_door_G2", "door_knock2" } },
	{ 8, "md006_door_sh_A", NULL, { NULL } },
	{ 9, "md006_door_sh_B", NULL, { NULL } },
	{ 10, "md008_spher_tmp", "md008_spher_tmp", { "mm008_spher_tmp", "sphere_in", "mm008_spher_tmp2", "sphere_loop" } },
	{ 11, "md007_spher_test", "md007_spher_test", { "mm007_spher_test", "scr_open" } },
	{ 12, "mask", NULL, { NULL } },
	{ 13, "test_A_plane_to_sphere_base", "test_A_plane_to_sphere_base", { "test_A_plane_to_sphere", "p2s" } },
	{ 14, "test_B_plane_to_sphere_base", "test_B_plane_to_sphere_base", { "test_B_plane_to_sphere", "p2s" } },
	{ 15, "test_C_plane_to_sphere_base", "test_C_plane_to_sphere_base", { "test_C_plane_to_sphere", "p2s" } },
	{ 16, "test_D_plane_to_sphere_base", "test_D_plane_to_sphere_base", { "test_D_plane_to_sphere", "p2s" } },
	{ 17, "test_E_plane_to_sphere_base", "test_E_plane_to_sphere_base", { "test_E_plane_to_sphere", "p2s" } },
	{ 18, "test_A_sphere_to_icon_base", "test_A_sphere_to_icon_base", { "test_A_sphere_to_icon", "s2i" } },
	{ 19, "test_B_sphere_to_icon_base", "test_B_sphere_to_icon_base", { "test_B_sphere_to_icon", "s2i" } },
	{ 20, "test_C_sphere_to_icon_base", "test_C_sphere_to_icon_base", { "test_C_sphere_to_icon", "s2i" } },
	{ 21, "test_D_sphere_to_icon_base", "test_D_sphere_to_icon_base", { "test_D_sphere_to_icon", "s2i" } },
	{ 22, "test_E_sphere_to_icon_base", "test_E_sphere_to_icon_base", { "test_E_sphere_to_icon", "s2i" } },
	{ 24, "md009_A_plane", "md009_A_plane", { "mm009_A_plane", "a_pln" } },
	{ 25, "md010_B_plane", "md010_B_plane", { "mm010_B_plane", "b_pln" } },
	{ 26, "md011_C_plane", "md011_C_plane", { "mm011_C_plane", "c_pln" } },
	{ 27, "md012_D_plane", "md012_D_plane", { "mm012_D_plane", "d_pln" } },
	{ 28, "md013_E_plane", "md013_E_plane", { "mm013_E_plane", "e_pln" } },
	{ 29, "ribon_A_base", "ribon_A_base", { "ribon_A", "rbn_a" } },
	{ 30, "ribon_B_base", "ribon_B_base", { "ribon_B", "rbn_b" } },
	{ 31, "ribon_C_base", "ribon_C_base", { "ribon_C", "rbn_c" } },
	{ 32, "ribon_D_base", "ribon_D_base", { "ribon_D", "rbn_d" } },
	{ 33, "ribon_E_base", "ribon_E_base", { "ribon_E", "rbn_e" } },
	{ 34, "md020_shadow", "md020_shadow", { "mm020_shadow_dondon", "dondon", "mm020_shadow_normal", "normal", "mm020_shadow_open", "open", "mm020_shadow_taore", "taore", "mm020_shadow_dondon2", "dondon2" } },
	{ 36, "effect01_A_base", "effect01_A_base", { "effect01_A", "ef_1" } },
	{ 37, "effect01_B_base", "effect01_B_base", { "effect01_B", "ef_1" } },
	{ 38, "effect01_C_base", "effect01_C_base", { "effect01_C", "ef_1" } },
	{ 39, "effect01_D_base", "effect01_D_base", { "effect01_D", "ef_1" } },
	{ 40, "effect01_E_base", "effect01_E_base", { "effect01_E", "ef_1" } },
	{ 41, "effect02_A_base", "effect02_A_base", { "effect02_A", "ef_2" } },
	{ 42, "effect02_B_base", "effect02_B_base", { "effect02_B", "ef_2" } },
	{ 43, "effect02_C_base", "effect02_C_base", { "effect02_C", "ef_2" } },
	{ 44, "effect02_D_base", "effect02_D_base", { "effect02_D", "ef_2" } },
	{ 45, "effect02_E_base", "effect02_E_base", { "effect02_E", "ef_2" } },
	{ 46, NULL, "pict_shadow", { "pict_shadow", "pict_shadow" } },
	{ 47, NULL, "pict_shadow_renderbase", { "pict_shadow_renderbase", "pict_shrb" } },
	{ 48, "effect03_A_base", "effect03_A_base", { "effect03_A", "ef_3" } },
	{ 49, "effect03_B_base", "effect03_B_base", { "effect03_B", "ef_3" } },
	{ 50, "effect03_C_base", "effect03_C_base", { "effect03_C", "ef_3" } },
	{ 51, "effect03_D_base", "effect03_D_base", { "effect03_D", "ef_3" } },
	{ 52, "effect03_E_base", "effect03_E_base", { "effect03_E", "ef_3" } },
	{ 3, "adjust", "adjust", { "adjust_pos", "adjust" } },
	{ 54, "adjust_title", "adjust_title", { "adjust_title_pos", "adjust_title" } },
	{ 55, "md030_door_ref", "md030_door_ref", { "mm030_door_ref_A", "door_ref", "mm030_door_ref_G", "ref_dondon", "mm030_door_ref_G2", "ref_dondon2" } },
	{ 7, "md005_door2", "md005_door2", { "mm005_door2", "door_LFD" } },
	{ 56, "md030_door_ref_mask", "md030_door_ref_mask", { "mm030_door_ref_mask", "ref_mask" } },
	{ 57, "adjust_ref_base", "adjust_ref_base", { "adjust_ref", "ref_adj" } },
	{ 58, "adjust_ref2_base", "adjust_ref2_base", { "adjust_ref2", "ref_adj2" } },
	{ 59, NULL, NULL, { NULL } },
};

static const OpeningObjDef s_openingMode1Objs[] = {
	{ 0, NULL, "cam_pos", { "cam_pos2", "cam_move_2nd" } },
	{ 1, NULL, "cam_scr", { "cam_scr2", "cam_scr_2nd" } },
	{ 4, "tmp_title", "tmp_title", { "tmp_title_pos2", "title_pos2" } },
	{ 5, "md001_pict_base", "md001_pict_base", { "mm001_pict_F", "2nd" } },
	{ 46, NULL, "pict_shadow", { "pict_shadow", "pict_shadow" } },
	{ 47, NULL, "pict_shadow_renderbase", { "pict_shadow_renderbase", "pict_shrb" } },
	{ 54, "adjust_title", "adjust_title", { "adjust_title_pos", "adjust_title" } },
	{ 59, NULL, NULL, { NULL } },
};

static const OpeningEvent s_openingMode0Events[] = {
	{ 0, 1, { 0 } },
	{ 0, 1, { 46 } },
	{ 0, 1, { 47 } },
	{ 0, 4, { 0, (uintptr_t)"cam_move" } },
	{ 0, 8, { 0 } },
	{ 0, 1, { 1 } },
	{ 0, 1, { 5 } },
	{ 0, 3, { 5, (uintptr_t)-700, (uintptr_t)-220, (uintptr_t)5 } },
	{ 0, 3, { 6, (uintptr_t)-737, (uintptr_t)-212, (uintptr_t)0 } },
	{ 0, 3, { 8, (uintptr_t)-737, (uintptr_t)-212, (uintptr_t)0 } },
	{ 0, 1, { 7 } },
	{ 0, 1, { 56 } },
	{ 0, 1, { 8 } },
	{ 0, 1, { 9 } },
	{ 0, 3, { 9, (uintptr_t)-737, (uintptr_t)-212, (uintptr_t)0 } },
	{ 0, 3, { 34, (uintptr_t)-737, (uintptr_t)-212, (uintptr_t)-50 } },
	{ 0, 12, { 4 } },
	{ 0, 4, { 4, (uintptr_t)"title_pos1" } },
	{ 0, 13, { 4, 255, 255, 1 } },
	{ 0, 3, { 4, (uintptr_t)-340, (uintptr_t)-150, (uintptr_t)-300 } },
	{ 0, 3, { 2, (uintptr_t)0, (uintptr_t)0, (uintptr_t)-600 } },
	{ 0, 3, { 55, (uintptr_t)-737, (uintptr_t)-212, (uintptr_t)0 } },
	{ 0, 1, { 24 } },
	{ 0, 1, { 25 } },
	{ 0, 1, { 26 } },
	{ 0, 1, { 27 } },
	{ 0, 1, { 28 } },
	{ 0, 1, { 10 } },
	{ 0, 1, { 11 } },
	{ 0, 1, { 12 } },
	{ 0, 1, { 13 } },
	{ 0, 1, { 14 } },
	{ 0, 1, { 15 } },
	{ 0, 1, { 16 } },
	{ 0, 1, { 17 } },
	{ 0, 1, { 18 } },
	{ 0, 1, { 19 } },
	{ 0, 1, { 20 } },
	{ 0, 1, { 21 } },
	{ 0, 1, { 22 } },
	{ 0, 1, { 34 } },
	{ 0, 1, { 29 } },
	{ 0, 1, { 30 } },
	{ 0, 1, { 31 } },
	{ 0, 1, { 32 } },
	{ 0, 1, { 33 } },
	{ 0, 1, { 3 } },
	{ 0, 1, { 23 } },
	{ 0, 12, { 23 } },
	{ 0, 10, { 0 } },
	{ 0, 1, { 35 } },
	{ 0, 11, { 35 } },
	{ 0, 1, { 36 } },
	{ 0, 1, { 37 } },
	{ 0, 1, { 38 } },
	{ 0, 1, { 39 } },
	{ 0, 1, { 40 } },
	{ 0, 1, { 41 } },
	{ 0, 1, { 42 } },
	{ 0, 1, { 43 } },
	{ 0, 1, { 44 } },
	{ 0, 1, { 45 } },
	{ 0, 1, { 48 } },
	{ 0, 1, { 49 } },
	{ 0, 1, { 50 } },
	{ 0, 1, { 51 } },
	{ 0, 1, { 52 } },
	{ 0, 1, { 58 } },
	{ 0, 13, { 7, 255, 255, 1 } },
	{ 0, 13, { 9, 255, 255, 1 } },
	{ 0, 13, { 26, 255, 255, 1 } },
	{ 0, 13, { 15, 255, 255, 1 } },
	{ 0, 13, { 20, 255, 255, 1 } },
	{ 0, 13, { 25, 255, 255, 1 } },
	{ 0, 13, { 14, 255, 255, 1 } },
	{ 0, 13, { 19, 255, 255, 1 } },
	{ 0, 13, { 28, 255, 255, 1 } },
	{ 0, 13, { 17, 255, 255, 1 } },
	{ 0, 13, { 22, 255, 255, 1 } },
	{ 0, 13, { 10, 255, 255, 1 } },
	{ 0, 13, { 54, 255, 255, 1 } },
	{ 0, 13, { 55, 255, 255, 1 } },
	{ 0, 13, { 56, 255, 255, 1 } },
	{ 0, 0, { 6 } },
	{ 0, 4, { 6, (uintptr_t)"door_knock" } },
	{ 0, 4, { 6, 0 } },
	{ 0, 0, { 34 } },
	{ 0, 4, { 34, (uintptr_t)"dondon" } },
	{ 0, 4, { 34, 0 } },
	{ 0, 11, { 6 } },
	{ 0, 11, { 8 } },
	{ 0, 11, { 5 } },
	{ 0, 0, { 56 } },
	{ 0, 4, { 56, (uintptr_t)"ref_mask" } },
	{ 0, 3, { 56, (uintptr_t)-776, (uintptr_t)-332, (uintptr_t)0 } },
	{ 0, 4, { 6, 0 } },
	{ 0, 4, { 55, (uintptr_t)"door_ref" } },
	{ 0, 4, { 55, 0 } },
	{ 0, 3, { 54, (uintptr_t)-340, (uintptr_t)-150, (uintptr_t)100 } },
	{ 0, 12, { 54 } },
	{ 0, 0, { 54 } },
	{ 0, 13, { 54, 255, 0, 55 } },
	{ 0, 16, { 0 } },
	{ 55, 1, { 54 } },
	{ 55, 14, { 1, 1 } },
	{ 55, 4, { 1, (uintptr_t)"cam_scr" } },
	{ 55, 17, { 0 } },
	{ 55, 1, { 0 } },
	{ 55, 4, { 0, (uintptr_t)"cam_move" } },
	{ 55, 8, { 0 } },
	{ 60, 6, { 0 } },
	{ 240, 13, { 4, 255, 0, 115 } },
	{ 380, 5, { 6, (uintptr_t)"door_knock", (uintptr_t)"door_knock2", 120, 180, (uintptr_t)"TOP_OP_KNOCK" } },
	{ 380, 5, { 34, (uintptr_t)"dondon", (uintptr_t)"dondon2", 120, 180, 0 } },
	{ 380, 5, { 55, (uintptr_t)"ref_dondon", (uintptr_t)"ref_dondon2", 120, 180, 0 } },
	{ 400, 12, { 6 } },
	{ 400, 12, { 8 } },
	{ 400, 12, { 56 } },
	{ 400, 12, { 5 } },
	{ 400, 6, { 1 } },
	{ 400, 4, { 1, 0 } },
	{ 400, 4, { 0, 0 } },
	{ 400, 7, { 0, 0, 1920, 1088, 2, 500, 270 } },
	{ 400, 2, { (uintptr_t)NULL } },
	{ 400, 5, { 6, 0, 0, 0, 0, 0 } },
	{ 400, 5, { 34, 0, 0, 0, 0, 0 } },
	{ 400, 5, { 55, 0, 0, 0, 0, 0 } },
	{ 400, 0, { 8 } },
	{ 400, 4, { 6, (uintptr_t)"openclose" } },
	{ 400, 2, { (uintptr_t)"TOP_OP_DOOROPEN" } },
	{ 400, 4, { 34, (uintptr_t)"open" } },
	{ 400, 4, { 55, (uintptr_t)"door_ref" } },
	{ 400, 0, { 5 } },
	{ 400, 4, { 5, (uintptr_t)"in_tchmis" } },
	{ 400, 4, { 46, (uintptr_t)"pict_shadow" } },
	{ 400, 4, { 47, (uintptr_t)"pict_shrb" } },
	{ 400, 13, { 56, 255, 210, 60 } },
	{ 540, 13, { 56, 210, 255, 35 } },
	{ 575, 2, { (uintptr_t)"TOP_OP_DOORCLOSE" } },
	{ 576, 1, { 8 } },
	{ 596, 4, { 6, (uintptr_t)"door_down" } },
	{ 596, 4, { 34, (uintptr_t)"taore" } },
	{ 600, 6, { 25 } },
	{ 699, 3, { 55, (uintptr_t)-737, (uintptr_t)-212, (uintptr_t)-20 } },
	{ 699, 13, { 57, 64, 64 } },
	{ 699, 3, { 57, (uintptr_t)-737, (uintptr_t)-212, (uintptr_t)0 } },
	{ 699, 0, { 57 } },
	{ 699, 4, { 57, (uintptr_t)"ref_adj" } },
	{ 699, 13, { 57, 64, 16, 7 } },
	{ 700, 11, { 6 } },
	{ 700, 11, { 8 } },
	{ 700, 11, { 5 } },
	{ 700, 11, { 56 } },
	{ 700, 1, { 56 } },
	{ 711, 13, { 57, 16, 64, 4 } },
	{ 715, 1, { 57 } },
	{ 954, 4, { 0, 1 } },
	{ 954, 8, { 0, 550 } },
	{ 954, 3, { 6, (uintptr_t)-737, (uintptr_t)-212, (uintptr_t)-50 } },
	{ 954, 3, { 9, (uintptr_t)-737, (uintptr_t)-212, (uintptr_t)-50 } },
	{ 954, 3, { 55, (uintptr_t)-737, (uintptr_t)-212, (uintptr_t)-80 } },
	{ 954, 0, { 9 } },
	{ 954, 11, { 9 } },
	{ 954, 1, { 34 } },
	{ 954, 4, { 6, (uintptr_t)"door_open" } },
	{ 954, 0, { 10 } },
	{ 954, 4, { 10, (uintptr_t)"sphere_in" } },
	{ 954, 12, { 10 } },
	{ 954, 2, { (uintptr_t)"TOP_OP_TAMA_APPEAR" } },
	{ 959, 12, { 6 } },
	{ 959, 13, { 58, 16, 16 } },
	{ 959, 3, { 58, (uintptr_t)-737, (uintptr_t)-212, (uintptr_t)0 } },
	{ 959, 0, { 58 } },
	{ 959, 4, { 58, (uintptr_t)"ref_adj2" } },
	{ 959, 13, { 58, 0, 48, 6 } },
	{ 960, 0, { 3 } },
	{ 960, 3, { 3, (uintptr_t)-737, (uintptr_t)-100, (uintptr_t)0 } },
	{ 960, 13, { 3, 0, 255, 25 } },
	{ 962, 13, { 10, 0, 255, 8 } },
	{ 965, 13, { 58, 48, 16, 8 } },
	{ 978, 13, { 58, 16, 64, 6 } },
	{ 984, 13, { 58, 64, 32, 6 } },
	{ 990, 13, { 58, 32, 64, 3 } },
	{ 1000, 13, { 3, 255, 230, 500 } },
	{ 1005, 1, { 6 } },
	{ 1005, 1, { 55 } },
	{ 1005, 1, { 58 } },
	{ 1005, 3, { 7, (uintptr_t)-737, (uintptr_t)-212, (uintptr_t)-50 } },
	{ 1005, 0, { 7 } },
	{ 1005, 4, { 7, (uintptr_t)"door_LFD" } },
	{ 1005, 4, { 7, 0 } },
	{ 1010, 13, { 7, 255, 0, 90 } },
	{ 1010, 13, { 9, 255, 0, 90 } },
	{ 1034, 4, { 0, 0 } },
	{ 1034, 4, { 1, 0 } },
	{ 1100, 1, { 7 } },
	{ 1100, 1, { 9 } },
	{ 1100, 1, { 55 } },
	{ 1100, 6, { 26 } },
	{ 1504, 13, { 3, 230, 0, 18 } },
	{ 1522, 1, { 3 } },
	{ 1522, 2, { (uintptr_t)"TOP_OP_WHOOSH1" } },
	{ 1522, 4, { 5, (uintptr_t)"urouro_away" } },
	{ 1522, 1, { 10 } },
	{ 1522, 0, { 11 } },
	{ 1522, 4, { 11, (uintptr_t)"scr_open" } },
	{ 1522, 0, { 10 } },
	{ 1522, 4, { 10, (uintptr_t)"sphere_loop" } },
	{ 1522, 13, { 10, 255, 0, 30 } },
	{ 1522, 4, { 0, 1 } },
	{ 1522, 8, { 0, 973 } },
	{ 1522, 4, { 1, 1 } },
	{ 1522, 8, { 1, 973 } },
	{ 1522, 13, { 11, 0, 80, 30 } },
	{ 1522, 4, { 24, (uintptr_t)"a_pln" } },
	{ 1522, 4, { 24, 0 } },
	{ 1522, 0, { 24 } },
	{ 1522, 4, { 25, (uintptr_t)"b_pln" } },
	{ 1522, 4, { 25, 0 } },
	{ 1522, 0, { 25 } },
	{ 1522, 4, { 26, (uintptr_t)"c_pln" } },
	{ 1522, 4, { 26, 0 } },
	{ 1522, 0, { 26 } },
	{ 1522, 4, { 27, (uintptr_t)"d_pln" } },
	{ 1522, 4, { 27, 0 } },
	{ 1522, 0, { 27 } },
	{ 1522, 4, { 28, (uintptr_t)"e_pln" } },
	{ 1522, 4, { 28, 0 } },
	{ 1522, 0, { 28 } },
	{ 1522, 13, { 49, 128, 0, 100 } },
	{ 1522, 13, { 50, 128, 0, 100 } },
	{ 1522, 13, { 51, 128, 0, 100 } },
	{ 1522, 13, { 52, 128, 0, 100 } },
	{ 1522, 4, { 24, (uintptr_t)"a_pln" } },
	{ 1522, 4, { 25, (uintptr_t)"b_pln" } },
	{ 1522, 4, { 26, (uintptr_t)"c_pln" } },
	{ 1522, 4, { 27, (uintptr_t)"d_pln" } },
	{ 1522, 4, { 28, (uintptr_t)"e_pln" } },
	{ 1522, 13, { 24, 0, 256, 10 } },
	{ 1522, 13, { 25, 0, 256, 10 } },
	{ 1522, 13, { 26, 0, 256, 10 } },
	{ 1522, 13, { 27, 0, 256, 10 } },
	{ 1522, 13, { 28, 0, 256, 10 } },
	{ 1552, 1, { 10 } },
	{ 1552, 13, { 11, 80, 0, 288 } },
	{ 1574, 6, { 27 } },
	{ 1649, 13, { 45, 0, 0, 20 } },
	{ 1649, 4, { 45, (uintptr_t)"ef_2" } },
	{ 1649, 4, { 45, 0 } },
	{ 1649, 0, { 45 } },
	{ 1649, 4, { 45, (uintptr_t)"ef_2" } },
	{ 1655, 13, { 43, 0, 255, 10 } },
	{ 1655, 4, { 43, (uintptr_t)"ef_2" } },
	{ 1655, 4, { 43, 0 } },
	{ 1655, 0, { 43 } },
	{ 1655, 4, { 43, (uintptr_t)"ef_2" } },
	{ 1675, 13, { 43, 255, 0, 35 } },
	{ 1675, 1, { 48 } },
	{ 1675, 1, { 49 } },
	{ 1675, 1, { 50 } },
	{ 1675, 1, { 51 } },
	{ 1675, 1, { 52 } },
	{ 1698, 1, { 26 } },
	{ 1698, 4, { 15, (uintptr_t)"p2s" } },
	{ 1698, 4, { 15, 0 } },
	{ 1698, 0, { 15 } },
	{ 1698, 13, { 15, 255, 0, 20 } },
	{ 1698, 4, { 15, 1 } },
	{ 1698, 4, { 20, (uintptr_t)"s2i" } },
	{ 1698, 4, { 20, 0 } },
	{ 1698, 0, { 20 } },
	{ 1698, 4, { 20, (uintptr_t)"s2i" } },
	{ 1698, 13, { 20, 0, 255, 30 } },
	{ 1698, 4, { 38, (uintptr_t)"ef_1" } },
	{ 1698, 4, { 38, 0 } },
	{ 1698, 4, { 38, (uintptr_t)"ef_1" } },
	{ 1708, 0, { 38 } },
	{ 1708, 13, { 38, 0, 255, 24 } },
	{ 1718, 13, { 15, 255, 0, 20 } },
	{ 1728, 13, { 20, 255, 96, 20 } },
	{ 1736, 13, { 44, 0, 128, 20 } },
	{ 1736, 4, { 44, (uintptr_t)"ef_2" } },
	{ 1736, 4, { 44, 0 } },
	{ 1736, 0, { 44 } },
	{ 1736, 4, { 44, (uintptr_t)"ef_2" } },
	{ 1738, 13, { 27, 255, 0, 20 } },
	{ 1745, 1, { 15 } },
	{ 1749, 1, { 25 } },
	{ 1749, 4, { 14, (uintptr_t)"p2s" } },
	{ 1749, 4, { 14, 0 } },
	{ 1749, 0, { 14 } },
	{ 1749, 13, { 14, 255, 0, 20 } },
	{ 1749, 4, { 19, (uintptr_t)"s2i" } },
	{ 1749, 4, { 19, 0 } },
	{ 1749, 0, { 19 } },
	{ 1749, 4, { 19, (uintptr_t)"s2i" } },
	{ 1749, 13, { 19, 0, 255, 20 } },
	{ 1749, 4, { 37, (uintptr_t)"ef_1" } },
	{ 1749, 4, { 37, 0 } },
	{ 1749, 4, { 37, (uintptr_t)"ef_1" } },
	{ 1749, 4, { 42, (uintptr_t)"ef_2" } },
	{ 1749, 4, { 42, 0 } },
	{ 1749, 4, { 42, (uintptr_t)"ef_2" } },
	{ 1749, 13, { 42, 0, 255, 40 } },
	{ 1750, 4, { 14, (uintptr_t)"p2s" } },
	{ 1754, 4, { 17, (uintptr_t)"p2s" } },
	{ 1754, 4, { 17, 0 } },
	{ 1754, 0, { 17 } },
	{ 1754, 4, { 17, (uintptr_t)"p2s" } },
	{ 1754, 13, { 17, 255, 0, 20 } },
	{ 1754, 4, { 22, (uintptr_t)"s2i" } },
	{ 1754, 4, { 22, 0 } },
	{ 1754, 0, { 22 } },
	{ 1754, 4, { 22, (uintptr_t)"s2i" } },
	{ 1754, 13, { 22, 255, 96, 20 } },
	{ 1754, 4, { 40, (uintptr_t)"ef_1" } },
	{ 1754, 4, { 40, 0 } },
	{ 1754, 4, { 40, (uintptr_t)"ef_1" } },
	{ 1754, 1, { 28 } },
	{ 1760, 0, { 40 } },
	{ 1760, 13, { 40, 0, 255, 40 } },
	{ 1761, 11, { 31 } },
	{ 1761, 4, { 31, (uintptr_t)"rbn_c" } },
	{ 1761, 4, { 31, 0 } },
	{ 1761, 0, { 31 } },
	{ 1761, 4, { 31, (uintptr_t)"rbn_c" } },
	{ 1761, 13, { 31, 0, 255, 30 } },
	{ 1766, 4, { 16, (uintptr_t)"p2s" } },
	{ 1766, 4, { 16, 0 } },
	{ 1766, 0, { 16 } },
	{ 1766, 13, { 16, 255, 0, 20 } },
	{ 1766, 4, { 16, (uintptr_t)"p2s" } },
	{ 1766, 4, { 21, (uintptr_t)"s2i" } },
	{ 1766, 4, { 21, 0 } },
	{ 1766, 0, { 21 } },
	{ 1766, 4, { 21, (uintptr_t)"s2i" } },
	{ 1766, 13, { 21, 255, 96, 20 } },
	{ 1766, 4, { 39, (uintptr_t)"ef_1" } },
	{ 1766, 4, { 39, 0 } },
	{ 1766, 4, { 39, (uintptr_t)"ef_1" } },
	{ 1768, 13, { 41, 0, 255, 18 } },
	{ 1768, 4, { 41, (uintptr_t)"ef_2" } },
	{ 1768, 4, { 41, 0 } },
	{ 1768, 0, { 41 } },
	{ 1768, 4, { 41, (uintptr_t)"ef_2" } },
	{ 1768, 13, { 44, 128, 0, 18 } },
	{ 1770, 13, { 45, 0, 255, 10 } },
	{ 1770, 13, { 19, 255, 96, 20 } },
	{ 1779, 13, { 42, 255, 0, 30 } },
	{ 1782, 0, { 39 } },
	{ 1782, 13, { 39, 0, 255, 12 } },
	{ 1785, 1, { 17 } },
	{ 1785, 13, { 45, 255, 0, 10 } },
	{ 1791, 0, { 42 } },
	{ 1792, 13, { 41, 255, 0, 50 } },
	{ 1800, 13, { 37, 0, 255, 30 } },
	{ 1800, 0, { 37 } },
	{ 1813, 13, { 14, 255, 0, 10 } },
	{ 1818, 4, { 13, (uintptr_t)"p2s" } },
	{ 1818, 4, { 13, 0 } },
	{ 1818, 0, { 13 } },
	{ 1818, 4, { 13, (uintptr_t)"p2s" } },
	{ 1818, 13, { 13, 255, 0, 30 } },
	{ 1818, 4, { 36, (uintptr_t)"ef_1" } },
	{ 1818, 4, { 36, 0 } },
	{ 1818, 4, { 36, (uintptr_t)"ef_1" } },
	{ 1818, 13, { 36, 0, 64, 16 } },
	{ 1818, 4, { 18, (uintptr_t)"s2i" } },
	{ 1818, 4, { 18, 0 } },
	{ 1818, 0, { 18 } },
	{ 1818, 4, { 18, 1 } },
	{ 1818, 13, { 18, 255, 96, 20 } },
	{ 1818, 1, { 24 } },
	{ 1819, 1, { 42 } },
	{ 1820, 3, { 20, (uintptr_t)0, (uintptr_t)0, (uintptr_t)-50 } },
	{ 1820, 3, { 31, (uintptr_t)0, (uintptr_t)0, (uintptr_t)-60 } },
	{ 1820, 3, { 21, (uintptr_t)0, (uintptr_t)0, (uintptr_t)150 } },
	{ 1820, 3, { 22, (uintptr_t)0, (uintptr_t)0, (uintptr_t)300 } },
	{ 1820, 3, { 19, (uintptr_t)0, (uintptr_t)0, (uintptr_t)-50 } },
	{ 1820, 3, { 30, (uintptr_t)0, (uintptr_t)0, (uintptr_t)-80 } },
	{ 1823, 1, { 14 } },
	{ 1828, 11, { 33 } },
	{ 1828, 4, { 33, (uintptr_t)"rbn_e" } },
	{ 1828, 4, { 33, 0 } },
	{ 1828, 1, { 33 } },
	{ 1828, 4, { 33, (uintptr_t)"rbn_e" } },
	{ 1840, 0, { 36 } },
	{ 1840, 13, { 36, 0, 255, 24 } },
	{ 1840, 1, { 11 } },
	{ 1840, 3, { 21, (uintptr_t)0, (uintptr_t)0, (uintptr_t)-200 } },
	{ 1840, 3, { 32, (uintptr_t)0, (uintptr_t)0, (uintptr_t)-300 } },
	{ 1841, 11, { 30 } },
	{ 1841, 4, { 30, (uintptr_t)"rbn_b" } },
	{ 1841, 4, { 30, 0 } },
	{ 1841, 0, { 30 } },
	{ 1841, 4, { 30, (uintptr_t)"rbn_b" } },
	{ 1841, 13, { 30, 0, 255, 60 } },
	{ 1842, 1, { 16 } },
	{ 1852, 11, { 32 } },
	{ 1852, 4, { 32, (uintptr_t)"rbn_d" } },
	{ 1852, 4, { 32, 0 } },
	{ 1852, 0, { 32 } },
	{ 1852, 4, { 32, (uintptr_t)"rbn_d" } },
	{ 1852, 3, { 39, (uintptr_t)0, (uintptr_t)0, (uintptr_t)-300 } },
	{ 1857, 1, { 13 } },
	{ 1880, 12, { 29 } },
	{ 1880, 4, { 29, (uintptr_t)"rbn_a" } },
	{ 1880, 4, { 29, 0 } },
	{ 1880, 0, { 29 } },
	{ 1880, 4, { 29, (uintptr_t)"rbn_a" } },
	{ 1880, 13, { 29, 0, 255, 30 } },
	{ 1885, 13, { 33, 0, 255, 60 } },
	{ 1885, 0, { 33 } },
	{ 1920, 0, { 35 } },
	{ 1960, 3, { 19, (uintptr_t)0, (uintptr_t)0, (uintptr_t)200 } },
	{ 1960, 3, { 37, (uintptr_t)0, (uintptr_t)0, (uintptr_t)200 } },
	{ 1987, 6, { 28 } },
	{ 2010, 3, { 19, (uintptr_t)0, (uintptr_t)0, (uintptr_t)250 } },
	{ 2010, 3, { 30, (uintptr_t)0, (uintptr_t)0, (uintptr_t)200 } },
	{ 2050, 3, { 20, (uintptr_t)0, (uintptr_t)0, (uintptr_t)50 } },
	{ 2060, 3, { 31, (uintptr_t)0, (uintptr_t)0, (uintptr_t)0 } },
	{ 2060, 3, { 21, (uintptr_t)0, (uintptr_t)0, (uintptr_t)100 } },
	{ 2060, 3, { 32, (uintptr_t)0, (uintptr_t)0, (uintptr_t)-10 } },
	{ 2067, 4, { 1, 0 } },
	{ 2067, 4, { 1, (uintptr_t)"cam_scr" } },
	{ 2067, 8, { 1, 1550 } },
	{ 2090, 3, { 39, (uintptr_t)0, (uintptr_t)0, (uintptr_t)0 } },
	{ 2100, 3, { 20, (uintptr_t)0, (uintptr_t)0, (uintptr_t)0 } },
	{ 2100, 1, { 31 } },
	{ 2132, 11, { 29 } },
	{ 2132, 11, { 18 } },
	{ 2132, 3, { 29, (uintptr_t)0, (uintptr_t)0, (uintptr_t)-300 } },
	{ 2160, 3, { 21, (uintptr_t)0, (uintptr_t)0, (uintptr_t)0 } },
	{ 2180, 3, { 22, (uintptr_t)0, (uintptr_t)0, (uintptr_t)0 } },
	{ 2183, 16, { 1 } },
	{ 2194, 1, { 32 } },
	{ 2203, 1, { 33 } },
	{ 2210, 3, { 19, (uintptr_t)0, (uintptr_t)0, (uintptr_t)10 } },
	{ 2210, 3, { 30, (uintptr_t)0, (uintptr_t)0, (uintptr_t)50 } },
	{ 2210, 3, { 37, (uintptr_t)0, (uintptr_t)0, (uintptr_t)-200 } },
	{ 2230, 3, { 30, (uintptr_t)0, (uintptr_t)0, (uintptr_t)0 } },
	{ 2263, 1, { 29 } },
	{ 2263, 1, { 30 } },
	{ 2263, 1, { 31 } },
	{ 2263, 1, { 32 } },
	{ 2263, 1, { 33 } },
	{ 2263, 1, { 18 } },
	{ 2263, 1, { 19 } },
	{ 2263, 1, { 20 } },
	{ 2263, 1, { 21 } },
	{ 2263, 1, { 22 } },
	{ 2263, 1, { 4 } },
	{ 2263, 1, { 6 } },
	{ 2263, 1, { 7 } },
	{ 2263, 1, { 8 } },
	{ 2263, 1, { 9 } },
	{ 2263, 1, { 10 } },
	{ 2263, 1, { 11 } },
	{ 2263, 1, { 12 } },
	{ 2263, 1, { 13 } },
	{ 2263, 1, { 14 } },
	{ 2263, 1, { 15 } },
	{ 2263, 1, { 16 } },
	{ 2263, 1, { 17 } },
	{ 2263, 1, { 18 } },
	{ 2263, 1, { 19 } },
	{ 2263, 1, { 20 } },
	{ 2263, 1, { 21 } },
	{ 2263, 1, { 22 } },
	{ 2263, 1, { 24 } },
	{ 2263, 1, { 25 } },
	{ 2263, 1, { 26 } },
	{ 2263, 1, { 27 } },
	{ 2263, 1, { 28 } },
	{ 2263, 1, { 29 } },
	{ 2263, 1, { 30 } },
	{ 2263, 1, { 31 } },
	{ 2263, 1, { 32 } },
	{ 2263, 1, { 33 } },
	{ 2263, 1, { 34 } },
	{ 2263, 1, { 36 } },
	{ 2263, 1, { 37 } },
	{ 2263, 1, { 38 } },
	{ 2263, 1, { 39 } },
	{ 2263, 1, { 40 } },
	{ 2263, 1, { 41 } },
	{ 2263, 1, { 42 } },
	{ 2263, 1, { 43 } },
	{ 2263, 1, { 44 } },
	{ 2263, 1, { 45 } },
	{ 2290, 6, { 29 } },
	{ 2400, 4, { 5, (uintptr_t)"tap_wait" } },
	{ 2400, 16, { 0 } },
	{ 2400, 0, { 23 } },
	{ 2400, 3, { 23, (uintptr_t)0, (uintptr_t)0, (uintptr_t)400 } },
	{ 2400, 7, { 0, 0, 1920, 1088, 2, 500 } },
	{ 2400, 4, { 5, (uintptr_t)"welcome2top" } },
	{ 2400, 17, { 1 } },
	{ 2400, 2, { (uintptr_t)"TOP_ICON_SEIRETSU" } },
	{ 2400, 6, { 3 } },
	{ 2400, 1, { 23 } },
	{ 2400, 10, { 1 } },
	{ 2505, 11, { 35 } },
	{ 2505, 19, { 0 } },
};

static const OpeningEvent s_openingMode1Events[] = {
	{ 0, 13, { 4, 255, 255, 1 } },
	{ 0, 1, { 23 } },
	{ 0, 3, { 5, (uintptr_t)-310, (uintptr_t)-195, (uintptr_t)5 } },
	{ 0, 3, { 4, (uintptr_t)0, (uintptr_t)0, (uintptr_t)0 } },
	{ 0, 3, { 2, (uintptr_t)0, (uintptr_t)0, (uintptr_t)-600 } },
	{ 0, 4, { 5, (uintptr_t)"2nd" } },
	{ 0, 0, { 5 } },
	{ 0, 4, { 5, 0 } },
	{ 0, 0, { 4 } },
	{ 0, 4, { 4, (uintptr_t)"title_pos2" } },
	{ 0, 1, { 0 } },
	{ 0, 1, { 1 } },
	{ 0, 1, { 46 } },
	{ 0, 1, { 47 } },
	{ 0, 4, { 46, (uintptr_t)"pict_shadow" } },
	{ 0, 4, { 47, (uintptr_t)"pict_shrb" } },
	{ 0, 8, { 46, 1900 } },
	{ 0, 8, { 47, 1900 } },
	{ 0, 3, { 54, (uintptr_t)-310, (uintptr_t)-195, (uintptr_t)50 } },
	{ 0, 12, { 54 } },
	{ 0, 0, { 54 } },
	{ 0, 13, { 54, 255, 0, 30 } },
	{ 0, 11, { 35 } },
	{ 0, 12, { 4 } },
	{ 0, 12, { 5 } },
	{ 0, 14, { 1, 1 } },
	{ 0, 4, { 1, (uintptr_t)"cam_scr_2nd" } },
	{ 0, 4, { 0, (uintptr_t)"cam_move_2nd" } },
	{ 0, 10, { 1 } },
	{ 0, 17, { 1 } },
	{ 30, 1, { 54 } },
	{ 120, 13, { 4, 255, 0, 60 } },
	{ 120, 4, { 5, (uintptr_t)"2nd" } },
	{ 180, 1, { 4 } },
	{ 200, 19, { 0 } },
};


static void wpOpeningStartLoop(CharaOpeningState *state, const OpeningEvent *ev)
{
	int slot = static_cast<int>(ev->m_args[0]);
	const char *animA = reinterpret_cast<const char *>(ev->m_args[1]);
	CharaObject *obj = state->m_slots[slot].m_obj;
	if (animA == NULL) {
		for (unsigned int i = 0; i < CharaOpeningState::LOOP_NUM; i++) {
			if (state->m_loopAnims[i].m_slot == slot) {
				state->m_loopAnims[i].m_slot = -1;
				wpCharaMotStop(&obj->m_motion);
				return;
			}
		}
	}
	OpeningLoopAnim *entry = &state->m_loopAnims[0];
	for (unsigned int i = 0; i < CharaOpeningState::LOOP_NUM; i++) {
		if (state->m_loopAnims[i].m_slot == -1) {
			entry = &state->m_loopAnims[i];
			break;
		}
	}
	entry->m_slot = slot;
	entry->m_animA = wpCharaMotFindIndex(&obj->m_motion, animA);
	entry->m_animB = wpCharaMotFindIndex(
		&obj->m_motion, reinterpret_cast<const char *>(ev->m_args[2]));
	entry->m_delay = static_cast<int>(ev->m_args[3]);
	entry->m_pad = static_cast<int>(ev->m_args[4]);
	entry->m_seName = reinterpret_cast<const char *>(ev->m_args[5]);
	if (entry->m_seName != NULL) {
		if (state->m_seHandle != 0) {
			g_charaSndSysStorage.stopSound(state->m_seHandle);
			state->m_seHandle = 0;
		}
		state->m_seHandle = g_charaSndSysStorage.playByName(entry->m_seName, 1);
	}
	wpCharaMotPlayById(&obj->m_motion, static_cast<unsigned int>(entry->m_animA), 1);
	entry->m_timer = 0;
	entry->m_toggle = 0;
}

static int wpOpeningStep(CharaOpeningState *state, unsigned char skipWait)
{
	uint8_t finished = 0;
	TouchPanel *panel = g_touchSys.getPanel(0);

	if (state->m_waitingTouch != 0) {
		if (state->m_waitNarrationId != -1 &&
		    state->m_waitNarrationFrame <= state->m_waitNarrationTimer) {
			state->m_narrationHandle = wpCharaPlayNarration(state->m_waitNarrationId, 1);
			state->m_waitNarrationTimer = 0;
		}
		TouchSlot slot;
		if (panel->getHistoryInRect(
			&slot,
			static_cast<unsigned short>(state->m_touchMinX),
			static_cast<unsigned short>(state->m_touchMinY),
			static_cast<unsigned short>(state->m_touchMaxX),
			static_cast<unsigned short>(state->m_touchMaxY), 0) != 0)
			state->m_waitingTouch = 0;
		state->m_waitNarrationTimer++;
		if (state->m_waitDuration > 0) {
			if (state->m_waitDuration > state->m_waitFrame)
				state->m_waitFrame++;
			else
				state->m_waitingTouch = 0;
		}
	} else {
		while (state->m_waitingTouch == 0 &&
		       state->m_events[state->m_eventIndex].m_frame == state->m_frame) {
			const OpeningEvent *ev = &state->m_events[state->m_eventIndex];
			switch (ev->m_opcode) {
			case 0:
				state->m_slots[ev->m_args[0]].m_obj->setPendingModeReset();
				break;
			case 1:
				state->m_slots[ev->m_args[0]].m_obj->setPendingModeTwo();
				break;
			case 2: {
				const char *se = reinterpret_cast<const char *>(ev->m_args[0]);
				if (state->m_seHandle != 0) {
					g_charaSndSysStorage.stopSound(state->m_seHandle);
					state->m_seHandle = 0;
				}
				if (se != NULL)
					state->m_seHandle = g_charaSndSysStorage.playByName(se, 1);
				break;
			}
			case 3: {
				CharaObject *obj = state->m_slots[ev->m_args[0]].m_obj;
				obj->m_position.x = static_cast<float>(static_cast<int>(ev->m_args[1]));
				obj->m_position.y = static_cast<float>(static_cast<int>(ev->m_args[2]));
				obj->m_position.z = static_cast<float>(static_cast<int>(ev->m_args[3]));
				break;
			}
			case 4: {
				CharaObject *obj = state->m_slots[ev->m_args[0]].m_obj;
				uintptr_t arg = ev->m_args[1];
				if (arg == 0)
					wpCharaMotPause(&obj->m_motion);
				else if (arg == 1)
					wpCharaMotResume(&obj->m_motion);
				else
					wpCharaMotPlayByName(&obj->m_motion,
							    reinterpret_cast<const char *>(arg), 1, -1);
				break;
			}
			case 5:
				wpOpeningStartLoop(state, ev);
				break;
			case 6:
				state->m_narrationHandle =
					wpCharaPlayNarrationForce(static_cast<int>(ev->m_args[0]));
				break;
			case 7:
				if (skipWait == 0) {
					state->m_touchMinX = static_cast<int>(ev->m_args[0]);
					state->m_touchMinY = static_cast<int>(ev->m_args[1]);
					state->m_touchMaxX = static_cast<int>(ev->m_args[2]);
					state->m_touchMaxY = static_cast<int>(ev->m_args[3]);
					state->m_waitNarrationId = static_cast<int>(ev->m_args[4]);
					if (state->m_waitNarrationId != -1)
						state->m_waitNarrationFrame = static_cast<int>(ev->m_args[5]);
					state->m_waitNarrationTimer = 0;
					state->m_waitDuration = static_cast<int>(ev->m_args[6]);
					state->m_waitFrame = 0;
					state->m_waitingTouch = 1;
				}
				break;
			case 8:
				wpCharaMotSetTime(&state->m_slots[ev->m_args[0]].m_obj->m_motion,
						  static_cast<float>(ev->m_args[1]) * (1.0f / 60.0f));
				break;
			case 9: {
				CharaObject *obj = state->m_slots[ev->m_args[0]].m_obj;
				obj->m_scaleX = static_cast<float>(static_cast<int>(ev->m_args[1]));
				obj->m_scaleY = static_cast<float>(static_cast<int>(ev->m_args[2]));
				obj->m_scaleZ = static_cast<float>(static_cast<int>(ev->m_args[3]));
				break;
			}
			case 10:
				state->m_targetBack = (ev->m_args[0] != 0) ? 1 : 0;
				break;
			case 11:
				state->m_slots[ev->m_args[0]].m_hidden = 0;
				break;
			case 12:
				state->m_slots[ev->m_args[0]].m_hidden = 1;
				break;
			case 13: {
				CharaObject *obj = state->m_slots[ev->m_args[0]].m_obj;
				obj->ensureAlphaParam();
				WpCharaAlphaParam *alpha = obj->getTransparency();
				alpha->m_enabled = 1;
				obj->getTransparency()->startFadeTo(
					static_cast<float>(ev->m_args[1]) / 255.0f,
					static_cast<float>(ev->m_args[2]) / 255.0f,
					static_cast<float>(ev->m_args[3]) / 60.0f);
				break;
			}
			case 14:
				state->m_useScrScale = static_cast<int>(ev->m_args[0]);
				state->m_scrScaleMode = static_cast<int>(ev->m_args[1]);
				break;
			case 16:
				state->m_flushMode = (ev->m_args[0] != 0) ? 1 : 0;
				break;
			case 17:
				state->m_skipEnabled = (ev->m_args[0] != 0) ? 1 : 0;
				break;
			case 18:
				state->m_active = (ev->m_args[0] != 0) ? 1 : 0;
				break;
			case 19:
				finished = 1;
				break;
			default:
				break;
			}
			state->m_eventIndex++;
		}
		state->m_frame++;
	}

	CharaObject *camObj = state->m_slots[0].m_obj;
	const float *camMat = reinterpret_cast<const float *>(camObj->m_motion.m_matrix);
	float scrScale = 1.0f;
	if (state->m_useScrScale != 0) {
		const float *scrMat =
			reinterpret_cast<const float *>(state->m_slots[1].m_obj->m_motion.m_matrix);
		scrScale = scrMat[0];
	}
	state->m_camera.setOrthographic(scrScale, 0.1f, 2000.0f);
	state->m_camera.lookAt(camMat[12], camMat[13], camMat[14],
				camMat[12], camMat[13], 0.0f, 0.0f);
	state->m_camTarget.x = camMat[12];
	state->m_camTarget.y = camMat[13];
	state->m_camTarget.z = camMat[14];

	const float *pictMat =
		reinterpret_cast<const float *>(state->m_slots[47].m_obj->m_motion.m_matrix);
	state->m_surfaceCamera.setOrthographic(1.0f, 0.1f, 2000.0f);
	state->m_surfaceCamera.lookAt(pictMat[12], pictMat[13], 100.0f,
				       pictMat[12], pictMat[13], 0.0f, 0.0f);

	if (state->m_slots[35].m_obj != NULL) {
		state->m_slots[35].m_obj->m_scaleX = 1.1613175f / scrScale;
		state->m_slots[35].m_obj->m_scaleY = 1.1613175f / scrScale;
		state->m_slots[35].m_obj->m_scaleZ = 1.0f;
	}
	if (state->m_slots[2].m_obj != NULL) {
		state->m_slots[2].m_obj->m_scaleX = 1.0f / scrScale;
		state->m_slots[2].m_obj->m_scaleY = 1.0f / scrScale;
		state->m_slots[2].m_obj->m_scaleZ = 1.0f;
	}

	for (unsigned int i = 0; i < CharaOpeningState::SLOT_NUM; i++) {
		if (state->m_slots[i].m_obj != NULL)
			state->m_slots[i].m_obj->update(0.0f);
	}

	for (unsigned int i = 0; i < CharaOpeningState::LOOP_NUM; i++) {
		OpeningLoopAnim *entry = &state->m_loopAnims[i];
		if (entry->m_slot == -1)
			continue;
		CharaObject *obj = state->m_slots[entry->m_slot].m_obj;
		if (entry->m_timer <= 0) {
			if (wpCharaMotIsPlaying(&obj->m_motion) == 0)
				entry->m_timer = entry->m_delay;
		} else {
			entry->m_timer--;
			if (entry->m_timer == 0) {
				entry->m_toggle++;
				if (entry->m_seName != NULL) {
					if (state->m_seHandle != 0) {
						g_charaSndSysStorage.stopSound(state->m_seHandle);
						state->m_seHandle = 0;
					}
					state->m_seHandle = g_charaSndSysStorage.playByName(entry->m_seName, 1);
				}
				int nextId = (entry->m_toggle & 1) ? entry->m_animB : entry->m_animA;
				wpCharaMotPlayById(&obj->m_motion, static_cast<unsigned int>(nextId), 1);
			}
		}
	}

	return finished;
}

CharaOpeningState *wpCharaOpeningCreate()
{
	void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(CharaOpeningState), false);
	if (mem != NULL)
		return new (mem) CharaOpeningState();
	return NULL;
}

int wpCharaOpeningInit(CharaOpeningState *state, int mode, int heapId, CharaObject *moon)
{
	wpCharaSetupResourceDir("opening");
	unsigned int width = 0;
	unsigned int height = 0;
	ColorDisplayBuffersPsp2 *display =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage);
	display->getBuffers(&width, &height);
	state->m_camera.setup(16.0f, 9.0f, static_cast<float>(width), static_cast<float>(height),
			      0.1f, 1.0f);

	const OpeningObjDef *objs = (mode == 0) ? s_openingMode0Objs : s_openingMode1Objs;
	state->m_events = (mode == 0) ? s_openingMode0Events : s_openingMode1Events;

	for (unsigned int i = 0; i < CharaOpeningState::SLOT_NUM; i++) {
		state->m_slots[i].m_hidden = 0;
		state->m_slots[i].m_obj = NULL;
	}

	char resPath[20];
	char locPath[24];
	memcpy(resPath, "graphics/opening/", 18);
	memcpy(locPath, "graphics/opening/xx", 20);
	strcpy(locPath + strlen(locPath) - 2, wpCharaInputStateGetDir(&g_charaInputStateStorage));
	strcat(locPath, "/");
	wpCharaSetBasePathStorages(resPath, locPath);

	WpCharaLoadOptions opts;
	opts.m_attrSet = 0;
	opts.m_attrMask = 0xFFFFFFDFu;
	opts.m_blendSet = 0;
	opts.m_blendMask = 0xFFFFFBFFu;
	opts.m_stateSet = 0;
	opts.m_stateMask = 0;
	opts.m_useOverride = 0;
	opts.m_priority = 2;
	opts.m_userArgA = 0;
	opts.m_userArgB = 0;

	char path[256];
	for (const OpeningObjDef *def = objs; def->m_slot != 59; def++) {
		CharaObject *obj = &state->m_objects[def->m_slot];
		state->m_slots[def->m_slot].m_obj = obj;
		obj->initMenuObject(&state->m_camera);
		if (def->m_model != NULL) {
			strcpy(path, def->m_model);
			strcat(path, ".irm");
			obj->allocateHeapHandle(path, reinterpret_cast<unsigned int *>(&opts), 1);
		}
		if (def->m_skel != NULL) {
			strcpy(path, def->m_skel);
			strcat(path, ".skelpsp2");
			wpCharaInitMotCtrl(&obj->m_motion, path);
			for (int k = 0; k < 16 && def->m_anims[k] != NULL; k += 2) {
				strcpy(path, def->m_anims[k]);
				strcat(path, ".animpsp2");
				wpCharaRegisterMotData(&obj->m_motion, path, def->m_anims[k + 1]);
			}
		}
	}

	state->m_objects[2].initMenuObject(&state->m_camera);
	state->m_objects[2].setHeapHandle(heapId);
	state->m_slots[2].m_obj = &state->m_objects[2];
	state->m_slots[35].m_obj = moon;

	const float *camMat =
		reinterpret_cast<const float *>(state->m_slots[0].m_obj->m_motion.m_matrix);
	state->m_camera.setOrthographic(1.0f, 0.1f, 1000.0f);
	state->m_camera.lookAt(camMat[12], camMat[13], camMat[14],
				camMat[12], camMat[13], 0.0f, 0.0f);
	state->m_useScrScale = 1;
	state->m_narrationHandle = 0;
	state->m_seHandle = 0;

	float w = static_cast<float>(s_openingHeight);
	float h = static_cast<float>(s_openingWidth);
	WpVertex shadowVerts[6];
	memset(shadowVerts, 0, sizeof(shadowVerts));
	shadowVerts[0].m_position[0] = 0.0f;
	shadowVerts[0].m_position[1] = h * 0.5f;
	shadowVerts[0].m_color = 0x3F800000u;
	shadowVerts[1].m_position[0] = (h * 0.5f * 0.6f) * (w / h) - w * 0.5f;
	shadowVerts[1].m_position[1] = h * 0.5f * 0.6f;
	shadowVerts[1].m_color = 0x03000000u;
	shadowVerts[1].m_uv[1] = 0.4f;
	shadowVerts[2].m_position[0] = shadowVerts[1].m_position[0] + w;
	shadowVerts[2].m_position[1] = h * 0.5f * 0.6f;
	shadowVerts[2].m_color = 0x03000000u;
	shadowVerts[2].m_uv[0] = 1.0f;
	shadowVerts[2].m_uv[1] = 0.4f;
	shadowVerts[3].m_position[0] = -w * 0.5f;
	shadowVerts[3].m_color = 0x35000000u;
	shadowVerts[3].m_uv[1] = 1.0f;
	shadowVerts[4].m_position[0] = w * 0.5f;
	shadowVerts[4].m_color = 0x35000000u;
	shadowVerts[4].m_uv[0] = 1.0f;
	shadowVerts[4].m_uv[1] = 1.0f;
	shadowVerts[5] = shadowVerts[0];
	wpOpeningShadowMesh().setVertices(shadowVerts, 6);

	WpVertex reflectVerts[6];
	memset(reflectVerts, 0, sizeof(reflectVerts));
	reflectVerts[0].m_position[0] = -w * 0.5f;
	reflectVerts[0].m_position[1] = -h;
	reflectVerts[0].m_color = 0x3F800000u;
	reflectVerts[1].m_position[0] = w * 0.5f;
	reflectVerts[1].m_position[1] = -h;
	reflectVerts[1].m_color = 0x3F800000u;
	reflectVerts[2].m_position[0] = -w * 0.5f;
	reflectVerts[2].m_position[1] = -h / 3.0f;
	reflectVerts[2].m_uv[1] = 2.0f / 3.0f;
	reflectVerts[3].m_position[0] = w * 0.5f;
	reflectVerts[3].m_position[1] = -h / 3.0f;
	reflectVerts[3].m_uv[0] = 1.0f;
	reflectVerts[3].m_uv[1] = 2.0f / 3.0f;
	reflectVerts[4].m_position[0] = -w * 0.5f;
	reflectVerts[4].m_color = 0x35000000u;
	reflectVerts[4].m_uv[1] = 1.0f;
	reflectVerts[5].m_position[0] = w * 0.5f;
	reflectVerts[5].m_color = 0x35000000u;
	reflectVerts[5].m_uv[0] = 1.0f;
	reflectVerts[5].m_uv[1] = 1.0f;
	wpOpeningReflectMesh().setVertices(reflectVerts, 6);

	const WpVprogVattrInfo *vattr = wpOpeningShadowMesh().getVprogVattrInfo();
	wpCreateShaderPrograms(
		reinterpret_cast<SceGxmShaderPatcher **>(g_shaderPatcherObject), &s_openingReflectVprog, &s_openingReflectFprog,
		reinterpret_cast<SceGxmRegisteredProgram *>(g_reflectVprogId),
		reinterpret_cast<SceGxmRegisteredProgram *>(g_reflectFprogId),
		vattr, NULL);
	s_openingMvpParam = wpFindProgramParameter(g_reflectVprogId, "mvp");
	wpCreateShaderPrograms(
		reinterpret_cast<SceGxmShaderPatcher **>(g_shaderPatcherObject), &s_openingShadowVprog, &s_openingShadowFprog,
		reinterpret_cast<SceGxmRegisteredProgram *>(g_reflectVprogId),
		reinterpret_cast<SceGxmRegisteredProgram *>(g_shadowFprogId),
		vattr, NULL);

	state->m_surfaceCamera.setup(static_cast<float>(s_openingWidth),
				     static_cast<float>(s_openingHeight),
				     static_cast<float>(s_openingWidth),
				     static_cast<float>(s_openingHeight), 0.1f, 1.0f);
	wpOpeningSurface().initializeSurface(0, s_openingWidth, s_openingHeight, 1, 0x100u);

	wpMenuTouchMeInit(reinterpret_cast<WpMenuTouchMeView *>(&state->m_touchMe), &state->m_camera);
	state->m_slots[23].m_obj = &state->m_touchMe;
	state->m_frame = 0;
	state->m_eventIndex = 0;
	state->m_waitingTouch = 0;
	state->m_targetBack = 0;
	state->m_flushMode = 0;
	state->m_scrScaleMode = 0;
	state->m_useScrScale = 0;
	state->m_skipEnabled = 0;
	state->m_finished = 0;
	wpSndxMtSeed(&state->m_random, 0x04400030u);
	for (unsigned int i = 0; i < CharaOpeningState::LOOP_NUM; i++) {
		state->m_loopAnims[i].m_slot = -1;
		state->m_loopAnims[i].m_timer = 0;
	}
	state->m_active = 1;
	return 1;
}

void wpCharaOpeningDestroy(CharaOpeningState *state)
{
	wpReleaseShaderPrograms(reinterpret_cast<SceGxmShaderPatcher **>(g_shaderPatcherObject), s_openingShadowVprog, s_openingShadowFprog);
	wpReleaseShaderPrograms(reinterpret_cast<SceGxmShaderPatcher **>(g_shaderPatcherObject), s_openingReflectVprog, s_openingReflectFprog);
	for (unsigned int i = 0; i < CharaOpeningState::SLOT_NUM; i++) {
		CharaObject *obj = state->m_slots[i].m_obj;
		if (obj != NULL && i != 35)
			obj->cleanup();
	}
	wpCharaReleaseResourceDir("opening");
}

int wpCharaOpeningUpdate(CharaOpeningState *state)
{
	if (state->m_active != 0)
		sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
	int finished = wpOpeningStep(state, 0);
	state->m_finished = static_cast<uint8_t>(finished);
	return finished;
}

void wpCharaOpeningRender(CharaOpeningState *state)
{
	ColorDisplayBuffersPsp2 *display =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage);
	GxmCmdBuffer *cmd = reinterpret_cast<GxmCmdBuffer *>(g_charaDisplayStorage + 0x2c);
	unsigned char *manager = reinterpret_cast<unsigned char *>(&g_charaHeapManager);

	display->beginScene(&wpOpeningSurface(), NULL, 0);
	wpCharaManagerBeginScene(manager, cmd, &state->m_surfaceCamera);
	wpDisplayFlushStream(reinterpret_cast<unsigned int *>(display));
	state->m_objects[5].render(0);
	cmd->emit(16, 0x01C00000u);
	wpCharaManagerFlushQueue(manager, cmd, 0);
	wpCharaManagerSubmitData(manager);
	display->endScene(0);

	display->beginScene(NULL, NULL, 0);
	wpDisplayFlushStream(reinterpret_cast<unsigned int *>(display));
	wpCharaApplyCameraLighting(&state->m_camera, cmd, 1);
	wpCharaManagerBeginScene(manager, cmd, &state->m_camera);
	for (unsigned int i = 0; i < 4; i++) {
		if (state->m_slots[i].m_hidden == 0 && state->m_slots[i].m_obj != NULL)
			state->m_slots[i].m_obj->render(0);
	}
	wpCharaManagerFlushQueue(manager, cmd, state->m_flushMode);
	wpCharaManagerSubmitData(manager);

	if (state->m_objects[5].isModeCurrent() != 0) {
		SceGxmTexture texture;
		void *data = sceGxmColorSurfaceGetData(wpOpeningSurface().getGxmSurface());
		sceGxmTextureInitLinear(&texture, data, SCE_GXM_TEXTURE_FORMAT_U8U8U8U8_ABGR,
					wpOpeningSurface().getWidth(), wpOpeningSurface().getHeight(), 0);
		wpCharaTextureSetMinFilterSafe(&texture, SCE_GXM_TEXTURE_FILTER_LINEAR);
		wpCharaTextureSetMagFilterSafe(&texture, SCE_GXM_TEXTURE_FILTER_LINEAR);
		wpCharaTextureSetUAddrModeSafe(&texture, 2);
		wpCharaTextureSetVAddrModeSafe(&texture, 2);
		cmd->setTexture(0, &texture);
		cmd->emit(64, reinterpret_cast<uint32_t>(s_openingReflectVprog));
		cmd->emit(66, reinterpret_cast<uint32_t>(s_openingReflectFprog));

		WpMat4 trans;
		WpMat4 mvp;
		const WpMat4 *vp =
			reinterpret_cast<const WpMat4 *>(state->m_camera.getViewProjectionMatrix());
		wpMat4Identity(&trans);
		wpMat4Translate(&trans, -700.0f, -220.0f, 0.0f);
		wpMat4Multiply(&mvp, vp, &trans);
		void *ubo = cmd->m_second.allocAligned(sizeof(WpMat4), 16);
		if (ubo != NULL)
			memcpy(ubo, &mvp, sizeof(WpMat4));
		cmd->setUniformDataF(s_openingMvpParam, 0, 16, static_cast<const float *>(ubo));
		cmd->emit(20, 0x00100000u);
		wpOpeningShadowMesh().emitVertexData(cmd);

		cmd->emit(64, reinterpret_cast<uint32_t>(s_openingShadowVprog));
		cmd->emit(66, reinterpret_cast<uint32_t>(s_openingShadowFprog));
		cmd->emit(73, 0);
		wpMat4IdentityColumns(&trans);
		wpMat4Translate(&trans, -700.0f, -220.0f, 0.0f);
		wpMat4Multiply(&mvp, vp, &trans);
		ubo = cmd->m_second.allocAligned(sizeof(WpMat4), 16);
		if (ubo != NULL)
			memcpy(ubo, &mvp, sizeof(WpMat4));
		cmd->setUniformDataF(s_openingMvpParam, 0, 16, static_cast<const float *>(ubo));
		cmd->emit(39, 0);
		wpOpeningReflectMesh().emitVertexData(cmd);
		cmd->emit(20, 0);
	}

	for (unsigned int i = 4; i < CharaOpeningState::SLOT_NUM; i++) {
		if (state->m_slots[i].m_hidden == 0 && state->m_slots[i].m_obj != NULL)
			state->m_slots[i].m_obj->render(0);
	}
	wpCharaManagerFlushQueue(manager, cmd, state->m_flushMode);
	wpCharaManagerSubmitData(manager);
	display->endScene(0);
}

void wpCharaOpeningRenderOverlay(CharaOpeningState *state)
{
	ColorDisplayBuffersPsp2 *display =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage);
	GxmCmdBuffer *cmd = reinterpret_cast<GxmCmdBuffer *>(g_charaDisplayStorage + 0x2c);
	unsigned char *manager = reinterpret_cast<unsigned char *>(&g_charaHeapManager);

	display->beginScene(NULL, NULL, 1);
	wpCharaManagerBeginScene(manager, cmd, &state->m_camera);
	for (unsigned int i = 0; i < CharaOpeningState::SLOT_NUM; i++) {
		if (state->m_slots[i].m_hidden != 0 && state->m_slots[i].m_obj != NULL)
			state->m_slots[i].m_obj->render(0);
	}
	wpCharaManagerFlushQueue(manager, cmd, state->m_flushMode);
	wpCharaManagerSubmitData(manager);
	display->endScene(1);
}

void wpCharaOpeningGetCameraPos(const CharaOpeningState *state, WpVec4 *out)
{
	*out = state->m_camTarget;
}

void wpCharaOpeningGetTarget(const CharaOpeningState *state, WpVec4 *out)
{
	WpVec4 back;
	WpVec4 front;
	wpVec4Set(&back, 0.5f, 0.0f, -240.0f, 1.0f);
	wpVec4Set(&front, 0.0f, 0.0f, 240.0f, 1.0f);
	*out = (state->m_targetBack != 0) ? front : back;
}

/* ------------------------------------------------------------------------- */
/* Opening finger icon & intro character motion helpers                      */
/* ------------------------------------------------------------------------- */

extern int wpCharaMotPlayByName(void *motCtrl, const char *name, int loop, int startFrame);
extern int wpCharaMotIsPlaying(void *motCtrl);
extern int wpCharaMotFindIndex(void *motCtrl, const char *name);
extern int wpCharaMotPlayById(void *motCtrl, unsigned int id, int loop);
extern int wpCharaMotStop(void *motCtrl);

struct WpOpeningFingerIcon : public CharaObject {
	uint8_t m_pendingFlag;
	uint8_t m_playSound;
	uint16_t m_iconAlign;
	int m_soundTimer;
	int m_iconState;
};

/* 0x81044698 */
void wpOpeningFingerIconUpdate(WpOpeningFingerIcon *icon)
{
	if (icon->m_iconState != 4) {
		switch (icon->m_iconState) {
		case 3:
			if (icon->m_pendingFlag != 0u) {
				icon->m_iconState = 4;
				icon->m_pendingFlag = 0u;
				icon->setPendingModeTwo();
			}
			break;
		case 2:
			if (icon->m_pendingFlag != 0u) {
				wpCharaMotPlayByName(&icon->m_motion, "loop", 1, -1);
				icon->m_pendingFlag = 0u;
			} else if (wpCharaMotIsPlaying(&icon->m_motion) != 0) {
				if (icon->m_soundTimer > 0) {
					icon->m_soundTimer--;
					if (icon->m_soundTimer == 0 && icon->m_playSound != 0u)
						g_charaSndSysStorage.playByName("TOP_FINGER_ICON", 1);
				}
			} else {
				wpCharaMotPlayByName(&icon->m_motion, "loop", 1, -1);
				icon->m_soundTimer = 60;
			}
			break;
		case 0:
			if (icon->m_pendingFlag != 0u) {
				icon->setPendingModeReset();
				wpCharaMotPlayByName(&icon->m_motion, "in", 1, -1);
				icon->m_pendingFlag = 0u;
			} else if (wpCharaMotIsPlaying(&icon->m_motion) == 0 && icon->m_iconState != 2) {
				icon->m_pendingFlag = 1u;
				icon->m_iconState = 2;
			}
			break;
		default:
			break;
		}
	}
	icon->CharaObject::update(0.0f);
}

/* 0x810447d8 */
void wpOpeningFingerIconFadeOut(WpOpeningFingerIcon *icon)
{
	if (icon->m_iconState != 3) {
		icon->m_pendingFlag = 1u;
		icon->m_iconState = 3;
	}
}

struct WpOpeningMotSlot {
	int m_actorIdx;
	int m_motStartId;
	int m_motLoopId;
	int m_paramA;
	int m_paramB;
	const char *m_soundName;
	int m_phase;
	int m_timer;
};

struct WpOpeningMotCmd {
	uint32_t m_cmdHdr[2];
	int m_actorIdx;
	const char *m_startMot;
	const char *m_loopMot;
	int m_paramA;
	int m_paramB;
	const char *m_soundName;
};

/* 0x81044b36 */
void wpOpeningPlayMot(uint8_t *opening, const WpOpeningMotCmd *cmd)
{
	CharaObject **actors = reinterpret_cast<CharaObject **>(opening + 0x394);
	CharaObject *actor = actors[cmd->m_actorIdx * 2];
	WpOpeningMotSlot *slots = reinterpret_cast<WpOpeningMotSlot *>(opening + 0x2B468);
	int *curSound = reinterpret_cast<int *>(opening + 0x2B4CC);

	if (cmd->m_startMot == NULL) {
		for (int i = 0; i < 3; ++i) {
			if (slots[i].m_actorIdx == cmd->m_actorIdx) {
				slots[i].m_actorIdx = -1;
				wpCharaMotStop(&actor->m_motion);
				return;
			}
		}
	}

	WpOpeningMotSlot *slot = slots;
	while (slot->m_actorIdx != -1)
		++slot;

	slot->m_actorIdx = cmd->m_actorIdx;
	slot->m_motStartId = wpCharaMotFindIndex(&actor->m_motion, cmd->m_startMot);
	slot->m_motLoopId = wpCharaMotFindIndex(&actor->m_motion, cmd->m_loopMot);
	slot->m_paramA = cmd->m_paramA;
	slot->m_paramB = cmd->m_paramB;
	slot->m_soundName = cmd->m_soundName;
	if (cmd->m_soundName != NULL) {
		if (*curSound != 0) {
			g_charaSndSysStorage.stopSound(*curSound);
			*curSound = 0;
		}
		*curSound = g_charaSndSysStorage.playByName(cmd->m_soundName, 1);
	}
	wpCharaMotPlayById(&actor->m_motion, static_cast<unsigned int>(slot->m_motStartId), 1);
	slot->m_phase = 0;
	slot->m_timer = 0;
}
