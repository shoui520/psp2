#include "tap_phase.h"

#include <math.h>
#include <motion.h>
#include <stdlib.h>
#include <string.h>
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
extern unsigned char g_charaBgmState[];
extern unsigned char g_hintAppState[];
extern unsigned char g_firstTouchTapIntroDone;
extern unsigned char g_charaTrophyStorage[];

extern int wpCharaMotIsPlaying(void *motCtrl);
extern int wpCharaMotPlayByName(void *motCtrl, const char *name, int loop, int startFrame);
extern void wpCharaSetBasePathStorages(const char *path, const char *alt);
extern void *wpCharaLoadResource(const char *path, int kind);
extern int wpCharaTopMenuBgmSetVolume(void *state, float volume);
extern int wpCharaPlayNarration(int id, unsigned char flag);
extern int wpCharaPlayNarrationForce(int id);
extern void wpMenuSetResultTime(WpAppMenu *menu, int appId, uint64_t time);
extern void *wpTrophyDialogStateInit(void *storage);
extern "C" void wpCharaTrophyRequest(void *state, int trophyId);
extern void wpCharaManagerBeginScene(unsigned char *manager, GxmCmdBuffer *cmd, WpCamera *camera);
extern void wpCharaManagerFlushQueue(unsigned char *manager, GxmCmdBuffer *cmd, unsigned char flag);
extern int wpCharaManagerSubmitData(unsigned char *manager);
class RenderSystem;
struct WpQuadDrawState;
extern WpQuadDrawState *wpCharaCreateQuadDrawState(RenderSystem *renderSys, void *target, int kind);
extern "C" void _ZN15WpQuadDrawStateD1Ev(void *quad);
extern void wpDigitCounterUpdate(void *counter);
extern void wpDigitCounterDraw(void *counter);

int g_tapRoundDelay = 10;
int g_tapClearDelay = 40;
float g_tapShakeThreshold = 1.4f;

static const float g_tapSlotPosTable[10][2] = {
	{ -222.0f, -158.0f },
	{    0.0f, -158.0f },
	{  222.0f, -158.0f },
	{ -333.0f,   -6.0f },
	{ -111.0f,   -6.0f },
	{  111.0f,   -6.0f },
	{  333.0f,   -6.0f },
	{ -222.0f,  166.0f },
	{    0.0f,  166.0f },
	{  222.0f,  166.0f },
};

struct CTapQuadHdr {
	uint8_t m_opaque[0x58];
	uint8_t m_finished;
};

static inline CharaObject *tapSeqObj(CFirstTouchSeq *seq, unsigned int offset)
{
	return reinterpret_cast<CharaObject *>(reinterpret_cast<uint8_t *>(seq) + offset);
}

/* 0x810329b0 */
void CTapIconVisual::init(int mode, CharaObject *iconBase, CharaObject *iconRing,
			  CharaObject *iconMark, CharaObject *effStart)
{
	if (iconBase->m_heapPtr == NULL)
		return;

	m_mode = mode;
	m_obj[0] = iconBase;
	m_obj[1] = iconRing;
	m_obj[2] = iconMark;

	m_obj[0]->setPendingModeReset();
	m_obj[1]->setPendingModeReset();
	m_obj[2]->setPendingModeReset();

	m_obj[0]->ensureAlphaParam();
	m_obj[0]->getTransparency()->reset();

	m_effActive = 0;
	m_effFrame = 0;

	if (effStart != NULL) {
		uint8_t *base = reinterpret_cast<uint8_t *>(effStart);
		m_eff[0] = effStart;
		m_eff[1] = reinterpret_cast<CharaObject *>(base + 2888);
		m_eff[2] = reinterpret_cast<CharaObject *>(base + 5776);
		m_eff[3] = reinterpret_cast<CharaObject *>(base + 8664);

		for (int i = 0; i < 4; i++)
			m_eff[i]->setPendingModeTwo();

		for (int i = 1; i < 4; i++) {
			m_eff[i]->ensureAlphaParam();
			m_eff[i]->getTransparency()->reset();
		}
	}
}

/* 0x81032b2e */
void CTapIconVisual::updateEffects()
{
	if (m_obj[0] == NULL || m_effActive == 0)
		return;

	if (m_eff[0] != NULL) {
		m_eff[0]->update(0.0f);
		if (wpCharaMotIsPlaying(&m_eff[0]->m_motion) == 0)
			m_eff[0]->setPendingModeTwo();
	}
	if (m_eff[1] != NULL) {
		m_eff[1]->update(0.0f);
		if (wpCharaMotIsPlaying(&m_eff[1]->m_motion) == 0)
			m_eff[1]->setPendingModeTwo();
	}
	if (m_eff[2] != NULL) {
		m_eff[2]->update(0.0f);
		if (wpCharaMotIsPlaying(&m_eff[2]->m_motion) == 0)
			m_eff[2]->setPendingModeTwo();
	}
	if (m_eff[3] != NULL) {
		m_eff[3]->update(0.0f);
		if (wpCharaMotIsPlaying(&m_eff[3]->m_motion) == 0)
			m_eff[3]->setPendingModeTwo();
	}
}

/* 0x81032bf2 */
void CTapIconVisual::update(float dt)
{
	if (m_obj[0] == NULL)
		return;

	if (m_animState == 4) {
		if (m_mode == 1) {
			if (wpCharaMotIsPlaying(&m_obj[1]->m_motion) != 0) {
				CharaMotionController *mot = &m_obj[1]->m_motion;
				if (static_cast<int>(mot->m_time / mot->m_fallbackDt) >= 10)
					wpCharaMotStop(mot);
			}
		} else {
			m_effFrame++;
			if (m_effFrame == 5) {
				m_eff[2]->setPendingModeReset();
				wpCharaMotPlayByName(&m_eff[2]->m_motion, "eff_play", 1, -1);
			} else if (m_effFrame == 10) {
				m_eff[3]->setPendingModeReset();
				wpCharaMotPlayByName(&m_eff[3]->m_motion, "eff_play", 1, -1);
			}

			WpCharaAlphaParam *alpha = NULL;
			if (m_effFrame == 18)
				alpha = m_eff[1]->getTransparency();
			else if (m_effFrame == 23)
				alpha = m_eff[2]->getTransparency();
			else if (m_effFrame == 28)
				alpha = m_eff[3]->getTransparency();
			if (alpha != NULL)
				alpha->startFade(1.0f, -0.18f);

			updateEffects();

			if (wpCharaMotIsPlaying(&m_obj[2]->m_motion) != 0) {
				CharaMotionController *mot = &m_obj[2]->m_motion;
				if (static_cast<int>(mot->m_time / mot->m_fallbackDt) >= 7)
					m_obj[2]->setPendingModeTwo();
			}
		}
	}

	for (int i = 0; i < 3; i++) {
		if (m_obj[i] != NULL)
			m_obj[i]->update(dt);
	}
}

/* 0x81032df2 */
void CTapIconVisual::hide()
{
	if (m_obj[0] == NULL)
		return;

	for (int i = 0; i < 3; i++) {
		if (m_obj[i] != NULL)
			m_obj[i]->render(0);
	}

	if (m_animState == 4 && m_effActive != 0) {
		for (int i = 0; i < 4; i++) {
			if (m_eff[i] != NULL)
				m_eff[i]->render(0);
		}
	}
}

/* 0x81032e7c */
void CTapIconVisual::playAnim(int animState, int loopFlag)
{
	if (m_obj[0] == NULL)
		return;

	const char *name = NULL;
	if (animState == 1)
		name = "loop";
	if (animState == 2)
		name = "idle";
	if (animState == 3)
		name = "touch";
	if (animState == 4)
		name = "correct";
	if (animState == 5)
		name = "fault";
	if (name == NULL)
		return;

	m_animState = animState;
	wpCharaMotPlayByName(&m_obj[0]->m_motion, name, loopFlag, -1);
	wpCharaMotPlayByName(&m_obj[1]->m_motion, name, loopFlag, -1);
	wpCharaMotPlayByName(&m_obj[2]->m_motion, name, loopFlag, -1);

	if (animState == 4 && m_mode == 0 && m_eff[0] != NULL) {
		m_effActive = 1;
		m_eff[0]->setPendingModeReset();
		wpCharaMotPlayByName(&m_eff[0]->m_motion, "eff_play", 1, -1);
		m_eff[1]->setPendingModeReset();
		wpCharaMotPlayByName(&m_eff[1]->m_motion, "eff_play", 1, -1);
		m_obj[0]->getTransparency()->startFade(1.0f, -0.04f);
	}
}

/* 0x81032fa2 */
void CTapTarget::init(CharaObject *mainObj, CharaObject *ringObj, CharaObject *markObj,
		      CharaObject *effObj, int kind, int slot, int extra, float posX, float posZ)
{
	if (mainObj->m_heapPtr == NULL)
		return;

	m_scale = 0.0f;
	float posY = 50.0f - static_cast<float>(slot) * 10.0f;
	switch (slot) {
	case 0:
		m_scale = 0.0f;
		break;
	case 1:
		m_scale = -0.5f;
		break;
	case 2:
		m_scale = -1.0f;
		break;
	case 3:
		m_scale = -1.5f;
		break;
	case 4:
		m_scale = -2.0f;
		break;
	default:
		break;
	}

	m_vis.init(kind, mainObj, ringObj, markObj, effObj);
	if (m_vis.m_obj[0] != NULL) {
		const float yOffs[7] = { 0.0f, 50.0f, 100.0f, 250.0f, 260.0f, 270.0f, 280.0f };
		for (int i = 0; i < 3; i++) {
			m_vis.m_obj[i]->m_position.x = posX;
			m_vis.m_obj[i]->m_position.y = posY + yOffs[i];
			m_vis.m_obj[i]->m_position.z = posZ;
		}
		for (int i = 0; i < 4; i++) {
			m_vis.m_eff[i]->m_position.x = posX;
			m_vis.m_eff[i]->m_position.y = posY + yOffs[i + 3];
			m_vis.m_eff[i]->m_position.z = posZ;
		}

		m_vis.m_animState = 1;
		for (int i = 0; i < 3; i++)
			wpCharaMotPlayByName(&m_vis.m_obj[i]->m_motion, "loop", 0, -1);
	}

	for (int i = 0; i < 3; i++)
		m_vis.m_obj[i]->setPendingModeReset();

	m_kind = kind;
	m_slot = slot;
	m_extra = extra;
	m_posX = posX;
	m_posY = posY;
	m_posZ = posZ;
	m_state = 0;
	m_scaleStep = 0.12f;
	m_touchId = -1;
	m_hitPlayed = 0;
	m_active = 1;
	m_idleTimer = rand() % 180 + 30;

	int rectLeft = 2 * (static_cast<int>(posX + 480.0f) - 69);
	int rectTop = 2 * (static_cast<int>(posZ + 272.0f) - 69);
	m_hitRect[0] = rectLeft;
	m_hitRect[1] = rectTop;
	m_hitRect[2] = rectLeft + 276;
	m_hitRect[3] = rectTop + 276;
}

/* 0x81033226 */
void CTapTarget::switchToSingle()
{
	unsigned int offset = static_cast<unsigned int>(2888 * m_slot);
	m_kind = 0;
	m_vis.init(0,
		   tapSeqObj(m_seq, offset + 2896u),
		   tapSeqObj(m_seq, offset + 46216u),
		   tapSeqObj(m_seq, offset + 89536u),
		   NULL);

	if (m_vis.m_obj[0] != NULL) {
		const float yOffs[7] = { 0.0f, 50.0f, 100.0f, 250.0f, 260.0f, 270.0f, 280.0f };
		for (int i = 0; i < 3; i++) {
			m_vis.m_obj[i]->m_position.x = m_posX;
			m_vis.m_obj[i]->m_position.y = m_posY + yOffs[i];
			m_vis.m_obj[i]->m_position.z = m_posZ;
		}
		for (int i = 0; i < 4; i++) {
			m_vis.m_eff[i]->m_position.x = m_posX;
			m_vis.m_eff[i]->m_position.y = m_posY + yOffs[i + 3];
			m_vis.m_eff[i]->m_position.z = m_posZ;
		}
	}

	for (int i = 0; i < 3; i++)
		m_vis.m_obj[i]->setPendingModeReset();
}

static bool tapAnyObjPlaying(const CTapIconVisual &vis)
{
	if (vis.m_obj[0] == NULL)
		return false;
	bool playing = false;
	if (wpCharaMotIsPlaying(&vis.m_obj[0]->m_motion) != 0)
		playing = true;
	if (wpCharaMotIsPlaying(&vis.m_obj[1]->m_motion) != 0)
		playing = true;
	if (wpCharaMotIsPlaying(&vis.m_obj[2]->m_motion) != 0)
		playing = true;
	return playing;
}

static void tapPlayLoop(CTapIconVisual &vis)
{
	if (vis.m_obj[0] == NULL)
		return;
	vis.m_animState = 1;
	for (int i = 0; i < 3; i++)
		wpCharaMotPlayByName(&vis.m_obj[i]->m_motion, "loop", 0, -1);
}

/* 0x81033344 */
int CTapTarget::update()
{
	int finished = 0;
	if (m_active == 0)
		return 0;

	switch (m_state) {
	case 0:
	case 1:
		if (!tapAnyObjPlaying(m_vis) && m_touchId == -1)
			tapPlayLoop(m_vis);
		m_idleTimer--;
		if (m_idleTimer <= 0) {
			if (m_vis.m_animState == 1)
				m_vis.playAnim(2, 1);
			m_idleTimer = rand() % 180 + 30;
		}
		break;
	case 2:
		if (!tapAnyObjPlaying(m_vis)) {
			tapPlayLoop(m_vis);
			m_state = 0;
		}
		break;
	case 3:
		if (m_vis.m_obj[0] != NULL &&
		    wpCharaMotIsPlaying(&m_vis.m_obj[0]->m_motion) == 0 &&
		    wpCharaMotIsPlaying(&m_vis.m_obj[1]->m_motion) == 0 &&
		    wpCharaMotIsPlaying(&m_vis.m_obj[2]->m_motion) == 0 &&
		    wpCharaMotIsPlaying(&m_vis.m_eff[0]->m_motion) == 0 &&
		    wpCharaMotIsPlaying(&m_vis.m_eff[1]->m_motion) == 0 &&
		    wpCharaMotIsPlaying(&m_vis.m_eff[2]->m_motion) == 0 &&
		    wpCharaMotIsPlaying(&m_vis.m_eff[3]->m_motion) == 0) {
			m_scale = 0.0f;
			tapPlayLoop(m_vis);
			m_state = 7;
			finished = 1;
		}
		break;
	case 4:
		if (!tapAnyObjPlaying(m_vis)) {
			switchToSingle();
			tapPlayLoop(m_vis);
			m_state = 0;
		}
		break;
	case 5:
		m_scale += m_scaleStep;
		if (m_scale >= 0.0f) {
			if (m_vis.m_animState != 2)
				m_vis.playAnim(2, 1);
			if (m_appearSePlayed == 0) {
				g_charaSndSysStorage.playByName("1ST_ICON_APPEAR", 1);
				m_appearSePlayed = 1;
			}
		}
		if (m_scale > 1.2f)
			m_state = 6;
		break;
	case 6:
		m_scale -= m_scaleStep;
		if (m_scale <= 1.0f) {
			m_scale = 1.0f;
			if (!tapAnyObjPlaying(m_vis)) {
				tapPlayLoop(m_vis);
				m_state = 0;
			}
		}
		break;
	default:
		break;
	}

	float clampedScale = (m_scale >= 0.0f) ? m_scale : 0.0f;
	if (m_vis.m_obj[0] != NULL) {
		for (int i = 0; i < 3; i++) {
			m_vis.m_obj[i]->m_scaleX = clampedScale;
			m_vis.m_obj[i]->m_scaleY = clampedScale;
			m_vis.m_obj[i]->m_scaleZ = clampedScale;
		}
		for (int i = 0; i < 4; i++) {
			m_vis.m_eff[i]->m_scaleX = clampedScale;
			m_vis.m_eff[i]->m_scaleY = clampedScale;
			m_vis.m_eff[i]->m_scaleZ = clampedScale;
		}
	}

	m_vis.update(0.0f);
	return finished;
}

/* 0x810337c2 */
int CTapTarget::handleTouch()
{
	TouchPanel *panel = g_charaTouchSys.getPanel(0);
	TouchSlot *slots = NULL;
	unsigned int count = 0;
	if (panel->getCurrentTouches(&slots, &count) != 0 && m_touchId == -1) {
		for (int i = 0; i < 6; i++) {
			if (slots[i].m_id != -1) {
				TouchSlot slot = slots[i];
				if (slot.m_x > m_hitRect[0] && slot.m_y > m_hitRect[1] &&
				    slot.m_x < m_hitRect[2] && slot.m_y < m_hitRect[3]) {
					m_touchId = slot.m_id;
					m_vis.playAnim(3, 1);
					m_scale = 1.0f;
				}
			}
		}
	}

	if (m_touchId == -1)
		return 0;

	TouchSlot slot;
	if (panel->getHistoryById(&slot, m_touchId) != 0) {
		m_touchId = -1;
		if (slot.m_x > m_hitRect[0] && slot.m_y > m_hitRect[1] &&
		    slot.m_x < m_hitRect[2] && slot.m_y < m_hitRect[3])
			return 1;
		return 2;
	}

	if (panel->getTouchById(&slot, m_touchId) != 0) {
		if (slot.m_x > m_hitRect[0] && slot.m_y > m_hitRect[1] &&
		    slot.m_x < m_hitRect[2] && slot.m_y < m_hitRect[3])
			return 0;
	}

	m_touchId = -1;
	return 2;
}

/* 0x81033902 */
int CFirstTouchTapState::loadPatternData()
{
	wpCharaSetBasePathStorages("graphics/firsttouch/", "");
	int *fileData = static_cast<int *>(wpCharaLoadResource("first_touch_tap.dat", 2));
	m_patternFile = fileData;
	if (fileData == NULL)
		return 0;

	int count = fileData[0];
	m_roundCount = count;
	CTapPatternStep *step = reinterpret_cast<CTapPatternStep *>(fileData + 1);
	for (int i = 0; i < count; i++) {
		m_patterns.push_back(step);
		CTapPatternStep *next = step + 1;
		if (step->m_slot >= 0) {
			while (next->m_slot >= 0)
				next++;
		}
		step = next;
	}
	return 1;
}

/* 0x81033c9c */
void CFirstTouchTapState::onEnter()
{
	float tableCopy[10][2];
	memcpy(tableCopy, g_tapSlotPosTable, sizeof(tableCopy));
	for (int i = 0; i < 10; i++) {
		m_slotPos[i][0] = tableCopy[i][0];
		m_slotPos[i][1] = tableCopy[i][1];
	}

	loadPatternData();
	m_elapsedTime = 0;
	m_timer.create("tap_timer");

	uint8_t *digitBank = *reinterpret_cast<uint8_t **>(
		reinterpret_cast<uint8_t *>(m_seq) + 0x729D0);
	if (digitBank != NULL) {
		*reinterpret_cast<uint64_t *>(digitBank + 0x39D20) = m_elapsedTime;
		uint64_t limit = *reinterpret_cast<uint64_t *>(digitBank + 0x39D28);
		if (limit != 0 && m_elapsedTime > limit)
			*reinterpret_cast<uint64_t *>(digitBank + 0x39D20) = limit;
		*reinterpret_cast<uint64_t *>(digitBank + 0x39D28) = 0x165A0BBFFULL;
		digitBank[0x39D1A] = 0;
	}

	sceMotionStartSampling();
	sceMotionSetDeadband(1);
	sceMotionSetTiltCorrection(1);

	WpAppMenu *menu = reinterpret_cast<WpAppMenu *>(g_hintAppState);
	menu->startApp("1st_app");
	m_menuInputEnabled = 0;
	wpCharaTopMenuBgmSetVolume(g_charaBgmState, 1.0f);
	m_phase = (g_firstTouchTapIntroDone != 0) ? 1 : 0;
}

/* 0x81033dd0 */
void CFirstTouchTapState::onPause()
{
	sceMotionStopSampling();
	uint8_t *digitBank = *reinterpret_cast<uint8_t **>(
		reinterpret_cast<uint8_t *>(m_seq) + 0x729D0);
	if (digitBank != NULL)
		digitBank[0x39D1A] = 0;

	m_timer.stop();
	m_timer.destroy();
	m_patterns.clear();

	if (m_patternFile != NULL) {
		void *ptr = m_patternFile;
		ShHeap *heap = ShHeap::getMyHeap(ptr);
		heap->free(ptr);
		m_patternFile = NULL;
	}
}

/* 0x81033e40 */
int CFirstTouchTapState::pollHover()
{
	TouchPanel *panel = g_charaTouchSys.getPanel(0);
	if (panel->isNewTouchInRect(0, 0, 1920, 1088) == 0)
		return 0;

	for (std::vector<CTapTarget>::iterator it = m_targets.begin(); it != m_targets.end(); ++it) {
		if (it->m_state == 0 || it->m_state == 1) {
			TouchPanel *hoverPanel = g_charaTouchSys.getPanel(0);
			if (hoverPanel->isTouchInRect(
				    static_cast<unsigned short>(it->m_hitRect[0]),
				    static_cast<unsigned short>(it->m_hitRect[1]),
				    static_cast<unsigned short>(it->m_hitRect[2]),
				    static_cast<unsigned short>(it->m_hitRect[3])) != 0) {
				if (it->m_hitPlayed == 0) {
					it->m_vis.playAnim(3, 1);
					it->m_scale = 1.0f;
				}
				it->m_hitPlayed = 1;
				return 0;
			}
			it->m_hitPlayed = 0;
		}
	}
	return 1;
}

/* 0x81033efe */
int CFirstTouchTapState::checkTouch()
{
	int anyHit = 0;
	int anyFault = 0;

	unsigned int idx = 0;
	while (idx < m_targets.size()) {
		CTapTarget &first = m_targets[idx];
		int steppedTwo = 0;
		int st = first.m_state;
		if (st < 2 || st == 4 || st == 6 || st == 2) {
			if (first.m_slot != m_hitCount) {
				int res = first.handleTouch();
				if (res == 1 || res == 2) {
					g_charaSndSysStorage.playByName("1ST_TAP_NG", 1);
					first.m_vis.playAnim(5, 1);
					first.m_scale = 1.0f;
					first.m_state = 2;
					anyFault = 1;
				}
			} else if (idx + 1 < m_targets.size() && first.m_slot == m_targets[idx + 1].m_slot) {
				steppedTwo = 1;
				CTapTarget &second = m_targets[idx + 1];
				TouchPanel *panelFirst = g_charaTouchSys.getPanel(0);
				bool hitFirst = panelFirst->isTouchInRect(
					static_cast<unsigned short>(first.m_hitRect[0]),
					static_cast<unsigned short>(first.m_hitRect[1]),
					static_cast<unsigned short>(first.m_hitRect[2]),
					static_cast<unsigned short>(first.m_hitRect[3])) != 0;
				if (hitFirst) {
					if (first.m_hitPlayed == 0) {
						first.m_vis.playAnim(3, 1);
						first.m_scale = 1.0f;
					}
					first.m_hitPlayed = 1;

					TouchPanel *panelSecond = g_charaTouchSys.getPanel(0);
					bool hitSecond = panelSecond->isTouchInRect(
						static_cast<unsigned short>(second.m_hitRect[0]),
						static_cast<unsigned short>(second.m_hitRect[1]),
						static_cast<unsigned short>(second.m_hitRect[2]),
						static_cast<unsigned short>(second.m_hitRect[3])) != 0;
					if (hitSecond) {
						if (second.m_hitPlayed == 0) {
							second.m_vis.playAnim(3, 1);
							second.m_scale = 1.0f;
						}
						second.m_hitPlayed = 1;
						first.m_vis.playAnim(4, 1);
						first.m_scale = 1.0f;
						first.m_state = 3;
						second.m_vis.playAnim(4, 1);
						second.m_state = 3;
						second.m_scale = 1.0f;
						if (idx + 2 == m_targets.size()) {
							g_charaSndSysStorage.playByName("1ST_1TURN_SUCCESS", 1);
							g_charaSndSysStorage.playByName("1ST_TAP_OK", 1);
						} else {
							g_charaSndSysStorage.playByName("1ST_MULCHITAP", 1);
						}
						m_hitCount++;
						anyHit = 1;
						break;
					}
					second.m_hitPlayed = 0;
				} else {
					first.m_hitPlayed = 0;
				}

				TouchSlot histFirst;
				TouchSlot histSecond;
				TouchPanel *checkFirst = g_charaTouchSys.getPanel(0);
				if (checkFirst->isTouchInRect(
					    static_cast<unsigned short>(first.m_hitRect[0]),
					    static_cast<unsigned short>(first.m_hitRect[1]),
					    static_cast<unsigned short>(first.m_hitRect[2]),
					    static_cast<unsigned short>(first.m_hitRect[3])) != 0) {
					if (first.m_hitPlayed == 0) {
						first.m_vis.playAnim(3, 1);
						first.m_scale = 1.0f;
					}
					first.m_hitPlayed = 1;
				} else {
					first.m_hitPlayed = 0;
				}
				bool relFirst = checkFirst->getHistoryInRect(
					&histFirst,
					static_cast<unsigned short>(first.m_hitRect[0]),
					static_cast<unsigned short>(first.m_hitRect[1]),
					static_cast<unsigned short>(first.m_hitRect[2]),
					static_cast<unsigned short>(first.m_hitRect[3]),
					0) != 0;

				bool relSecond = false;
				if (!relFirst) {
					TouchPanel *checkSecond = g_charaTouchSys.getPanel(0);
					if (checkSecond->isTouchInRect(
						    static_cast<unsigned short>(second.m_hitRect[0]),
						    static_cast<unsigned short>(second.m_hitRect[1]),
						    static_cast<unsigned short>(second.m_hitRect[2]),
						    static_cast<unsigned short>(second.m_hitRect[3])) != 0) {
						if (second.m_hitPlayed == 0) {
							second.m_vis.playAnim(3, 1);
							second.m_scale = 1.0f;
						}
						second.m_hitPlayed = 1;
					} else {
						second.m_hitPlayed = 0;
					}
					relSecond = checkSecond->getHistoryInRect(
						&histSecond,
						static_cast<unsigned short>(second.m_hitRect[0]),
						static_cast<unsigned short>(second.m_hitRect[1]),
						static_cast<unsigned short>(second.m_hitRect[2]),
						static_cast<unsigned short>(second.m_hitRect[3]),
						0) != 0;
				}

				if (relFirst || relSecond) {
					g_charaSndSysStorage.playByName("1ST_TAP_NG", 1);
					first.m_vis.playAnim(5, 1);
					first.m_scale = 1.0f;
					first.m_state = 2;
					second.m_vis.playAnim(5, 1);
					second.m_state = 2;
					second.m_scale = 1.0f;
					anyFault = 1;
				}
			} else {
				int res = first.handleTouch();
				if (res == 1) {
					if (first.m_kind == 1) {
						if (first.m_state == 4) {
							first.switchToSingle();
							first.m_vis.playAnim(4, 1);
							first.m_scale = 1.0f;
							first.m_state = 3;
							if (idx + 1 == m_targets.size()) {
								g_charaSndSysStorage.playByName("1ST_1TURN_SUCCESS", 1);
								g_charaSndSysStorage.playByName("1ST_TAP_OK", 1);
							} else {
								g_charaSndSysStorage.playByName("1ST_TAP_OK", 1);
							}
							m_hitCount++;
							anyHit = 1;
							break;
						}
						first.m_vis.playAnim(4, 1);
						first.m_state = 4;
						g_charaSndSysStorage.playByName("1ST_DOUBLE_TAP", 1);
						anyFault = 1;
					} else {
						first.m_vis.playAnim(4, 1);
						first.m_scale = 1.0f;
						first.m_state = 3;
						if (idx + 1 == m_targets.size()) {
							g_charaSndSysStorage.playByName("1ST_1TURN_SUCCESS", 1);
							g_charaSndSysStorage.playByName("1ST_TAP_OK", 1);
						} else {
							g_charaSndSysStorage.playByName("1ST_TAP_OK", 1);
						}
						m_hitCount++;
						anyHit = 1;
						break;
					}
				} else if (res == 2) {
					g_charaSndSysStorage.playByName("1ST_TAP_NG", 1);
					first.m_vis.playAnim(5, 1);
					first.m_scale = 1.0f;
					first.m_state = 2;
					anyFault = 1;
				}
			}
		}
		idx += steppedTwo ? 2u : 1u;
	}

	if (!anyFault && pollHover() != 0) {
		for (std::vector<CTapTarget>::iterator iter = m_targets.begin();
		     iter != m_targets.end(); ++iter) {
			if (iter->m_state < 2) {
				TouchPanel *hoverPanel = g_charaTouchSys.getPanel(0);
				if (hoverPanel->isTouchInRect(
					    static_cast<unsigned short>(iter->m_hitRect[0]),
					    static_cast<unsigned short>(iter->m_hitRect[1]),
					    static_cast<unsigned short>(iter->m_hitRect[2]),
					    static_cast<unsigned short>(iter->m_hitRect[3])) != 0) {
					if (iter->m_hitPlayed == 0) {
						iter->m_vis.playAnim(3, 1);
						iter->m_scale = 1.0f;
					}
					iter->m_hitPlayed = 1;
				} else {
					iter->m_hitPlayed = 0;
					if (iter->m_state == 0)
						iter->m_vis.playAnim(5, 2);
				}
			}
		}
		g_charaSndSysStorage.playByName("1ST_TAP_BG", 1);
	}

	int allDone = 1;
	for (std::vector<CTapTarget>::iterator iter = m_targets.begin();
	     iter != m_targets.end(); ++iter) {
		if (iter->m_state != 7)
			allDone = 0;
	}
	if (allDone != 0)
		return 2;
	return (anyHit != 0) ? 1 : 0;
}

/* 0x81034530 */
void CFirstTouchTapState::spawnPattern(CTapPatternStep *step)
{
	uint8_t used[10];
	memset(used, 0, sizeof(used));
	m_targets.clear();

	CTapPatternStep *prev = NULL;
	unsigned int effOffset = 0;
	int chosenPos = -1;

	while (step->m_slot >= 0) {
		int isMulti = 0;
		if (prev != NULL && prev->m_slot == step->m_slot && prev->m_kind != 1)
			isMulti = 1;

		if (step->m_kind == 0 || step->m_kind == 1) {
			int avail = step->m_count;
			for (int i = 0; i < step->m_count; i++) {
				int pos = step->m_positions[i];
				if (used[pos] != 0)
					avail--;
				else
					chosenPos = pos;
			}

			if (avail > 0) {
				if (avail == 1) {
					used[chosenPos] = 1;
				} else {
					int searching = 1;
					while (searching != 0) {
						chosenPos = step->m_positions[rand() % step->m_count];
						if (used[chosenPos] == 0) {
							used[chosenPos] = 1;
							searching = 0;
						}
					}
				}
			} else {
				for (int i = 0; i < 10; i++) {
					if (used[i] == 0) {
						chosenPos = i;
						used[i] = 1;
					}
				}
			}

			int group = 0;
			if (isMulti != 0)
				group = 2;
			if (step->m_kind == 1)
				group = 1;

			unsigned int baseOff = static_cast<unsigned int>(14440 * group + 2888 * step->m_slot);
			CTapTarget target;
			memset(&target, 0, sizeof(target));
			target.m_owner = reinterpret_cast<uint32_t>(m_camera);
			target.m_seq = m_seq;
			target.m_vis.m_animState = -1;
			target.m_vis.m_mode = -1;
			target.m_scaleStep = 0.12f;
			target.init(tapSeqObj(m_seq, baseOff + 2896u),
				    tapSeqObj(m_seq, baseOff + 46216u),
				    tapSeqObj(m_seq, baseOff + 89536u),
				    tapSeqObj(m_seq, effOffset + 132856u),
				    step->m_kind,
				    step->m_slot,
				    chosenPos,
				    m_slotPos[chosenPos][0],
				    m_slotPos[chosenPos][1]);
			m_targets.push_back(target);
			effOffset += 11552u;
		}

		prev = step;
		step++;
	}
}

/* 0x81034796 */
int CFirstTouchTapState::updateIntro()
{
	CFirstTouchHand *hand = reinterpret_cast<CFirstTouchHand *>(
		reinterpret_cast<uint8_t *>(m_seq) + 0x72E20);

	if (m_introPhase <= 1) {
		if (m_introPhase > 0) {
			m_targets.clear();
			const int introPos[3] = { 5, 7, 2 };
			for (int i = 0; i < 3; i++) {
				unsigned int objOff = static_cast<unsigned int>(2888 * i);
				unsigned int effOff = static_cast<unsigned int>(11552 * i);
				CTapTarget target;
				memset(&target, 0, sizeof(target));
				target.m_owner = reinterpret_cast<uint32_t>(m_camera);
				target.m_seq = m_seq;
				target.m_vis.m_animState = -1;
				target.m_vis.m_mode = -1;
				target.m_scaleStep = 0.12f;
				float posX = 0.0f;
				float posZ = 0.0f;
				if (i == 0) {
					posX = -240.0f;
					posZ = 90.0f;
				} else if (i == 1) {
					posX = 240.0f;
					posZ = -90.0f;
				}
				target.init(tapSeqObj(m_seq, objOff + 2896u),
					    tapSeqObj(m_seq, objOff + 46216u),
					    tapSeqObj(m_seq, objOff + 89536u),
					    tapSeqObj(m_seq, effOff + 132856u),
					    0,
					    i,
					    introPos[i],
					    posX,
					    posZ);
				m_targets.push_back(target);
			}
			for (unsigned int i = 0; i < m_targets.size(); i++)
				m_targets.at(i).m_state = 5;
			wpCharaPlayNarration(14, 0);
			m_hitCount = 0;
			m_introPhase = 2;
		}
		return 0;
	}

	if (m_introPhase <= 2) {
		int allReady = 1;
		for (std::vector<CTapTarget>::iterator it = m_targets.begin();
		     it != m_targets.end(); ++it) {
			if (it->m_state != 0)
				allReady = 0;
		}
		if (allReady != 0) {
			m_introPhase = 3;
			hand->play("hand_tap");
		}
		return 0;
	}

	if (m_introPhase <= 3) {
		int frame = hand->update(reinterpret_cast<CFirstTouchSeq *>(
			reinterpret_cast<uint8_t *>(m_seq) + 0xE20)->getFrameTime());
		if (frame == 138) {
			m_targets.at(0).m_vis.playAnim(4, 1);
			m_targets.at(0).m_state = 3;
			m_targets.at(0).m_scale = 1.0f;
			g_charaSndSysStorage.playByName("1ST_TAP_OK", 1);
			hand->triggerTap(0);
		}
		if (frame == 165) {
			m_targets.at(1).m_vis.playAnim(4, 1);
			m_targets.at(1).m_state = 3;
			m_targets.at(1).m_scale = 1.0f;
			g_charaSndSysStorage.playByName("1ST_TAP_OK", 1);
			hand->triggerTap(1);
		}
		if (frame == 198) {
			m_targets.at(2).m_vis.playAnim(4, 1);
			m_targets.at(2).m_state = 3;
			m_targets.at(2).m_scale = 1.0f;
			g_charaSndSysStorage.playByName("1ST_1TURN_SUCCESS", 1);
			hand->triggerTap(2);
		}
		if (frame < 0) {
			m_introPhase = 1;
			g_firstTouchTapIntroDone = 1;
			return 1;
		}
	}

	return 0;
}

/* 0x81035798 */
int CFirstTouchTapState::update()
{
	int nextPhase = -1;

	if (m_menuInputEnabled != 0 && m_menuButton != -1 && m_menuKind == 1) {
		if (m_menuAction == 3 && m_menuButton == 5)
			return 7;
		if (m_menuButton == 1 || m_menuButton == 7) {
			m_paused = 1;
			m_timer.stop();
			wpCharaTopMenuBgmSetVolume(g_charaBgmState, 0.25f);
		}
		if ((m_menuAction == 1 && m_menuButton == 8) ||
		    m_menuButton == 9 ||
		    (m_menuAction == 3 && m_menuButton == 6) ||
		    (m_menuAction == 3 && m_menuButton == 2)) {
			m_paused = 0;
			m_timer.start();
			wpCharaTopMenuBgmSetVolume(g_charaBgmState, 1.0f);
		}
	}

	if (m_menuButton != -1 && m_menuAction == 3 && m_menuButton == 2)
		m_phase = 10;

	if (m_paused != 0)
		return nextPhase;

	uint8_t *digitBank = *reinterpret_cast<uint8_t **>(
		reinterpret_cast<uint8_t *>(m_seq) + 0x729D0);
	uint8_t *seqBytes = reinterpret_cast<uint8_t *>(m_seq);

	switch (m_phase) {
	case 0:
		if (updateIntro() != 0)
			m_phase = 1;
		break;
	case 1: {
		void **quadSlot = reinterpret_cast<void **>(seqBytes + 0x258);
		if (*quadSlot != NULL) {
			_ZN15WpQuadDrawStateD1Ev(*quadSlot);
			operator delete(*quadSlot);
		}
		*quadSlot = wpCharaCreateQuadDrawState(
			reinterpret_cast<RenderSystem *>(seqBytes + 0x38), seqBytes + 0x04, 0);
		g_charaSndSysStorage.playByName("COM_START", 0);
		wpCharaPlayNarrationForce(23);
		m_menuInputEnabled = 0;
		m_phase = 2;
		break;
	}
	case 2: {
		CTapQuadHdr *quad = *reinterpret_cast<CTapQuadHdr **>(seqBytes + 0x258);
		if (quad->m_finished != 0) {
			g_charaSndSysStorage.playByName("1ST_PHASE_START", 1);
			m_timer.reset();
			m_timer.start();
			if (digitBank != NULL)
				digitBank[0x39D1A] = 1;
			m_menuInputEnabled = 1;
			m_phase = 3;
		}
		break;
	}
	case 3:
		srand(static_cast<unsigned int>(time(NULL)));
		m_hitCount = 0;
		spawnPattern(m_patterns.at(m_roundIndex));
		for (unsigned int i = 0; i < m_targets.size(); i++)
			m_targets.at(i).m_state = 5;
		m_phase = 4;
		break;
	case 4: {
		m_elapsedTime = m_timer.getTime();
		SceMotionState motion;
		sceMotionGetState(&motion);
		if (fabsf(motion.acceleration.x) > g_tapShakeThreshold ||
		    fabsf(motion.acceleration.y) > g_tapShakeThreshold ||
		    fabsf(motion.acceleration.z) > g_tapShakeThreshold) {
			for (std::vector<CTapTarget>::iterator it = m_targets.begin();
			     it != m_targets.end(); ++it) {
				if (it->m_state == 0)
					it->m_vis.playAnim(5, 2);
			}
		}
		int res = checkTouch();
		if (res == 1) {
			m_delayCounter = 1;
			m_phase = 5;
		} else if (res == 2) {
			m_roundIndex++;
			if (m_roundIndex < m_roundCount) {
				m_phase = 6;
			} else {
				m_delayCounter = g_tapClearDelay;
				m_phase = 7;
			}
		}
		break;
	}
	case 5:
		m_elapsedTime = m_timer.getTime();
		m_delayCounter--;
		if (m_delayCounter < 0) {
			m_delayCounter = 1;
			m_phase = 4;
		}
		break;
	case 6:
		m_elapsedTime = m_timer.getTime();
		m_delayCounter--;
		if (m_delayCounter < 0) {
			m_delayCounter = g_tapRoundDelay;
			m_phase = 3;
		}
		break;
	case 7:
		if (m_delayCounter > 0) {
			m_delayCounter--;
		} else {
			m_delayCounter = 0;
			g_charaSndSysStorage.playByName("1ST_PHASE_CLEAR", 1);
			if (digitBank != NULL)
				digitBank[0x39D1A] = 0;
			void **quadSlot = reinterpret_cast<void **>(seqBytes + 0x258);
			if (*quadSlot != NULL) {
				_ZN15WpQuadDrawStateD1Ev(*quadSlot);
				operator delete(*quadSlot);
			}
			*quadSlot = wpCharaCreateQuadDrawState(
				reinterpret_cast<RenderSystem *>(seqBytes + 0x38), seqBytes + 0x04, 1);
			g_charaSndSysStorage.playByName("COM_CLEAR", 0);
			wpCharaPlayNarrationForce(24);
			m_menuInputEnabled = 0;
			m_phase = 8;
		}
		break;
	case 8: {
		CTapQuadHdr *quad = *reinterpret_cast<CTapQuadHdr **>(seqBytes + 0x258);
		if (quad->m_finished != 0) {
			m_menuInputEnabled = 1;
			WpAppMenu *menu = reinterpret_cast<WpAppMenu *>(g_hintAppState);
			menu->startApp("1st_result");
			wpMenuSetResultTime(menu, 0, m_elapsedTime);
			wpCharaTopMenuBgmSetVolume(g_charaBgmState, 0.25f);
			uint64_t seconds = m_elapsedTime / 1000ULL;
			*reinterpret_cast<uint64_t *>(seqBytes + 0x78888) = seconds;
			if (seconds <= 30000ULL) {
				void *trophyState = wpTrophyDialogStateInit(g_charaTrophyStorage);
				wpCharaTrophyRequest(trophyState, 3);
			}
			m_phase = 9;
		}
		break;
	}
	case 9:
		if (m_menuInputEnabled != 0 && m_menuButton != -1 && m_menuKind == 1) {
			if (m_menuButton == 2)
				m_phase = 10;
			else if (m_menuButton == 3)
				nextPhase = 3;
			else if (m_menuButton == 5)
				nextPhase = 7;
		}
		break;
	case 10:
		if (digitBank != NULL)
			digitBank[0x39D1A] = 0;
		m_targets.clear();
		m_roundIndex = 0;
		m_delayCounter = g_tapRoundDelay;
		m_hitCount = 0;
		m_elapsedTime = 0;
		m_timer.reset();
		wpCharaTopMenuBgmSetVolume(g_charaBgmState, 1.0f);
		m_phase = 1;
		break;
	default:
		break;
	}

	if (digitBank != NULL) {
		*reinterpret_cast<uint64_t *>(digitBank + 0x39D20) = m_elapsedTime;
		uint64_t limit = *reinterpret_cast<uint64_t *>(digitBank + 0x39D28);
		if (limit != 0 && m_elapsedTime > limit) {
			*reinterpret_cast<uint64_t *>(digitBank + 0x39D20) = limit;
			m_timer.stop();
		}
		wpDigitCounterUpdate(digitBank);
	}

	for (std::vector<CTapTarget>::iterator it = m_targets.begin();
	     it != m_targets.end(); ++it)
		it->update();

	return nextPhase;
}

/* 0x810361b6 */
void CFirstTouchTapState::render()
{
	unsigned char *mgr = reinterpret_cast<unsigned char *>(&g_charaHeapManager);
	GxmCmdBuffer *cmd = reinterpret_cast<GxmCmdBuffer *>(g_charaDisplayStorage + 0x2C);
	cmd->m_first.push(20, 0);
	cmd->m_first.push(26, 0);
	cmd->m_first.push(16, 0x00400000u);

	m_camera->setOrthographic(1.0f, 0.1f, 2048.0f);
	m_camera->lookAt(0.0f, 400.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	wpCharaManagerBeginScene(mgr, cmd, m_camera);

	uint8_t *digitBank = *reinterpret_cast<uint8_t **>(
		reinterpret_cast<uint8_t *>(m_seq) + 0x729D0);
	if (digitBank != NULL)
		wpDigitCounterDraw(digitBank);

	for (unsigned int i = 0; i < m_targets.size(); i++) {
		if (m_targets.at(i).m_active != 0)
			m_targets.at(i).m_vis.hide();
	}

	if (m_phase != 0)
		return;

	wpCharaManagerFlushQueue(mgr, cmd, 0);
	wpCharaManagerSubmitData(mgr);

	cmd->m_first.push(20, 0x00100000u);
	cmd->m_first.push(16, 0x01C00000u);
	m_camera->setOrthographic(1.0f, 0.1f, 2048.0f);
	m_camera->lookAt(0.0f, 1000.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	wpCharaManagerBeginScene(mgr, cmd, m_camera);

	CFirstTouchHand *hand = reinterpret_cast<CFirstTouchHand *>(
		reinterpret_cast<uint8_t *>(m_seq) + 0x72E20);
	hand->render();
}

/* 0x8114339c */
CFirstTouchTapState::CFirstTouchTapState(CFirstTouchSeq *owner)
	: m_owner(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(owner)))
	, m_camera(&owner->m_camera)
	, m_seq(reinterpret_cast<CFirstTouchSeq *>(&owner->m_bgObj))
	, m_timer(0x0000000165a0bbffULL)
	, m_elapsedTime(0)
	, m_paused(0)
	, m_menuInputEnabled(0)
	, m_phase(0)
	, m_roundCount(0)
	, m_roundIndex(0)
	, m_delayCounter(g_tapRoundDelay)
	, m_hitCount(0)
	, m_introPhase(1)
	, m_patternFile(NULL)
{
}
