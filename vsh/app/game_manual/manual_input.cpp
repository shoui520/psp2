#include <stddef.h>
#include <scetypes.h>
#include <inputdevice/hidkeyboard.h>
#include <inputdevice/btrm.h>
#include <inputdevice/hidrm.h>
#include <inputdevice/pad.h>
#include <kernel/processmgr.h>
#include <rtc/rtc.h>
#include "manual_input.h"
#include "manual_viewer.h"

using namespace paf;

/* a held key repeats after this time, in microseconds, from its fourth period on */
#define MANUAL_KEY_REPEAT_TIME		80000
#define MANUAL_KEY_REPEAT_COUNT		3

/* the sticks: how far they count as pushed or let back, and how a held one repeats */
#define MANUAL_STICK_CENTER		128
#define MANUAL_STICK_LOW		91
#define MANUAL_STICK_HIGH		165
#define MANUAL_STICK_MAX		255
#define MANUAL_STICK_REPEAT_COUNT	18
#define MANUAL_STICK_REPEAT_Y		54000
#define MANUAL_STICK_REPEAT_X		40000

ManualPadListener::ManualPadListener(ManualViewer *viewer, const bool &focusEnabled)
	: InputListener(inputdevice::DEVICE_TYPE_PAD), m_viewer(viewer),
	  m_focusEnabled(focusEnabled), m_time(0), m_repeatCount(0), m_keys(0)
{
}

ManualPadListener::~ManualPadListener()
{
}

int32_t ManualPadListener::GetKeyEvent(const inputdevice::Data *data, uint32_t *keys)
{
	uint32_t now = data->m_pad_data->buttons & ~inputdevice::pad::Data::PAD_KEY_OPEN;
	uint32_t before = (data->m_pad_data_pre->buttons & ~inputdevice::pad::Data::PAD_KEY_OPEN) |
			  m_keys;
	int32_t event;

	/* no key of the pad's: the remote control's */
	if ((data->m_pad_data->buttons & 0x3F) == 0) {
		for (int32_t i = 0; i < inputdevice::hidkeyboard::Data::KEY_MAX; i++) {
			switch (data->m_keyboard_data->keycode[i]) {
			case inputdevice::hidkeyboard::Data::Keycode_Up:
				now |= inputdevice::pad::Data::PAD_UP;
				break;
			case inputdevice::hidkeyboard::Data::Keycode_Down:
				now |= inputdevice::pad::Data::PAD_DOWN;
				break;
			case inputdevice::hidkeyboard::Data::Keycode_Left:
				now |= inputdevice::pad::Data::PAD_LEFT;
				break;
			case inputdevice::hidkeyboard::Data::Keycode_Right:
				now |= inputdevice::pad::Data::PAD_RIGHT;
				break;
			case inputdevice::hidkeyboard::Data::Keycode_Return:
				now |= inputdevice::pad::Data::PAD_ENTER;
				break;
			case inputdevice::hidkeyboard::Data::Keycode_Escape:
				now |= inputdevice::pad::Data::PAD_ESCAPE;
				break;
			default:
				break;
			}
		}
	}

	m_keys = now;
	event = KEY_EVENT_NONE;
	if (now != 0) {
		if (now == before) {
			if (sceKernelGetProcessTimeWide() - m_time > MANUAL_KEY_REPEAT_TIME) {
				m_repeatCount++;
				m_time = sceKernelGetProcessTimeWide();
				if (m_repeatCount >= MANUAL_KEY_REPEAT_COUNT)
					event = KEY_EVENT_REPEAT;
			}
		} else {
			m_time = sceKernelGetProcessTimeWide();
			m_repeatCount = 0;
			event = KEY_EVENT_PRESS;
		}
	} else if (now != before) {
		m_repeatCount = 0;
		event = KEY_EVENT_RELEASE;
	}

	*keys = now;
	return event;
}

void ManualPadListener::OnUpdate(const inputdevice::Data *data)
{
	uint32_t keys = 0;

	switch (GetKeyEvent(data, &keys)) {
	case KEY_EVENT_PRESS:
		if (keys == inputdevice::pad::Data::PAD_UP) {
			if (m_viewer->m_footerShown == true || m_viewer->m_sliderShown == true ||
			    !m_focusEnabled)
				m_viewer->ScrollUp();
		} else if (keys == inputdevice::pad::Data::PAD_DOWN) {
			if (m_viewer->m_footerShown == true || m_viewer->m_sliderShown == true ||
			    !m_focusEnabled)
				m_viewer->ScrollDown();
		} else if (m_focusEnabled) {
			if (keys == inputdevice::pad::Data::PAD_MENU) {
				if (!m_viewer->m_sliderShown)
					m_viewer->ShowFooter(true);
			} else if (keys == inputdevice::pad::Data::PAD_ESCAPE) {
				if (m_viewer->m_footerShown)
					m_viewer->ShowFooter(true);
				if (m_viewer->m_sliderShown) {
					m_viewer->ShowFooter(false);
					m_viewer->ShowSlider(false);
				}
			} else if (keys == inputdevice::pad::Data::PAD_ENTER) {
				if (m_viewer->m_sliderShown) {
					m_viewer->ShowFooter(false);
					m_viewer->ShowSlider(false);
				}
			}
		} else if (keys == inputdevice::pad::Data::PAD_LEFT) {
			if (!m_viewer->m_footerShown && !m_viewer->m_sliderShown)
				m_viewer->ScrollLeft();
		} else if (keys == inputdevice::pad::Data::PAD_RIGHT) {
			if (!m_viewer->m_footerShown && !m_viewer->m_sliderShown)
				m_viewer->ScrollRight();
		}
		break;
	case KEY_EVENT_REPEAT:
		if (keys == inputdevice::pad::Data::PAD_UP) {
			if (m_viewer->m_footerShown == true || m_viewer->m_sliderShown == true ||
			    !m_focusEnabled)
				m_viewer->ScrollUp();
		} else if (keys == inputdevice::pad::Data::PAD_DOWN) {
			if (m_viewer->m_footerShown == true || m_viewer->m_sliderShown == true ||
			    !m_focusEnabled)
				m_viewer->ScrollDown();
		} else if (!m_focusEnabled) {
			if (keys == inputdevice::pad::Data::PAD_LEFT) {
				if (!m_viewer->m_footerShown && !m_viewer->m_sliderShown)
					m_viewer->ScrollLeft();
			} else if (keys == inputdevice::pad::Data::PAD_RIGHT) {
				if (!m_viewer->m_footerShown && !m_viewer->m_sliderShown)
					m_viewer->ScrollRight();
			}
		}
		break;
	}
}

ManualStickListener::ManualStickListener(ui::Environment *env, ManualViewer *viewer,
					 const bool &focusEnabled)
	: UIInputGestureListener(env), m_viewer(viewer), m_focusEnabled(focusEnabled),
	  m_upTime(0), m_downTime(0), m_rightTime(0), m_leftTime(0), m_upCount(0), m_downCount(0),
	  m_rightCount(0), m_leftCount(0)
{
	m_type = inputdevice::DEVICE_TYPE_ANALOG;
}

ManualStickListener::~ManualStickListener()
{
}

void ManualStickListener::OnUpdate(const inputdevice::Data *data)
{
	const inputdevice::pad::Data *pad = data->m_pad_data;
	const inputdevice::pad::Data *before = data->m_pad_data_pre;

	if (m_viewer->m_layout == MANUAL_LAYOUT_SINGLE) {
		/* the right stick zooms */
		if (pad->ry < MANUAL_STICK_LOW && pad->ry <= 0) {
			m_viewer->ZoomIn();
			return;
		}
		if (pad->ry > MANUAL_STICK_HIGH && pad->ry >= MANUAL_STICK_MAX) {
			m_viewer->ZoomOut();
			return;
		}

		/* the left one scrolls */
		if (pad->ly < MANUAL_STICK_LOW && pad->ly <= 0) {
			if (before->ly <= pad->ly) {
				m_upCount++;
				if (m_upCount == 1) {
					if (m_viewer->m_footerShown || m_viewer->m_sliderShown ||
					    !m_focusEnabled)
						m_viewer->ScrollUp();
				} else if (m_upCount > MANUAL_STICK_REPEAT_COUNT) {
					SceUInt64 time;

					rtc::GetCurrentTick(&time);
					if (m_upTime == 0)
						m_upTime = time;
					if (time - m_upTime > MANUAL_STICK_REPEAT_Y) {
						if (m_viewer->m_footerShown ||
						    m_viewer->m_sliderShown || !m_focusEnabled)
							m_viewer->ScrollUp();
						m_upTime = 0;
					}
				}
			}
			return;
		}
		if (pad->ly < MANUAL_STICK_CENTER && pad->ly > MANUAL_STICK_LOW) {
			m_upCount = 0;
			m_upTime = 0;
		}
		if (pad->ly > MANUAL_STICK_HIGH && pad->ly >= MANUAL_STICK_MAX) {
			if (before->ly <= pad->ly) {
				m_downCount++;
				if (m_downCount == 1) {
					if (m_viewer->m_footerShown || m_viewer->m_sliderShown ||
					    !m_focusEnabled)
						m_viewer->ScrollDown();
				} else if (m_downCount > MANUAL_STICK_REPEAT_COUNT) {
					SceUInt64 time;

					rtc::GetCurrentTick(&time);
					if (m_downTime == 0)
						m_downTime = time;
					if (time - m_downTime > MANUAL_STICK_REPEAT_Y) {
						if (m_viewer->m_footerShown ||
						    m_viewer->m_sliderShown || !m_focusEnabled)
							m_viewer->ScrollDown();
						m_downTime = 0;
					}
				}
			}
			return;
		}
		if (pad->ly > MANUAL_STICK_CENTER && pad->ly < MANUAL_STICK_HIGH) {
			m_downCount = 0;
			m_downTime = 0;
		}
	}

	if (pad->lx > MANUAL_STICK_HIGH && pad->lx >= MANUAL_STICK_MAX) {
		if (before->lx > pad->lx)
			return;
		m_rightCount++;
		if (m_rightCount == 1) {
			if (!m_viewer->m_footerShown && !m_viewer->m_sliderShown && !m_focusEnabled)
				m_viewer->ScrollRight();
			return;
		}
		if (m_rightCount > MANUAL_STICK_REPEAT_COUNT) {
			SceUInt64 time;

			rtc::GetCurrentTick(&time);
			if (m_rightTime == 0)
				m_rightTime = time;
			if (time - m_rightTime > MANUAL_STICK_REPEAT_X) {
				if (!m_viewer->m_footerShown && !m_viewer->m_sliderShown &&
				    !m_focusEnabled)
					m_viewer->ScrollRight();
				m_rightTime = 0;
				return;
			}
		}
	} else if (pad->lx > MANUAL_STICK_CENTER && pad->lx < MANUAL_STICK_HIGH) {
		m_rightCount = 0;
		m_rightTime = 0;
	}

	if (pad->lx < MANUAL_STICK_LOW && pad->lx <= 0) {
		if (before->lx > pad->lx)
			return;
		m_leftCount++;
		if (m_leftCount == 1) {
			if (!m_viewer->m_footerShown && !m_viewer->m_sliderShown && !m_focusEnabled)
				m_viewer->ScrollLeft();
		} else if (m_leftCount > MANUAL_STICK_REPEAT_COUNT) {
			SceUInt64 time;

			rtc::GetCurrentTick(&time);
			if (m_leftTime == 0)
				m_leftTime = time;
			if (time - m_leftTime > MANUAL_STICK_REPEAT_X) {
				if (!m_viewer->m_footerShown && !m_viewer->m_sliderShown &&
				    !m_focusEnabled)
					m_viewer->ScrollLeft();
				m_leftTime = 0;
			}
		}
	} else if (pad->lx < MANUAL_STICK_CENTER && pad->lx > MANUAL_STICK_LOW) {
		m_leftCount = 0;
		m_leftTime = 0;
	}
}
