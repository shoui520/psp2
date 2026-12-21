#include "wp_neon_const.h"
#include "wp_gui_widgets.h"
#include <list>
#include <new>
#include <stdint.h>

struct WpGuiOverlayTextObj {
	std::list<void *, WpGuiAllocator<void *> > m_listA;
	std::list<void *, WpGuiAllocator<void *> > m_listB;
	float m_interval;
	uint8_t m_flagA;
	uint8_t m_flagB;
};

/* 0x81073e08 */
__attribute__((noinline)) void *wpGuiOverlayTextObjInit(void *mem)
{
	WpGuiOverlayTextObj *obj = new (mem) WpGuiOverlayTextObj();
	obj->m_flagA = 0;
	obj->m_interval = 240.0f;
	obj->m_flagB = 0;
	return obj;
}
