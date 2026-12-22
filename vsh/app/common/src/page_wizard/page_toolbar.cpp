/*
 * PageToolbar implementation (vsh/app/common/src/page_wizard/page_toolbar.cpp).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <math/math.h>
#include <plugin.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_button.h>
#include <widget/w_button_base.h>
#include "page_toolbar.h"

using namespace paf;

namespace {

static const math::v4 s_hiddenPos(0.0f, -272.0f, 0.0f, 0.0f);

static ui::Button *findToolbarButton(ui::Widget *parent, const IDParam &toolbarId,
				     const IDParam &buttonId)
{
	if (parent == NULL)
		return NULL;
	ui::Widget *toolbar = parent->FindChild(toolbarId, 2);
	if (toolbar == NULL)
		return NULL;
	if (toolbar->FindChild(buttonId, 0) == NULL)
		return NULL;
	ui::Widget *child = toolbar->FindChild(buttonId, 0);
	if (!child->IsInherit(ui::Button::TypeName()))
		return NULL;
	return static_cast<ui::Button *>(toolbar->FindChild(buttonId, 0));
}

} // namespace

PageToolbar::PageToolbar(Plugin *plugin, const IDParam &templateId, const IDParam &toolbarId)
	: PageObservable(),
	  m_plugin(plugin),
	  m_templateId(templateId),
	  m_toolbarId(toolbarId),
	  m_parent(NULL),
	  m_flags(0)
{
}

PageToolbar::~PageToolbar()
{
}

int PageToolbar::Create(ui::Widget *parent)
{
	m_flags = 0;
	Plugin::TemplateOpenParam param;
	int ret = m_plugin->TemplateOpen(parent, m_templateId, param);
	if (ret == 0)
		m_parent = parent;
	return ret;
}

void PageToolbar::AddButton(const IDParam &buttonId)
{
	ui::Button *btn = findToolbarButton(m_parent, m_toolbarId, buttonId);
	if (btn != NULL)
		btn->AddEventCallback(ui::ButtonBase::CB_BTN_DECIDE, ButtonCallback, this);
}

void PageToolbar::SetButtonKey(const IDParam &buttonId, uint32_t key)
{
	ui::Button *btn = findToolbarButton(m_parent, m_toolbarId, buttonId);
	if (btn != NULL)
		ScePafWidget_21125870(btn, key);
}

void PageToolbar::SetButtonFocus(const IDParam &buttonId, int32_t direction,
				 const IDParam &targetId)
{
	ui::Button *btn = findToolbarButton(m_parent, m_toolbarId, buttonId);
	if (btn != NULL)
		btn->SetFocusDirection(direction, targetId);
}

void PageToolbar::SetButtonFocusable(const IDParam &buttonId, bool focusable)
{
	ui::Button *btn = findToolbarButton(m_parent, m_toolbarId, buttonId);
	if (btn != NULL) {
		btn->EnableFocusEvent(focusable);
		if (!focusable)
			btn->ReleaseFocus();
	}
}

void PageToolbar::Show()
{
	if ((m_flags & 1u) != 0)
		return;
	if (m_parent != NULL) {
		ui::Widget *toolbar = m_parent->FindChild(m_toolbarId, 0);
		if (toolbar != NULL) {
			math::v4 size = *toolbar->GetSize(0);
			math::v4 pos = s_hiddenPos + math::v4(0.0f, size.extract_y(), 0.0f, 0.0f);
			toolbar->SetPos(pos, new Timer(200.0f), ui::Widget::ANIM_MOVE, 0,
					0.0f, NULL, NULL);
			toolbar->Show(new Timer(200.0f), NULL, 0.0f);
		}
	}
	m_flags |= 1u;
}

void PageToolbar::Hide()
{
	if ((m_flags & 1u) == 0)
		return;
	if (m_parent != NULL) {
		ui::Widget *toolbar = m_parent->FindChild(m_toolbarId, 0);
		if (toolbar != NULL) {
			toolbar->SetPos(s_hiddenPos, new Timer(200.0f), ui::Widget::ANIM_MOVE, 0,
					0.0f, NULL, NULL);
			toolbar->Hide(0xff, new Timer(200.0f), NULL, 0.0f);
		}
	}
	m_flags &= ~1u;
}

void PageToolbar::EnableButton(const IDParam &buttonId)
{
	ui::Button *btn = findToolbarButton(m_parent, m_toolbarId, buttonId);
	if (btn != NULL)
		btn->Enable(false);
}

void PageToolbar::DisableButton(const IDParam &buttonId)
{
	ui::Button *btn = findToolbarButton(m_parent, m_toolbarId, buttonId);
	if (btn != NULL)
		btn->Disable(false);
}

void PageToolbar::ShowButton(const IDParam &buttonId)
{
	ui::Button *btn = findToolbarButton(m_parent, m_toolbarId, buttonId);
	if (btn != NULL)
		btn->Show(NULL, NULL, 0.0f);
}

void PageToolbar::HideButton(const IDParam &buttonId)
{
	ui::Button *btn = findToolbarButton(m_parent, m_toolbarId, buttonId);
	if (btn != NULL)
		btn->Hide(0xff, NULL, NULL, 0.0f);
}

void PageToolbar::OnButtonPressed(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
	(void)eventCode;
	(void)event;
	if (handler == NULL)
		return;
	IDParam id("");
	id = static_cast<ui::Widget *>(handler)->m_name;
	NotifyObservers(0, id);
}

void PageToolbar::ButtonCallback(int32_t eventCode, ui::Handler *handler, ui::Event *event,
				 void *userContext)
{
	static_cast<PageToolbar *>(userContext)->OnButtonPressed(eventCode, handler, event);
}

#ifdef PAGE_WIZARD_SETTINGS_EXTRA
void PageObservable::AddObserver(PageObserver *observer)
{
	m_observers.push_back(observer);
}

void PageObservable::RemoveObserver(PageObserver *observer)
{
	for (list<PageObserver *>::iterator it = m_observers.begin(); it != m_observers.end(); ++it) {
		if (*it == observer) {
			m_observers.erase(it);
			break;
		}
	}
}

const wchar_t *PageBase::GetString(const IDParam &strId)
{
	if (m_plugin != NULL)
		return m_plugin->GetString(strId);
	return L"";
}

void PageBase::AddButtonCallback(const IDParam &childId)
{
	ui::Scene *scene;
	ui::Widget *child;

	if (m_plugin != NULL && (scene = m_plugin->PageRoot(m_pageId)) != NULL &&
	    (child = scene->FindChild(childId, 0)) != NULL)
		child->AddEventCallback(ui::ButtonBase::CB_BTN_DECIDE, DecideCallback, this);
}

void PageBase::SetButtonKey(const IDParam &childId, uint32_t key)
{
	ui::Scene *scene;
	ui::Widget *child;

	if (m_plugin != NULL && (scene = m_plugin->PageRoot(m_pageId)) != NULL &&
	    (child = scene->FindChild(childId, 0)) != NULL)
		ScePafWidget_21125870(child, key);
}

void PageBase::SetTimer(const IDParam &childId, int16_t timerId, float timeout)
{
	ui::Scene *scene;
	ui::Widget *child;

	if (m_plugin != NULL && (scene = m_plugin->PageRoot(m_pageId)) != NULL &&
	    (child = scene->FindChild(childId, 0)) != NULL)
		child->SetTimerListener(0x02000000 | (uint16_t)timerId, timeout,
					new ui::EventCBListener(TimerCallback, this));
}

void PageBase::KillTimer(const IDParam &childId, int16_t timerId)
{
	ui::Scene *scene;
	ui::Widget *child;

	if (m_plugin != NULL && (scene = m_plugin->PageRoot(m_pageId)) != NULL &&
	    (child = scene->FindChild(childId, 0)) != NULL)
		child->KillTimer(0x02000000 | (uint16_t)timerId);
}

void PageBase::DecideCallback(int32_t eventCode, ui::Handler *handler, ui::Event *event,
			      void *userContext)
{
	if (userContext != NULL)
		static_cast<PageBase *>(userContext)->OnDecide(eventCode, handler, event);
}

void PageBase::TimerCallback(int32_t eventCode, ui::Handler *handler, ui::Event *event,
			     void *userContext)
{
	if (userContext != NULL)
		static_cast<PageBase *>(userContext)->OnCancel(eventCode, handler, event);
}

paf::ui::Scene *PageWizard::GetForegroundScene()
{
	return m_foregroundScene;
}

void WizardPage::SetDeferredJob(common::JobSlots *slots, int32_t slotIndex,
				common::SharedPtr<job::JobItem> job, job::JobQueue *queue)
{
	m_jobSlots = slots;
	m_jobSlotIndex = slotIndex;
	m_deferredJob = job;
	if (queue == NULL)
		queue = job::JobQueue::default_queue;
	m_jobQueue = queue;
}

void WizardPage::NotifyPageEvent(int32_t eventCode, const IDParam &pageId)
{
	NotifyObservers(eventCode, pageId);
}
#endif
