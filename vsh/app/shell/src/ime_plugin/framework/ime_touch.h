#ifndef IME_TOUCH_H
#define IME_TOUCH_H

#include <kernel.h>

#include "ime_candidate_widget.h"
#include "ime_framework.h"
#include "ime_ui.h"

struct ImeTouchPortState {
	int32_t x;
	int32_t y;
	SceUInt32 buttonCode;
	bool active;
};

class ImeTouchTracker {
public:
	ImeTouchTracker() : m_lastTapTime(0), m_doubleTapActive(false)
	{
		m_ports[0].active = true;
		m_ports[0].buttonCode = 0;
		m_ports[1].active = true;
		m_ports[1].buttonCode = 0;
	}

	~ImeTouchTracker()
	{
	}

	void Reset();

	void DispatchPress(ImeUnitEventListener *listener, const ImeTouchInputEvent *ev,
			   SceUInt32 code, uint8_t soundEnabled);

	void HandleTouchEvent(ImeUnitEventListener *listener, const ImeTouchInputEvent *ev);

	SceUInt64 m_lastTapTime;
	bool m_doubleTapActive;
	SceUInt32 m_lastTapCode;
	SceUInt64 m_holdTimer;
	uint32_t m_repeatCount;
	ImeTouchPortState m_ports[2];
};

extern ImeTouchTracker g_touchTracker;

#endif
