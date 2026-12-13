#include "ime_touch.h"

#include <framework.h>
#include <graphics/surface/surface.h>
#include <job/job.h>
#include <kernel.h>
#include <math/ngp/v4.h>
#include <memory/heap_allocator.h>
#include <thread/thread.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>

#include "ime_candidate_widget.h"
#include "ime_framework.h"
#include "ime_resource.h"

ImeTouchTracker g_touchTracker;

void ImeTouchTracker::Reset()
{
	m_lastTapTime = 0;
	m_doubleTapActive = false;
	m_ports[0].active = true;
	m_ports[0].buttonCode = 0;
	m_ports[1].buttonCode = 0;
	m_ports[1].active = true;
}

void ImeTouchTracker::DispatchPress(ImeUnitEventListener *listener, const ImeTouchInputEvent *ev,
				    SceUInt32 code, uint8_t soundEnabled)
{
	m_holdTimer = sceKernelGetProcessTimeWide();
	m_repeatCount = 0;
	m_ports[ev->port].buttonCode = code;

	uint32_t otherPort = (ev->port == 0) ? 1U : 0U;
	ImeButton *otherBtn = ImeFindPanelButton(
		g_activePanel, static_cast<int>(m_ports[otherPort].buttonCode));
	if (otherBtn != NULL && m_ports[otherPort].active &&
	    (otherBtn->m_desc.flags & 0xF000U) == 0x1000U) {
		ImeUnitEvent releaseEv;
		releaseEv.type = m_ports[otherPort].buttonCode;
		releaseEv.code = 0;
		releaseEv.mode = 2;
		releaseEv.option = 0;
		releaseEv.state = 0;
		releaseEv.flags = 0;
		listener->PushUnitEvent(&releaseEv);
		m_ports[otherPort].active = false;
		m_ports[otherPort].buttonCode = 0;
	}

	ImeUnitEvent pressEv;
	pressEv.type = code;
	pressEv.code = 0;
	pressEv.mode = 1;
	pressEv.option = 0;
	pressEv.state = 0;
	pressEv.flags = soundEnabled;
	listener->PushUnitEvent(&pressEv);
}

void ImeDispatchTouchEvent(ImeUnitEventListener *listener, const ImeTouchInputEvent *ev)
{
	g_touchTracker.HandleTouchEvent(listener, ev);
}
