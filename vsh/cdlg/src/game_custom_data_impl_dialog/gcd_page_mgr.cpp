/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * PageManager: page registration, activation/deactivation transitions,
 * event routing, and teardown.
 */
#include <stddef.h>
#include <scetypes.h>
#include <widget/w_button_base.h>
#include "gcd_common.h"

namespace gcd_dlg {

PageManager::PageManager()
	: m_registered(false)
{
}

PageManager::~PageManager()
{
}

void PageManager::Register()
{
	if (!m_registered) {
		GetApp()->GetEventMgr().AddListener(this);
		m_registered = true;
	}
}

void PageManager::Unregister()
{
	if (m_registered) {
		GetApp()->GetEventMgr().RemoveListener(this);
		m_registered = false;
	}
}

void PageManager::AddPage(IntrusivePtr<PageBase> page)
{
	if (page.Get() == NULL)
		return;
	m_pages[page->GetPageId()] = page;
}

IntrusivePtr<PageBase> PageManager::GetPage(SceInt32 pageId)
{
	paf::map<SceInt32, IntrusivePtr<PageBase> >::iterator it = m_pages.find(pageId);
	if (it == m_pages.end())
		return IntrusivePtr<PageBase>();
	return it->second;
}

void PageManager::DetachButtonListeners(paf::ui::Widget *widget, paf::ui::EventListener *listener)
{
	if (widget == NULL)
		return;

	for (paf::list<paf::ui::Widget *>::iterator it = widget->m_children.begin();
	     it != widget->m_children.end(); ++it) {
		paf::ui::Widget *child = *it;
		if (child == NULL)
			continue;
		if (child->IsInherit(paf::ui::ButtonBase::TypeName()))
			child->DeleteEventListener(0x10000008, listener);
		if (child->m_children.size() > 0)
			DetachButtonListeners(child, listener);
	}
}

void PageManager::HandleAppFinish(IntrusivePtr<DialogEvent> ev)
{
	GetApp()->GetDialogMgr()->CloseDialog(DIALOG_TYPE_ANY_B);

	paf::Plugin *plugin = GetApp()->GetPlugin();
	for (paf::map<SceInt32, IntrusivePtr<PageBase> >::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		PageBase *page = it->second.Get();
		DetachButtonListeners(page->GetPageWidget(), page);
		page->OnClose();
		paf::Plugin::PageCloseParam closeParam;
		closeParam.transition_type = paf::Plugin::TransitionType_SlideFromBottom;
		plugin->PageClose(page->GetPageResId(), closeParam);
	}
	plugin->PageCloseAll();
	m_activePage.Reset(NULL);
	m_prevPage.Reset(NULL);
	m_pages.clear();

	SceInt32 exitStatus = 1;
	if (ev->m_valueA != 0)
		exitStatus = static_cast<SceInt32>(ev->m_valueA);
	GetApp()->SetDialogStatus(exitStatus);
	plugin->Notify(0);
}

void PageManager::HandlePageDeactivate(IntrusivePtr<DialogEvent> ev)
{
	SceInt32 targetId = static_cast<SceInt32>(ev->m_valueA);
	paf::map<SceInt32, IntrusivePtr<PageBase> >::iterator it = m_pages.find(targetId);
	if (it != m_pages.end()) {
		IntrusivePtr<PageBase> page = it->second;
		page->Deactivate(PAGE_ID_NONE);
	}
}

void PageManager::HandlePageActivate(IntrusivePtr<DialogEvent> ev)
{
	SceInt32 targetId = static_cast<SceInt32>(ev->m_valueA);
	paf::map<SceInt32, IntrusivePtr<PageBase> >::iterator it = m_pages.find(targetId);
	if (it == m_pages.end())
		return;

	IntrusivePtr<PageBase> nextPage = it->second;
	m_prevPage = m_activePage;

	SceInt32 fromId = PAGE_ID_NONE;
	if (m_prevPage.Get() != NULL) {
		fromId = m_prevPage->GetPageId();
		if (fromId == targetId) {
			m_activePage->Activate(targetId, ev->m_obj);
			return;
		}
		if (m_prevPage->GetPageWidget() != NULL)
			ScePafWidget_A96A0B4A(m_prevPage->GetPageWidget(), 1);
		m_prevPage->Deactivate(nextPage->GetPageId());
	}

	if (nextPage->GetPageWidget() != NULL)
		ScePafWidget_A96A0B4A(nextPage->GetPageWidget(), -1);
	m_activePage = nextPage;
	m_activePage->Activate(fromId, ev->m_obj);
}

SceInt32 PageManager::DispatchToPages(IntrusivePtr<DialogEvent> ev)
{
	if (ev->IsMainThread()) {
		for (paf::map<SceInt32, IntrusivePtr<PageBase> >::iterator it = m_pages.begin();
		     it != m_pages.end(); ++it) {
			IntrusivePtr<PageBase> page = it->second;
			if (page.Get() == m_activePage.Get() || page->GetPageWidget() != NULL) {
				SceInt32 ret = page->OnEvent(ev);
				if (ret != 0)
					return ret;
			}
		}
		return 0;
	}

	for (paf::map<SceInt32, IntrusivePtr<PageBase> >::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		SceInt32 ret = it->second->OnEvent(ev);
		if (ret != 0)
			return ret;
	}
	return 0;
}

SceInt32 PageManager::OnEvent(IntrusivePtr<DialogEvent> ev)
{
	switch (ev->m_id) {
	case EV_PAGE_ACTIVATE:
		HandlePageActivate(ev);
		return 1;
	case EV_PAGE_DEACTIVATE:
		HandlePageDeactivate(ev);
		return 1;
	case EV_APP_FINISH:
		HandleAppFinish(ev);
		return 1;
	default:
		return DispatchToPages(ev);
	}
}

} /* namespace gcd_dlg */
