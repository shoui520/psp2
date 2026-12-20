#pragma once

#include <stdint.h>
#include <vector>

#include "chara.h"
#include "wp_camera.h"
#include "wp_timer.h"

class CFirstTouchSeq;
class GxmCmdBuffer;

struct CBackTouchBall {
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
	uint32_t m_animHandle[3];
};

struct CBackTouchPatternRecord {
	uint8_t m_bytes[220];
};

struct CBackTouchPatternFile {
	int m_count;
	CBackTouchPatternRecord m_records[1];
};

struct CBackTouchTarget {
	uint8_t m_data[28];
	int m_index;
	uint8_t m_extra[8];
	uint8_t m_active;
	uint8_t m_tail[3];

	float getPosY() const { return *reinterpret_cast<const float *>(&m_data[24]); }
};

struct CFirstTouchBackState {
	int loadPatternData();
	int onEnter();
	void onPause();
	int pollBackTouch();
	void initRound(int roundIdx);
	int update(float dt);
	void renderOverlay(GxmCmdBuffer *cmd);

	uint32_t m_vptr;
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
