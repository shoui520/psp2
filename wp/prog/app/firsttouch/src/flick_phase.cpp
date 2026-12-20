#include "flick_phase.h"

#include <math.h>
#include <motion.h>
#include <stdlib.h>
#include <time.h>

#include "firsttouch_hand.h"
#include "firsttouch_seq.h"
#include "menu.h"
#include "render_queue.h"
#include "sh_heap.h"
#include "snd_sys.h"
#include "touch_sys.h"
#include "wp_fade.h"

extern SndSys g_charaSndSysStorage;
extern TouchSys g_charaTouchSys;
extern unsigned char g_charaDisplayStorage[];
extern CharaManagerStorage g_charaHeapManager;
extern unsigned char g_charaBgmState[];
extern unsigned char g_hintAppState[];
extern unsigned char g_firstTouchFlickIntroDone;
extern unsigned char g_charaTrophyStorage[];

extern int wpCharaMotIsActive(void *motCtrl);
extern void wpCharaMotApplyFrame(void *motCtrl, unsigned int frame);
extern int wpCharaMotSetByName(void *motCtrl, const char *name, int flag);
extern int wpCharaTopMenuBgmSetVolume(void *state, float volume);
extern int wpCharaPlayNarration(int id, unsigned char flag);
extern int wpCharaPlayNarrationForce(int id);
extern void wpMenuDigitBankReset(WpMenuDigitBank *bank);
extern void wpMenuSetResultTime(WpAppMenu *menu, int appId, uint64_t time);
extern void *wpTrophyDialogStateInit(void *storage);
extern "C" void wpCharaTrophyRequest(void *state, int trophyId);
extern void wpCharaManagerBeginScene(unsigned char *manager, GxmCmdBuffer *cmd, WpCamera *camera);
extern void wpCharaManagerFlushQueue(unsigned char *manager, GxmCmdBuffer *cmd, unsigned char flag);
extern void wpFlickSetStickerObj(int slot, CharaObject *obj);
extern void wpFlickRenderStage(GxmCmdBuffer *cmd, WpCamera *camera);
class RenderSystem;
struct WpQuadDrawState;
extern WpQuadDrawState *wpCharaCreateQuadDrawState(RenderSystem *renderSys, void *target, int kind);
extern "C" void _ZN15WpQuadDrawStateD1Ev(void *quad);

int g_flickNextDelay = 12;
int g_flickClearDelay = 30;
float g_flickDragScale = 0.08f;
int g_flickDragMinDelta = 1;
int g_flickReleaseMinDelta = 1;
float g_flickVelocityScale = 0.052f;
float g_flickMaxVelocity = 9.0f;
float g_flickMinCoastSpeed = 1.0f;
float g_flickFriction = 0.1f;
float g_flickSlideSpeed = 5.0f;
float g_flickSnapSpeed = 6.0f;
float g_flickFrontZ = 75.0f;
float g_flickBackZ = 94.0f;

struct CFlickQuadHdr {
	uint8_t m_opaque[0x58];
	uint8_t m_finished;
};

/* 0x8102e7f4 */
int CFlickSticker::update()
{
	if (m_active == 0)
		return 0;

	float totalAngle = fabsf(m_baseAngle + m_carouselAngle);
	int isFront = (totalAngle < 10.0f || totalAngle > 350.0f) ? 1 : 0;

	switch (m_state) {
	case 0:
	case 1:
	case 4:
	case 5:
		if (isFront != 0) {
			if (m_posZ <= g_flickFrontZ) {
				m_state = 2;
				g_charaSndSysStorage.playByName("1ST_FILM_IDO", 1);
			}
		} else if (m_posZ >= g_flickBackZ) {
			m_state = 3;
		}
		break;
	case 2:
		m_posZ += g_flickSlideSpeed;
		if (m_posZ > g_flickBackZ) {
			m_posZ = g_flickBackZ;
			m_state = 1;
		}
		if (isFront == 0)
			m_state = 3;
		break;
	case 3:
		m_posZ -= g_flickSlideSpeed;
		if (m_posZ < g_flickFrontZ) {
			m_posZ = g_flickFrontZ;
			m_state = 1;
		}
		if (isFront != 0)
			m_state = 2;
		break;
	case 6:
		if (wpCharaMotIsActive(m_mot) == 0) {
			m_state = 9;
			g_charaSndSysStorage.playByName("1ST_FLICK_SUCCESS", 1);
			m_active = 0;
		}
		break;
	case 7:
		if (wpCharaMotIsActive(m_mot) == 0) {
			wpCharaMotApplyFrame(m_mot, 73u);
			m_state = 1;
		}
		break;
	case 8:
		if (wpCharaMotIsActive(m_mot) == 0) {
			wpCharaMotPlayForwardFrames(m_mot, 73u);
			m_state = 7;
		}
		break;
	default:
		break;
	}

	WpMat4 mat;
	wpMat4Identity(&mat);
	mat = *wpMat4IdentityColumns(&mat);
	wpMat4RotateY(&mat, (m_baseAngle + m_carouselAngle) * 3.1415927f / 180.0f);
	wpMat4Translate(&mat, 0.0f, 0.0f, m_posZ);
	WpMat4 copy;
	wpMat4Copy(&copy, &mat);
	m_obj->m_useLocalMatrix = 1;
	for (int i = 0; i < 16; i++)
		m_obj->m_localMatrix[i] = copy.m[i];
	m_obj->update(0.0f);
	m_animFrame = static_cast<int>(m_mot->m_time / m_mot->m_fallbackDt);
	return 0;
}

/* 0x8102eac0 */
int CFlickSticker::handleTouch()
{
	TouchPanel *panel = g_charaTouchSys.getPanel(0);
	if (m_state == 6 || m_state == 9)
		return 0;

	TouchSlot *slots = NULL;
	unsigned int count = 0;
	if (panel->getCurrentTouches(&slots, &count) != 0) {
		if (m_touchId == -1) {
			int idx = 0;
			while (slots[idx].m_id == -1)
				idx++;
			TouchSlot slot = slots[idx];
			if (slot.m_x > 700 && slot.m_x < 1220 &&
			    slot.m_y > 340 && slot.m_y < 700) {
				wpCharaMotApplyFrame(m_mot, (slot.m_y - 440) / 12 + 63);
				m_touchId = slot.m_id;
				g_charaSndSysStorage.playByName("1ST_FLICK_MEKURU1", 1);
			}
		}
		bool shouldRelease = false;
		if (m_touchId != -1) {
			TouchSlot slot;
			panel->getTouchById(&slot, m_touchId);
			int touchY = slot.m_y;
			if (slot.m_x > 680 && slot.m_x < 1240 &&
			    touchY > 320 && touchY < 790) {
				m_lastTouchY = touchY;
				m_targetFrame = (touchY - 440) / 12 + 63;
				m_state = 5;
			} else {
				m_lastTouchY = touchY;
				shouldRelease = true;
			}
		}
		if (!shouldRelease) {
			if (m_touchId != -1 && m_targetFrame > 0) {
				int curFrame = static_cast<int>(m_mot->m_time / m_mot->m_fallbackDt);
				m_mot->m_rate = 0.4f;
				if (m_targetFrame > curFrame)
					wpCharaMotPlayForwardFrames(m_mot, m_targetFrame);
				else if (m_targetFrame < curFrame)
					wpCharaMotPlayReverseFrames(m_mot, m_targetFrame);
			}
			return (m_touchId != -1) ? 1 : 0;
		}
	} else if (m_touchId == -1) {
		return 0;
	}

	{
		int releaseY = m_lastTouchY;
		m_mot->m_rate = 1.0f;
		if (releaseY >= 790) {
			m_mot->m_rate = 1.7f;
			wpCharaMotResume(m_mot);
			m_state = 6;
			g_charaSndSysStorage.playByName("1ST_FLICK_FALL", 1);
		} else if (releaseY >= 700) {
			wpCharaMotPlayReverse(m_mot);
			m_state = 7;
		} else if (releaseY >= 640) {
			wpCharaMotPlayReverseFrames(m_mot, 70u);
			m_state = 8;
		} else {
			if (static_cast<int>(m_mot->m_time / m_mot->m_fallbackDt) >= 73)
				wpCharaMotPlayReverseFrames(m_mot, 73u);
			else
				wpCharaMotPlayForwardFrames(m_mot, 73u);
			m_state = 7;
		}
		m_touchId = -1;
		m_lastTouchY = -1;
		return 0;
	}
}

/* 0x8102ed06 */
void CFirstTouchFlickState::initStickers()
{
	int order[10];
	order[0] = 0;
	for (int i = 1; i < 10; i++)
		order[i] = -1;

	srand(static_cast<unsigned int>(time(NULL)));
	for (int slot = 1; slot < 10; slot++) {
		int candidate = 0;
		int tries = 0;
		int ok = 0;
		do {
			candidate = rand() % 10;
			ok = 1;
			for (int j = 0; j < slot; j++) {
				if (order[j] == candidate)
					ok = 0;
			}
			if (tries < 500 && slot < 9) {
				int prev = order[slot - 1];
				if (candidate < prev + 2 && candidate > prev - 2)
					ok = 0;
			}
			if (slot == 1 && candidate == 9)
				ok = 0;
			tries++;
		} while (ok == 0);
		order[slot] = candidate;
	}

	uint8_t *seqBase = reinterpret_cast<uint8_t *>(m_seq);
	float angle = 0.0f;
	for (int i = 0; i < 10; i++) {
		int id = order[i];
		uint8_t *objBase = seqBase + 28880 * (i % 5) + 2888 * id;
		CharaObject *obj = reinterpret_cast<CharaObject *>(objBase + 251264);
		CharaMotionController *mot = &obj->m_motion;
		CFlickSticker &st = m_stickers[i];
		st.m_obj = obj;
		st.m_mot = mot;
		wpCharaMotSetByName(mot, "peel", 1);
		wpCharaMotApplyFrame(mot, 63u);
		st.m_state = 1;
		st.m_baseAngle = angle;
		st.m_carouselAngle = 0.0f;
		st.m_active = 1;
		st.m_posZ = g_flickFrontZ;
		st.m_animFrame = 0;
		st.m_targetFrame = 0;
		st.m_stickerId = id;
		st.m_touchId = -1;
		st.m_lastTouchY = -1;
		angle -= 36.0f;
		wpFlickSetStickerObj(i, obj);
	}

	m_activeSticker = &m_stickers[0];
	CFlickSticker *target = NULL;
	for (int i = 0; i < 10; i++) {
		if (m_stickers[i].m_stickerId == m_targetId) {
			target = &m_stickers[i];
			break;
		}
	}
	wpCharaMotPlayForwardFrames(target->m_mot, 73u);
	target->m_state = 4;
	g_charaSndSysStorage.playByName("1ST_FLICK_MEKURU2", 1);
}

/* 0x8102eef8 */
void CFirstTouchFlickState::onEnter()
{
	CFlickCarousel *carousel = static_cast<CFlickCarousel *>(
		g_wpHeaps[4].mHeap.allocate(sizeof(CFlickCarousel), false));
	if (carousel != NULL) {
		uint8_t *seqBase = reinterpret_cast<uint8_t *>(m_seq);
		carousel->m_obj = reinterpret_cast<CharaObject *>(seqBase + 248376);
		carousel->m_mode = 0;
		for (int i = 0; i < 5; i++)
			carousel->m_touchHist[i] = -1;
		carousel->m_angle = 0.0f;
		carousel->m_velocity = 0.0f;
		carousel->m_snapStep = 0.0f;
	}
	m_carousel = carousel;
	initStickers();
	m_timer.create("flick_timer");
	WpMenuDigitBank *bank = *reinterpret_cast<WpMenuDigitBank **>(
		reinterpret_cast<uint8_t *>(m_seq) + 0x729D4);
	wpMenuDigitBankReset(bank);
	*reinterpret_cast<uint64_t *>(reinterpret_cast<uint8_t *>(bank) + 0xD0) =
		0x0000000165A0BBFFULL;
	sceMotionStartSampling();
	sceMotionSetDeadband(1);
	sceMotionSetTiltCorrection(1);
	reinterpret_cast<WpAppMenu *>(g_hintAppState)->startApp("flick_app");
	wpCharaTopMenuBgmSetVolume(g_charaBgmState, 1.0f);
	m_phase = (g_firstTouchFlickIntroDone != 0) ? 1 : 0;
	m_targetId = 0;
	m_touchId = 0;
	m_menuInputEnabled = 0;
	m_camEye[0] = 0.0f;
	m_camEye[1] = 120.0f;
	m_camEye[2] = 340.0f;
	m_camTarget[0] = 0.0f;
	m_camTarget[1] = 14.0f;
	m_camTarget[2] = 0.0f;
}

/* 0x8102f002 */
void CFirstTouchFlickState::onPause()
{
	if (m_carousel != NULL) {
		delete m_carousel;
		m_carousel = NULL;
	}
	sceMotionStopSampling();
	m_timer.stop();
	m_timer.destroy();
}

/* 0x8102f028 */
void CFlickCarousel::updateInertia()
{
	if (m_mode == 1) {
		int clamped = 0;
		if (m_velocity >= g_flickMinCoastSpeed) {
			m_velocity -= g_flickFriction;
			if (m_velocity <= g_flickMinCoastSpeed) {
				m_velocity = g_flickMinCoastSpeed;
				clamped = 1;
			}
		} else if (m_velocity <= -g_flickMinCoastSpeed) {
			m_velocity += g_flickFriction;
			if (m_velocity >= -g_flickMinCoastSpeed) {
				m_velocity = -g_flickMinCoastSpeed;
				clamped = 1;
			}
		}
		m_angle += m_velocity;
		if (m_angle < 0.0f)
			m_angle += 360.0f;
		else if (m_angle >= 360.0f)
			m_angle -= 360.0f;
		if (clamped != 0) {
			int deg = static_cast<int>(fabsf(m_angle));
			if (deg % 36 == 0) {
				m_velocity = 0.0f;
				m_mode = 0;
				m_angle = static_cast<float>(static_cast<int>(m_angle));
			}
		}
	} else if (m_mode == 2) {
		m_angle += m_snapStep;
		int reached = (m_snapStep > 0.0f) ? (m_angle >= m_snapTarget)
						  : (m_angle <= m_snapTarget);
		if (m_angle < 0.0f)
			m_angle += 360.0f;
		else if (m_angle >= 360.0f)
			m_angle -= 360.0f;
		if (reached) {
			m_snapStep = 0.0f;
			m_mode = 0;
			m_angle = static_cast<float>(static_cast<int>(m_snapTarget));
		}
	}
}

/* 0x8102f204 */
int CFlickCarousel::handleTouch()
{
	TouchPanel *panel = g_charaTouchSys.getPanel(0);
	if (panel->isTouchInRect(0, 500, 1920, 1000) == 0) {
		if (m_touchHist[0] != -1) {
			if (m_touchHist[1] != -1 &&
			    abs(m_touchHist[1] - m_touchHist[0]) > g_flickReleaseMinDelta) {
				m_velocity = -static_cast<float>(m_touchHist[1] - m_touchHist[0]) *
					     g_flickVelocityScale;
				if (m_velocity <= 1.0f && m_velocity >= -1.0f) {
					m_velocity = 0.0f;
				} else if (fabsf(m_velocity) > 3.2f) {
					g_charaSndSysStorage.playByName("1ST_FLICK_DAIZA_2", 1);
				}
				if (m_velocity > g_flickMaxVelocity)
					m_velocity = g_flickMaxVelocity;
				if (m_velocity < -g_flickMaxVelocity)
					m_velocity = -g_flickMaxVelocity;
			}
			if (m_velocity == 0.0f) {
				int deg = static_cast<int>(m_angle);
				int rem = deg % 36;
				if (rem != 0) {
					m_mode = 2;
					int base = 36 * (deg / 36);
					if (rem < 18) {
						m_snapStep = -g_flickSnapSpeed;
						m_snapTarget = static_cast<float>(base);
					} else {
						m_snapStep = g_flickSnapSpeed;
						m_snapTarget = static_cast<float>(base + 36);
					}
				} else {
					m_angle = static_cast<float>(deg);
				}
			} else {
				m_mode = 1;
			}
		}
		for (int i = 0; i < 5; i++)
			m_touchHist[i] = -1;
		return 0;
	}

	TouchSlot *slots = NULL;
	unsigned int count = 0;
	if (panel->getCurrentTouches(&slots, &count) == 0)
		return 0;
	if (static_cast<int>(count) > 1) {
		for (int i = 0; i < 5; i++)
			m_touchHist[i] = -1;
		return 0;
	}

	int curX = slots[0].m_x;
	if (m_touchHist[0] == -1) {
		m_touchHist[0] = curX;
		m_velocity = 0.0f;
		g_charaSndSysStorage.playByName("1ST_FLICK_DAIZA_TURN", 1);
	} else {
		int delta = curX - m_touchHist[0];
		if (abs(delta) > g_flickDragMinDelta) {
			m_angle += static_cast<float>(delta) * g_flickDragScale;
			if (m_angle < 0.0f)
				m_angle += 360.0f;
			else if (m_angle >= 360.0f)
				m_angle -= 360.0f;
			m_touchHist[4] = m_touchHist[3];
			m_touchHist[3] = m_touchHist[2];
			m_touchHist[2] = m_touchHist[1];
			m_touchHist[1] = m_touchHist[0];
			m_touchHist[0] = curX;
		}
	}
	return 1;
}

/* 0x8102f4ac */
int CFirstTouchFlickState::pollStartTouch()
{
	TouchPanel *panel = g_charaTouchSys.getPanel(0);
	int started = 0;
	TouchSlot *slots = NULL;
	unsigned int count = 0;
	if (panel->getCurrentTouches(&slots, &count) != 0) {
		if (m_touchId == -1) {
			int idx = 0;
			while (slots[idx].m_id == -1)
				idx++;
			int touchId = slots[idx].m_id;
			int touchX = slots[idx].m_x;
			int touchY = slots[idx].m_y;
			if (m_activeSticker->m_stickerId == m_targetId &&
			    touchX > 700 && touchX < 1220 &&
			    touchY > 340 && touchY < 700) {
				m_touchId = touchId;
				m_phase = 3;
				started = 1;
			} else if (touchX > 0 && touchX < 1920 &&
				   touchY > 500 && touchY < 1090) {
				m_touchId = touchId;
				m_phase = 5;
				started = 1;
			}
		}
	} else {
		m_touchId = -1;
	}
	return started;
}

/* 0x8102f576 */
int CFirstTouchFlickState::updateIntro()
{
	int finished = 0;
	uint8_t *seqBase = reinterpret_cast<uint8_t *>(m_seq);
	CFirstTouchHand *hand = reinterpret_cast<CFirstTouchHand *>(seqBase + 470560);
	WpFadeState *fade = reinterpret_cast<WpFadeState *>(seqBase + 470536);

	switch (m_introPhase) {
	case 1: {
		int order[10] = { 0, 5, 2, 7, 4, 8, 3, 9, 1, 6 };
		float angle = 0.0f;
		m_introPhase = 2;
		for (int i = 0; i < 10; i++) {
			int id = order[i];
			uint8_t *objBase = seqBase + 28880 * (i % 5) + 2888 * id;
			CharaObject *obj = reinterpret_cast<CharaObject *>(objBase + 251264);
			CharaMotionController *mot = &obj->m_motion;
			CFlickSticker &st = m_stickers[i];
			st.m_obj = obj;
			st.m_mot = mot;
			wpCharaMotSetByName(mot, "peel", 1);
			wpCharaMotApplyFrame(mot, 63u);
			st.m_baseAngle = angle;
			st.m_carouselAngle = 0.0f;
			st.m_state = 1;
			st.m_active = 1;
			st.m_posZ = g_flickFrontZ;
			st.m_animFrame = 0;
			st.m_targetFrame = 0;
			st.m_stickerId = id;
			st.m_touchId = -1;
			st.m_lastTouchY = -1;
			angle -= 36.0f;
			wpFlickSetStickerObj(i, obj);
		}
		m_activeSticker = &m_stickers[0];
		wpCharaPlayNarration(15, 0);
		break;
	}
	case 2:
		wpCharaMotSetByName(m_activeSticker->m_mot, "peel", 1);
		wpCharaMotApplyFrame(m_activeSticker->m_mot, 73u);
		m_activeSticker->m_state = 4;
		hand->play("hand_flick");
		m_introPhase = 3;
		break;
	case 3: {
		float dt = m_seq->getFrameTime();
		int frame = hand->update(dt);
		if (frame == 144) {
			wpCharaMotResume(m_activeSticker->m_mot);
			hand->triggerFlick();
			g_charaSndSysStorage.playByName("1ST_FLICK_FALL", 1);
		}
		if (frame == 200) {
			CFlickSticker *target = NULL;
			for (int i = 0; i < 10; i++) {
				if (m_stickers[i].m_stickerId == 1) {
					target = &m_stickers[i];
					break;
				}
			}
			wpCharaMotPlayForwardFrames(target->m_mot, 73u);
			target->m_state = 4;
			g_charaSndSysStorage.playByName("1ST_FLICK_MEKURU2", 1);
		}
		if (frame >= 235 && frame <= 261) {
			if (frame == 235) {
				hand->triggerDrag();
				g_charaSndSysStorage.playByName("1ST_FLICK_DAIZA_2", 1);
			}
			float angle = 360.0f - static_cast<float>(frame - 235) * 2.6666667f;
			m_carousel->m_angle = angle;
			if (frame == 261) {
				int deg = static_cast<int>(angle);
				int rem = deg % 36;
				if (rem != 0) {
					m_carousel->m_mode = 2;
					int base = 36 * (deg / 36);
					if (rem < 18) {
						m_carousel->m_snapStep = -g_flickSnapSpeed;
						m_carousel->m_snapTarget = static_cast<float>(base);
					} else {
						m_carousel->m_snapStep = g_flickSnapSpeed;
						m_carousel->m_snapTarget = static_cast<float>(base + 36);
					}
				} else {
					m_carousel->m_angle = static_cast<float>(deg);
				}
			}
		}
		if (frame < 0) {
			fade->start(1, 0xFFFFFFu, 0.5f);
			m_introPhase = 4;
		}
		break;
	}
	case 4:
		if (fade->isFinished() != 0)
			m_introPhase = 5;
		break;
	case 5:
		finished = 1;
		m_introPhase = 1;
		for (int i = 1; i < 10; i++)
			m_stickers[i].m_active = 1;
		g_firstTouchFlickIntroDone = 1;
		break;
	default:
		break;
	}
	return finished;
}

/* 0x8102f8f8 */
int CFirstTouchFlickState::update()
{
	int nextState = -1;
	if (m_menuInputEnabled != 0 && m_menuButton != -1 && m_menuKind == 1) {
		if (m_menuAction == 3 && m_menuButton == 5)
			return 7;
		if (m_menuButton == 1 || m_menuButton == 7) {
			m_paused = 1;
			m_timer.stop();
			wpCharaTopMenuBgmSetVolume(g_charaBgmState, 0.25f);
		}
		if ((m_menuAction == 1 && m_menuButton == 8) || m_menuButton == 9 ||
		    (m_menuAction == 3 && m_menuButton == 6) ||
		    (m_menuAction == 3 && m_menuButton == 2)) {
			m_paused = 0;
			m_timer.start();
			wpCharaTopMenuBgmSetVolume(g_charaBgmState, 1.0f);
		}
	}

	if (m_menuButton != -1 && m_menuAction == 3 && m_menuButton == 2)
		m_phase = 8;

	if (m_paused != 0)
		return nextState;

	uint8_t *ownerBase = reinterpret_cast<uint8_t *>(m_owner);
	void **quadSlot = reinterpret_cast<void **>(ownerBase + 600);
	WpFadeState *fade = reinterpret_cast<WpFadeState *>(ownerBase + 470536);

	switch (m_phase) {
	case -1:
		pollStartTouch();
		break;
	case 0:
		if (updateIntro() != 0)
			m_phase = 1;
		break;
	case 1:
		m_targetId = 0;
		m_elapsedTime = 0;
		initStickers();
		m_carousel->m_mode = 0;
		if (*quadSlot != NULL) {
			_ZN15WpQuadDrawStateD1Ev(*quadSlot);
			operator delete(*quadSlot);
		}
		*quadSlot = wpCharaCreateQuadDrawState(
			reinterpret_cast<RenderSystem *>(ownerBase + 56), ownerBase + 4, 4);
		g_charaSndSysStorage.playByName("COM_START", 0);
		wpCharaPlayNarrationForce(23);
		m_menuInputEnabled = 0;
		m_phase = 2;
		if (fade->isIdle() == 0)
			fade->start(0, 0xFFFFFFu, 0.5f);
		break;
	case 2:
		if (reinterpret_cast<CFlickQuadHdr *>(*quadSlot)->m_finished != 0) {
			m_phase = -1;
			m_menuInputEnabled = 1;
			fade->reset();
			m_timer.reset();
			m_timer.start();
		}
		break;
	case 3:
		if (m_activeSticker->handleTouch() == 0) {
			m_phase = -1;
			int st = m_activeSticker->m_state;
			if (st == 6 || st == 9) {
				int nextId = m_targetId + 1;
				if (nextId >= 10) {
					m_delayCounter = g_flickClearDelay;
					m_phase = 9;
				} else {
					m_targetId = nextId;
					m_phase = 4;
					m_delayCounter = g_flickNextDelay;
				}
			}
		}
		break;
	case 4:
		m_delayCounter--;
		if (m_delayCounter <= 10) {
			int touching = m_carousel->handleTouch();
			if (m_delayCounter <= 0) {
				CFlickSticker *target = NULL;
				for (int i = 0; i < 10; i++) {
					if (m_stickers[i].m_stickerId == m_targetId) {
						target = &m_stickers[i];
						break;
					}
				}
				wpCharaMotPlayForwardFrames(target->m_mot, 73u);
				target->m_state = 4;
				g_charaSndSysStorage.playByName("1ST_FLICK_MEKURU2", 1);
				m_phase = (touching != 0) ? 5 : -1;
			}
		}
		break;
	case 5: {
		m_carousel->handleTouch();
		int deg = static_cast<int>(fabsf(m_carousel->m_angle));
		if (deg % 36 == 0 && m_carousel->m_velocity == 0.0f &&
		    m_carousel->m_touchHist[0] == -1) {
			m_phase = -1;
			int signedDeg = static_cast<int>(m_carousel->m_angle);
			int idx = 0;
			if (signedDeg > 0) {
				idx = abs(signedDeg / 36);
				if (idx >= 10)
					idx -= 10;
			} else if (signedDeg < 0) {
				idx = 10 - abs(signedDeg / 36);
			}
			m_activeSticker = &m_stickers[idx];
		}
		break;
	}
	case 6:
		if (reinterpret_cast<CFlickQuadHdr *>(*quadSlot)->m_finished != 0) {
			m_phase = 7;
			m_menuInputEnabled = 1;
			WpAppMenu *menu = reinterpret_cast<WpAppMenu *>(g_hintAppState);
			menu->startApp("flick_result");
			wpMenuSetResultTime(menu, 1, m_elapsedTime);
			wpCharaTopMenuBgmSetVolume(g_charaBgmState, 0.25f);
			uint64_t ms = m_elapsedTime / 1000ULL;
			*reinterpret_cast<uint64_t *>(ownerBase + 493712) = ms;
			if (ms <= 20000ULL)
				wpCharaTrophyRequest(wpTrophyDialogStateInit(g_charaTrophyStorage),
						     4);
		}
		break;
	case 7:
		if (m_menuInputEnabled != 0 && m_menuButton != -1 && m_menuKind == 1) {
			switch (m_menuButton) {
			case 2:
				m_phase = 8;
				break;
			case 3:
				nextState = 4;
				break;
			case 5:
				nextState = 7;
				break;
			default:
				break;
			}
		}
		break;
	case 8:
		m_camEye[0] = 0.0f;
		m_camEye[1] = 120.0f;
		m_camEye[2] = 340.0f;
		m_camTarget[0] = 0.0f;
		m_camTarget[1] = 14.0f;
		m_camTarget[2] = 0.0f;
		m_timer.reset();
		m_carousel->m_mode = 0;
		m_carousel->m_angle = 0.0f;
		for (int i = 0; i < 5; i++)
			m_carousel->m_touchHist[i] = -1;
		m_carousel->m_velocity = 0.0f;
		m_carousel->m_snapStep = 0.0f;
		m_carousel->m_snapTarget = 0.0f;
		wpCharaTopMenuBgmSetVolume(g_charaBgmState, 1.0f);
		m_phase = 1;
		break;
	case 9:
		m_delayCounter--;
		if (m_delayCounter < 0) {
			m_delayCounter = 0;
			g_charaSndSysStorage.playByName("1ST_FLICK_SUCCESS", 1);
			if (*quadSlot != NULL) {
				_ZN15WpQuadDrawStateD1Ev(*quadSlot);
				operator delete(*quadSlot);
			}
			*quadSlot = wpCharaCreateQuadDrawState(
				reinterpret_cast<RenderSystem *>(ownerBase + 56), ownerBase + 4, 5);
			g_charaSndSysStorage.playByName("COM_CLEAR", 0);
			wpCharaPlayNarrationForce(24);
			m_menuInputEnabled = 0;
			m_phase = 6;
		}
		break;
	default:
		break;
	}

	if (m_phase != 0 && m_phase != 7) {
		SceMotionState motionState;
		sceMotionGetState(&motionState);
		float vel = fabsf(motionState.angularVelocity.x) * 0.5f;
		if (motionState.angularVelocity.x > 0.0f) {
			if (m_camEye[1] < 142.0f) {
				m_camTarget[1] -= vel;
				m_camEye[1] += vel * 3.0f;
			}
		} else if (motionState.angularVelocity.x < 0.0f) {
			if (m_camEye[1] > 70.0f) {
				m_camTarget[1] += vel;
				m_camEye[1] -= vel * 3.0f;
			}
		}
	}

	if (m_phase == -1 || m_phase == 3 || m_phase == 5 || m_phase == 4 || m_phase == 9) {
		m_elapsedTime = m_timer.getTime();
		WpMenuDigitBank *bank = *reinterpret_cast<WpMenuDigitBank **>(
			reinterpret_cast<uint8_t *>(m_seq) + 0x729D4);
		if (*reinterpret_cast<uint8_t *>(reinterpret_cast<uint8_t *>(bank) + 0xD8) != 0)
			m_timer.stop();
	}

	m_carousel->updateInertia();
	CharaObject *carouselObj = m_carousel->m_obj;
	carouselObj->m_useQuaternion = 0;
	carouselObj->m_eulerX = 0.0f;
	carouselObj->m_eulerY = m_carousel->m_angle;
	carouselObj->m_eulerZ = 0.0f;
	carouselObj->update(0.0f);

	for (int i = 0; i < 10; i++) {
		if (m_stickers[i].m_state != 6 && m_stickers[i].m_state != 9)
			m_stickers[i].m_carouselAngle = m_carousel->m_angle;
		m_stickers[i].update();
	}
	reinterpret_cast<CharaObject *>(reinterpret_cast<uint8_t *>(m_seq) + 8)->update(0.0f);
	return nextState;
}

/* 0x8102ff54 */
void CFirstTouchFlickState::render()
{
	WpUniformParams params;
	GxmCmdBuffer *cmd = reinterpret_cast<GxmCmdBuffer *>(g_charaDisplayStorage + 0x2C);
	unsigned char *manager = reinterpret_cast<unsigned char *>(&g_charaHeapManager);

	cmd->m_first.push(20, 0);
	cmd->m_first.push(26, 0);
	cmd->m_first.push(16, 0x400000);
	m_camera->lookAt(m_camEye[0], m_camEye[1], m_camEye[2],
			 m_camTarget[0], m_camTarget[1], m_camTarget[2], 0.0f);
	wpCharaManagerBeginScene(manager, cmd, m_camera);
	m_camera->setFov(20.0f, 0.1f, 1000.0f);
	wpCharaManagerBeginScene(manager, cmd, m_camera);
	wpFlickRenderStage(cmd, m_camera);

	if (m_phase != 0)
		return;

	wpCharaManagerFlushQueue(manager, cmd, 0);
	wpCharaManagerSubmitData(manager);
	cmd->m_first.push(20, 0x100000);
	cmd->m_first.push(16, 0x1C00000);
	m_camera->lookAt(0.0f, 500.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	m_camera->setOrthographic(1.0f, 0.1f, 2048.0f);
	wpCharaManagerBeginScene(manager, cmd, m_camera);
	reinterpret_cast<CFirstTouchHand *>(
		reinterpret_cast<uint8_t *>(m_seq) + 470560)->render();
}

/* 0x8103027a */
void CFirstTouchFlickState::renderOverlay(GxmCmdBuffer *cmd)
{
	if (m_phase == 0)
		return;
	WpMenuDigitBank *bank = *reinterpret_cast<WpMenuDigitBank **>(
		reinterpret_cast<uint8_t *>(m_seq) + 0x729D4);
	bank->draw(cmd, 1, 2, 8.0f, 8.0f, 1.0f, m_elapsedTime, 0xFFE0E0E0);
}
