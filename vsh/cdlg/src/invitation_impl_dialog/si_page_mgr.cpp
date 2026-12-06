/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * PageManager - registers and switches between the 8 dialog UI pages.
 */
#include <stddef.h>
#include <scetypes.h>
#include "si_common.h"

namespace si_dlg {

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
	if (it != m_pages.end() && it->second != NULL)
		delete it->second;
	m_pages[id] = page;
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
	if (prevId != PAGE_ID_NONE) {
		PageBase *prev = FindPage(prevId);
		if (prev != NULL)
			prev->Deactivate(pageId);
	}

	m_activePageId = pageId;
	if (pageId != PAGE_ID_NONE) {
		PageBase *next = FindPage(pageId);
		if (next != NULL)
			next->Activate(prevId, param);
	}
}

void PageManager::DismissActivePage()
{
	if (m_activePageId == PAGE_ID_NONE)
		return;
	PageBase *cur = FindPage(m_activePageId);
	m_activePageId = PAGE_ID_NONE;
	if (cur != NULL) {
		cur->Deactivate(PAGE_ID_NONE);
		cur->ClosePageWidget();
	}
}

void PageManager::DestroyAllPages()
{
	DismissActivePage();
	for (paf::map<SceInt32, PageBase *>::iterator it = m_pages.begin();
	     it != m_pages.end(); ++it) {
		if (it->second != NULL) {
			it->second->ClosePageWidget();
			delete it->second;
		}
	}
	m_pages.clear();
}

void PageManager::OnEvent(const IntrusivePtr<DialogEvent> &ev)
{
	if (ev.Get() == NULL)
		return;

	switch (ev->m_id) {
	case EV_PAGE_OPEN:
		SwitchToPage(static_cast<SceInt32>(ev->m_valueA), ev->m_obj);
		break;
	case EV_PAGE_CLOSE:
		if (m_activePageId == static_cast<SceInt32>(ev->m_valueA) ||
		    ev->m_valueA == PAGE_ID_NONE) {
			DismissActivePage();
		}
		break;
	case EV_APP_FINISH: {
		StringPayload *uri = static_cast<StringPayload *>(ev->m_obj.Get());
		paf::string uriStr = (uri != NULL) ? uri->m_str : paf::string();
		GetApp()->RequestFinish(static_cast<SceInt32>(ev->m_valueA),
					static_cast<SceInt32>(ev->m_valueB), uriStr);
		break;
	}
	default:
		if (m_activePageId != PAGE_ID_NONE) {
			PageBase *cur = FindPage(m_activePageId);
			if (cur != NULL)
				cur->OnEvent(ev);
		}
		break;
	}
}

} /* namespace si_dlg */
