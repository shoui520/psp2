/*
 * initialsetup_page_base: base class for all 18 wizard pages — sub-page template map,
 * cross-fade switcher, message/busy sub-page builders, scroll/text layout helpers, and
 * async data-access job dispatch (0x8100ccb4..0x8100eb98).
 */
#include <stddef.h>
#include <stdint.h>
#include <common/shared_ptr.h>
#include <framework.h>
#include <job/job.h>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <timer/timer.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_box.h>
#include <widget/w_busyindicator.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include "initialsetup_plugin.h"

using namespace paf;

namespace {

const math::v2 kScreenSize(960.0f, 544.0f);
const math::v2 kPanelSize(760.0f, 430.0f);

class DataAccessJob : public job::JobItem {
public:
	DataAccessJob(InitialSetupPageBase *page, uint16_t jobId)
		: job::JobItem("dataAccessJob", NULL), m_jobId(jobId), m_page(page)
	{
	}
	virtual ~DataAccessJob()
	{
	}
	virtual int32_t Run()
	{
		return m_page->OnDataAccess(m_jobId);
	}
	virtual void Finish(int32_t result)
	{
		m_page->OnDataAccessComplete(m_jobId, result);
	}

	uint16_t m_jobId;
	InitialSetupPageBase *m_page;
};

} /* namespace */

InitialSetupPageBase::InitialSetupPageBase()
	: m_plane(NULL), m_closed(false), m_subPages(), m_currentSubPage()
{
}

InitialSetupPageBase::~InitialSetupPageBase()
{
}

void InitialSetupPageBase::AttachPlane(ui::Plane *plane)
{
	m_plane = plane;
	OnOpen();
}

void InitialSetupPageBase::Close()
{
	m_plane = NULL;
	m_closed = true;
	m_subPages.clear();
}

ui::Plane *InitialSetupPageBase::GetPlane()
{
	return m_plane;
}

bool InitialSetupPageBase::UseSlideAnim()
{
	return m_closed;
}

bool InitialSetupPageBase::EnableDrawTarget(ui::Widget *widget)
{
	widget->m_clip_mode = 1;
	return true;
}

void InitialSetupPageBase::ShrinkScrollBox(ui::Widget *widget)
{
	math::v4 size(*widget->GetSize(0));
	size.set_y(230.0f);
	widget->SetSize(size, new Timer(350.0f, 30), 0x10004, 2, 0.0f, NULL, NULL);
}

void InitialSetupPageBase::ExpandScrollBox(ui::Widget *widget)
{
	math::v4 size(*widget->GetSize(0));
	size.set_y(405.0f);
	widget->SetSize(size, new Timer(350.0f, 30), 0x10004, 2, 0.0f, NULL, NULL);
}

void InitialSetupPageBase::ScrollToTop(ui::Widget *scrollView, float offset, float duration)
{
	if (scrollView == NULL || !scrollView->IsInherit(ui::ScrollView::TypeName()))
		return;
	float viewHeight = scrollView->GetSize(1)->extract_y();
	if (scrollView->FindChild(IDParam(0xC0277F3Du), 0) == NULL)
		return;
	float boxHeight = scrollView->FindChild(IDParam(0xC0277F3Du), 0)->GetSize(0)->extract_y();
	if (boxHeight > viewHeight) {
		math::v2 pos(0.0f, (boxHeight - viewHeight) * 0.5f - offset);
		static_cast<ui::ScrollView *>(scrollView)
			->SetViewFocus(pos, new Timer(duration, 0), false, true);
	}
}

void InitialSetupPageBase::ScrollToBottom(ui::Widget *scrollView, float offset)
{
	if (scrollView == NULL || !scrollView->IsInherit(ui::ScrollView::TypeName()))
		return;
	float viewHeight = scrollView->GetSize(1)->extract_y();
	if (scrollView->FindChild(IDParam(0xC0277F3Du), 0) == NULL)
		return;
	float boxHeight = scrollView->FindChild(IDParam(0xC0277F3Du), 0)->GetSize(0)->extract_y();
	if (boxHeight > viewHeight) {
		math::v2 pos(0.0f, (boxHeight - viewHeight) * -0.5f + offset);
		static_cast<ui::ScrollView *>(scrollView)
			->SetViewFocus(pos, new Timer(200.0f, 0), false, true);
	}
}

void InitialSetupPageBase::EnqueueDataAccess(uint16_t jobId)
{
	common::SharedPtr<job::JobItem> item(new DataAccessJob(this, jobId));
	job::JobQueue::default_queue->Enqueue(item);
}

void InitialSetupPageBase::RegisterTitleAdjust(ui::Widget *widget)
{
	if (widget != NULL) {
		widget->AddEventListener(ui::Handler::CB_STATE_READY,
					 new ui::EventCBListener(OnTitleReadyCallback, this),
					 false);
	}
}

void InitialSetupPageBase::RegisterScaleToWidth(ui::Widget *widget, int32_t maxWidth)
{
	if (widget != NULL) {
		widget->AddEventListener(ui::Handler::CB_STATE_READY,
					 new ui::EventCBListener(OnScaleReadyCallback, this),
					 false);
		widget->m_user_data[0] = reinterpret_cast<void *>(maxWidth);
	}
}

void InitialSetupPageBase::FocusWidget(ui::Widget *widget)
{
	if (widget != NULL)
		widget->SetFocus(static_cast<ui::Widget::SetFocusInfo *>(NULL));
}

ui::Widget *InitialSetupPageBase::FindPageChild(const string &pageName,
						const IDParam &childId) const
{
	map<string, ui::Plane *>::iterator it = m_subPages.find(pageName);
	if (it != m_subPages.end())
		return it->second->FindChild(childId, 0);
	return NULL;
}

void InitialSetupPageBase::SwitchSubPage(const string &pageName)
{
	map<string, ui::Plane *>::iterator it = m_subPages.find(pageName);
	if (it == m_subPages.end())
		return;
	Timer *fadeInTimer = NULL;
	map<string, ui::Plane *>::iterator prevIt = m_subPages.find(m_currentSubPage);
	if (prevIt != m_subPages.end()) {
		prevIt->second->SetMetaAlpha(0.0f, new Timer(300.0f, 0), 0x10003, 0, 0.0f, NULL,
					     NULL);
		fadeInTimer = new Timer(500.0f, 0);
		ScePafMisc_CAABF0B0(127, 500.0f);
	}
	m_currentSubPage = pageName;
	ui::Plane *nextPlane = it->second;
	nextPlane->SetMetaAlpha(1.0f, fadeInTimer, 0x10003, 0, 0.0f, NULL, NULL);
	nextPlane->SetParent(nextPlane->m_parent, NULL, 6);
}

void InitialSetupPageBase::OpenSubPage(const string &pageName, const IDParam &templateId)
{
	if (m_subPages.find(pageName) != m_subPages.end())
		return;
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	ui::Plane *plane = new ui::Plane(m_plane, NULL);
	plane->SetSize(*m_plane->GetSize(0), NULL, 0x10004, 0, 0.0f, NULL, NULL);
	plane->SetColor(math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10001, 0, 0.0f, NULL, NULL);
	plane->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	Plugin::TemplateOpenParam param;
	plugin->TemplateOpen(plane, templateId, param);
	m_subPages.insert(pair<string, ui::Plane *>(pageName, plane));
}

void InitialSetupPageBase::ShowMessagePage(const string &pageName, const wstring &message,
					   int32_t buttonMode)
{
	IDParam templateId("");
	wstring btn0Text;
	wstring btn1Text;

	switch (buttonMode) {
	case 0:
		templateId.SetIDHash(0x0360765Au);
		break;
	case 1:
		templateId.SetIDHash(0x924F4764u);
		btn0Text = Framework::Instance()->GetCommonString(IDParam(0x805BECA6u));
		break;
	case 2:
		templateId.SetIDHash(0xB463C277u);
		btn0Text = Framework::Instance()->GetCommonString(IDParam(0x18A9DA04u));
		btn1Text = Framework::Instance()->GetCommonString(IDParam(0xA060AED9u));
		break;
	case 3:
		templateId.SetIDHash(0xB463C277u);
		btn0Text = Framework::Instance()->GetCommonString(IDParam(0x805BECA6u));
		btn1Text = Framework::Instance()->GetCommonString(IDParam(0xADCD9ADFu));
		break;
	default:
		return;
	}

	OpenSubPage(pageName, templateId);
	FindPageChild(pageName, IDParam(0x33B23E32u))->m_clip_mode = 1;

	ui::Box *box = NULL;
	if (FindPageChild(pageName, IDParam(0xC0277F3Du)) != NULL &&
	    FindPageChild(pageName, IDParam(0xC0277F3Du))->IsInherit(ui::Box::TypeName())) {
		box = static_cast<ui::Box *>(FindPageChild(pageName, IDParam(0xC0277F3Du)));
	}
	if (box != NULL) {
		if (box->m_hold_count <= 0)
			box->ChangeState(box->CheckState(), -1);
		if (box->m_state != 0) {
			box->m_user_data[0] = FindPageChild(pageName, IDParam(0x33B23E32u));
			box->AddEventListener(
				ui::Handler::CB_STATE_READY,
				new ui::EventCBListener(OnScrollBoxReadyCallback, this), false);
		} else {
			ScrollToTop(FindPageChild(pageName, IDParam(0x33B23E32u)), 0.0f, 0.0f);
		}
	}

	SwitchSubPage(pageName);

	ui::Text *text = NULL;
	if (FindPageChild(pageName, IDParam(0x7CE4CCE7u)) != NULL &&
	    FindPageChild(pageName, IDParam(0x7CE4CCE7u))->IsInherit(ui::Text::TypeName())) {
		text = static_cast<ui::Text *>(FindPageChild(pageName, IDParam(0x7CE4CCE7u)));
	}
	if (text != NULL)
		text->SetString(message);

	ui::Button *btn0 = NULL;
	if (FindPageChild(pageName, IDParam(0x3345F1B5u)) != NULL &&
	    FindPageChild(pageName, IDParam(0x3345F1B5u))->IsInherit(ui::Button::TypeName())) {
		btn0 = static_cast<ui::Button *>(FindPageChild(pageName, IDParam(0x3345F1B5u)));
	}
	if (btn0 != NULL) {
		btn0->SetString(btn0Text);
		btn0->AddEventListener(0x10000008,
				       new ui::EventCBListener(OnDialogButtonCallback, this),
				       true);
		btn0->SetFocus(static_cast<ui::Widget::SetFocusInfo *>(NULL));
	}

	ui::Button *btn1 = NULL;
	if (FindPageChild(pageName, IDParam(0x3A32E826u)) != NULL &&
	    FindPageChild(pageName, IDParam(0x3A32E826u))->IsInherit(ui::Button::TypeName())) {
		btn1 = static_cast<ui::Button *>(FindPageChild(pageName, IDParam(0x3A32E826u)));
	}
	if (btn1 != NULL) {
		btn1->SetString(btn1Text);
		btn1->AddEventListener(0x10000008,
				       new ui::EventCBListener(OnDialogButtonCallback, this),
				       true);
		btn1->EnableEvent(0x10);
		ScePafWidget_21125870(btn1, 0x20);
	}
}

void InitialSetupPageBase::ShowBusyPage(const wstring &message)
{
	string pageName("busy_page");
	OpenSubPage(pageName, IDParam(0x9A49030Au));
	SwitchSubPage(pageName);

	ui::Text *text = NULL;
	if (FindPageChild(pageName, IDParam(0x6341EB91u)) != NULL &&
	    FindPageChild(pageName, IDParam(0x6341EB91u))->IsInherit(ui::Text::TypeName())) {
		text = static_cast<ui::Text *>(FindPageChild(pageName, IDParam(0x6341EB91u)));
	}
	if (text != NULL)
		text->SetString(message);

	ui::BusyIndicator *busy = NULL;
	if (FindPageChild(pageName, IDParam(0x531E99E7u)) != NULL &&
	    FindPageChild(pageName, IDParam(0x531E99E7u))
		    ->IsInherit(ui::BusyIndicator::TypeName())) {
		busy = static_cast<ui::BusyIndicator *>(
			FindPageChild(pageName, IDParam(0x531E99E7u)));
	}
	if (busy != NULL)
		busy->Start();
}

void InitialSetupPageBase::OnTitleReadyCallback(int32_t eventId, ui::Handler *handler,
						ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)event;
	(void)userdata;
	ui::Widget *w = static_cast<ui::Widget *>(handler);
	if (w == NULL || !w->IsInherit(ui::Text::TypeName()))
		return;
	ui::Text *text = static_cast<ui::Text *>(w);
	if (text->GetSize(0)->extract_x() > 660.0f) {
		text->SetAdjust(0, text->m_adjust_y, text->m_adjust_z);
		math::v4 size(*text->GetSize(0));
		size.set_x(660.0f);
		text->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		text->SetLayoutAttribute(graph::TextLayoutAttribute(13), true);
	}
	uint32_t lineCount = 0;
	text->GetLineCount(lineCount);
	if (lineCount > 1) {
		ui::Widget *parent = text->m_parent;
		ui::Plane *bg = NULL;
		if (parent->FindChild(IDParam(0xB4222594u), 0) != NULL &&
		    parent->FindChild(IDParam(0xB4222594u), 0)->IsInherit(ui::Plane::TypeName())) {
			bg = static_cast<ui::Plane *>(parent->FindChild(IDParam(0xB4222594u), 0));
		}
		if (bg != NULL) {
			float linePitch = 0.0f;
			text->GetLayoutAttribute(graph::TextLayoutAttribute(5), linePitch);
			float newHeight =
				bg->GetSize(0)->extract_y() - linePitch * static_cast<float>(lineCount - 1);
			math::v4 bgSize(*bg->GetSize(0));
			bgSize.set_y(newHeight);
			bg->SetSize(bgSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		}
	}
}

void InitialSetupPageBase::OnScaleReadyCallback(int32_t eventId, ui::Handler *handler,
						ui::Event *event, void *userdata)
{
	(void)event;
	ui::Widget *w = static_cast<ui::Widget *>(handler);
	if (w != NULL) {
		float maxWidth = static_cast<float>(reinterpret_cast<int32_t>(w->m_user_data[0]));
		if (w->GetSize(0)->extract_x() > maxWidth) {
			float sx = maxWidth / w->GetSize(0)->extract_x();
			w->SetScale(math::v4(sx, 1.0f, 1.0f, 0.0f), NULL, 0x10005, 0, 0.0f, NULL,
				    NULL);
		}
		w->DeleteEventCallback(eventId, OnScaleReadyCallback, userdata);
	}
}

void InitialSetupPageBase::OnDialogButtonCallback(int32_t eventId, ui::Handler *handler,
						  ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)event;
	InitialSetupPageBase *self = static_cast<InitialSetupPageBase *>(userdata);
	if (self != NULL) {
		ui::Widget *w = static_cast<ui::Widget *>(handler);
		uint32_t hash = w->m_name.GetIDHash();
		if (hash == 0x3345F1B5u)
			self->OnDialogButton(self->m_currentSubPage, 0);
		else if (hash == 0x3A32E826u)
			self->OnDialogButton(self->m_currentSubPage, 1);
	}
}

void InitialSetupPageBase::OnScrollBoxReadyCallback(int32_t eventId, ui::Handler *handler,
						    ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)event;
	ui::Widget *w = static_cast<ui::Widget *>(handler);
	w->DeleteEventCallback(ui::Handler::CB_STATE_READY, OnScrollBoxReadyCallback, NULL);
	ui::Widget *scrollView = static_cast<ui::Widget *>(w->m_user_data[0]);
	InitialSetupPageBase *self = static_cast<InitialSetupPageBase *>(userdata);
	if (scrollView != NULL && self != NULL)
		self->ScrollToTop(scrollView, 0.0f, 0.0f);
}
