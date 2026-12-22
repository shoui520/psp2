/*
 * system_update_debug_detected_view.cpp: page_debug_detecting view
 * Covers 0x810cddc4..0x810cdfc4 (CEX).
 */
#include "system_update_debug_detected_view.h"
#include "../system_update_plugin_controller.h"
#include "../system_update_plugin_viewctrl.h"

using namespace paf;
using namespace paf::ui;

SystemUpdateDebugDetectedView *SystemUpdateDebugDetectedView::s_instance = NULL;

struct DebugSelectErrorEvent {
	IDParam id;
	int error;
	int detail;
};

SystemUpdateDebugDetectedView::SystemUpdateDebugDetectedView(
	Plugin *plugin, const IDParam &pageId, const Plugin::PageOpenParam &openParam)
	: WizardPage(plugin, pageId, openParam)
{
	s_instance = this;
}

SystemUpdateDebugDetectedView::~SystemUpdateDebugDetectedView()
{
	s_instance = NULL;
}

void SystemUpdateDebugDetectedView::OnInit(int32_t eventCode, Handler *handler, Event *event)
{
	(void)eventCode;
	(void)handler;
	(void)event;
	SystemUpdateViewCtrl::Instance()->SetupDebugListView(GetRoot());
}

int SystemUpdateDebugDetectedView::Close()
{
	return PageBase::Close();
}

void SystemUpdateDebugDetectedView::NotifySelectResult(int err, int detail)
{
	if (err != 0) {
		DebugSelectErrorEvent ev;
		ev.id = IDParam((uint32_t)0);
		ev.error = err;
		ev.detail = detail;
		NotifyPageEvent(7, ev.id);
	} else {
		IDParam id((uint32_t)0);
		NotifyPageEvent(5, id);
	}
}

void SystemUpdateDebugDetectedView::OnItemDecide(
	int eventId, Handler *handler, Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;
	SystemUpdateDebugDetectedView *view = s_instance;
	SystemUpdateResult res = SystemUpdateController::Instance()->OnDebugItemSelected(
		static_cast<Widget *>(handler));
	if (view != NULL)
		view->NotifySelectResult(res.error, res.detail);
}
