#pragma once

#include <stdint.h>
#include <vector>

#include "chara.h"
#include "firsttouch_seq.h"
#include "sh_heap.h"
#include "wp_camera.h"
#include "wp_timer.h"

class CFirstTouchSeq;
class GxmCmdBuffer;

struct CTapIconVisual {
	void init(int mode, CharaObject *iconBase, CharaObject *iconRing, CharaObject *iconMark, CharaObject *effStart);
	void updateEffects();
	void update(float dt);
	void hide();
	void playAnim(int animState, int loopFlag);

	CharaObject *m_obj[3];
	CharaObject *m_eff[4];
	int m_animState;
	int m_mode;
	uint8_t m_effActive;
	int m_effFrame;
};

struct CTapTarget {
	void init(CharaObject *mainObj, CharaObject *ringObj, CharaObject *markObj,
		  CharaObject *effObj, int kind, int slot, int extra, float posX, float posZ);
	void switchToSingle();
	int update();
	int handleTouch();

	uint32_t m_owner;
	CFirstTouchSeq *m_seq;
	CTapIconVisual m_vis;
	int m_kind;
	int m_slot;
	int m_reserved;
	int m_extra;
	float m_posX;
	float m_posY;
	float m_posZ;
	uint8_t m_active;
	int m_state;
	float m_scale;
	float m_scaleStep;
	int m_idleTimer;
	uint8_t m_appearSePlayed;
	uint8_t m_hitPlayed __attribute__((aligned(2)));
	int m_touchId;
	int m_hitRect[4];
};

struct CTapPatternStep {
	int m_kind;
	int m_slot;
	int m_count;
	int m_positions[10];
};

struct CFirstTouchTapState {
	CFirstTouchTapState(CFirstTouchSeq *owner);
	virtual ~CFirstTouchTapState()
	{
		CFirstTouchHand *hand = reinterpret_cast<CFirstTouchHand *>(
			reinterpret_cast<uint8_t *>(m_seq) + 0x729D0);
		uint8_t **ptrSlot = reinterpret_cast<uint8_t **>(hand);
		if (*ptrSlot != NULL)
			(*ptrSlot)[0x39D1A] = 0;

		if (m_patternFile != NULL) {
			void *mem = m_patternFile;
			ShHeap::getMyHeap(mem)->free(mem);
			m_patternFile = NULL;
		}
	}
	int loadPatternData();
	int pollHover();
	int checkTouch();
	void spawnPattern(CTapPatternStep *step);
	int updateIntro();
	virtual void onEnter();
	virtual void onPause();
	virtual int update();
	virtual void render();
	virtual void renderOverlay(GxmCmdBuffer *cmd) {}

	uint32_t m_owner;
	WpCamera *m_camera;
	CFirstTouchSeq *m_seq;
	WpTimer m_timer;
	uint64_t m_elapsedTime;
	uint8_t m_paused;
	int m_menuKind;
	int m_menuAction;
	int m_menuButton;
	uint32_t m_menuExtra[2];
	uint8_t m_menuInputEnabled;
	std::vector<CTapTarget> m_targets;
	std::vector<CTapPatternStep *> m_patterns;
	float m_slotPos[10][2];
	int m_phase;
	int m_roundCount;
	int m_roundIndex;
	int m_delayCounter;
	int m_hitCount;
	int m_introPhase;
	int *m_patternFile;
};

extern int g_tapRoundDelay;
extern int g_tapClearDelay;
extern float g_tapShakeThreshold;
