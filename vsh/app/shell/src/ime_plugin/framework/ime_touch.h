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

	void HandleTouchEvent(ImeUnitEventListener *listener, const ImeTouchInputEvent *ev)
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
					    ((btn->m_desc.flags >> 16) & 2U) != 0) {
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
						portState->buttonCode = 0;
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
							ImeButton *btn = ImeFindPanelButton(
								g_activePanel,
								static_cast<int>(code));
							if (((btn->m_desc.flags >> 16) & 4U) != 0) {
								if (portState->buttonCode == 0)
									portState->buttonCode = code;
								if (sceKernelGetProcessTimeWide() - m_holdTimer > 40000ULL) {
									if (m_repeatCount > 10) {
										ImeUnitEvent repEv;
										repEv.type = code;
										repEv.code = 0;
										repEv.mode = 1;
										repEv.option = 0;
										repEv.state = 0;
										repEv.flags = 1;
										listener->PushUnitEvent(&repEv);
									}
									++m_repeatCount;
									m_holdTimer = sceKernelGetProcessTimeWide();
								}
							}
						} else {
							ImeButton *prevBtn = ImeFindPanelButton(
								g_activePanel,
								static_cast<int>(portState->buttonCode));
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
							portState->buttonCode = 0;
							DispatchPress(listener, ev, code, 0);
						}
					}
				} else {
					ImeButton *prevBtn = ImeFindPanelButton(
						g_activePanel,
						static_cast<int>(portState->buttonCode));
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
					portState->buttonCode = 0;
				}
			}
			break;

		case 0x1000F:
		case 0x10010:
			if (portState->active) {
				ImeCandidateView *cand = ImeCandidateView::GetInstance();
				cand->HideKeyPreview();
				ImeButton *prevBtn = ImeFindPanelButton(
					g_activePanel,
					static_cast<int>(portState->buttonCode));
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
				portState->buttonCode = 0;
			} else {
				portState->active = true;
			}
			m_doubleTapActive = false;
			break;

		default:
			break;
		}
	}

	SceUInt64 m_lastTapTime;
	bool m_doubleTapActive;
	SceUInt32 m_lastTapCode;
	SceUInt64 m_holdTimer;
	uint32_t m_repeatCount;
	ImeTouchPortState m_ports[2];
};

extern ImeTouchTracker g_touchTracker;

#endif
