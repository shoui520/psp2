#pragma once

#include <stdint.h>

#include "app_scene.h"
#include "chara.h"
#include "firsttouch_hand.h"
#include "model_resources.h"
#include "render_system.h"
#include "wp_camera.h"
#include "wp_fade.h"
#include "wp_timer.h"

class CFirstTouchSeq;
class GxmCmdBuffer;
extern void wpFirstTouchStageLoad(void *stage, WpCamera *camera);

/* Sub-object entry in CFirstTouchSeq (896 bytes). */
struct CFirstTouchSubSlot {
	CFirstTouchSubSlot()
		: m_scale(1.0f)
		, m_state(0)
	{
	}

	uint8_t m_data[888];
	float m_scale;
	uint32_t m_state;
};

struct CFirstTouchStageHandle {
	CFirstTouchStageHandle()
		: m_active(0)
	{
	}
	~CFirstTouchStageHandle()
	{
		wpCharaDisplayAuxReleaseSlot(&m_handle);
	}

	uint32_t m_handle;
	uint8_t m_active;
	uint8_t m_reserved[3];
};

extern const uint64_t g_firstTouchTimerLimit;

/* Base state interface for First Touch (Quick Touch) minigame states. */
class CFirstTouchStateBase {
public:
	inline CFirstTouchStateBase(CFirstTouchSeq *owner);
	virtual ~CFirstTouchStateBase() {}
	virtual void onEnter() = 0;
	virtual void onPause() = 0;
	virtual int update() = 0;
	virtual void render() = 0;
	virtual void renderOverlay(GxmCmdBuffer *cmd) = 0;

	CFirstTouchSeq *m_owner;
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
};

/* Stage load state for First Touch (0x68 bytes, vtable 0x812241b4). */
class CFirstTouchLoadState : public CFirstTouchStateBase {
public:
	CFirstTouchLoadState(CFirstTouchSeq *owner)
		: CFirstTouchStateBase(owner)
	{
	}
	virtual void onEnter() { wpFirstTouchStageLoad(m_seq, m_camera); }
	virtual void onPause() {}
	virtual int update() { return 2; }
	virtual void render() {}
	virtual void renderOverlay(GxmCmdBuffer *cmd) { (void)cmd; }
};

/* Debug select state for First Touch (0x68 bytes, vtable 0x812242d8). */
class CFirstTouchDebugState : public CFirstTouchStateBase {
public:
	CFirstTouchDebugState(CFirstTouchSeq *owner)
		: CFirstTouchStateBase(owner)
	{
	}
	virtual void onEnter();
	virtual void onPause() {}
	virtual int update();
	virtual void render();
	virtual void renderOverlay(GxmCmdBuffer *cmd) { (void)cmd; }
};

/* Result summary state for First Touch (0x68 bytes, vtable 0x812241d8). */
class CFirstTouchResultState : public CFirstTouchStateBase {
public:
	CFirstTouchResultState(CFirstTouchSeq *owner)
		: CFirstTouchStateBase(owner)
	{
	}
	virtual void onEnter();
	virtual void onPause() {}
	virtual int update();
	virtual void render();
	virtual void renderOverlay(GxmCmdBuffer *cmd) { (void)cmd; }
};

/* Welcome Park "Quick Touch" (firsttouch) minigame scene (0x788A0 bytes). */
class CFirstTouchSeq : public WpAppSceneBase {
public:
	__attribute__((always_inline)) CFirstTouchSeq()
		: m_quadDraw(0)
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
	uint32_t m_cameraReserved;
	CFirstTouchStageHandle m_stage;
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
	CFirstTouchStateBase *m_subState;
	int m_state;
	uint32_t m_counters[8];
};

inline CFirstTouchStateBase::CFirstTouchStateBase(CFirstTouchSeq *owner)
	: m_owner(owner)
	, m_camera(&owner->m_camera)
	, m_seq(reinterpret_cast<CFirstTouchSeq *>(&owner->m_stage))
	, m_timer(g_firstTouchTimerLimit)
	, m_elapsedTime(0)
	, m_paused(0)
	, m_menuInputEnabled(0)
{
}
