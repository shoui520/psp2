#include "sh_heap.h"
#define WP_NO_STATIC_SINGLETONS
#include "menu.h"

struct SndSys {
	int playByName(const char *name, int flag);
};
extern SndSys g_charaSndSysStorage;

/* 0x81044698 */
void WpMenuTouchMeView::update(float dt)
{
	(void)dt;
	if (m_mode != 4) {
		switch (m_mode) {
		case 3:
			if (m_triggered != 0u) {
				m_mode = 4;
				m_triggered = 0u;
				CharaObject::setPendingModeTwo();
			}
			break;
		case 2:
			if (m_triggered != 0u) {
				wpCharaMotPlayByName(&m_motion, "loop", 1, -1);
				m_triggered = 0u;
			} else if (wpCharaMotIsPlaying(&m_motion) != 0) {
				if (m_soundTimer > 0) {
					m_soundTimer--;
					if (m_soundTimer == 0 && m_ready != 0u)
						g_charaSndSysStorage.playByName("TOP_FINGER_ICON", 1);
				}
			} else {
				wpCharaMotPlayByName(&m_motion, "loop", 1, -1);
				m_soundTimer = 60;
			}
			break;
		case 0:
			if (m_triggered != 0u) {
				CharaObject::setPendingModeReset();
				wpCharaMotPlayByName(&m_motion, "in", 1, -1);
				m_triggered = 0u;
			} else if (wpCharaMotIsPlaying(&m_motion) == 0 && m_mode != 2) {
				m_triggered = 1u;
				m_mode = 2;
			}
			break;
		default:
			break;
		}
	}
	CharaObject::update(0.0f);
}

/* 0x810447b0 */
void WpMenuTouchMeView::render(int variant)
{
	CharaObject::render(variant);
}

/* 0x810447b8 */
CharaObject *WpMenuTouchMeView::setPendingModeReset()
{
	CharaObject::setPendingModeReset();
	if (m_mode != 0) {
		m_triggered = 1;
		m_mode = 0;
	}
	return this;
}

/* 0x810447d8 */
CharaObject *WpMenuTouchMeView::setPendingModeTwo()
{
	if (m_mode != 3) {
		m_triggered = 1;
		m_mode = 3;
	}
	return this;
}
