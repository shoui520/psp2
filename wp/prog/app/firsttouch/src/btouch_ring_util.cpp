#include "wp_display_singleton.h"
#include "sh_heap.h"
#include "touch_sys.h"
#include "render_queue.h"
#include "app_scene.h"
#include "menu.h"

extern float g_backTouchFrameStep;

/* 0x8102e386 */
int wpBackTouchFrameToTick(int frame)
{
	return frame / static_cast<int>(g_backTouchFrameStep * 60.0f);
}

/* 0x8102e3b0 */
void wpBackTouchSetupMotion(float step)
{
	g_backTouchFrameStep = step;
}
