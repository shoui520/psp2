#pragma once

#include <stdint.h>

#include "chara.h"
#include "firsttouch_seq.h"
#include "wp_camera.h"
#include "wp_timer.h"

struct CFlickSticker {
	int update();
	int handleTouch();

	CharaObject *m_obj;
	CharaMotionController *m_mot;
	float m_baseAngle;
	float m_carouselAngle;
	float m_posZ;
	uint8_t m_active;
	int m_stickerId;
	int m_state;
	int m_touchId;
	int m_lastTouchY;
	int m_animFrame;
	int m_targetFrame;
};

struct CFlickCarousel {
	void updateInertia();
	int handleTouch();

	CharaObject *m_obj;
	int m_mode;
	int m_touchHist[5];
	float m_angle;
	float m_velocity;
	float m_snapStep;
	float m_snapTarget;
};

struct CFirstTouchFlickState : public CFirstTouchStateBase {
	CFirstTouchFlickState(CFirstTouchSeq *owner)
		: CFirstTouchStateBase(owner)
		, m_carousel(NULL)
		, m_phase(0)
		, m_activeSticker(NULL)
		, m_targetId(0)
		, m_delayCounter(0)
		, m_touchId(-1)
		, m_introPhase(1)
	{
		wpVec4Init(reinterpret_cast<WpVec4 *>(m_camEye));
		wpVec4Init(reinterpret_cast<WpVec4 *>(m_camTarget));
	}
	void initStickers();
	int pollStartTouch();
	int updateIntro();
	virtual void onEnter();
	virtual void onPause();
	virtual int update();
	virtual void render();
	virtual void renderOverlay(GxmCmdBuffer *cmd);

	CFlickCarousel *m_carousel;
	CFlickSticker m_stickers[10];
	float m_camEye[3];
	uint32_t m_camEyeTail;
	float m_camTarget[3];
	uint32_t m_camTargetTail;
	int m_phase;
	CFlickSticker *m_activeSticker;
	int m_targetId;
	int m_delayCounter;
	int m_touchId;
	int m_introPhase;
};

extern int g_flickNextDelay;
extern int g_flickClearDelay;
extern float g_flickDragScale;
extern int g_flickDragMinDelta;
extern int g_flickReleaseMinDelta;
extern float g_flickVelocityScale;
extern float g_flickMaxVelocity;
extern float g_flickMinCoastSpeed;
extern float g_flickFriction;
extern float g_flickSlideSpeed;
extern float g_flickSnapSpeed;
extern float g_flickFrontZ;
extern float g_flickBackZ;
