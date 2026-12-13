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

void ImeTouchTracker::HandleTouchEvent(ImeUnitEventListener *listener,
				       const ImeTouchInputEvent *ev)
{
	if (g_activePanel == NULL)
		return;

	ImeTouchPortState *portState = &m_ports[ev->port];
	switch (ev->type) {
	case 0x1000B:
		if (portState->active) {
			SceUInt32 code = ImeFindButtonAtPoint(
				g_activePanel, static_cast<float>(ev->x),
				static_cast<float>(ev->y));
			if (code != 0) {
				ImeButton *btn = ImeFindPanelButton(
					g_activePanel, static_cast<int>(code));
				SceUInt64 now = sceKernelGetProcessTimeWide();
				SceUInt64 elapsed = now - m_lastTapTime;
				if (elapsed < 300000ULL && code == m_lastTapCode &&
				    (btn->m_desc.bits.attrFlags & 2U) != 0) {
					m_doubleTapActive = true;
					ImeUnitEvent dblEv;
					dblEv.type = code;
					dblEv.code = 0;
					dblEv.mode = 5;
					dblEv.option = 0;
					dblEv.state = 0;
					dblEv.flags = 0;
					listener->PushUnitEvent(&dblEv);
					portState->buttonCode = 0;
				} else {
					DispatchPress(listener, ev, code, 1);
					m_lastTapCode = code;
				}
				m_lastTapTime = now;
				portState->x = ev->x;
				portState->y = ev->y;
			}
		}
		break;

	case 0x1000C:
		if (portState->active) {
			SceUInt32 code = ImeFindButtonAtPoint(
				g_activePanel, static_cast<float>(ev->x),
				static_cast<float>(ev->y));
			if (code != 0) {
				if (m_doubleTapActive) {
					m_doubleTapActive = false;
				} else {
					ImeUnitEvent relEv;
					relEv.type = code;
					relEv.code = 0;
					relEv.mode = 2;
					relEv.option = 0;
					relEv.state = 0;
					relEv.flags = 0;
					listener->PushUnitEvent(&relEv);
					m_ports[ev->port].buttonCode = 0;
				}
			}
		} else {
			portState->active = true;
		}
		break;

	case 0x1000D:
		if (portState->active) {
			SceUInt32 code = ImeFindButtonAtPoint(
				g_activePanel, static_cast<float>(ev->x),
				static_cast<float>(ev->y));
			if (code != 0) {
				if (!m_doubleTapActive) {
					if (portState->buttonCode == code) {
						if ((ImeFindPanelButton(
							     g_activePanel,
							     static_cast<int>(code))
							     ->m_desc.bits.attrFlags &
						     4U) != 0) {
							if (portState->buttonCode == 0)
								portState->buttonCode = code;
							if (sceKernelGetProcessTimeWide() -
								    m_holdTimer >
							    40000ULL) {
								if (m_repeatCount > 10) {
									ImeUnitEvent repEv;
									repEv.type = code;
									repEv.code = 0;
									repEv.mode = 1;
									repEv.option = 0;
									repEv.state = 0;
									repEv.flags = 1;
									listener->PushUnitEvent(
										&repEv);
								}
								++m_repeatCount;
								m_holdTimer =
									sceKernelGetProcessTimeWide();
							}
						}
					} else {
						ImeButton *prevBtn = ImeFindPanelButton(
							g_activePanel,
							static_cast<int>(
								m_ports[ev->port].buttonCode));
						if (prevBtn != NULL) {
							ImeUnitEvent cancelEv;
							cancelEv.type = prevBtn->m_desc.keyCode;
							cancelEv.code = 0;
							cancelEv.mode = 4;
							cancelEv.option = 0;
							cancelEv.state = 0;
							cancelEv.flags = 0;
							listener->PushUnitEvent(&cancelEv);
						}
						m_ports[ev->port].buttonCode = 0;
						DispatchPress(listener, ev, code, 0);
					}
				}
			} else {
				ImeButton *prevBtn = ImeFindPanelButton(
					g_activePanel,
					static_cast<int>(m_ports[ev->port].buttonCode));
				if (prevBtn != NULL) {
					ImeUnitEvent cancelEv;
					cancelEv.type = prevBtn->m_desc.keyCode;
					cancelEv.code = 0;
					cancelEv.mode = 4;
					cancelEv.option = 0;
					cancelEv.state = 0;
					cancelEv.flags = 0;
					listener->PushUnitEvent(&cancelEv);
				}
				m_ports[ev->port].buttonCode = 0;
			}
		}
		break;

	case 0x1000F:
	case 0x10010:
		if (portState->active) {
			ImeGetCandidateView()->HideKeyPreview();
			ImeButton *prevBtn = ImeFindPanelButton(
				g_activePanel,
				static_cast<int>(m_ports[ev->port].buttonCode));
			if (prevBtn != NULL) {
				ImeUnitEvent cancelEv;
				cancelEv.type = prevBtn->m_desc.keyCode;
				cancelEv.code = 0;
				cancelEv.mode = 4;
				cancelEv.option = 0;
				cancelEv.state = 0;
				cancelEv.flags = 0;
				listener->PushUnitEvent(&cancelEv);
			}
			m_ports[ev->port].buttonCode = 0;
		} else {
			portState->active = true;
		}
		m_doubleTapActive = false;
		break;

	default:
		break;
	}
}
