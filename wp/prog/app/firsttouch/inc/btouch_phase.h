#pragma once

#include <stdint.h>
#include <vector>

#include "btouch_ring.h"
#include "chara.h"
#include "firsttouch_hand.h"
#include "firsttouch_seq.h"
#include "sh_heap.h"
#include "wp_camera.h"
#include "wp_timer.h"

struct CBackTouchAdjList;
extern void wpBackTouchReleaseAdjList(CBackTouchAdjList *list);

struct CBackTouchAdjPart;
struct CBackTouchAdjList {
	~CBackTouchAdjList() { wpBackTouchReleaseAdjList(this); }
	uint32_t m_count;
	CBackTouchAdjPart *m_parts;
	uint32_t m_reserved;
};

struct CBackTouchBall {
	CBackTouchBall() { wpVec4Init(reinterpret_cast<WpVec4 *>(&m_posX)); }
	int stepDrop();
	void update(float dt);
	void triggerRise(int strength);

	CharaObject *m_obj;
	float m_posX;
	float m_posY;
	float m_posZ;
	float m_rotY;
	float m_startX;
	float m_baseY;
	float m_offsetY;
	float m_velY;
	int m_waitTimer;
	int m_strength;
	uint32_t m_reserved;
	int m_state;
	uint8_t m_active;
	uint8_t m_alignA[3];
	CharaObject *m_effectObj;
	uint8_t m_landedSePlayed;
	uint8_t m_alignB[3];
};

struct CBackTouchSlot {
	CBackTouchBall m_ball;
	CBackTouchAdjList m_animList;
};

struct CBackTouchPatternRecord {
	uint8_t m_bytes[220];
};

struct CBackTouchPatternFile {
	int m_count;
	CBackTouchPatternRecord m_records[1];
};

struct CFirstTouchBackState : public CFirstTouchStateBase {
	CFirstTouchBackState(CFirstTouchSeq *owner)
		: CFirstTouchStateBase(owner)
		, m_patternFile(NULL)
		, m_phase(3)
		, m_round(0)
		, m_targetCursor(0)
		, m_frameCounter(0)
		, m_spawnIdx(0)
		, m_introPhase(1)
		, m_introVisible(1)
	{
	}
	virtual ~CFirstTouchBackState()
	{
		if (m_patternFile != NULL) {
			void *mem = m_patternFile;
			ShHeap::getMyHeap(mem)->free(mem);
		}
	}
	int loadPatternData();
	virtual void onEnter();
	virtual void onPause();
	virtual int update();
	virtual void render();
	virtual void renderOverlay(GxmCmdBuffer *cmd);
	int pollBackTouch();
	void initRound(int roundIdx);
	int updateIntro();

	CBackTouchPatternFile *m_patternFile;
	CBackTouchSlot m_slots[2];
	std::vector<CBackTouchTarget> m_targets;
	std::vector<CBackTouchPatternRecord *> m_patterns;
	int m_phase;
	int m_round;
	int m_targetCursor;
	int m_frameCounter;
	int m_missTargets[2];
	int m_spawnIdx;
	int m_leftDownForce;
	int m_leftUpForce;
	int m_rightDownForce;
	int m_rightUpForce;
	int m_introPhase;
	uint8_t m_introVisible;
};

extern float g_backTouchDropStep;
extern int g_backTouchWaitFrames;
extern float g_backTouchStrengthScale;
extern int g_backTouchMaxStrength;
extern int g_backTouchMinStrength;
