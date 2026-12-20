#include "firsttouch_stage.h"
#include "firsttouch_timer.h"

#include <new>
#include <string.h>

#include "chara.h"
#include "flick_stage.h"
#include "menu.h"
#include "sh_heap.h"

extern void wpCharaSetBasePathStorages(const char *path, const char *alt);
extern int wpCharaDisplayAuxInitSlot(unsigned int *slot, int namePtr);
extern int wpCharaInitMotCtrl(void *motCtrl, const char *skelName);
extern int wpCharaRegisterMotData(void *motCtrl, const char *animName, const char *alias);
extern void wpCharaSubObjectDestroy(CharaMotionController *motCtrl);
extern void wpMenuDigitBankLoad(WpMenuDigitBank *bank);
extern void wpMenuDigitBankReset(WpMenuDigitBank *bank);

struct CFirstTouchTapAssetSet {
	const char *m_irm;
	const char *m_skel;
	const char *m_loop;
	const char *m_idle;
	const char *m_touch;
	const char *m_correct;
	const char *m_fault;
};

struct CFirstTouchEffAssetSet {
	const char *m_irm;
	const char *m_skel;
	const char *m_anim;
};

struct CFirstTouchOverlayLayout {
	WpCamera *m_camera;
	uint32_t m_reserved;
	CharaObject m_objsA[10];
	CharaObject m_objB;
	CharaObject m_objC;
	CharaObject m_objsD[70];
	uint8_t m_flagA;
	uint8_t m_flagReleased;
	uint8_t m_flagActive;
	uint8_t m_pad[5];
	uint64_t m_elapsed;
	uint64_t m_limit;
	WpVec4 m_vecA;
	WpVec4 m_vecB;
	float m_scale;
};

struct CFirstTouchStageTexParams {
	uint32_t m_fields[10];
};

static const CFirstTouchTapAssetSet g_ftTapAssetsCircle[15] = {
	{ "md111_circle01.irm", "md111_circle01.skelpsp2", "mm111_circle01_default.animpsp2",
	  "mm111_circle01_idle.animpsp2", "mm111_circle01_touch.animpsp2",
	  "mm111_circle01_correct.animpsp2", "mm111_circle01_fault.animpsp2" },
	{ "md112_circle02.irm", "md111_circle01.skelpsp2", "mm111_circle01_default.animpsp2",
	  "mm111_circle01_idle.animpsp2", "mm111_circle01_touch.animpsp2",
	  "mm111_circle01_correct.animpsp2", "mm111_circle01_fault.animpsp2" },
	{ "md113_circle03.irm", "md111_circle01.skelpsp2", "mm111_circle01_default.animpsp2",
	  "mm111_circle01_idle.animpsp2", "mm111_circle01_touch.animpsp2",
	  "mm111_circle01_correct.animpsp2", "mm111_circle01_fault.animpsp2" },
	{ "md114_circle04.irm", "md111_circle01.skelpsp2", "mm111_circle01_default.animpsp2",
	  "mm111_circle01_idle.animpsp2", "mm111_circle01_touch.animpsp2",
	  "mm111_circle01_correct.animpsp2", "mm111_circle01_fault.animpsp2" },
	{ "md115_circle05.irm", "md111_circle01.skelpsp2", "mm111_circle01_default.animpsp2",
	  "mm111_circle01_idle.animpsp2", "mm111_circle01_touch.animpsp2",
	  "mm111_circle01_correct.animpsp2", "mm111_circle01_fault.animpsp2" },
	{ "md101_num01.irm", "md101_num01.skelpsp2", "mm101_num01_default.animpsp2",
	  "mm101_num01_idle.animpsp2", "mm101_num01_touch.animpsp2",
	  "mm101_num01_correct.animpsp2", "mm101_num01_fault.animpsp2" },
	{ "md102_num02.irm", "md101_num01.skelpsp2", "mm101_num01_default.animpsp2",
	  "mm101_num01_idle.animpsp2", "mm101_num01_touch.animpsp2",
	  "mm101_num01_correct.animpsp2", "mm101_num01_fault.animpsp2" },
	{ "md103_num03.irm", "md101_num01.skelpsp2", "mm101_num01_default.animpsp2",
	  "mm101_num01_idle.animpsp2", "mm101_num01_touch.animpsp2",
	  "mm101_num01_correct.animpsp2", "mm101_num01_fault.animpsp2" },
	{ "md104_num04.irm", "md101_num01.skelpsp2", "mm101_num01_default.animpsp2",
	  "mm101_num01_idle.animpsp2", "mm101_num01_touch.animpsp2",
	  "mm101_num01_correct.animpsp2", "mm101_num01_fault.animpsp2" },
	{ "md105_num05.irm", "md101_num01.skelpsp2", "mm101_num01_default.animpsp2",
	  "mm101_num01_idle.animpsp2", "mm101_num01_touch.animpsp2",
	  "mm101_num01_correct.animpsp2", "mm101_num01_fault.animpsp2" },
	{ "md108_specular.irm", "md108_specular.skelpsp2", "mm108_specular_default.animpsp2",
	  "mm108_specular_idle.animpsp2", "mm108_specular_touch.animpsp2",
	  "mm108_specular_correct.animpsp2", "mm108_specular_fault.animpsp2" },
	{ "md108_specular.irm", "md108_specular.skelpsp2", "mm108_specular_default.animpsp2",
	  "mm108_specular_idle.animpsp2", "mm108_specular_touch.animpsp2",
	  "mm108_specular_correct.animpsp2", "mm108_specular_fault.animpsp2" },
	{ "md108_specular.irm", "md108_specular.skelpsp2", "mm108_specular_default.animpsp2",
	  "mm108_specular_idle.animpsp2", "mm108_specular_touch.animpsp2",
	  "mm108_specular_correct.animpsp2", "mm108_specular_fault.animpsp2" },
	{ "md108_specular.irm", "md108_specular.skelpsp2", "mm108_specular_default.animpsp2",
	  "mm108_specular_idle.animpsp2", "mm108_specular_touch.animpsp2",
	  "mm108_specular_correct.animpsp2", "mm108_specular_fault.animpsp2" },
	{ "md108_specular.irm", "md108_specular.skelpsp2", "mm108_specular_default.animpsp2",
	  "mm108_specular_idle.animpsp2", "mm108_specular_touch.animpsp2",
	  "mm108_specular_correct.animpsp2", "mm108_specular_fault.animpsp2" },
};

static const CFirstTouchTapAssetSet g_ftTapAssetsSquare[15] = {
	{ "md121_square01.irm", "md121_square01.skelpsp2", "mm121_square01_default.animpsp2",
	  "mm121_square01_idle.animpsp2", "mm121_square01_touch.animpsp2",
	  "mm121_square01_correct.animpsp2", "mm121_square01_fault.animpsp2" },
	{ "md122_square02.irm", "md121_square01.skelpsp2", "mm121_square01_default.animpsp2",
	  "mm121_square01_idle.animpsp2", "mm121_square01_touch.animpsp2",
	  "mm121_square01_correct.animpsp2", "mm121_square01_fault.animpsp2" },
	{ "md123_square03.irm", "md121_square01.skelpsp2", "mm121_square01_default.animpsp2",
	  "mm121_square01_idle.animpsp2", "mm121_square01_touch.animpsp2",
	  "mm121_square01_correct.animpsp2", "mm121_square01_fault.animpsp2" },
	{ "md124_square04.irm", "md121_square01.skelpsp2", "mm121_square01_default.animpsp2",
	  "mm121_square01_idle.animpsp2", "mm121_square01_touch.animpsp2",
	  "mm121_square01_correct.animpsp2", "mm121_square01_fault.animpsp2" },
	{ "md125_square05.irm", "md121_square01.skelpsp2", "mm121_square01_default.animpsp2",
	  "mm121_square01_idle.animpsp2", "mm121_square01_touch.animpsp2",
	  "mm121_square01_correct.animpsp2", "mm121_square01_fault.animpsp2" },
	{ "md101_num01_small.irm", "md101_num01_small.skelpsp2", "mm101_num01_small_default.animpsp2",
	  "mm101_num01_small_idle.animpsp2", "mm101_num01_small_touch.animpsp2",
	  "mm101_num01_small_correct.animpsp2", "mm101_num01_small_fault.animpsp2" },
	{ "md102_num02_small.irm", "md101_num01_small.skelpsp2", "mm101_num01_small_default.animpsp2",
	  "mm101_num01_small_idle.animpsp2", "mm101_num01_small_touch.animpsp2",
	  "mm101_num01_small_correct.animpsp2", "mm101_num01_small_fault.animpsp2" },
	{ "md103_num03_small.irm", "md101_num01_small.skelpsp2", "mm101_num01_small_default.animpsp2",
	  "mm101_num01_small_idle.animpsp2", "mm101_num01_small_touch.animpsp2",
	  "mm101_num01_small_correct.animpsp2", "mm101_num01_small_fault.animpsp2" },
	{ "md104_num04_small.irm", "md101_num01_small.skelpsp2", "mm101_num01_small_default.animpsp2",
	  "mm101_num01_small_idle.animpsp2", "mm101_num01_small_touch.animpsp2",
	  "mm101_num01_small_correct.animpsp2", "mm101_num01_small_fault.animpsp2" },
	{ "md105_num05_small.irm", "md101_num01_small.skelpsp2", "mm101_num01_small_default.animpsp2",
	  "mm101_num01_small_idle.animpsp2", "mm101_num01_small_touch.animpsp2",
	  "mm101_num01_small_correct.animpsp2", "mm101_num01_small_fault.animpsp2" },
	{ "md109_specular_sq.irm", "md109_specular_sq.skelpsp2", "mm109_specular_sq_default.animpsp2",
	  "mm109_specular_sq_idle.animpsp2", "mm109_specular_sq_touch.animpsp2",
	  "mm109_specular_sq_correct.animpsp2", "mm109_specular_sq_fault.animpsp2" },
	{ "md109_specular_sq.irm", "md109_specular_sq.skelpsp2", "mm109_specular_sq_default.animpsp2",
	  "mm109_specular_sq_idle.animpsp2", "mm109_specular_sq_touch.animpsp2",
	  "mm109_specular_sq_correct.animpsp2", "mm109_specular_sq_fault.animpsp2" },
	{ "md109_specular_sq.irm", "md109_specular_sq.skelpsp2", "mm109_specular_sq_default.animpsp2",
	  "mm109_specular_sq_idle.animpsp2", "mm109_specular_sq_touch.animpsp2",
	  "mm109_specular_sq_correct.animpsp2", "mm109_specular_sq_fault.animpsp2" },
	{ "md109_specular_sq.irm", "md109_specular_sq.skelpsp2", "mm109_specular_sq_default.animpsp2",
	  "mm109_specular_sq_idle.animpsp2", "mm109_specular_sq_touch.animpsp2",
	  "mm109_specular_sq_correct.animpsp2", "mm109_specular_sq_fault.animpsp2" },
	{ "md109_specular_sq.irm", "md109_specular_sq.skelpsp2", "mm109_specular_sq_default.animpsp2",
	  "mm109_specular_sq_idle.animpsp2", "mm109_specular_sq_touch.animpsp2",
	  "mm109_specular_sq_correct.animpsp2", "mm109_specular_sq_fault.animpsp2" },
};

static const CFirstTouchEffAssetSet g_ftEffAssets[4] = {
	{ "md107_correct_particle_star.irm", "md107_correct_particle_star.skelpsp2", "mm107_correct_particle_star.animpsp2" },
	{ "md107_correct_particle_a.irm", "md107_correct_particle_a.skelpsp2", "mm107_correct_particle_a.animpsp2" },
	{ "md107_correct_particle_b.irm", "md107_correct_particle_b.skelpsp2", "mm107_correct_particle_b.animpsp2" },
	{ "md107_correct_particle_c.irm", "md107_correct_particle_c.skelpsp2", "mm107_correct_particle_c.animpsp2" },
};

static const char *g_ftFlickPanels[50] = {
	"md221_red01_panel.irm", "md221_red02_panel.irm", "md221_red03_panel.irm", "md221_red04_panel.irm", "md221_red05_panel.irm",
	"md221_red06_panel.irm", "md221_red07_panel.irm", "md221_red08_panel.irm", "md221_red09_panel.irm", "md221_red10_panel.irm",
	"md222_orange01_panel.irm", "md222_orange02_panel.irm", "md222_orange03_panel.irm", "md222_orange04_panel.irm", "md222_orange05_panel.irm",
	"md222_orange06_panel.irm", "md222_orange07_panel.irm", "md222_orange08_panel.irm", "md222_orange09_panel.irm", "md222_orange10_panel.irm",
	"md223_yellow01_panel.irm", "md223_yellow02_panel.irm", "md223_yellow03_panel.irm", "md223_yellow04_panel.irm", "md223_yellow05_panel.irm",
	"md223_yellow06_panel.irm", "md223_yellow07_panel.irm", "md223_yellow08_panel.irm", "md223_yellow09_panel.irm", "md223_yellow10_panel.irm",
	"md224_green01_panel.irm", "md224_green02_panel.irm", "md224_green03_panel.irm", "md224_green04_panel.irm", "md224_green05_panel.irm",
	"md224_green06_panel.irm", "md224_green07_panel.irm", "md224_green08_panel.irm", "md224_green09_panel.irm", "md224_green10_panel.irm",
	"md225_blue01_panel.irm", "md225_blue02_panel.irm", "md225_blue03_panel.irm", "md225_blue04_panel.irm", "md225_blue05_panel.irm",
	"md225_blue06_panel.irm", "md225_blue07_panel.irm", "md225_blue08_panel.irm", "md225_blue09_panel.irm", "md225_blue10_panel.irm",
};

static inline CharaObject *stageObjAt(uint8_t *base, unsigned int offset)
{
	return reinterpret_cast<CharaObject *>(base + offset);
}

static inline void loadTapObj(CharaObject *obj, WpCamera *camera, const CFirstTouchTapAssetSet &asset,
			      unsigned int *texParams)
{
	obj->initMenuObject(camera);
	obj->allocateHeapHandle(asset.m_irm, texParams, 1);
	wpCharaInitMotCtrl(&obj->m_motion, asset.m_skel);
	wpCharaRegisterMotData(&obj->m_motion, asset.m_loop, "loop");
	wpCharaRegisterMotData(&obj->m_motion, asset.m_idle, "idle");
	wpCharaRegisterMotData(&obj->m_motion, asset.m_touch, "touch");
	wpCharaRegisterMotData(&obj->m_motion, asset.m_correct, "correct");
	wpCharaRegisterMotData(&obj->m_motion, asset.m_fault, "fault");
	obj->setPendingModeReset();
}

static inline void cloneTapObj(CharaObject *obj, CharaObject *src, WpCamera *camera,
			       const CFirstTouchTapAssetSet &asset)
{
	obj->initMenuObject(camera);
	obj->setHeapHandle(src->getHeapId());
	wpCharaInitMotCtrl(&obj->m_motion, asset.m_skel);
	wpCharaRegisterMotData(&obj->m_motion, asset.m_loop, "loop");
	wpCharaRegisterMotData(&obj->m_motion, asset.m_idle, "idle");
	wpCharaRegisterMotData(&obj->m_motion, asset.m_touch, "touch");
	wpCharaRegisterMotData(&obj->m_motion, asset.m_correct, "correct");
	wpCharaRegisterMotData(&obj->m_motion, asset.m_fault, "fault");
	obj->setPendingModeReset();
}

/* 0x81030774 */
void wpFirstTouchStageLoad(void *stage, WpCamera *camera)
{
	uint8_t *base = static_cast<uint8_t *>(stage);

	CFirstTouchStageTexParams commonParams[2];
	for (int i = 0; i < 2; i++) {
		commonParams[i].m_fields[0] = 0;
		commonParams[i].m_fields[1] = 0xFFFFFFFFu;
		commonParams[i].m_fields[2] = 0;
		commonParams[i].m_fields[3] = 0xFFFFFFFFu;
		commonParams[i].m_fields[4] = 0;
		commonParams[i].m_fields[5] = 0;
		commonParams[i].m_fields[6] = 0;
		commonParams[i].m_fields[7] = 2;
		commonParams[i].m_fields[8] = 0;
		commonParams[i].m_fields[9] = 0;
	}
	commonParams[0].m_fields[1] = 0xFFFFFFDFu;
	commonParams[0].m_fields[3] = 0xFFFFFBFFu;

	CFirstTouchStageTexParams tapParams[2];
	for (int i = 0; i < 2; i++) {
		tapParams[i].m_fields[0] = 0;
		tapParams[i].m_fields[1] = 0xFFFFFFFFu;
		tapParams[i].m_fields[2] = 0;
		tapParams[i].m_fields[3] = 0xFFFFFFFFu;
		tapParams[i].m_fields[4] = 0;
		tapParams[i].m_fields[5] = 0;
		tapParams[i].m_fields[6] = 0;
		tapParams[i].m_fields[7] = 2;
		tapParams[i].m_fields[8] = 0;
		tapParams[i].m_fields[9] = 0;
	}
	tapParams[0].m_fields[1] = 0xFFFFFFDFu;
	tapParams[0].m_fields[3] = 0xFFFFFBFFu;

	wpCharaSetBasePathStorages("graphics/firsttouch/00_common/", "");
	wpCharaDisplayAuxInitSlot(static_cast<unsigned int *>(stage),
				  reinterpret_cast<int>("tex_bg"));

	wpCharaSetBasePathStorages("graphics/firsttouch/01_tap/", "");
	for (int slot = 0; slot < 5; slot++) {
		unsigned int step = static_cast<unsigned int>(slot * 2888);
		CharaObject *circleBase = stageObjAt(base, 2896u + step);
		CharaObject *circleNum = stageObjAt(base, 46216u + step);
		CharaObject *circleSpec = stageObjAt(base, 89536u + step);
		CharaObject *dupBase = stageObjAt(base, 31776u + step);
		CharaObject *dupNum = stageObjAt(base, 75096u + step);
		CharaObject *dupSpec = stageObjAt(base, 118416u + step);
		CharaObject *sqBase = stageObjAt(base, 17336u + step);
		CharaObject *sqNum = stageObjAt(base, 60656u + step);
		CharaObject *sqSpec = stageObjAt(base, 103976u + step);

		loadTapObj(circleBase, camera, g_ftTapAssetsCircle[slot], tapParams[0].m_fields);
		loadTapObj(circleNum, camera, g_ftTapAssetsCircle[slot + 5], tapParams[0].m_fields);
		loadTapObj(circleSpec, camera, g_ftTapAssetsCircle[slot + 10], tapParams[0].m_fields);

		cloneTapObj(dupBase, circleBase, camera, g_ftTapAssetsCircle[slot]);
		cloneTapObj(dupNum, circleNum, camera, g_ftTapAssetsCircle[slot + 5]);
		cloneTapObj(dupSpec, circleSpec, camera, g_ftTapAssetsCircle[slot + 10]);

		loadTapObj(sqBase, camera, g_ftTapAssetsSquare[slot], tapParams[0].m_fields);
		loadTapObj(sqNum, camera, g_ftTapAssetsSquare[slot + 5], tapParams[0].m_fields);
		loadTapObj(sqSpec, camera, g_ftTapAssetsSquare[slot + 10], tapParams[0].m_fields);
	}

	for (int group = 0; group < 10; group++) {
		unsigned int groupOff = static_cast<unsigned int>(group * 11552);
		for (int kind = 0; kind < 4; kind++) {
			CharaObject *eff = stageObjAt(base, 132856u + groupOff + static_cast<unsigned int>(kind * 2888));
			eff->initMenuObject(camera);
			eff->allocateHeapHandle(g_ftEffAssets[kind].m_irm, tapParams[0].m_fields, 1);
			wpCharaInitMotCtrl(&eff->m_motion, g_ftEffAssets[kind].m_skel);
			wpCharaRegisterMotData(&eff->m_motion, g_ftEffAssets[kind].m_anim, "eff_play");
			eff->setPendingModeReset();
		}
	}

	commonParams[0].m_fields[5] = 0;
	commonParams[0].m_fields[6] = 0x80000007u;
	commonParams[0].m_fields[7] = 0;
	commonParams[0].m_fields[8] = 0x80000007u;

	wpCharaSetBasePathStorages("graphics/firsttouch/00_common/", "");
	CharaObject *stageBg = stageObjAt(base, 8u);
	stageBg->initMenuObject(camera);
	stageBg->allocateHeapHandle("md000_1st_bg.irm", commonParams[0].m_fields, 2);
	stageBg->setPendingModeReset();
	wpFlickSetStageObj(stageBg);

	wpCharaSetBasePathStorages("graphics/firsttouch/02_flick/", "");
	CharaObject *flickCircle = stageObjAt(base, 248376u);
	flickCircle->initMenuObject(camera);
	flickCircle->allocateHeapHandle("md210_circle.irm", commonParams[0].m_fields, 2);
	flickCircle->setPendingModeReset();

	commonParams[0].m_fields[1] = 8;
	commonParams[0].m_fields[2] = 0x80000009u;
	commonParams[0].m_fields[3] = 0;
	commonParams[0].m_fields[4] = 0x80000009u;
	commonParams[0].m_fields[5] = 8;
	commonParams[0].m_fields[6] = 0x80000008u;
	commonParams[0].m_fields[7] = 0;
	commonParams[0].m_fields[8] = 0x80000008u;

	for (int row = 0; row < 5; row++) {
		unsigned int rowOff = static_cast<unsigned int>(row * 28880);
		for (int col = 0; col < 10; col++) {
			CharaObject *panel = stageObjAt(base, 251264u + rowOff + static_cast<unsigned int>(col * 2888));
			panel->initMenuObject(camera);
			panel->allocateHeapHandle(g_ftFlickPanels[row * 10 + col], commonParams[0].m_fields, 2);
			wpCharaInitMotCtrl(&panel->m_motion, "md221_red01_panel.skelpsp2");
			wpCharaRegisterMotData(&panel->m_motion, "mm221_red01_panel.animpsp2", "peel");
			panel->setPendingModeReset();
		}
	}

	wpFlickStageInit(0);
	wpFlickSetBgObj(flickCircle);

	wpCharaSetBasePathStorages("graphics/firsttouch/03_backtouch/", "");
	CharaObject *ballL = stageObjAt(base, 395664u);
	ballL->initMenuObject(camera);
	ballL->allocateHeapHandle("md300_ball.irm", tapParams[1].m_fields, 1);
	wpCharaInitMotCtrl(&ballL->m_motion, "md300_ball.skelpsp2");
	wpCharaRegisterMotData(&ballL->m_motion, "mm300_ball_up.animpsp2", "up");
	wpCharaRegisterMotData(&ballL->m_motion, "mm300_ball_down.animpsp2", "down");
	wpCharaRegisterMotData(&ballL->m_motion, "mm300_ball_hold.animpsp2", "bind");
	ballL->setPendingModeReset();
	ballL->m_scaleX = 0.8f;
	ballL->m_scaleY = 0.8f;
	ballL->m_scaleZ = 0.8f;

	CharaObject *ballR = stageObjAt(base, 398552u);
	ballR->initMenuObject(camera);
	ballR->allocateHeapHandle("md300_ball_r.irm", tapParams[1].m_fields, 1);
	wpCharaInitMotCtrl(&ballR->m_motion, "md300_ball.skelpsp2");
	wpCharaRegisterMotData(&ballR->m_motion, "mm300_ball_up.animpsp2", "up");
	wpCharaRegisterMotData(&ballR->m_motion, "mm300_ball_down.animpsp2", "down");
	wpCharaRegisterMotData(&ballR->m_motion, "mm300_ball_hold.animpsp2", "bind");
	ballR->setPendingModeReset();
	ballR->m_scaleX = 0.8f;
	ballR->m_scaleY = 0.8f;
	ballR->m_scaleZ = 0.8f;

	CFirstTouchStageTexParams waveParams;
	waveParams.m_fields[0] = 0;
	waveParams.m_fields[1] = 0xFFFFFFF7u;
	waveParams.m_fields[2] = 0;
	waveParams.m_fields[3] = 0xFFFFFFFFu;
	waveParams.m_fields[4] = 0;
	waveParams.m_fields[5] = 0;
	waveParams.m_fields[6] = 0;
	waveParams.m_fields[7] = 2;
	waveParams.m_fields[8] = 0;
	waveParams.m_fields[9] = 0;

	CharaObject *waveL = stageObjAt(base, 401440u);
	waveL->initMenuObject(camera);
	waveL->allocateHeapHandle("md301_wave_L.irm", waveParams.m_fields, 1);
	wpCharaInitMotCtrl(&waveL->m_motion, "md301_wave_L.skelpsp2");
	wpCharaRegisterMotData(&waveL->m_motion, "mm301_default.animpsp2", "default");
	wpCharaRegisterMotData(&waveL->m_motion, "mm301_up_high.animpsp2", "up_high");
	wpCharaRegisterMotData(&waveL->m_motion, "mm301_up_mid.animpsp2", "up_mid");
	wpCharaRegisterMotData(&waveL->m_motion, "mm301_up_low.animpsp2", "up_low");
	wpCharaRegisterMotData(&waveL->m_motion, "mm301_down_high.animpsp2", "down_high");
	wpCharaRegisterMotData(&waveL->m_motion, "mm301_down_mid.animpsp2", "down_mid");
	wpCharaRegisterMotData(&waveL->m_motion, "mm301_down_low.animpsp2", "down_low");
	waveL->setPendingModeReset();

	CharaObject *waveR = stageObjAt(base, 404328u);
	waveR->initMenuObject(camera);
	waveR->allocateHeapHandle("md302_wave_R.irm", waveParams.m_fields, 1);
	wpCharaInitMotCtrl(&waveR->m_motion, "md302_wave_R.skelpsp2");
	wpCharaRegisterMotData(&waveR->m_motion, "mm302_default.animpsp2", "default");
	wpCharaRegisterMotData(&waveR->m_motion, "mm302_up_high.animpsp2", "up_high");
	wpCharaRegisterMotData(&waveR->m_motion, "mm302_up_mid.animpsp2", "up_mid");
	wpCharaRegisterMotData(&waveR->m_motion, "mm302_up_low.animpsp2", "up_low");
	wpCharaRegisterMotData(&waveR->m_motion, "mm302_down_high.animpsp2", "down_high");
	wpCharaRegisterMotData(&waveR->m_motion, "mm302_down_mid.animpsp2", "down_mid");
	wpCharaRegisterMotData(&waveR->m_motion, "mm302_down_low.animpsp2", "down_low");
	waveR->setPendingModeReset();

	const char *ringNames[5] = {
		"md311_ring01.irm", "md312_ring02.irm", "md313_ring03.irm",
		"md314_ring04.irm", "md315_ring05.irm"
	};
	const char *numNames[5] = {
		"md321_num01.irm", "md321_num02.irm", "md321_num03.irm",
		"md321_num04.irm", "md321_num05.irm"
	};

	CFirstTouchStageTexParams ringParams;
	ringParams.m_fields[0] = 0;
	ringParams.m_fields[1] = 0xFFFFFFDFu;
	ringParams.m_fields[2] = 64;
	ringParams.m_fields[3] = 0xFFFFFBFFu;
	ringParams.m_fields[4] = 64;
	ringParams.m_fields[5] = 0;
	ringParams.m_fields[6] = 0;
	ringParams.m_fields[7] = 2;
	ringParams.m_fields[8] = 0;
	ringParams.m_fields[9] = 0;

	for (int i = 0; i < 5; i++) {
		unsigned int objOff = static_cast<unsigned int>(i * 2888);
		unsigned int motOff = static_cast<unsigned int>(i * 896);
		CharaObject *ringA = stageObjAt(base, 407216u + objOff);
		CharaObject *ringB = stageObjAt(base, 421656u + objOff);
		CharaObject *rainbow = stageObjAt(base, 450536u + objOff);
		CharaMotionController *ringMot = reinterpret_cast<CharaMotionController *>(
			base + 464976u + motOff);

		ringA->initMenuObject(camera);
		ringA->allocateHeapHandle(ringNames[i], ringParams.m_fields, 1);
		ringA->m_scaleX = 0.8f;
		ringA->m_scaleY = 0.8f;
		ringA->m_scaleZ = 0.8f;
		ringA->setPendingModeReset();

		ringB->initMenuObject(camera);
		ringB->setHeapHandle(ringA->getHeapId());
		ringB->m_scaleX = 0.8f;
		ringB->m_scaleY = 0.8f;
		ringB->m_scaleZ = 0.8f;
		ringB->setPendingModeReset();

		wpCharaInitMotCtrl(ringMot, "md311_ring01.skelpsp2");
		wpCharaRegisterMotData(ringMot, "mm311_ring_roll.animpsp2", "idle");
		wpCharaRegisterMotData(ringMot, "mm311_ring_fail.animpsp2", "bind");
		wpCharaRegisterMotData(ringMot, "mm311_ring_success.animpsp2", "erase");

		rainbow->initMenuObject(camera);
		rainbow->allocateHeapHandle("md320_success_rainbow.irm", ringParams.m_fields, 1);
		wpCharaInitMotCtrl(&rainbow->m_motion, "md320_success_rainbow.skelpsp2");
		wpCharaRegisterMotData(&rainbow->m_motion, "mm320_success.animpsp2", "erase");
		wpCharaRegisterMotData(&rainbow->m_motion, "mm320_in.animpsp2", "appear");
		rainbow->ensureAlphaParam();
		rainbow->m_scaleX = 0.8f;
		rainbow->m_scaleY = 0.8f;
		rainbow->m_scaleZ = 0.8f;
		rainbow->setPendingModeReset();
	}

	for (int i = 0; i < 5; i++) {
		CharaObject *numObj = stageObjAt(base, 436096u + static_cast<unsigned int>(i * 2888));
		numObj->initMenuObject(camera);
		numObj->allocateHeapHandle(numNames[i], ringParams.m_fields, 1);
		wpCharaInitMotCtrl(&numObj->m_motion, "md321_num01.skelpsp2");
		wpCharaRegisterMotData(&numObj->m_motion, "mm321_num01_success.animpsp2", "erase");
		numObj->m_scaleX = 0.8f;
		numObj->m_scaleY = 0.8f;
		numObj->m_scaleZ = 0.8f;
		numObj->ensureAlphaParam();
		numObj->setPendingModeReset();
	}

	CFirstTouchOverlayLayout *overlay = NULL;
	void *overlayMem = g_wpHeaps[4].mHeap.allocate(sizeof(CFirstTouchOverlayLayout), false);
	if (overlayMem != NULL) {
		overlay = new (overlayMem) CFirstTouchOverlayLayout();
		overlay->m_camera = camera;
		overlay->m_flagReleased = 0;
		overlay->m_flagActive = 0;
		overlay->m_elapsed = 0;
		overlay->m_limit = 0;
		wpVec4Init(&overlay->m_vecA);
		wpVec4Init(&overlay->m_vecB);
		overlay->m_scale = 1.0f;
	}
	*reinterpret_cast<void **>(base + 469456u) = overlay;
	reinterpret_cast<CFirstTouchTimer *>(overlay)->load();
	reinterpret_cast<CFirstTouchTimer *>(overlay)->init();

	WpMenuDigitBank *digitBank = NULL;
	void *digitMem = g_wpHeaps[4].mHeap.allocate(sizeof(WpMenuDigitBank), false);
	if (digitMem != NULL) {
		memset(digitMem, 0, sizeof(WpMenuDigitBank));
		digitBank = static_cast<WpMenuDigitBank *>(digitMem);
	}
	*reinterpret_cast<WpMenuDigitBank **>(base + 469460u) = digitBank;
	wpMenuDigitBankLoad(digitBank);
	wpMenuDigitBankReset(digitBank);

	base[469464u] = 1;
}

/* 0x81031eb4 */
void wpFirstTouchStageRelease(void *stage)
{
	uint8_t *base = static_cast<uint8_t *>(stage);
	wpCharaDisplayAuxReleaseSlot(static_cast<unsigned int *>(stage));

	for (int group = 0; group < 3; group++) {
		unsigned int groupOff = static_cast<unsigned int>(group * 14440);
		for (int slot = 0; slot < 5; slot++) {
			unsigned int off = groupOff + static_cast<unsigned int>(slot * 2888);
			stageObjAt(base, 2896u + off)->cleanup();
			stageObjAt(base, 46216u + off)->cleanup();
			stageObjAt(base, 89536u + off)->cleanup();
		}
	}

	for (int group = 0; group < 10; group++) {
		unsigned int groupOff = static_cast<unsigned int>(group * 11552);
		stageObjAt(base, 132856u + groupOff)->cleanup();
		stageObjAt(base, 135744u + groupOff)->cleanup();
		stageObjAt(base, 138632u + groupOff)->cleanup();
		stageObjAt(base, 141520u + groupOff)->cleanup();
	}

	stageObjAt(base, 248376u)->cleanup();
	for (int row = 0; row < 5; row++) {
		unsigned int rowOff = static_cast<unsigned int>(row * 28880);
		for (int col = 0; col < 5; col++) {
			unsigned int off = rowOff + static_cast<unsigned int>(col * 5776);
			stageObjAt(base, 251264u + off)->cleanup();
			stageObjAt(base, 254152u + off)->cleanup();
		}
	}

	stageObjAt(base, 8u)->cleanup();
	wpFlickStageRelease();

	stageObjAt(base, 395664u)->cleanup();
	stageObjAt(base, 401440u)->cleanup();
	stageObjAt(base, 398552u)->cleanup();
	stageObjAt(base, 404328u)->cleanup();

	for (int i = 0; i < 5; i++) {
		unsigned int objOff = static_cast<unsigned int>(i * 2888);
		unsigned int motOff = static_cast<unsigned int>(i * 896);
		stageObjAt(base, 407216u + objOff)->cleanup();
		stageObjAt(base, 421656u + objOff)->cleanup();
		wpCharaSubObjectDestroy(reinterpret_cast<CharaMotionController *>(base + 464976u + motOff));
		stageObjAt(base, 436096u + objOff)->cleanup();
		stageObjAt(base, 450536u + objOff)->cleanup();
	}

	CFirstTouchOverlayLayout **overlaySlot = reinterpret_cast<CFirstTouchOverlayLayout **>(base + 469456u);
	reinterpret_cast<CFirstTouchTimer *>(*overlaySlot)->cleanup();
	if (*overlaySlot != NULL) {
		if ((*overlaySlot)->m_flagReleased == 0)
			reinterpret_cast<CFirstTouchTimer *>(*overlaySlot)->cleanup();
		delete *overlaySlot;
	}
	*overlaySlot = NULL;

	WpMenuDigitBank **digitSlot = reinterpret_cast<WpMenuDigitBank **>(base + 469460u);
	(*digitSlot)->release();
	if (*digitSlot != NULL) {
		(*digitSlot)->release();
		delete *digitSlot;
	}
	*digitSlot = NULL;

	base[469464u] = 0;
}

/* 0x8105bbac */
__attribute__((noinline))
void wpDbgMenuText(int x, int y, int color, const char *fmt, ...)
{
	(void)x;
	(void)y;
	(void)color;
	(void)fmt;
}

/* 0x8105bbbe */
__attribute__((noinline))
int wpDbgMenuButton(int x, int y, int color, const char *fmt, ...)
{
	(void)x;
	(void)y;
	(void)color;
	(void)fmt;
	return 0;
}

static const int kDebugMenuColor = -1;

/* 0x8103244e */
int wpFirstTouchDebugSelectMenu()
{
	int selected = -1;
	wpDbgMenuText(20, 20, kDebugMenuColor, "SELECT GAMEN");
	if (wpDbgMenuButton(100, 100, kDebugMenuColor, "TAP PHASE") != 0)
		selected = 2;
	if (wpDbgMenuButton(100, 200, kDebugMenuColor, "FLICK PHASE") != 0)
		selected = 3;
	if (wpDbgMenuButton(100, 300, kDebugMenuColor, "BACK TOUCH PHASE") != 0)
		selected = 4;
	if (wpDbgMenuButton(100, 400, kDebugMenuColor, "TEST SEQUENCE") != 0)
		return 6;
	return selected;
}

extern unsigned char g_charaDisplayStorage[];
extern unsigned char g_charaRenderContext[];
extern void wpCharaManagerBeginScene(unsigned char *manager, GxmCmdBuffer *cmd, WpCamera *camera);

struct CFirstTouchStageDebugView {
	uint32_t m_owner;
	uint32_t m_state;
	WpCamera *m_camera;
};

/* 0x810324ec */
void wpFirstTouchStageSubmitDebug(CFirstTouchStageDebugView *view)
{
	GxmCmdBuffer *cmd = reinterpret_cast<GxmCmdBuffer *>(g_charaDisplayStorage + 0x2C);
	cmd->emit(20u, 0u);
	cmd->emit(26u, 0u);
	cmd->emit(16u, 0x00400000u);
	view->m_camera->setFov(1.0f, 0.1f, 2048.0f);
	view->m_camera->lookAt(0.0f, 400.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	wpCharaManagerBeginScene(g_charaRenderContext, cmd, view->m_camera);
}
