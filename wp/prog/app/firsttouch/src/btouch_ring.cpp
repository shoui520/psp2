#include "btouch_ring.h"

#include <string.h>

#include "render_queue.h"
#include "sh_log.h"
#include "snd_sys.h"

extern SndSys g_charaSndSysStorage;

extern void wpCharaEvalSkinMatrices(void *dst, unsigned int src, float *out,
				    unsigned short *joints, int count);
extern void wpCharaMotBlendStep(CharaAnimPlayer *player, void *motCtrl);
extern void wpCharaMotBlendStepEx(CharaAnimPlayer *player, void *motCtrl, float weight);
extern void wpCharaMotApplyFrame(void *motCtrl, unsigned int frame);
extern int wpCharaMotPlayByName(void *motCtrl, const char *name, int repeat, int blend);

int g_backTouchBindHoldFrames = 20;
float g_backTouchFrameStep = 1.0f / 60.0f;

/* 0x8102e386 */
int wpBackTouchFrameToTick(int frame)
{
	return frame / static_cast<int>(g_backTouchFrameStep * 60.0f);
}

/* 0x8102cce0 */
void wpBackTouchClearState()
{
	g_backTouchFrameStep = 1.0f / 60.0f;
}

/* 0x8102e3b0 */
void wpBackTouchSetupMotion(float step)
{
	g_backTouchFrameStep = step;
}

/* 0x81029542 */
int CBackTouchRingAnim::step(int state)
{
	int nextState = state;
	switch (state) {
	case 0:
	case 1:
		wpCharaSubBegin(this, 1);
		wpCharaMotBlendStep(&m_players[0], this);
		break;
	case 2:
		m_blendWeight -= 0.1f;
		if (m_blendWeight < 0.0f)
			m_blendWeight = 0.0f;
		wpCharaSubBegin(this, 1);
		wpCharaMotBlendStep(&m_players[0], this);
		wpCharaSubBegin(this, 1);
		wpCharaMotBlendStepEx(&m_players[1], this, m_blendWeight);
		wpCharaSubEnd(this, 1);
		m_blendFrame++;
		if (m_blendFrame > 10) {
			m_blendFrame = 0;
			nextState = 3;
		}
		break;
	case 3:
		wpCharaSubBegin(this, 1);
		wpCharaMotBlendStep(&m_players[1], this);
		m_blendFrame++;
		if (m_blendFrame > g_backTouchBindHoldFrames - 10) {
			m_blendFrame = 0;
			m_blendWeight = 1.0f;
			nextState = 4;
		}
		break;
	case 4:
		m_blendWeight -= 0.1f;
		if (m_blendWeight < 0.0f)
			m_blendWeight = 0.0f;
		wpCharaSubBegin(this, 1);
		wpCharaMotBlendStep(&m_players[1], this);
		wpCharaSubBegin(this, 1);
		wpCharaMotBlendStepEx(&m_players[0], this, m_blendWeight);
		wpCharaSubEnd(this, 1);
		m_blendFrame++;
		if (m_blendFrame > 10) {
			m_blendFrame = 0;
			nextState = 0;
		}
		break;
	case 5:
		m_blendWeight -= 0.1f;
		if (m_blendWeight < 0.0f)
			m_blendWeight = 0.0f;
		wpCharaSubBegin(this, 1);
		wpCharaMotBlendStep(&m_players[0], this);
		wpCharaSubBegin(this, 1);
		wpCharaMotBlendStepEx(&m_players[2], this, m_blendWeight);
		wpCharaSubEnd(this, 1);
		m_blendFrame++;
		if (m_blendFrame > 10) {
			m_blendFrame = 0;
			nextState = 6;
		}
		break;
	case 6:
	case 7:
	case 8:
	case 9:
		return state;
	default:
		break;
	}

	CharaSubTrackBounds bounds;
	wpCharaSubGetState(this, &bounds, 0);
	uint8_t *motBytes = static_cast<uint8_t *>(m_motionData);
	unsigned short *joints = reinterpret_cast<unsigned short *>(motBytes + 64);
	int count = *reinterpret_cast<int *>(motBytes + 60);
	wpCharaEvalSkinMatrices(m_blendBuffer, bounds.m_baseOffset, m_matrix, joints, count);
	wpCharaSubEnd(this, 1);
	return nextState;
}

/* 0x81029780 */
void CBackTouchTarget::init(CharaObject *ringObj, CharaObject *glowObj,
			    CharaObject *effectObj, CBackTouchRingAnim *anim,
			    int index, float x, float y, float z)
{
	(void)z;
	m_state = 0;
	m_ringObj = ringObj;
	m_glowObj = glowObj;
	m_effectObj = effectObj;
	m_anim = anim;
	m_posX = x;
	m_posY = y + 20.0f;
	m_active = 1;
	m_index = index;
	m_ringObj->setPendingModeReset();
	if (m_anim->m_players[0].m_channel == NULL)
		m_anim->playIdle(index * 8);
	m_state = 0;
	m_ringObj->setUvOffset(0.0f, 0.4f, 0.0f, 0.0f);
}

/* 0x810298aa */
int CBackTouchTarget::step(float dt)
{
	if (m_active == 0)
		return 0;

	m_state = m_anim->step(m_state);
	switch (m_state) {
	case 1: {
		int frame = static_cast<int>(
			m_effectObj->m_motion.m_time / m_effectObj->m_motion.m_fallbackDt);
		if (frame >= 14) {
			wpCharaMotStop(&m_effectObj->m_motion);
			m_effectObj->setPendingModeTwo();
			m_glowObj->setPendingModeReset();
			wpCharaMotApplyFrame(&m_glowObj->m_motion, 0);
			m_glowObj->getTransparency()->reset();
			m_ringObj->setPendingModeReset();
			if (m_anim->m_players[0].m_channel == NULL)
				m_anim->playIdle(0);
			m_state = 0;
			m_ringObj->m_position.x = m_posX;
			m_ringObj->m_position.y = m_posY;
			m_ringObj->m_position.z = 0.0f;
			m_ringObj->update(0.0f);
		} else if (frame == 5) {
			m_effectObj->getTransparency()->startFade(1.0f, -0.1f);
		}
		m_effectObj->m_position.x = m_posX;
		m_effectObj->m_position.y = m_posY;
		m_effectObj->m_position.z = 0.0f;
		m_effectObj->update(0.0f);
		break;
	}
	case 6:
		m_effectObj->setPendingModeReset();
		wpCharaMotPlayByName(&m_effectObj->m_motion, "erase", 1, -1);
		m_effectObj->m_position.x = m_posX;
		m_effectObj->m_position.y = m_posY;
		m_effectObj->m_position.z = 0.0f;
		m_effectObj->getTransparency()->reset();
		m_effectObj->update(0.0f);
		m_effectObj->getTransparency()->startFade(0.0f, 0.25f);
		m_state = 7;
		break;
	case 7:
		if (m_effectObj->getTransparency()->isFading() == 0) {
			m_effectObj->getTransparency()->startFade(1.0f, -0.04f);
			wpCharaMotPlayByName(&m_glowObj->m_motion, "erase", 1, -1);
			m_glowObj->getTransparency()->startFade(1.0f, -0.04f);
			m_state = 8;
		}
		m_effectObj->m_position.x = m_posX;
		m_effectObj->m_position.y = m_posY;
		m_effectObj->m_position.z = 0.0f;
		m_effectObj->update(0.0f);
		break;
	case 8:
		if (m_effectObj->getTransparency()->isFading() == 0)
			m_state = 9;
		m_effectObj->m_position.x = m_posX;
		m_effectObj->m_position.y = m_posY;
		m_effectObj->m_position.z = 0.0f;
		m_effectObj->update(0.0f);
		break;
	case 9:
		m_active = 0;
		m_ringObj->setPendingModeTwo();
		m_glowObj->setPendingModeTwo();
		m_effectObj->setPendingModeTwo();
		wpCharaAnimPlayerClear(&m_anim->m_players[0]);
		wpCharaAnimPlayerClear(&m_anim->m_players[1]);
		wpCharaAnimPlayerClear(&m_anim->m_players[2]);
		return 1;
	default:
		m_ringObj->m_position.x = m_posX;
		m_ringObj->m_position.y = m_posY;
		m_ringObj->m_position.z = 0.0f;
		m_ringObj->m_pUvOffset->update(1.0f / 60.0f);
		m_ringObj->update(dt);
		break;
	}

	m_glowObj->m_position.x = m_posX;
	m_glowObj->m_position.y = m_posY;
	m_glowObj->m_position.z = 0.0f;
	m_glowObj->update(dt);
	return 0;
}

/* 0x81029d70 */
void CBackTouchTarget::render()
{
	if (m_active == 0)
		return;
	if (m_state >= 7 || m_state == 1)
		m_effectObj->render(0);
	else
		m_ringObj->renderWithMatrices(m_anim->m_blendBuffer, 0);
	m_glowObj->render(0);
}

/* 0x81029dbc */
int CBackTouchTarget::isHit(float x, float y) const
{
	return (x == m_posX && y > m_posY) ? 1 : 0;
}

/* 0x81029de2 */
int CBackTouchTarget::markMiss()
{
	unsigned int idx = 0;
	for (; idx < m_anim->m_nameCount; idx++) {
		if (strcmp(m_anim->m_names[idx], "bind") == 0)
			break;
	}
	if (idx >= m_anim->m_nameCount) {
		wpHeapLog("0", "d:/sce_prj/psp2/wp/prog/app/firsttouch/src/btouch_ring.cpp",
			  375, "can't find motion. bind\n");
	} else {
		wpCharaAnimPlayerInit(&m_anim->m_players[1], m_anim->m_motionData,
				      m_anim->m_dataPtrs[idx], 0);
		m_anim->m_time = 0.0f;
		m_anim->m_prevTime = 0.0f;
		m_anim->m_blendWeight = 1.0f;
		m_anim->m_blendFrame = 0;
	}
	m_state = 2;
	return 2;
}

/* 0x81029e76 */
void CBackTouchTarget::start()
{
	m_effectObj->setPendingModeReset();
	wpCharaMotPlayByName(&m_effectObj->m_motion, "appear", 1, -1);
	m_effectObj->getTransparency()->m_enabled = 1;
	m_effectObj->getTransparency()->reset();
	m_state = 1;
	g_charaSndSysStorage.playByName("1ST_SLIDE_RING_APPEAR", 1);
}

/* 0x81029f18 */
void CBackTouchTarget::markHit()
{
	unsigned int idx = 0;
	for (; idx < m_anim->m_nameCount; idx++) {
		if (strcmp(m_anim->m_names[idx], "bind") == 0)
			break;
	}
	if (idx >= m_anim->m_nameCount) {
		wpHeapLog("0", "d:/sce_prj/psp2/wp/prog/app/firsttouch/src/btouch_ring.cpp",
			  397, "can't find motion. erase\n");
	} else {
		wpCharaAnimPlayerInit(&m_anim->m_players[2], m_anim->m_motionData,
				      m_anim->m_dataPtrs[idx], 0);
		m_anim->m_time = 0.0f;
		m_anim->m_prevTime = 0.0f;
		m_anim->m_blendWeight = 1.0f;
		m_anim->m_blendFrame = 0;
	}
	m_state = 5;
	g_charaSndSysStorage.playByName("1ST_SLIDE_OK", 1);
}

/* 0x81029fc2 */
int CBackTouchTarget::isDone() const
{
	return (m_state == 1) ? 1 : 0;
}

/* 0x81029fce */
int CBackTouchTarget::isCleared() const
{
	return (m_state >= 5) ? 1 : 0;
}
