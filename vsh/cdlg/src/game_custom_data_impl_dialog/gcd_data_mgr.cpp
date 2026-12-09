/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * GcdDataManager implementation.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include "gcd_common.h"

namespace gcd_dlg {

static __attribute__((noinline)) bool CompareGcdItems(const IntrusivePtr<GcdItemEntry> &a,
						      const IntrusivePtr<GcdItemEntry> &b)
{
	if (a->IsVitaSupported() && !b->IsVitaSupported())
		return false;
	if (!a->IsVitaSupported() && b->IsVitaSupported())
		return true;
	return static_cast<SceUInt64>(a->GetItem()->GetReceivedDateTick()) <
	       static_cast<SceUInt64>(b->GetItem()->GetReceivedDateTick());
}

GcdDataManager::GcdDataManager()
	: m_userLock("SceGcdDialogUseMapLock", 0),
	  m_itemLock("SceGcdDialogItemInfoLock", 0),
	  m_iconLock("SceGcdDialogIconLock", 0),
	  m_signedIn(false),
	  m_dbCorrupt(false)
{
}

GcdDataManager::~GcdDataManager()
{
}

void GcdDataManager::Initialize()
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

void GcdDataManager::Terminate()
{
}

IntrusivePtr<UserItem> GcdDataManager::GetSelfUser()
{
	m_userLock.Lock();
	IntrusivePtr<UserItem> user = m_selfUser;
	m_userLock.Unlock();
	return user;
}

IntrusivePtr<UserItem> GcdDataManager::GetOrCreateUser(const char *onlineId)
{
	m_userLock.Lock();
	paf::string key = ToLowerAscii(paf::string(onlineId != NULL ? onlineId : ""));

	if (m_selfUser.Get() != NULL &&
	    sce_paf_strncmp(m_selfUser->GetOnlineId().c_str(),
			    onlineId != NULL ? onlineId : "", 16) == 0) {
		IntrusivePtr<UserItem> self = m_selfUser;
		m_userLock.Unlock();
		return self;
	}

	paf::map<paf::string, IntrusivePtr<UserItem> >::iterator it = m_users.find(key);
	if (it == m_users.end()) {
		IntrusivePtr<UserItem> created(new UserItem(onlineId, false));
		m_users.insert(paf::pair<paf::string, IntrusivePtr<UserItem> >(key, created));
		it = m_users.find(key);
	}
	IntrusivePtr<UserItem> res = it->second;
	m_userLock.Unlock();
	return res;
}

paf::vector<IntrusivePtr<GcdItemEntry> > GcdDataManager::GetListSnapshot(bool *outHasStale)
{
	m_itemLock.Lock();
	if (outHasStale != NULL)
		*outHasStale = false;

	for (SceSize i = 0; i < m_items.size(); ++i) {
		if (m_items[i]->IsStale()) {
			if (outHasStale != NULL)
				*outHasStale = true;
			m_itemLock.Unlock();
			return paf::vector<IntrusivePtr<GcdItemEntry> >();
		}
	}

	paf::vector<IntrusivePtr<GcdItemEntry> > copy(m_items);
	m_itemLock.Unlock();
	return copy;
}

void GcdDataManager::AddOrUpdateListItem(IntrusivePtr<GcdItemEntry> entry)
{
	if (entry.Get() == NULL)
		return;

	const char *newId = entry->GetItem()->GetItemId();
	m_itemLock.Lock();
	for (paf::vector<IntrusivePtr<GcdItemEntry> >::iterator it = m_items.begin();
	     it != m_items.end(); ++it) {
		IntrusivePtr<GcdItemEntry> existing = *it;
		if (sce_paf_strcmp(existing->GetItem()->GetItemId(), newId) == 0) {
			if (entry->GetItem()->IsDataUsed()) {
				m_items.erase(it);
				m_itemLock.Unlock();
				return;
			}
			existing->SetStale(false);
			m_itemLock.Unlock();
			return;
		}
	}

	if (entry->GetItem()->IsDataUsed()) {
		m_itemLock.Unlock();
		return;
	}

	m_items.push_back(entry);
	if (m_items.size() > 100)
		m_items.erase(m_items.begin());
	m_itemLock.Unlock();
}

__attribute__((noinline)) void GcdDataManager::SetAllStale(bool stale)
{
	m_itemLock.Lock();
	for (paf::vector<IntrusivePtr<GcdItemEntry> >::iterator it = m_items.begin();
	     it != m_items.end(); ++it) {
		IntrusivePtr<GcdItemEntry> item = *it;
		item->SetStale(stale);
	}
	m_itemLock.Unlock();
}

void GcdDataManager::FinalizeListRefresh(bool pruneStale)
{
	m_itemLock.Lock();
	if (pruneStale) {
		for (paf::vector<IntrusivePtr<GcdItemEntry> >::iterator it = m_items.begin();
		     it != m_items.end(); ) {
			if ((*it)->IsStale())
				it = m_items.erase(it);
			else
				++it;
		}
	}

	/* Insertion sort descending by Vita support + receivedDateTick */
	SceSize n = m_items.size();
	for (SceSize i = 1; i < n; ++i) {
		IntrusivePtr<GcdItemEntry> key = m_items[i];
		SceSize pos = i;
		while (pos > 0 && CompareGcdItems(m_items[pos - 1], key)) {
			m_items[pos] = m_items[pos - 1];
			--pos;
		}
		if (pos != i)
			m_items[pos] = key;
	}

	m_itemLock.Unlock();
}

IntrusivePtr<GcdItemEntry> GcdDataManager::GetDetailItem()
{
	m_itemLock.Lock();
	IntrusivePtr<GcdItemEntry> item = m_detailItem;
	m_itemLock.Unlock();
	return item;
}

void GcdDataManager::SetDetailItem(IntrusivePtr<GcdItemEntry> entry)
{
	m_itemLock.Lock();
	m_detailItem = entry;
	m_itemLock.Unlock();
}

IntrusivePtr<IconEntry> GcdDataManager::GetIndexIcon()
{
	m_iconLock.Lock();
	IntrusivePtr<IconEntry> icon = m_indexIcon;
	m_iconLock.Unlock();
	return icon;
}

void GcdDataManager::SetIndexIcon(IntrusivePtr<IconEntry> icon)
{
	m_iconLock.Lock();
	m_indexIcon = icon;
	m_iconLock.Unlock();
}

IntrusivePtr<IconEntry> GcdDataManager::GetThumbnail()
{
	m_iconLock.Lock();
	IntrusivePtr<IconEntry> icon = m_thumbnail;
	m_iconLock.Unlock();
	return icon;
}

void GcdDataManager::SetThumbnail(IntrusivePtr<IconEntry> icon)
{
	m_iconLock.Lock();
	m_thumbnail = icon;
	m_iconLock.Unlock();
}

} /* namespace gcd_dlg */
