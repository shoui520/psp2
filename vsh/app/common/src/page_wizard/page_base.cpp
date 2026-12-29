/*
 * PageWizard's page classes: the observer list a page notifies and the base every page derives
 * from. Sony's build compiles them apart from the wizard (no call from page_wizard.cpp is
 * inlined: WizardPage calls the base-object constructors and destructors, the wizard GetID and
 * GetRoot).
 */

#include <stddef.h>
#include <stdint.h>
#include <std/new>
#include <plugin.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#ifdef PAGE_BASE_INPUT_EVENTS
#include <widget/w_button_base.h>
#endif
#include "page_wizard.h"
#ifdef LSDB_CM_EXTRA
#include <livespace_db/lsdb_keys.h>
#endif

using namespace paf;

PageObserver::~PageObserver()
{
}

PageObservable::PageObservable() : m_notifying(false)
{
}

#ifdef PAF_BUILD_2014
__attribute__((noinline))
#endif
PageObservable::~PageObservable()
{
}

void PageObservable::NotifyObservers(int32_t eventCode, const IDParam &pageId)
{
	list<PageObserver *> snapshot(m_observers);

	for (list<PageObserver *>::iterator it = snapshot.begin(); it != snapshot.end(); ++it)
		(*it)->OnPageNotify(this, eventCode, pageId);
}

PageBase::PageBase(Plugin *plugin, const IDParam &pageId, const Plugin::PageOpenParam &openParam)
	: m_plugin(plugin), m_pageId(pageId), m_openParam(openParam)
{
}

#ifdef PAF_BUILD_2014
__attribute__((noinline))
#endif
PageBase::~PageBase()
{
}

int PageBase::OnCreate()
{
	return 0;
}

int PageBase::OnDestroy()
{
	return 0;
}

int PageBase::Open()
{
	ui::Scene *scene = m_plugin->PageOpen(m_pageId, m_openParam);

	if (scene != NULL) {
		scene->AddEventCallback(ui::Handler::CB_STATE_INIT, InitCallback, this);
		scene->AddEventCallback(ui::Scene::CB_SCENE_ACTIVATE, ActivateCallback, this);
		scene->AddEventCallback(ui::Scene::CB_SCENE_INACTIVATE, InactivateCallback, this);
	}
	return 0;
}

int PageBase::Close()
{
	m_plugin->PageClose(m_pageId, Plugin::PageCloseParam());
	return 0;
}

int PageBase::Activate()
{
	m_plugin->PageActivate(m_pageId);
	return 0;
}

int PageBase::Inactivate()
{
	m_plugin->PageInactivate(m_pageId);
	return 0;
}

#ifdef PAF_BUILD_2014
__attribute__((noinline))
#endif
ui::Scene *PageBase::GetRoot()
{
	if (m_plugin != NULL)
		return m_plugin->PageRoot(m_pageId);
	return NULL;
}

void PageBase::FadeIn(float durationMs, float delayMs)
{
	ui::Scene *scene;

	if (m_plugin != NULL && (scene = m_plugin->PageRoot(m_pageId)) != NULL)
		scene->SetMetaAlpha(1.0f, new Timer(durationMs), ui::Widget::ANIM_META_ALPHA, 2,
				    delayMs, FadeEndCallback, this);
}

void PageBase::FadeOut(float durationMs, float delayMs)
{
	ui::Scene *scene;

	if (m_plugin != NULL && (scene = m_plugin->PageRoot(m_pageId)) != NULL)
		scene->SetMetaAlpha(0.0f, new Timer(durationMs), ui::Widget::ANIM_META_ALPHA, 2,
				    delayMs, FadeEndCallback, this);
}

void PageBase::Hide(float durationMs)
{
	ui::Scene *scene;

	if (m_plugin != NULL && (scene = m_plugin->PageRoot(m_pageId)) != NULL)
		scene->SetMetaAlpha(0.0f, new Timer(durationMs), ui::Widget::ANIM_META_ALPHA, 2,
				    0.0f, HiddenCallback, this);
}

bool PageBase::IsOpen()
{
	return m_plugin != NULL && m_plugin->PageRoot(m_pageId) != NULL;
}

IDParam PageBase::GetID() const
{
	return m_pageId;
}

ui::Widget *PageBase::FindChild(const IDParam &childId, int32_t searchOption)
{
	ui::Scene *scene;

	if (m_plugin != NULL && (scene = m_plugin->PageRoot(m_pageId)) != NULL)
		return scene->FindChild(childId, searchOption);
	return NULL;
}

#ifdef PAGE_BASE_INPUT_EVENTS
/* the widget's presses go to OnButton */
void PageBase::ListenButton(ui::Widget *widget)
{
	if (widget != NULL)
		widget->AddEventCallback(ui::ButtonBase::CB_BTN_DECIDE, ButtonCallback, this);
}
#endif

void PageBase::OnInit(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void PageBase::OnActivate(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void PageBase::OnInactivate(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void PageBase::OnCancel(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void PageBase::OnDecide(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void PageBase::OnButton(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void PageBase::OnContextMenu(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void PageBase::OnSystemEvent(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void PageBase::OnKeyEvent(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

#ifdef PAGE_BASE_INPUT_EVENTS
void PageBase::OnTouchEvent(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void PageBase::OnGestureEvent(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}

void PageBase::OnTimerEvent(int32_t eventCode, ui::Handler *handler, ui::Event *event)
{
}
#endif

void PageBase::OnFadeEnd(Timer *timer, ui::AnimListener *listener, void *targetWidget,
			 void *userContext, void *userContextExtra)
{
}

void PageBase::OnHidden()
{
}

void PageBase::InitCallback(int32_t eventCode, ui::Handler *handler, ui::Event *event,
			    void *userContext)
{
	if (userContext != NULL)
		static_cast<PageBase *>(userContext)->OnInit(eventCode, handler, event);
}

void PageBase::ActivateCallback(int32_t eventCode, ui::Handler *handler, ui::Event *event,
				void *userContext)
{
	if (userContext != NULL)
		static_cast<PageBase *>(userContext)->OnActivate(eventCode, handler, event);
}

void PageBase::InactivateCallback(int32_t eventCode, ui::Handler *handler, ui::Event *event,
				  void *userContext)
{
	if (userContext != NULL)
		static_cast<PageBase *>(userContext)->OnInactivate(eventCode, handler, event);
}

#ifdef PAGE_BASE_INPUT_EVENTS
void PageBase::ButtonCallback(int32_t eventCode, ui::Handler *handler, ui::Event *event,
			      void *userContext)
{
	if (userContext != NULL)
		static_cast<PageBase *>(userContext)->OnButton(eventCode, handler, event);
}
#endif

void PageBase::FadeEndCallback(Timer *timer, ui::AnimListener *listener, void *targetWidget,
			       void *userContext, void *userContextExtra)
{
	if (userContext != NULL)
		static_cast<PageBase *>(userContext)->OnFadeEnd(timer, listener, targetWidget,
								userContext, userContextExtra);
}

void PageBase::HiddenCallback(Timer *timer, ui::AnimListener *listener, void *targetWidget,
			      void *userContext, void *userContextExtra)
{
	if (userContext != NULL)
		static_cast<PageBase *>(userContext)->OnHidden();
}
