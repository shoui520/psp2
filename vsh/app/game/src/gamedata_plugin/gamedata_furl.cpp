#include "gamedata_plugin.h"

#include <stdio.h>
#include <inputdevice/inputdevice.h>
#include <timer/timer.h>
#include <widget/core/animlistener.h>

extern "C" {
int sce_paf_snprintf(char *dst, unsigned int max, const char *fmt, ...);
}

GameDataFurlManager *g_furlMgr = NULL;

/* 0x81035750 */
static void OnFurlPopAnimFinish(paf::Timer *timer, paf::ui::AnimListener *listener,
				void *, void *, void *)
{
	(void)timer;
	if (listener != NULL && listener->m_widget != NULL)
		listener->m_widget->DestroyWidget();
}

/* 0x810354E0 */
void gamedataFurlSetTitleWidget(GameDataFurlManager *mgr, paf::ui::Widget *widget)
{
	ScePafMisc_CAABF0B0(127, 200.0f);
	if (widget != NULL) {
		widget->SetMetaAlpha(0.0f, NULL, 0x00010003, 0, 0.0f, NULL, NULL);
		paf::Timer *timer = new paf::Timer(200.0f, 0, 0, -1, NULL);
		widget->SetMetaAlpha(1.0f, timer, 0x00010003, 0, 0.0f, NULL, NULL);
		mgr->stack.Push(widget);
	}
}

/* 0x8103559C */
void gamedataFurlPop(GameDataFurlManager *mgr)
{
	if (mgr->isPopping)
		return;

	ScePafMisc_CAABF0B0(127, 200.0f);
	if (mgr->onPopCallback != NULL)
		mgr->onPopCallback(&mgr->stack, mgr->onPopUserData);

	paf::ui::Widget *widget = mgr->stack.Pop();
	if (widget != NULL) {
		typedef void (*WidgetPopCallback)(void);
		WidgetPopCallback popCb =
			reinterpret_cast<WidgetPopCallback>(widget->m_user_data[0]);
		if (popCb != NULL)
			popCb();

		paf::Timer *timer = new paf::Timer(200.0f, 0, 0, -1, NULL);
		widget->SetMetaAlpha(0.0f, timer, 0x00010003, 0, 0.0f,
				     OnFurlPopAnimFinish, NULL);
	}
}

/* 0x8103565C */
void gamedataFurlSetCallback(GameDataFurlManager *mgr, FurlStackNotifyCallback cb, void *userData)
{
	mgr->onPopCallback = cb;
	mgr->onPopUserData = userData;
}

/* 0x81035662 */
paf::string gamedataFurlMakeListId(GameDataFurlManager *mgr)
{
	char buf[128];
	sce_paf_snprintf(buf, sizeof(buf), "view_%p_%p_%p_%u",
			 mgr->plugin, mgr->page, mgr, mgr->stack.GetCount());
	return paf::string(buf);
}

/* 0x810356DC */
void gamedataFurlCreate(paf::Plugin *plugin, paf::ui::Scene *page)
{
	if (g_furlMgr == NULL)
		g_furlMgr = new GameDataFurlManager(plugin, page);
}

/* 0x81035722 */
void gamedataFurlDestroy(void)
{
	if (g_furlMgr != NULL) {
		delete g_furlMgr;
		g_furlMgr = NULL;
	}
}
