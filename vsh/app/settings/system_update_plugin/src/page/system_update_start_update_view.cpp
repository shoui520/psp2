/*
 * system_update_start_update_view.cpp: page_start_update view
 * Covers 0x810cf5dc..0x810cfba8 (CEX).
 */
#include "system_update_start_update_view.h"
#include "../system_update_plugin_controller.h"
#include <widget/w_text.h>

#define RCO_ID_TEXT_START_UPDATE	0x7AA84EF4u
#define RCO_ID_MSG_COM_UPDATE_CONF	0xF68F828Du

using namespace paf;
using namespace paf::ui;
using namespace paf::job;
using namespace paf::common;

SystemUpdateStartUpdateView::SystemUpdateStartUpdateView(
	Plugin *plugin, const IDParam &pageId, const Plugin::PageOpenParam &openParam)
	: WizardPage(plugin, pageId, openParam),
	  m_closed(false),
	  m_job()
{
}

SystemUpdateStartUpdateView::~SystemUpdateStartUpdateView()
{
}

void SystemUpdateStartUpdateView::OnInit(int32_t eventCode, Handler *handler, Event *event)
{
	(void)eventCode;
	(void)handler;
	(void)event;
	if (SystemUpdateController::Instance()->IsComMode()) {
		wstring msg(m_plugin->GetString(IDParam(RCO_ID_MSG_COM_UPDATE_CONF)));
		Widget *w = FindChild(IDParam(RCO_ID_TEXT_START_UPDATE), 0);
		if (w != NULL) {
			Text *t = w->IsInherit(Text::TypeName()) ? static_cast<Text *>(w) : NULL;
			if (t != NULL)
				t->SetString(msg);
		}
	}

	Widget *w = FindChild(IDParam(RCO_ID_TEXT_START_UPDATE), 0);
	if (w != NULL) {
		Text *t = w->IsInherit(Text::TypeName()) ? static_cast<Text *>(w) : NULL;
		if (t != NULL) {
			t->SetLayoutAttribute(graph::TextLayoutAttribute_LayoutOnly, true);
			t->AddEventListener(0x100004,
				new EventCBListener(OnTextResize, this), true);
		}
	}
}

int SystemUpdateStartUpdateView::Close()
{
	m_closed = true;
	return PageBase::Close();
}

void SystemUpdateStartUpdateView::SetDeferredJob(
	JobSlots *slots, SceUInt32 slotIndex, JobItem *job, JobQueue *queue)
{
	SharedPtr<JobItem> ptr(job);
	m_job = ptr;
	WizardPage::SetDeferredJob(slots, slotIndex, ptr, queue);
}

void SystemUpdateStartUpdateView::OnTextResize(
	int eventId, Handler *handler, Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	if (userData == NULL || handler == NULL)
		return;

	Widget *w = static_cast<Widget *>(handler);
	if (!w->IsInherit(Text::TypeName()))
		return;

	Text *t = static_cast<Text *>(w);
	math::v4 sz = *w->GetSize(0);
	uint32_t lineCount = 0;
	t->GetLineCount(lineCount);
	if (lineCount > 8) {
		sz = math::v4(sz.extract_x() + 140.0f, sz.extract_y(),
			      sz.extract_z(), sz.extract_w());
		w->SetSize(sz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	}
	t->SetLayoutAttribute(graph::TextLayoutAttribute_LayoutOnly, false);
	t->AddEventListener(0x100004, new EventCBListener(NULL, NULL), true);
}
