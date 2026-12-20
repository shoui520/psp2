#pragma once

#include <stdint.h>
#include <string.h>

#include "chara.h"
#include "sh_log.h"

struct CBackTouchRingAnim : public CharaMotionController {
	int step(int state);
	int playIdle(int delayFrames)
	{
		unsigned int idx = 0;
		for (; idx < m_nameCount; idx++) {
			if (strcmp(m_names[idx], "idle") == 0)
				break;
		}
		if (idx >= m_nameCount) {
			wpHeapLog("0",
				  "d:/sce_prj/psp2/wp/prog/app/firsttouch/src/btouch_ring.cpp",
				  353, "can't find motion. idle\n");
			return 0;
		}
		wpCharaAnimPlayerInit(&m_players[0], m_motionData, m_dataPtrs[idx], 0);
		m_blendWeight = 1.0f;
		if (delayFrames < 0) {
			m_time = 0.0f;
		} else {
			float frames = static_cast<float>(delayFrames);
			m_players[0].m_time = m_players[0].m_step * frames;
			m_time = m_fallbackDt * frames;
		}
		m_prevTime = 0.0f;
		m_blendFrame = 0;
		return 1;
	}

	CharaAnimPlayer m_players[3];
	float m_blendWeight;
	int m_blendFrame;
};

struct CBackTouchTarget {
	void init(CharaObject *ringObj, CharaObject *glowObj, CharaObject *effectObj,
		  CBackTouchRingAnim *anim, int index, float x, float y, float z);
	int step(float dt);
	void render();
	int isHit(float x, float y) const;
	int markMiss();
	void start();
	void markHit();
	int isDone() const;
	int isCleared() const;

	float getPosY() const { return m_posY; }

	int m_state;
	CharaObject *m_ringObj;
	CharaObject *m_glowObj;
	CharaObject *m_effectObj;
	CBackTouchRingAnim *m_anim;
	float m_posX;
	float m_posY;
	int m_index;
	uint8_t m_reserved[8];
	uint8_t m_active;
	uint8_t m_tail[3];
};

extern int g_backTouchBindHoldFrames;
extern float g_backTouchFrameStep;

int wpBackTouchFrameToTick(int frame);
void wpBackTouchClearState();
void wpBackTouchSetupMotion(float step);
