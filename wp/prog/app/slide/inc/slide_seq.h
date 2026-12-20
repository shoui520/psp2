#pragma once

#include <stdint.h>
#include <map>
#include <vector>

#include "app_scene.h"
#include "chara.h"
#include "model_resources.h"
#include "render_system.h"
#include "wp_camera.h"

struct __attribute__((aligned(8))) CSlidePiece {
	void updateBounce(float x, float y, float size);

	CharaObject m_objs[3];
	float m_wrapX;
	uint32_t m_padX;
	float m_wrapY;
	uint32_t m_padY;
	float m_edgeX;
	uint32_t m_padEdgeX;
	float m_edgeY;
	uint32_t m_padEdgeY;
};

struct __attribute__((aligned(8))) CSlideEffect {
	~CSlideEffect();

	uint32_t m_header[2];
	CharaObject m_model;
	uint8_t m_effectPad[0x14];
	std::map<unsigned int, unsigned int> m_map;
	uint32_t m_tail[2];
};

struct CSlidePuzzleBoard {
	~CSlidePuzzleBoard();
	void initBorderPieces(WpCamera *camera);

	CSlidePiece m_smallPieces[9];
	CSlidePiece m_bigPieces[16];
	CharaObject m_centerFrames[4];
	CharaObject m_extraFrames[6];
	CharaObject m_borderL;
	CharaObject m_borderR;
	CharaObject m_borderTop;
	CharaObject m_borderBottom;
	uint8_t m_borderPad[0x400];
	CSlideEffect m_effects[10];
	uint8_t m_boardTail[0x24];
};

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
