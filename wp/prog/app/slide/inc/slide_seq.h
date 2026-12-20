#pragma once

#include <stdint.h>
#include <vector>

#include "app_scene.h"
#include "model_resources.h"
#include "render_system.h"
#include "wp_camera.h"

class CSlideStateBase {
public:
	virtual ~CSlideStateBase() {}
	virtual void onEnter() = 0;
	virtual void onPause() = 0;
	virtual int update() = 0;
	virtual void render() = 0;
};

/* Welcome Park "Snap Slide" (slide / sp_app2) minigame scene (0x46660 bytes). */
class CSlideSeq : public WpAppSceneBase {
public:
	CSlideSeq();
	virtual ~CSlideSeq() {}
	virtual void onEnter();
	virtual void onExit();
	virtual void onPause();
	virtual WpAppSceneBase *update();
	virtual int render();

	void switchState(int state);

	WpModelDefineList m_modelDefs;
	uint32_t m_modelPad;
	uint8_t m_stage[0x461fc];
	RenderSystem m_renderSys;
	WpCamera m_camera;
	CSlideStateBase *m_subState;
	uint32_t m_state;
	uint32_t m_initA;
	uint32_t m_initB;
	uint32_t m_reserved;
	std::vector<CSlideStateBase *> m_history;
	void *m_dialog;
	uint32_t m_flagA;
	uint32_t m_flagB;
	uint32_t m_flagC;
	uint32_t m_flagD;
	uint32_t m_flagE;
	uint32_t m_flagF;
	void *m_quadDraw;
};
