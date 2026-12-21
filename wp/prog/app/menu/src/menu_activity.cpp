#include "wp_display_singleton.h"
#include "sh_heap.h"
#include "render_queue.h"
#define WP_NO_STATIC_SINGLETONS
#include "menu.h"

/* 0x8103ed3e */
__attribute__((noinline)) void WpAppMenu::activateHover()
{
	m_activeView.setPendingModeReset();
}

/* 0x8103ed50 */
__attribute__((noinline)) void WpAppMenu::setHoverCursor(float x, float y)
{
	m_activeView.m_position.x = (x + 28.0f) - 480.0f;
	m_activeView.m_position.y = 272.0f - (y + 28.0f);
	m_activeView.m_position.z = 0.0f;
}
