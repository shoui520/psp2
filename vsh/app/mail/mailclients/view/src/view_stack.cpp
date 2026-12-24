/*
 * ViewStack implementation (0x81051CC4..0x810525E4).
 */
#include "psn_mail_main/psn_mail_plugin.h"
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <sce_atomic.h>
#include <plugin.h>
#include <widget/w_text_box.h>
#include <versatileparam/idparam.h>
#include <math/math.h>
#include "controller/include/task_mgr.h"
#include "view/include/view_stack.h"
#include "view/include/widget_util.h"

using namespace paf;
using namespace paf::common;
using namespace paf::ui;

namespace mail {

ViewStack::ViewStack()
	: MailEventObserver()
	, m_objectId(0)
	, m_views()
	, m_currentView()
	, m_prevView()
	, m_basePage(NULL)
	, m_inputLockCount(0)
	, m_isReady(false)
{
}

ViewStack::~ViewStack()
{
}

void ViewStack::Initialize()
{
	IDParam pageBaseId(0xADFD96F4u);
	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 150;
	m_basePage = PsnMailPlugin::GetInstance()->m_plugin->PageOpen(pageBaseId, openParam);

	IDParam bgPlaneId(0x1CBC9453u);
	Widget *bgWidget = m_basePage->FindChild(bgPlaneId, 0);
	m_bgPlane = (bgWidget != NULL && bgWidget->IsInherit(Plane::TypeName()))
			? (Plane *)bgWidget : NULL;

	IDParam dimmerPageId(0x1F62E09Au);
	Plugin::PageOpenParam dimmerParam;
	dimmerParam.overwrite_draw_priority = 142;
	Scene *dimmerPage = PsnMailPlugin::GetInstance()->m_plugin->PageOpen(dimmerPageId, dimmerParam);

	IDParam dimmerPlaneId(0x40EE6AA0u);
	Widget *dimmerWidget = dimmerPage->FindChild(dimmerPlaneId, 0);
	m_dimmerPlane = (dimmerWidget != NULL && dimmerWidget->IsInherit(Plane::TypeName()))
			? (Plane *)dimmerWidget : NULL;

	math::v4 color(0.14901961f, 0.15686275f, 0.18039216f, 1.0f);
	m_dimmerPlane->SetColor(color, NULL, 0x10001, 0, 0.0f, NULL, NULL);
	m_dimmerPlane->Hide(transition::Type_Reset, NULL, NULL, 0.0f);

	MailEventManager *evMgr = &PsnMailPlugin::GetInstance()->m_eventMgr;
	evMgr->AddObserver(this);
}

void ViewStack::Finalize()
{
	MailEventManager *evMgr = &PsnMailPlugin::GetInstance()->m_eventMgr;
	evMgr->RemoveObserver(this);
}

void ViewStack::RegisterView(intrusive_ptr<MailView> view)
{
	if (view.get() != NULL) {
		uint32_t id = view->GetViewId();
		m_views[id] = view;
	}
}

intrusive_ptr<MailView> ViewStack::FindView(uint32_t viewId)
{
	map<uint32_t, intrusive_ptr<MailView> >::iterator it = m_views.find(viewId);
	if (it == m_views.end())
		return intrusive_ptr<MailView>(NULL);
	return it->second;
}

void ViewStack::CloseAllPopups()
{
	ClosePopupMenu();
	for (map<uint32_t, intrusive_ptr<MailView> >::iterator it = m_views.begin();
	     it != m_views.end(); ++it) {
		intrusive_ptr<MailView> view = it->second;
		if (view->m_page != NULL)
			EndAllTextEdits(view->m_page);
	}
}

int32_t ViewStack::OnEvent(intrusive_ptr<MailEvent> event)
{
	if (event.get() == NULL)
		return 0;

	switch (event->m_eventId) {
	case 4: {
		intrusive_ptr<MailTask> task = static_pointer_cast<MailTask>(event->m_obj);
		if (task.get() != NULL) {
			if (task->GetTaskType() == 1)
				m_isReady = true;
		}
		break;
	}
	case 8:
		CloseAllPopups();
		break;
	case 11: {
		uint32_t targetId = (uint32_t)event->m_valueA;
		map<uint32_t, intrusive_ptr<MailView> >::iterator it = m_views.find(targetId);
		if (it != m_views.end()) {
			intrusive_ptr<MailView> target = it->second;
			if ((target->m_viewFlags & 0x10000000u) != 0) {
				target->Open(0, event->m_valueB, event->m_obj);
			} else {
				m_prevView = m_currentView;
				uint32_t prevId = 0;
				if (m_prevView.get() != NULL) {
					prevId = m_prevView->GetViewId();
					if (m_prevView->GetViewId() == targetId) {
						m_currentView->Open(targetId, event->m_valueB,
								    event->m_obj);
						break;
					}
					if (m_prevView->m_page != NULL)
						ScePafWidget_A96A0B4A(m_prevView->m_page, 1);
					m_prevView->Close(target->GetViewId());
					CloseAllPopups();
				}
				if (target->m_page != NULL)
					ScePafWidget_A96A0B4A(target->m_page, -1);
				m_currentView = target;
				m_currentView->Open(prevId, event->m_valueB, event->m_obj);
			}
		}
		return 1;
	}
	case 12: {
		uint32_t targetId = (uint32_t)event->m_valueA;
		map<uint32_t, intrusive_ptr<MailView> >::iterator it = m_views.find(targetId);
		if (it != m_views.end()) {
			intrusive_ptr<MailView> target = it->second;
			target->Close(0);
		}
		return 1;
	}
	default:
		break;
	}

	if ((event->m_flags & MailEvent::FLAG_MAIN_THREAD) != 0) {
		for (map<uint32_t, intrusive_ptr<MailView> >::iterator it = m_views.begin();
		     it != m_views.end(); ++it) {
			intrusive_ptr<MailView> view = it->second;
			if (view.get() == m_currentView.get() ||
			    ((view->m_viewFlags & 0x10000002u) != 0 && view->m_page != NULL)) {
				int32_t ret = it->second->OnEvent(event);
				if (ret != 0)
					return ret;
			}
		}
	} else {
		for (map<uint32_t, intrusive_ptr<MailView> >::iterator it = m_views.begin();
		     it != m_views.end(); ++it) {
			int32_t ret = it->second->OnEvent(event);
			if (ret != 0)
				return ret;
		}
	}

	return 0;
}

void ViewStack::SetViewsInputDisabled(bool disabled)
{
	for (map<uint32_t, intrusive_ptr<MailView> >::iterator it = m_views.begin();
	     it != m_views.end(); ++it) {
		intrusive_ptr<MailView> view = it->second;
		if (view->m_page != NULL) {
			if (disabled)
				ScePafWidget_A96A0B4A(view->m_page, 1);
			else
				ScePafWidget_A96A0B4A(view->m_page, -1);
		}
	}
}

void ViewStack::LockInput()
{
	if (sceAtomicIncrement32AcqRel(&m_inputLockCount) == 0)
		SetViewsInputDisabled(true);
}

void ViewStack::UnlockInput()
{
	if (sceAtomicDecrement32AcqRel(&m_inputLockCount) == 1)
		SetViewsInputDisabled(false);
}

} /* namespace mail */
