/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * SiDataManager and CompareSiItems (0x810257b2..0x810269a8).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/algorithm>
#include <std/string.h>
#include "si_common.h"

namespace si_dlg {

static __attribute__((noinline)) bool CompareSiItems(const IntrusivePtr<SiInvitationEntry> &a,
						     const IntrusivePtr<SiInvitationEntry> &b)
{
	if (a->IsVitaSupported() && !b->IsVitaSupported())
		return false;
	if (!a->IsVitaSupported() && b->IsVitaSupported())
		return true;
	return a->GetInvitation()->GetReceivedDateTick() <
	       b->GetInvitation()->GetReceivedDateTick();
}

SiDataManager::SiDataManager()
	: m_userLock("SceSessionInvitationDlgUseMapLock", 0),
	  m_signedIn(false),
	  m_dbCorrupt(false),
	  m_itemLock("SceSessionInvitationDlgInvitationListLock", 0),
	  m_iconLock("SceSessionInvitationDlgIconLock", 0)
{
}

SiDataManager::~SiDataManager()
{
}

void SiDataManager::Initialize()
{
	SceNpId npId;
	if (sceNpManagerGetNpId(&npId) == 0) {
		paf::string lowerId = ToLowerAscii(paf::string(npId.handle.data));
		m_selfUser = new UserItem(lowerId.c_str(), true);
		m_selfUser->SetNpId(npId);
		m_selfUser->ApplyToWidgets(GetApp()->GetPlugin(), NULL, NULL, NULL, NULL);
		m_signedIn = true;
	}
}

void SiDataManager::Terminate()
{
}

IntrusivePtr<UserItem> SiDataManager::GetSelfUser()
{
	m_userLock.Lock();
	IntrusivePtr<UserItem> user = m_selfUser;
	m_userLock.Unlock();
	return user;
}

IntrusivePtr<UserItem> SiDataManager::GetOrCreateUser(const char *onlineId)
{
	m_userLock.Lock();

	if (m_selfUser.Get() != NULL &&
	    sce_paf_strncmp(m_selfUser->GetOnlineId().c_str(),
			    onlineId != NULL ? onlineId : "", 16) == 0) {
		IntrusivePtr<UserItem> self = m_selfUser;
		m_userLock.Unlock();
		return self;
	}

	paf::string key(onlineId != NULL ? onlineId : "");
	paf::map<paf::string, IntrusivePtr<UserItem> >::iterator it = m_users.find(key);
	if (it == m_users.end()) {
		IntrusivePtr<UserItem> created(new UserItem(onlineId, false));
		it = m_users.insert(paf::pair<paf::string, IntrusivePtr<UserItem> >(key, created)).first;
	}
	IntrusivePtr<UserItem> res = it->second;
	m_userLock.Unlock();
	return res;
}

IntrusivePtr<UserItem> SiDataManager::AddSessionMember(IntrusivePtr<SiMemberInfo> member)
{
	if (member.Get() == NULL)
		return IntrusivePtr<UserItem>();

	paf::string idStr(member->m_onlineId);
	SceInt32 platform = member->m_platform;

	m_userLock.Lock();
	IntrusivePtr<UserItem> found;
	for (SceSize i = 0; i < m_sessionMembers.size(); ++i) {
		IntrusivePtr<UserItem> cur = m_sessionMembers[i];
		if (cur.Get() != NULL &&
		    sce_paf_strcmp(cur->GetOnlineId().c_str(), idStr.c_str()) == 0) {
			found = cur;
			break;
		}
	}

	if (found.Get() == NULL) {
		found = new UserItem(idStr.c_str(), false);
		if (found.Get() == NULL) {
			m_userLock.Unlock();
			return IntrusivePtr<UserItem>();
		}
		m_sessionMembers.push_back(found);
	}

	found->SetMemberRole(static_cast<SceUInt32>(platform));
	m_userLock.Unlock();
	return found;
}

paf::vector<IntrusivePtr<UserItem> > SiDataManager::GetSessionMembersSnapshot()
{
	m_userLock.Lock();
	paf::vector<IntrusivePtr<UserItem> > copy(m_sessionMembers);
	m_userLock.Unlock();
	return copy;
}

void SiDataManager::ClearSessionMembers()
{
	m_userLock.Lock();
	m_sessionMembers.clear();
	m_userLock.Unlock();
}

IntrusivePtr<SiSessionEntry> SiDataManager::GetSessionInfo()
{
	m_itemLock.Lock();
	IntrusivePtr<SiSessionEntry> info = m_sessionInfo;
	m_itemLock.Unlock();
	return info;
}

void SiDataManager::SetSessionInfo(IntrusivePtr<SiSessionEntry> session)
{
	m_itemLock.Lock();
	m_sessionInfo = session;
	m_itemLock.Unlock();
}

paf::vector<IntrusivePtr<SiInvitationEntry> > SiDataManager::GetListSnapshot(bool *outHasStale)
{
	m_itemLock.Lock();
	if (outHasStale != NULL)
		*outHasStale = false;

	for (SceSize i = 0; i < m_items.size(); ++i) {
		if (m_items[i]->IsStale()) {
			if (outHasStale != NULL)
				*outHasStale = true;
			m_itemLock.Unlock();
			return paf::vector<IntrusivePtr<SiInvitationEntry> >();
		}
	}

	paf::vector<IntrusivePtr<SiInvitationEntry> > copy(m_items);
	m_itemLock.Unlock();
	return copy;
}

void SiDataManager::AddOrUpdateListItem(IntrusivePtr<si_core::SiInvitation> inv)
{
	if (inv.Get() == NULL)
		return;

	IntrusivePtr<SiInvitationEntry> entry(new SiInvitationEntry(inv));
	if (entry.Get() == NULL)
		return;

	const char *newId = entry->GetInvitation()->GetInvitationId();
	m_itemLock.Lock();
	for (paf::vector<IntrusivePtr<SiInvitationEntry> >::iterator it = m_items.begin();
	     it != m_items.end(); ++it) {
		IntrusivePtr<SiInvitationEntry> existing = *it;
		if (sce_paf_strcmp(existing->GetInvitation()->GetInvitationId(), newId) == 0) {
			if (inv->IsUsed()) {
				m_items.erase(it);
				m_itemLock.Unlock();
				return;
			}
			existing->SetInvitation(inv);
			existing->SetStale(false);
			m_itemLock.Unlock();
			return;
		}
	}

	if (inv->IsUsed()) {
		m_itemLock.Unlock();
		return;
	}

	m_items.push_back(entry);
	if (m_items.size() > 100)
		m_items.erase(m_items.begin());
	m_itemLock.Unlock();
}

__attribute__((noinline)) void SiDataManager::SetAllStale(bool stale)
{
	m_itemLock.Lock();
	for (paf::vector<IntrusivePtr<SiInvitationEntry> >::iterator it = m_items.begin();
	     it != m_items.end(); ++it) {
		IntrusivePtr<SiInvitationEntry> item = *it;
		item->SetStale(stale);
	}
	m_itemLock.Unlock();
}

void SiDataManager::FinalizeListRefresh(bool pruneStale)
{
	m_itemLock.Lock();
	if (pruneStale) {
		for (paf::vector<IntrusivePtr<SiInvitationEntry> >::iterator it = m_items.begin();
		     it != m_items.end(); ) {
			IntrusivePtr<SiInvitationEntry> item = *it;
			if (item->IsStale())
				it = m_items.erase(it);
			else
				++it;
		}
	}

	paf::_Make_heap(m_items.begin(), m_items.end(), CompareSiItems);
	paf::_Sort_heap(m_items.begin(), m_items.end(), CompareSiItems);

	m_itemLock.Unlock();
}

IntrusivePtr<SiInvitationEntry> SiDataManager::GetDetailItem()
{
	m_itemLock.Lock();
	IntrusivePtr<SiInvitationEntry> item = m_detailItem;
	m_itemLock.Unlock();
	return item;
}

void SiDataManager::SetDetailItem(IntrusivePtr<SiInvitationEntry> entry)
{
	m_itemLock.Lock();
	m_detailItem = entry;
	m_itemLock.Unlock();
}

IntrusivePtr<IconEntry> SiDataManager::GetIndexIcon()
{
	m_iconLock.Lock();
	IntrusivePtr<IconEntry> icon = m_indexIcon;
	m_iconLock.Unlock();
	return icon;
}

void SiDataManager::SetIndexIcon(IntrusivePtr<IconEntry> icon)
{
	m_iconLock.Lock();
	m_indexIcon = icon;
	m_iconLock.Unlock();
}

IntrusivePtr<IconEntry> SiDataManager::GetSessionImage()
{
	m_iconLock.Lock();
	IntrusivePtr<IconEntry> icon = m_sessionImage;
	m_iconLock.Unlock();
	return icon;
}

void SiDataManager::SetSessionImage(IntrusivePtr<IconEntry> icon)
{
	m_iconLock.Lock();
	m_sessionImage = icon;
	m_iconLock.Unlock();
}

} /* namespace si_dlg */
