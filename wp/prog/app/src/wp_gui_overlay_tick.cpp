#include "wp_neon_const.h"
#include <stddef.h>
#include <stdint.h>

struct WpGuiOverlayTickFields {
	int m_state;
	void *m_talkScript;
	int m_busy;
	int m_timer;
	uint32_t m_pendingEvent;
	uint8_t m_text[28];
	uint32_t m_textTail;
	uint32_t m_curLine;
	int m_curSlot;
	uint32_t m_cursorState[2];
	void *m_subA;
	void *m_inner;
	uint8_t m_slots[6 * 16];
	uint8_t m_pendingReset;
};

struct WpGuiOverlayInner;

extern void wpGuiOverlayInnerDraw(void *inner);
extern void wpGuiOverlayInnerTick(void *overlay);
extern void wpGuiOverlayInnerFinish(void *inner);
extern int wpGuiOverlayInnerGetTagOffset(WpGuiOverlayInner *inner);

/* 0x81070254 */
void wpGuiOverlayTick(void *overlayPtr)
{
	WpGuiOverlayTickFields *overlay = static_cast<WpGuiOverlayTickFields *>(overlayPtr);
	wpGuiOverlayInnerDraw(overlay->m_inner);
	wpGuiOverlayInnerTick(overlay);
	switch (overlay->m_state) {
	case 2:
		if (overlay->m_busy == 0) {
			overlay->m_state = 1;
			if (overlay->m_pendingReset != 0) {
				wpGuiOverlayInnerFinish(overlay->m_inner);
				overlay->m_pendingReset = 0;
			}
		}
		break;
	case 3:
	case 4:
		if (overlay->m_busy == 0)
			overlay->m_state = 1;
		break;
	case 6:
		if (overlay->m_busy == 0)
			overlay->m_state = 7;
		break;
	default:
		break;
	}
}

/* 0x810702be */
__attribute__((noinline)) int wpGuiOverlayTagCallback(void *overlayPtr)
{
	WpGuiOverlayTickFields *ov = static_cast<WpGuiOverlayTickFields *>(overlayPtr);
	return wpGuiOverlayInnerGetTagOffset(static_cast<WpGuiOverlayInner *>(ov->m_inner)) - 1;
}
