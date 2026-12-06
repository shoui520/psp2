/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * PageManager for page registration, switching, and lifecycle events.
 */
#include <stddef.h>
#include <scetypes.h>
#include "gcd_common.h"

namespace gcd_dlg {

PageManager::PageManager()
	: m_activePageId(PAGE_ID_NONE)
{
}

PageManager::~PageManager()
{
	DestroyAllPages();
}

void PageManager::RegisterPage(PageBase *page)
{
	if (page == NULL)
		return;
	SceInt32 id = page->GetPageId();
	paf::map<SceInt32, PageBase *>::iterator it = m_pages.find(id);
	if (it != m_pages.end() && it->second != page) {
		GetApp()->GetEventMgr().UnregisterMainListener(it->second);
		delete it->second;
	}
	m_pages[id] = page;
	GetApp()->GetEventMgr().RegisterMainListener(page);
}

void PageManager::DestroyAllPages()
{
	for (paf::map<SceInt32, PageBase *>::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		if (it->second != NULL) {
			if (GetApp() != NULL)
				GetApp()->GetEventMgr().UnregisterMainListener(it->second);
			it->second->ClosePageWidget();
			delete it->second;
		}
	}
	m_pages.clear();
	if (GetApp() != NULL && GetApp()->GetPlugin() != NULL)
		GetApp()->GetPlugin()->PageCloseAll();
	m_activePageId = PAGE_ID_NONE;
}

PageBase *PageManager::FindPage(SceInt32 pageId)
{
	paf::map<SceInt32, PageBase *>::iterator it = m_pages.find(pageId);
	if (it == m_pages.end())
		return NULL;
	return it->second;
}

void PageManager::SwitchToPage(SceInt32 pageId, const IntrusivePtr<RefObj> &param)
{
	SceInt32 prevId = m_activePageId;
	if (prevId != PAGE_ID_NONE && prevId != pageId) {
		PageBase *prevPage = FindPage(prevId);
		if (prevPage != NULL)
			prevPage->Deactivate(pageId);
	}

	PageBase *nextPage = FindPage(pageId);
	m_activePageId = pageId;
	if (nextPage != NULL)
		nextPage->Activate(prevId, param);
}

void PageManager::DismissActivePage()
{
	if (m_activePageId != PAGE_ID_NONE) {
		PageBase *cur = FindPage(m_activePageId);
		if (cur != NULL)
			cur->Deactivate(PAGE_ID_NONE);
		m_activePageId = PAGE_ID_NONE;
	}
}

void PageManager::OnEvent(const IntrusivePtr<DialogEvent> &ev)
{
	if (ev.Get() == NULL)
		return;

	switch (ev->m_id) {
	case EV_PAGE_ACTIVATE:
		SwitchToPage(static_cast<SceInt32>(ev->m_valueA), ev->m_obj);
		break;
	case EV_PAGE_DEACTIVATE:
		if (m_activePageId == static_cast<SceInt32>(ev->m_valueA) ||
		    ev->m_valueA == PAGE_ID_NONE) {
			DismissActivePage();
		}
		break;
	case EV_PAGE_DISMISS:
		DismissActivePage();
		break;
	case EV_APP_FINISH:
		GetApp()->RequestFinish(static_cast<SceInt32>(ev->m_valueA),
					GetApp()->GetErrorCode());
		break;
	default:
		break;
	}
}

} /* namespace gcd_dlg */
