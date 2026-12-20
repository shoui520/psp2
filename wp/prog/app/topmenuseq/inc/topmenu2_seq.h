#pragma once

#include <stdint.h>

#include "app_scene.h"
#include "chara.h"
#include "pict.h"
#include "top_obj.h"
#include "wp_camera.h"

struct CharaOpeningState;

/* Main Welcome Park top-menu scene: rotating globe, five launching icon balls,
 * character picture frame, touch/flick tracking, and ambient/BGM audio. */
class CTopMenu2Seq : public WpAppSceneBase {
public:
	enum {
		ICON_NUM = 5,
		IGNORED_TOUCH_NUM = 6,
	};

	virtual ~CTopMenu2Seq() {}
	virtual void onEnter();
	virtual void onPause();
	virtual WpAppSceneBase *update();
	virtual int render();
	virtual int isFinished();

private:
	void alignIconsTo(const WpVec4 *target);
	void stepIconPhysics();
	int updateTouch(bool blocked, short fallbackCoord);
	WpAppSceneBase *pollMenu(int *outAnyEvent, int *outExitEvent);

	WpCamera m_camera;
	WpCamera m_bgCamera;
	uint8_t m_openingDone;
	uint8_t m_openingActive;
	uint8_t m_ambientPending;
	uint8_t m_aligning;
	CPict m_pict;
	CharaObject m_bgModel;
	CGlobe m_globe;
	CIconBall m_icons[ICON_NUM];
	int m_touchState;
	int m_activeTouchId;
	int m_ignoredTouchIds[IGNORED_TOUCH_NUM];
	int m_selectedIcon;
	int m_turnSeHandle;
	int m_ambSeHandle;
	int m_prevGlobeState;
	uint8_t m_globeHit;
	uint8_t m_globeHitPad[3];
	WpVec4 m_alignTarget;
	int m_alignFrames;
	WpVec4 m_savedIconPos;
	uint16_t m_dragStartX;
	uint16_t m_dragStartY;
	uint16_t m_dragCurX;
	uint16_t m_dragCurY;
	CharaOpeningState *m_opening;
	uint8_t m_launching;
	uint8_t m_launchingPad[3];
	int m_bgmVolumeState;
	float m_cameraZ;
	float m_nearZ;
	int m_unplayedIcon;
};
