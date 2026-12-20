#include "firsttouch_hand.h"

#include "render_queue.h"

extern int wpCharaMotIsPlaying(void *motCtrl);
extern int wpCharaMotPlayByName(void *motCtrl, const char *name, int repeat, int blend);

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
