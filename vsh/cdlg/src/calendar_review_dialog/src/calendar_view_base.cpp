/*
 * CalendarViewBase: common subview base class for ScheduleListView,
 * ScheduleDetailView, and CalendarSelectView (0x8100a438..0x8100a860).
 */
#include <stddef.h>
#include <plugin.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/event.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include "cal_ui_const.h"
#include "calendar_review_dialog_plugin.h"

using namespace paf;

static const char kCalendarViewBaseTypeName[] = "calendar_view_base";

const char *CalendarViewBase::TypeName()
{
	return kCalendarViewBaseTypeName;
}

bool CalendarViewBase::IsTypeOf(const char *name) const
{
	return name == kCalendarViewBaseTypeName;
}

const char *CalendarViewBase::GetTypeName() const
{
	return kCalendarViewBaseTypeName;
}

CalendarViewBase::CalendarViewBase(Plugin *plugin)
	: m_plugin(plugin), m_root(NULL)
{
}

CalendarViewBase::~CalendarViewBase()
{
}

void CalendarViewBase::Show(float timeMs, float delayMs)
{
	if (m_root == NULL)
		return;
	if (timeMs <= 0.0f && delayMs <= 0.0f) {
		m_root->Show(0xFF, NULL, NULL, 0.0f);
	} else {
		paf::Timer *timer = new paf::Timer(timeMs, 0, 0, -1, 0);
		m_root->Show(0xFF, timer, NULL, delayMs);
	}
}

void CalendarViewBase::Hide(float timeMs, float delayMs)
{
	if (m_root != NULL)
		m_root->Hide(timeMs, delayMs);
}

bool CalendarViewBase::IsCreated() const
{
	return m_root != NULL;
}

ui::Widget *CalendarViewBase::GetRoot() const
{
	return m_root;
}

ui::Widget *CalendarViewBase::FindChild(const IDParam &id, int32_t opt)
{
	if (m_root != NULL)
		return m_root->FindChild(id, opt);
	return NULL;
}

void CalendarViewBase::AttachDecideHandler(ui::Widget *widget)
{
	if (widget == NULL)
		return;
	if (widget->m_map_e_listener.find(ui::ButtonBase::CB_BTN_DECIDE) ==
	    widget->m_map_e_listener.end())
		widget->AddEventCallback(ui::ButtonBase::CB_BTN_DECIDE, DecideCB, this);
}

void CalendarViewBase::AttachItemDecideHandler(ui::Widget *widget)
{
	if (widget == NULL)
		return;
	if (widget->m_map_e_listener.find(ui::ButtonBase::CB_BTN_DECIDE) ==
	    widget->m_map_e_listener.end())
		widget->AddEventCallback(ui::ButtonBase::CB_BTN_DECIDE, ItemDecideCB, this);
}

int CalendarViewBase::OpenTemplate(ui::Widget *parent, const IDParam &tmplId,
				   const IDParam &rootId)
{
	int ret = 0;

	if (m_root == NULL) {
		Plugin::TemplateOpenParam param;
		ret = m_plugin->TemplateOpen(parent, tmplId, param);
		if (ret == 0)
			m_root = parent->FindChild(rootId, 2);
	}
	return ret;
}

int CalendarViewBase::CloseTemplate()
{
	if (m_root != NULL)
		m_root->DestroyWidget();
	m_root = NULL;
	return 0;
}

void CalendarViewBase::OnDecide(int32_t type, ui::Handler *self, ui::Event *e)
{
	(void)type;
	(void)self;
	(void)e;
}

void CalendarViewBase::OnItemDecide(int32_t type, ui::Handler *self, ui::Event *e)
{
	(void)type;
	(void)self;
	(void)e;
}

void CalendarViewBase::OnUnused()
{
}

void CalendarViewBase::DecideCB(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	CalendarViewBase *view = static_cast<CalendarViewBase *>(userdata);
	if (view != NULL)
		view->OnDecide(type, self, e);
}

void CalendarViewBase::ItemDecideCB(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	CalendarViewBase *view = static_cast<CalendarViewBase *>(userdata);
	if (view != NULL)
		view->OnItemDecide(type, self, e);
}
