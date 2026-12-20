#pragma once

#include <stdint.h>

#include "app_scene.h"
#include "chara.h"
#include "firsttouch_hand.h"
#include "model_resources.h"
#include "render_system.h"
#include "wp_camera.h"
#include "wp_fade.h"

class CFirstTouchSeq;

/* Sub-object entry in CFirstTouchSeq (896 bytes: CharaSubObject + 16B tail). */
struct CFirstTouchSubSlot {
	CFirstTouchSubSlot()
		: m_scale(1.0f)
		, m_state(0)
	{
	}

	CharaSubObject m_sub;
	float m_scale;
	uint32_t m_state;
};

/* Base state interface for First Touch (Quick Touch) minigame states. */
class CFirstTouchStateBase {
public:
	virtual ~CFirstTouchStateBase() {}
	virtual void onEnter() = 0;
	virtual void onPause() = 0;
	virtual int update() = 0;
	virtual void render() = 0;
	virtual void renderOverlay(GxmCmdBuffer *cmd) = 0;

	CFirstTouchSeq *m_owner;
	WpCamera *m_camera;
	void *m_stage;
	uint8_t m_pad[80];
	uint8_t m_showMenu;
};

/* Result summary state for First Touch (0x68 bytes, vtable 0x812241d8). */
class CFirstTouchResultState : public CFirstTouchStateBase {
public:
	virtual void onEnter();
	virtual void onPause() {}
	virtual int update();
	virtual void render();
	virtual void renderOverlay(GxmCmdBuffer *cmd) {}
};

/* Welcome Park "Quick Touch" (firsttouch) minigame scene (0x788A0 bytes). */
class CFirstTouchSeq : public WpAppSceneBase {
public:
	__attribute__((always_inline)) CFirstTouchSeq()
		: m_quadDraw(0)
		, m_stageActive(0)
		, m_stateA(0)
		, m_stateB(0)
		, m_stageReady(0)
		, m_subState(0)
		, m_state(-1)
	{
	}
	virtual ~CFirstTouchSeq()
	{
		if (m_hand.m_initialized != 0) {
			m_hand.cleanup();
			m_hand.m_initialized = 0;
		}
		wpCharaDisplayAuxReleaseSlot(&m_stageHandle);
	}
	virtual void onEnter();
	virtual void onPause();
	virtual WpAppSceneBase *update();
	virtual int render();

	static float getFrameTime();

	WpModelDefineList m_modelDefs;
	uint32_t m_modelPad;
	RenderSystem m_renderSys;
	void *m_quadDraw;
	WpCamera m_camera;
	uint32_t m_stageHandle;
	uint8_t m_stageActive;
	uint8_t m_stagePad[3];
	CharaObject m_bgObj;
	CharaObject m_objsA[15];
	CharaObject m_objsB[15];
	CharaObject m_objsC[15];
	CharaObject m_objsD[40];
	CharaObject m_centerObj;
	CharaObject m_objsE[50];
	CharaObject m_objsF[2];
	CharaObject m_objsG[2];
	CharaObject m_objsH[10];
	CharaObject m_objsI[5];
	CharaObject m_objsJ[5];
	CFirstTouchSubSlot m_subSlots[5];
	uint32_t m_stateA;
	uint32_t m_stateB;
	uint8_t m_stageReady;
	uint8_t m_stageReadyPad[7];
	WpFadeState m_fade;
	CFirstTouchHand m_hand;
	uint8_t m_handPad[2];
	uint32_t m_tailWord;
	uint32_t m_tailReserved;
	CFirstTouchStateBase *m_subState;
	int m_state;
	uint32_t m_counters[8];
};
