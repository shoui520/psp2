#include "btouch_phase.h"

#include <kernel.h>
#include <motion.h>
#include <power.h>
#include <stdio.h>

#include "firsttouch_seq.h"
#include "menu.h"
#include "sh_heap.h"
#include "snd_sys.h"
#include "touch_sys.h"

extern SndSys g_charaSndSysStorage;
extern TouchSys g_charaTouchSys;
extern unsigned char g_charaBgmState[];
extern unsigned char g_hintAppState[];
extern unsigned char g_charaBackTouchReady;
extern unsigned char g_charaBackTouchFlag;

extern int wpCharaMotionPlayByName(void *motCtrl, const char *name, int loop, int flag);
extern void wpCharaSubObjectReset(void *motCtrl);
extern void wpCharaSetBasePathStorages(const char *soundPath, const char *basePath);
extern void *wpCharaLoadFileData(const char *filename, int heapIdx);
extern void wpCharaFatalAssert(const char *expr, const char *file, int line, const char *msg);
extern int wpCharaTopMenuBgmSetVolume(void *state, float volume);
extern void wpMenuDigitBankReset(WpMenuDigitBank *bank);
extern void wpBackTouchSetupMotion(float step);
extern void wpBackTouchInitCamera();
extern void wpBackTouchStopCamera();
extern void wpBackTouchBindSingleAnim(uint32_t src, uint32_t *outHandle, int flag);
extern void wpBackTouchBindIndexedAnim(uint32_t src, uint32_t *outHandle, int idx, int flag);
extern void wpBackTouchClearState();

float g_backTouchDropStep = 0.7f;
int g_backTouchWaitFrames = 20;
float g_backTouchStrengthScale = 0.13f;
int g_backTouchMaxStrength = 105;
int g_backTouchMinStrength = 0;

/* 0x810273b2 */
int CBackTouchBall::stepDrop()
{
	int finished = 0;
	if (m_state == 1) {
		m_velY -= g_backTouchDropStep;
		m_offsetY += m_velY;
		if (m_velY <= 0.0f) {
			wpCharaMotionPlayByName(&m_obj->m_layers, "down", 1, -1);
			m_state = 2;
		}
	} else if (m_state == 2) {
		m_velY += g_backTouchDropStep;
		m_offsetY -= m_velY;
		if (m_offsetY > 0.0f && m_offsetY < 20.0f && m_landedSePlayed == 0) {
			void *fxMot = &m_effectObj->m_layers;
			if (m_velY > 10.0f)
				wpCharaMotionPlayByName(fxMot, "down_high", 1, -1);
			else if (m_velY > 5.0f)
				wpCharaMotionPlayByName(fxMot, "down_mid", 1, -1);
			else
				wpCharaMotionPlayByName(fxMot, "down_low", 1, -1);

			switch (m_strength / 60) {
			case 0:
				g_charaSndSysStorage.playByName("1ST_SLIDE_DROPDOWN5", 1);
				break;
			case 1:
				g_charaSndSysStorage.playByName("1ST_SLIDE_DROPDOWN4", 1);
				break;
			case 2:
				g_charaSndSysStorage.playByName("1ST_SLIDE_DROPDOWN3", 1);
				break;
			case 3:
				g_charaSndSysStorage.playByName("1ST_SLIDE_DROPDOWN2", 1);
				break;
			case 4:
				g_charaSndSysStorage.playByName("1ST_SLIDE_DROPDOWN1", 1);
				break;
			default:
				break;
			}
			m_landedSePlayed = 1;
		}
	}

	if (m_offsetY < 0.0f) {
		m_strength = 0;
		m_offsetY = 0.0f;
		m_velY = 0.0f;
		finished = 1;
	}
	return finished;
}

/* 0x81027590 */
void CBackTouchBall::update(float dt)
{
	if (m_active == 0)
		return;

	switch (m_state) {
	case 0:
		break;
	case 1:
	case 2:
	case 3:
		if (stepDrop() != 0)
			m_state = 4;
		break;
	case 4:
		m_state = 0;
		break;
	case 5:
		m_waitTimer++;
		if (m_waitTimer > g_backTouchWaitFrames)
			m_state = 6;
		break;
	case 6:
		m_waitTimer = 0;
		m_posX = m_startX;
		wpCharaMotionPlayByName(&m_obj->m_layers, "down", 1, -1);
		m_state = 2;
		break;
	default:
		break;
	}

	m_posY = m_baseY + m_offsetY;
	m_obj->m_position.x = m_posX;
	m_obj->m_position.y = m_posY;
	m_obj->m_position.z = m_posZ;
	m_obj->m_position.w = m_rotY;
	m_obj->update(0.0f);
	m_effectObj->update(dt);
}

/* 0x810276aa */
void CBackTouchBall::triggerRise(int strength)
{
	int clamped = strength * 2 + 62;
	if (clamped >= 256)
		clamped = 255;
	if (m_state != 0 || g_backTouchMinStrength > clamped)
		return;
	if (g_backTouchMaxStrength < clamped)
		clamped = g_backTouchMaxStrength;

	m_strength = clamped;
	m_state = 1;
	m_landedSePlayed = 0;
	m_velY = static_cast<float>(clamped) * g_backTouchStrengthScale;
	wpCharaMotionPlayByName(&m_obj->m_layers, "up", 1, -1);

	void *fxMot = &m_effectObj->m_layers;
	wpCharaSubObjectReset(fxMot);
	float span = static_cast<float>(g_backTouchMaxStrength - g_backTouchMinStrength);
	int rel = clamped - g_backTouchMinStrength;
	if (rel > static_cast<int>(span * 0.7f))
		wpCharaMotionPlayByName(fxMot, "up_high", 1, -1);
	else if (rel > static_cast<int>(span * 0.4f))
		wpCharaMotionPlayByName(fxMot, "up_mid", 1, -1);
	else
		wpCharaMotionPlayByName(fxMot, "up_low", 1, -1);

	switch (clamped / 60) {
	case 0:
		g_charaSndSysStorage.playByName("1ST_SLIDE_DROP5", 1);
		break;
	case 1:
		g_charaSndSysStorage.playByName("1ST_SLIDE_DROP4", 1);
		break;
	case 2:
		g_charaSndSysStorage.playByName("1ST_SLIDE_DROP3", 1);
		break;
	case 3:
		g_charaSndSysStorage.playByName("1ST_SLIDE_DROP2", 1);
		break;
	case 4:
		g_charaSndSysStorage.playByName("1ST_SLIDE_DROP1", 1);
		break;
	default:
		break;
	}
}

/* 0x81027868 */
int CFirstTouchBackState::loadPatternData()
{
	wpCharaSetBasePathStorages("graphics/firsttouch/", "");
	CBackTouchPatternFile *file =
		static_cast<CBackTouchPatternFile *>(
			wpCharaLoadFileData("first_touch_backtouch.dat", 2));
	m_patternFile = file;
	int count = file->m_count;
	for (int i = 0; i < count; i++)
		m_patterns.push_back(&file->m_records[i]);
	return 1;
}

/* 0x81027bcc */
int CFirstTouchBackState::onEnter()
{
	g_charaBackTouchFlag = 1;
	int err = scePowerSetConfigurationMode(0x10880);
	if (err != 0)
		wpCharaFatalAssert("err == 0",
				   "d:/sce_prj/psp2/wp/prog/app/firsttouch/src/btouch_phase.cpp",
				   69, "power is failed\n");

	wpBackTouchSetupMotion(1.0f / 60.0f);
	wpBackTouchInitCamera();

	for (int i = 0; i < 2; i++) {
		CBackTouchSlot &slot = m_slots[i];
		float side = (i == 0) ? -1.0f : 1.0f;
		float posX = side * 40.0f;
		slot.m_ball.m_obj = &m_seq->m_objsJ[i];
		slot.m_ball.m_effectObj = &m_seq->m_objsI[i];
		slot.m_ball.m_posX = posX;
		slot.m_ball.m_posY = 0.0f;
		slot.m_ball.m_posZ = 0.0f;
		slot.m_ball.m_startX = posX;
		slot.m_ball.m_baseY = -20.0f;
		slot.m_ball.m_offsetY = 0.0f;
		slot.m_ball.m_velY = 0.0f;
		slot.m_ball.m_waitTimer = 0;
		slot.m_ball.m_strength = 0;
		slot.m_ball.m_reserved = static_cast<uint32_t>(i);
		slot.m_ball.m_state = 0;
		slot.m_ball.m_active = 1;
		slot.m_ball.m_landedSePlayed = 1;
		slot.m_animHandle[2] = 0;
		uint32_t animSrc = *reinterpret_cast<uint32_t *>(
			reinterpret_cast<uint8_t *>(slot.m_ball.m_effectObj) + 0x18C);
		if (i >= 0)
			wpBackTouchBindIndexedAnim(animSrc, slot.m_animHandle, i, 0);
		else
			wpBackTouchBindSingleAnim(animSrc, slot.m_animHandle, 0);
		slot.m_ball.m_active = 1;
	}

	loadPatternData();
	reinterpret_cast<WpAppMenu *>(g_hintAppState)->startApp("back_app");
	m_menuInputEnabled = 0;
	m_timer.create("backtouch_timer");

	WpMenuDigitBank *bank = *reinterpret_cast<WpMenuDigitBank **>(
		reinterpret_cast<uint8_t *>(m_seq) + 0x729D4);
	wpMenuDigitBankReset(bank);
	*reinterpret_cast<uint64_t *>(reinterpret_cast<uint8_t *>(bank) + 0xD0) =
		0x0000000165A0BBFFULL;
	wpCharaTopMenuBgmSetVolume(g_charaBgmState, 1.0f);

	m_round = 0;
	m_missTargets[0] = -1;
	m_missTargets[1] = -1;
	m_leftDownForce = 0;
	m_leftUpForce = 0;
	m_rightDownForce = 0;
	m_rightUpForce = 0;
	m_phase = (g_charaBackTouchReady != 0) ? 1 : 0;
	return m_phase;
}

/* 0x81027df6 */
int CFirstTouchBackState::pollBackTouch()
{
	TouchPanel *panel = g_charaTouchSys.getPanel(1);
	TouchSlot *slots = NULL;
	unsigned int count = 0;
	if (panel->getCurrentTouches(&slots, &count) != 0) {
		for (int i = 0; i < 6; i++) {
			const TouchSlot &slot = slots[i];
			if (slot.m_id == -1)
				continue;
			uint16_t touchX = static_cast<uint16_t>(slot.m_x);
			uint16_t touchY = static_cast<uint16_t>(slot.m_y);
			uint8_t force = slot.m_force;
			if (touchX != 0 && touchX <= 0x3C0u && touchY != 0 && touchY <= 0x440u) {
				if (slot.m_frame_count == 0) {
					m_leftDownForce = force;
				} else if (slot.m_frame_count == 1) {
					m_leftUpForce = force;
					int peak = (m_leftDownForce >= force) ? m_leftDownForce : force;
					m_slots[0].m_ball.triggerRise(peak);
					m_leftUpForce = 0;
					m_leftDownForce = 0;
				}
			} else if (touchX > 0x3C0u && touchX <= 0x780u &&
				   touchY != 0 && touchY <= 0x440u) {
				if (slot.m_frame_count == 0) {
					m_rightDownForce = force;
				} else if (slot.m_frame_count == 1) {
					m_rightUpForce = force;
					int peak = (m_rightDownForce >= force) ? m_rightDownForce : force;
					m_slots[1].m_ball.triggerRise(peak);
					m_rightUpForce = 0;
					m_rightDownForce = 0;
				}
			}
		}
		return 1;
	}
	if (m_leftDownForce > 0 && m_leftUpForce == 0) {
		m_slots[0].m_ball.triggerRise(m_leftDownForce);
		m_leftUpForce = 0;
		m_leftDownForce = 0;
	}
	if (m_rightDownForce > 0 && m_rightUpForce == 0) {
		m_slots[1].m_ball.triggerRise(m_rightDownForce);
		m_rightUpForce = 0;
		m_rightDownForce = 0;
	}
	return 0;
}

/* 0x81027d8e */
void CFirstTouchBackState::onPause()
{
	sceMotionStopSampling();
	m_timer.stop();
	m_timer.destroy();
	int err = scePowerSetConfigurationMode(0x80);
	if (err != 0)
		wpCharaFatalAssert("err == 0",
				   "d:/sce_prj/psp2/wp/prog/app/firsttouch/src/btouch_phase.cpp",
				   129, "power is failed\n");
	wpBackTouchClearState();
	wpBackTouchStopCamera();
	if (m_patternFile != NULL) {
		void *ptr = m_patternFile;
		ShHeap::getMyHeap(ptr)->free(ptr);
		m_patternFile = NULL;
	}
}
