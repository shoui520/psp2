#include "firsttouch_hand.h"

#include <string.h>

#include "render_queue.h"

extern int wpCharaMotIsPlaying(void *motCtrl);
extern int wpCharaMotPlayByName(void *motCtrl, const char *name, int repeat, int blend);
extern int wpCharaInitMotCtrl(void *motCtrl, const char *path);
extern int wpCharaRegisterMotData(void *motCtrl, const char *path, const char *name);
extern void wpCharaSetBasePathStorages(const char *mainPath, const char *localePath);
extern const char *wpCharaInputStateGetDir(void *state);

/* 0x8102b064 */
void CFirstTouchHand::init(WpCamera *camera)
{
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

	m_camera = camera;
	wpCharaSetBasePathStorages("graphics/firsttouch/00_common/", "");
	m_hand.initMenuObject(camera);
	m_hand.allocateHeapHandle("md001_hand01.irm",
				  reinterpret_cast<unsigned int *>(&opts), 1);
	wpCharaInitMotCtrl(&m_hand.m_motion, "md001_hand01.skelpsp2");
	wpCharaRegisterMotData(&m_hand.m_motion, "mm001_hand01_tap.animpsp2", "hand_tap");
	wpCharaRegisterMotData(&m_hand.m_motion, "mm001_hand01_flick.animpsp2", "hand_flick");
	wpCharaRegisterMotData(&m_hand.m_motion, "mm001_hand01_back.animpsp2", "hand_back");
	m_hand.setPendingModeTwo();

	char baseDir[32];
	char localeDir[64];
	memcpy(baseDir, "graphics/firsttouch/00_common/", 31);
	memcpy(localeDir, "graphics/firsttouch/00_common/xx", 33);
	size_t len = strlen(localeDir);
	strcpy(localeDir + len - 2, wpCharaInputStateGetDir(&g_charaInputStateStorage));
	strcat(localeDir, "/");
	wpCharaSetBasePathStorages(baseDir, localeDir);

	for (int i = 0; i < 3; i++) {
		CharaObject &tap = m_tapEffects[i];
		tap.initMenuObject(camera);
		tap.allocateHeapHandle("md192_demo_word_tap.irm",
				       reinterpret_cast<unsigned int *>(&opts), 1);
		wpCharaInitMotCtrl(&tap.m_motion, "md192_demo_word_tap.skelpsp2");
		wpCharaRegisterMotData(&tap.m_motion, "mm192_demo_word_tap.animpsp2",
				       "demo_tap");
		tap.m_position.x = 0.0f;
		tap.m_position.y = 30.0f;
		tap.m_position.z = 0.0f;
		tap.ensureAlphaParam();
		tap.setPendingModeTwo();
	}
	m_tapActive = 0;

	m_flickEffect.initMenuObject(camera);
	m_flickEffect.allocateHeapHandle("md193_demo_word_flick.irm",
					 reinterpret_cast<unsigned int *>(&opts), 1);
	wpCharaInitMotCtrl(&m_flickEffect.m_motion, "md193_demo_word_flick.skelpsp2");
	wpCharaRegisterMotData(&m_flickEffect.m_motion, "mm193_demo_word_flick.animpsp2",
			       "demo_flick");
	m_flickEffect.m_position.x = 0.0f;
	m_flickEffect.m_position.y = 30.0f;
	m_flickEffect.m_position.z = 0.0f;
	m_flickEffect.ensureAlphaParam();
	m_flickEffect.setPendingModeTwo();
	m_flickActive = 0;

	m_dragEffect.initMenuObject(camera);
	m_dragEffect.allocateHeapHandle("md194_demo_word_drag.irm",
					reinterpret_cast<unsigned int *>(&opts), 1);
	wpCharaInitMotCtrl(&m_dragEffect.m_motion, "md194_demo_word_drag.skelpsp2");
	wpCharaRegisterMotData(&m_dragEffect.m_motion, "mm194_demo_word_drag.animpsp2",
			       "demo_drag");
	m_dragEffect.m_position.x = 0.0f;
	m_dragEffect.m_position.y = 30.0f;
	m_dragEffect.m_position.z = 0.0f;
	m_dragEffect.ensureAlphaParam();
	m_dragEffect.setPendingModeTwo();
	m_dragActive = 0;

	m_rearEffects[0].initMenuObject(camera);
	m_rearEffects[0].allocateHeapHandle("md195_demo_word_reartouch.irm",
					    reinterpret_cast<unsigned int *>(&opts), 1);
	wpCharaInitMotCtrl(&m_rearEffects[0].m_motion, "md195_demo_word_reartouch.skelpsp2");
	wpCharaRegisterMotData(&m_rearEffects[0].m_motion,
			       "mm195_demo_word_reartouch.animpsp2", "demo_rear");
	m_rearEffects[0].m_position.x = 0.0f;
	m_rearEffects[0].m_position.y = 30.0f;
	m_rearEffects[0].m_position.z = 0.0f;
	m_rearEffects[0].ensureAlphaParam();
	m_rearEffects[0].setPendingModeTwo();

	m_rearEffects[1].initMenuObject(camera);
	m_rearEffects[1].allocateHeapHandle("md196_demo_word_reartouch2.irm",
					    reinterpret_cast<unsigned int *>(&opts), 1);
	wpCharaInitMotCtrl(&m_rearEffects[1].m_motion, "md196_demo_word_reartouch2.skelpsp2");
	wpCharaRegisterMotData(&m_rearEffects[1].m_motion,
			       "mm196_demo_word_reartouch2.animpsp2", "demo_rear");
	m_rearEffects[1].m_position.x = 0.0f;
	m_rearEffects[1].m_position.y = 30.0f;
	m_rearEffects[1].m_position.z = 0.0f;
	m_rearEffects[1].ensureAlphaParam();
	m_rearEffects[1].setPendingModeTwo();
	m_rearActive = 0;

	m_initialized = 1;
	m_playing = 0;
}

/* 0x8102b3e2 */
void CFirstTouchHand::cleanup()
{
	if (m_initialized == 0)
		return;
	m_hand.cleanup();
	m_flickEffect.cleanup();
	m_dragEffect.cleanup();
	m_rearEffects[0].cleanup();
	m_rearEffects[1].cleanup();
	m_tapEffects[0].cleanup();
	m_tapEffects[1].cleanup();
	m_tapEffects[2].cleanup();
	m_initialized = 0;
}

/* 0x8102b44e */
int CFirstTouchHand::update(float dt)
{
	if (m_playing == 0) {
		m_frame = -1;
		return -1;
	}

	m_frame++;
	m_flickEffect.update(dt);
	if (wpCharaMotIsPlaying(&m_flickEffect.m_motion) == 0)
		m_flickEffect.setPendingModeTwo();

	m_dragEffect.update(dt);
	if (wpCharaMotIsPlaying(&m_dragEffect.m_motion) == 0)
		m_dragEffect.setPendingModeTwo();

	for (int i = 0; i < 2; i++) {
		m_rearEffects[i].update(dt);
		if (wpCharaMotIsPlaying(&m_rearEffects[i].m_motion) == 0)
			m_rearEffects[i].setPendingModeTwo();
	}

	for (int i = 0; i < 3; i++) {
		m_tapEffects[i].update(dt);
		if (wpCharaMotIsPlaying(&m_tapEffects[i].m_motion) == 0)
			m_tapEffects[i].setPendingModeTwo();
	}

	m_hand.update(dt);
	if (wpCharaMotIsPlaying(&m_hand.m_motion) == 0) {
		m_hand.setPendingModeTwo();
		m_playing = 0;
		m_frame = -1;
		return -1;
	}
	return m_frame;
}

/* 0x8102b572 */
void CFirstTouchHand::render()
{
	if (m_playing == 0)
		return;
	m_hand.render(0);
	if (m_flickActive != 0)
		m_flickEffect.render(0);
	if (m_dragActive != 0)
		m_dragEffect.render(0);
	if (m_rearActive != 0) {
		m_rearEffects[0].render(0);
		m_rearEffects[1].render(0);
	}
	if (m_tapActive != 0) {
		m_tapEffects[0].render(0);
		m_tapEffects[1].render(0);
		m_tapEffects[2].render(0);
	}
}

/* 0x8102b614 */
void CFirstTouchHand::play(const char *name)
{
	m_hand.setPendingModeReset();
	wpCharaMotPlayByName(&m_hand.m_motion, name, 1, -1);
	m_flickEffect.setPendingModeTwo();
	m_dragEffect.setPendingModeTwo();
	m_rearEffects[0].setPendingModeTwo();
	m_rearEffects[1].setPendingModeTwo();
	m_tapEffects[0].setPendingModeTwo();
	m_tapEffects[1].setPendingModeTwo();
	m_tapEffects[2].setPendingModeTwo();
	m_playing = 1;
}

/* 0x8102b688 */
void CFirstTouchHand::triggerTap(int index)
{
	m_tapEffects[index].setPendingModeReset();
	m_tapEffects[index].getTransparency()->startFade(3.0f, -0.1f);
	wpCharaMotPlayByName(&m_tapEffects[index].m_motion, "demo_tap", 1, -1);
	m_tapActive = 1;
}

/* 0x8102b702 */
void CFirstTouchHand::triggerFlick()
{
	m_flickEffect.setPendingModeReset();
	m_flickEffect.getTransparency()->startFade(3.2f, -0.1f);
	wpCharaMotPlayByName(&m_flickEffect.m_motion, "demo_flick", 1, -1);
	m_flickActive = 1;
}

/* 0x8102b77c */
void CFirstTouchHand::triggerDrag()
{
	m_dragEffect.setPendingModeReset();
	m_dragEffect.getTransparency()->startFade(3.0f, -0.1f);
	wpCharaMotPlayByName(&m_dragEffect.m_motion, "demo_drag", 1, -1);
	m_dragActive = 1;
}

/* 0x8102b7f2 */
void CFirstTouchHand::triggerRear(int side)
{
	m_rearEffects[side].setPendingModeReset();
	m_rearEffects[side].getTransparency()->startFade(2.8f, -0.1f);
	wpCharaMotPlayByName(&m_rearEffects[side].m_motion, "demo_rear", 1, -1);
	m_rearActive = 1;
}
