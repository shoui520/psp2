#pragma once

#include <stdint.h>

#include "chara.h"

class WpCamera;

struct CFirstTouchHand {
	void init(WpCamera *camera);
	void cleanup();
	int update(float dt);
	void render();
	void play(const char *name);
	void triggerTap(int index);
	void triggerFlick();
	void triggerDrag();
	void triggerRear(int side);

	WpCamera *m_camera;
	CharaObject m_hand;
	CharaObject m_tapEffects[3];
	CharaObject m_flickEffect;
	CharaObject m_dragEffect;
	CharaObject m_rearEffects[2];
	uint8_t m_tapActive;
	uint8_t m_flickActive;
	uint8_t m_dragActive;
	uint8_t m_rearActive;
	uint8_t m_initialized;
	uint8_t m_playing;
	int m_frame;
};
