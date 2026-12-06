/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * UserItem, IconEntry, GcdDataManager, and GcdServiceClient.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/algorithm>
#include <graphics/surface/surface.h>
#include <activity_drawobj.h>
#include "gcd_common.h"

namespace gcd_dlg {

namespace {

static const SceSize kWebApiPoolSize   = 0x4000u;
static const SceSize kMaxListItems     = 100u;
static const SceUInt32 kAvatarDefaultRes = 0xAA3E58D1u;
static const SceUInt32 kAvatarMaskRes    = 0x62D04031u;
static const SceUInt32 kAvatarOverlayRes = 0xA48A22AAu;

static void *g_webApiPool = NULL;

static bool CompareItemEntries(const IntrusivePtr<GcdItemEntry> &a,
			       const IntrusivePtr<GcdItemEntry> &b)
{
	bool expA = (a.Get() != NULL) ? a->IsExpired() : true;
	bool expB = (b.Get() != NULL) ? b->IsExpired() : true;
	if (expA && !expB)
		return false;
	if (!expA && expB)
		return true;

	SceInt64 tickA = (a.Get() != NULL && a->GetItem() != NULL)
				 ? a->GetItem()->GetReceivedDateTick()
				 : 0;
	SceInt64 tickB = (b.Get() != NULL && b->GetItem() != NULL)
				 ? b->GetItem()->GetReceivedDateTick()
				 : 0;
	return tickA > tickB;
}

} /* namespace */

/* --- UserItem --- */

UserItem::UserItem()
	: m_panelColor(0xFF999999u),
	  m_hasNpId(false),
	  m_profileLoaded(false),
	  m_blocked(false)
{
	sce_paf_memset(&m_npId, 0, sizeof(m_npId));
}

UserItem::UserItem(const char *onlineId, const SceNpId *npId)
	: m_panelColor(0xFF999999u),
	  m_hasNpId(false),
	  m_profileLoaded(false),
	  m_blocked(false)
{
	sce_paf_memset(&m_npId, 0, sizeof(m_npId));
	if (onlineId != NULL)
		m_onlineId = onlineId;
	if (npId != NULL) {
		m_npId = *npId;
		m_hasNpId = true;
		if (m_onlineId.empty())
			m_onlineId = npId->handle.data;
	}
}

UserItem::~UserItem()
{
}

void UserItem::SetNpId(const SceNpId &npId)
{
	m_npId = npId;
	m_hasNpId = true;
	if (m_onlineId.empty())
		m_onlineId = npId.handle.data;
}

paf::intrusive_ptr<paf::graph::Surface> UserItem::GetAvatarSurface()
{
	if (m_avatar.get() != NULL)
		return m_avatar;
	paf::intrusive_ptr<paf::graph::Surface> defSurf;
	if (GetApp() != NULL && GetApp()->GetPlugin() != NULL)
		defSurf = GetApp()->GetPlugin()->GetTexture(paf::IDParam(kAvatarDefaultRes));
	return defSurf;
}

paf::intrusive_ptr<paf::graph::Surface> UserItem::GetPanelSurface()
{
	return m_panel;
}

void UserItem::SetAvatarSurface(const paf::intrusive_ptr<paf::graph::Surface> &surf)
{
	m_avatar = surf;
}

void UserItem::SetPanelSurface(const paf::intrusive_ptr<paf::graph::Surface> &surf)
{
	m_panel = surf;
}

void UserItem::ApplyAvatarToWidget(paf::ui::Widget *widget)
{
	if (widget == NULL || GetApp() == NULL || GetApp()->GetPlugin() == NULL)
		return;

	paf::intrusive_ptr<paf::graph::Surface> avatar = GetAvatarSurface();
	paf::intrusive_ptr<paf::graph::Surface> mask =
		GetApp()->GetPlugin()->GetTexture(paf::IDParam(kAvatarMaskRes));
	paf::intrusive_ptr<paf::graph::Surface> overlay =
		GetApp()->GetPlugin()->GetTexture(paf::IDParam(kAvatarOverlayRes));

	paf::common::SharedPtr<ActivityDrawObj> drawObj(new ActivityDrawObj());
	paf::common::SharedPtr<paf::graph::DrawObj> baseObj(drawObj);
	widget->SwapDrawObj(baseObj, 0);

	ActivityDrawObj *attached = static_cast<ActivityDrawObj *>(widget->GetDrawObj(0));
	if (attached != NULL) {
		attached->SetMode(ACTIVITY_DRAW_MODE_FULL_MASK);
		attached->SetTexture(avatar, 0);
		attached->SetTexture(mask, 1);
		attached->SetTexture(overlay, 2);
		attached->SetVariant(0);
	}
}

/* --- IconEntry --- */

IconEntry::IconEntry(const char *key,
		     const paf::intrusive_ptr<paf::graph::Surface> &surface,
		     const paf::string &url)
	: m_surface(surface),
	  m_url(url)
{
	if (key != NULL)
		m_key = key;
}

IconEntry::~IconEntry()
{
}

/* --- GcdDataManager --- */

GcdDataManager::GcdDataManager()
	: m_userLock("SceGcdDialogUseMapLock", 0),
	  m_itemLock("SceGcdDialogItemInfoLock", 0),
	  m_iconLock("SceGcdDialogIconLock", 0)
{
}

GcdDataManager::~GcdDataManager()
{
	ClearAll();
}

void GcdDataManager::ClearAll()
{
	m_userLock.Lock();
	m_users.clear();
	m_userLock.Unlock();

	m_itemLock.Lock();
	m_items.clear();
	m_detailItem.Reset(NULL);
	m_itemLock.Unlock();

	m_iconLock.Lock();
	m_thumbnail.Reset(NULL);
	m_indexIcon.Reset(NULL);
	m_titleIcons.clear();
	m_iconLock.Unlock();
}

IntrusivePtr<UserItem> GcdDataManager::GetOrCreateUser(const char *onlineId,
						       const SceNpId *npId)
{
	if (onlineId == NULL || onlineId[0] == '\0')
		return IntrusivePtr<UserItem>();

	paf::string key(onlineId);
	m_userLock.Lock();
	paf::map<paf::string, IntrusivePtr<UserItem> >::iterator it = m_users.find(key);
	if (it != m_users.end()) {
		IntrusivePtr<UserItem> existing = it->second;
		if (npId != NULL && !existing->HasNpId())
			existing->SetNpId(*npId);
		m_userLock.Unlock();
		return existing;
	}

	IntrusivePtr<UserItem> created(new UserItem(onlineId, npId));
	m_users[key] = created;
	m_userLock.Unlock();
	return created;
}

IntrusivePtr<UserItem> GcdDataManager::FindUser(const char *onlineId)
{
	if (onlineId == NULL || onlineId[0] == '\0')
		return IntrusivePtr<UserItem>();

	paf::string key(onlineId);
	m_userLock.Lock();
	paf::map<paf::string, IntrusivePtr<UserItem> >::iterator it = m_users.find(key);
	IntrusivePtr<UserItem> found = (it != m_users.end()) ? it->second : IntrusivePtr<UserItem>();
	m_userLock.Unlock();
	return found;
}

void GcdDataManager::MarkAllListItemsDeleted()
{
	m_itemLock.Lock();
	for (SceSize i = 0; i < m_items.size(); ++i) {
		if (m_items[i].Get() != NULL)
			m_items[i]->SetMarkedDeleted(true);
	}
	m_itemLock.Unlock();
}

void GcdDataManager::AddOrUpdateListItem(const IntrusivePtr<GcdItemEntry> &entry)
{
	if (entry.Get() == NULL || entry->GetItem() == NULL)
		return;

	const paf::string &id = entry->GetItem()->GetItemId();

	m_itemLock.Lock();
	for (SceSize i = 0; i < m_items.size(); ++i) {
		if (m_items[i].Get() != NULL && m_items[i]->GetItem() != NULL &&
		    m_items[i]->GetItem()->GetItemId() == id) {
			m_items[i] = entry;
			m_items[i]->SetMarkedDeleted(false);
			m_itemLock.Unlock();
			return;
		}
	}
	if (m_items.size() < kMaxListItems) {
		entry->SetMarkedDeleted(false);
		m_items.push_back(entry);
	}
	m_itemLock.Unlock();
}

void GcdDataManager::FinalizeListRefresh(bool pruneDeleted)
{
	m_itemLock.Lock();
	if (pruneDeleted) {
		for (paf::vector<IntrusivePtr<GcdItemEntry> >::iterator it = m_items.begin();
		     it != m_items.end(); ) {
			if ((*it).Get() == NULL || (*it)->IsMarkedDeleted())
				it = m_items.erase(it);
			else
				++it;
		}
	}
	if (m_items.size() >= 2)
		paf::sort(m_items.begin(), m_items.end(), CompareItemEntries);
	m_itemLock.Unlock();
}

void GcdDataManager::RemoveListItemById(const paf::string &itemId)
{
	m_itemLock.Lock();
	for (paf::vector<IntrusivePtr<GcdItemEntry> >::iterator it = m_items.begin();
	     it != m_items.end(); ++it) {
		if ((*it).Get() != NULL && (*it)->GetItem() != NULL &&
		    (*it)->GetItem()->GetItemId() == itemId) {
			m_items.erase(it);
			break;
		}
	}
	m_itemLock.Unlock();
}

paf::vector<IntrusivePtr<GcdItemEntry> > GcdDataManager::GetListSnapshot()
{
	m_itemLock.Lock();
	paf::vector<IntrusivePtr<GcdItemEntry> > copy = m_items;
	m_itemLock.Unlock();
	return copy;
}

SceSize GcdDataManager::GetListCount()
{
	m_itemLock.Lock();
	SceSize count = m_items.size();
	m_itemLock.Unlock();
	return count;
}

IntrusivePtr<GcdItemEntry> GcdDataManager::GetDetailItem()
{
	m_itemLock.Lock();
	IntrusivePtr<GcdItemEntry> copy = m_detailItem;
	m_itemLock.Unlock();
	return copy;
}

void GcdDataManager::SetDetailItem(const IntrusivePtr<GcdItemEntry> &entry)
{
	m_itemLock.Lock();
	m_detailItem = entry;
	m_itemLock.Unlock();
}

IntrusivePtr<IconEntry> GcdDataManager::GetThumbnail()
{
	m_iconLock.Lock();
	IntrusivePtr<IconEntry> copy = m_thumbnail;
	m_iconLock.Unlock();
	return copy;
}

void GcdDataManager::SetThumbnail(const IntrusivePtr<IconEntry> &icon)
{
	m_iconLock.Lock();
	m_thumbnail = icon;
	m_iconLock.Unlock();
}

IntrusivePtr<IconEntry> GcdDataManager::GetIndexIcon()
{
	m_iconLock.Lock();
	IntrusivePtr<IconEntry> copy = m_indexIcon;
	m_iconLock.Unlock();
	return copy;
}

void GcdDataManager::SetIndexIcon(const IntrusivePtr<IconEntry> &icon)
{
	m_iconLock.Lock();
	m_indexIcon = icon;
	m_iconLock.Unlock();
}

IntrusivePtr<IconEntry> GcdDataManager::FindTitleIcon(const paf::string &titleId)
{
	m_iconLock.Lock();
	paf::map<paf::string, IntrusivePtr<IconEntry> >::iterator it = m_titleIcons.find(titleId);
	IntrusivePtr<IconEntry> copy = (it != m_titleIcons.end()) ? it->second : IntrusivePtr<IconEntry>();
	m_iconLock.Unlock();
	return copy;
}

void GcdDataManager::PutTitleIcon(const paf::string &titleId, const IntrusivePtr<IconEntry> &icon)
{
	m_iconLock.Lock();
	m_titleIcons[titleId] = icon;
	m_iconLock.Unlock();
}

/* --- GcdServiceClient --- */

GcdServiceClient::GcdServiceClient()
	: m_coreCreated(false),
	  m_webApiInited(false),
	  m_libCtxId(0),
	  m_core(NULL),
	  m_activeCount(0)
{
	g_webApiPool = new unsigned char[kWebApiPoolSize];
}

GcdServiceClient::~GcdServiceClient()
{
	DestroyCore();
	if (m_libCtxId > 0) {
		SceNpWebApi_66CEC1A6(m_libCtxId);
		m_libCtxId = 0;
	}
	if (g_webApiPool != NULL) {
		delete[] static_cast<unsigned char *>(g_webApiPool);
		g_webApiPool = NULL;
	}
}

SceInt32 GcdServiceClient::CreateCore()
{
	gcd_core::CreateGcdCore(&m_core, 0x100000FB, 0x8000);
	if (m_core == NULL)
		return -1;
	m_coreCreated = true;
	return SCE_OK;
}

void GcdServiceClient::DestroyCore()
{
	if (!m_coreCreated)
		return;
	if (m_core != NULL) {
		m_core->Terminate();
		gcd_core::DestroyGcdCore(&m_core);
	}
	if (m_libCtxId > 0)
		SceNpWebApi_B280EA3D(m_libCtxId);
	m_coreCreated = false;
	m_webApiInited = false;
}

void GcdServiceClient::AbortAll()
{
	if (m_activeCount > 0 && m_core != NULL)
		m_core->AbortAll();
	m_reqMgr.CancelAll();
}

int GcdServiceClient::StaticCreateRequest(int libCtxId, const char *apiGroup, const char *path,
					  SceNpWebApiHttpMethod method,
					  const SceNpWebApiContentParameter *content,
					  const void *extraData, SceInt64 *outReqId)
{
	return SceNpWebApi_0D910413(libCtxId, apiGroup, path, method, content, extraData, outReqId);
}

int GcdServiceClient::StaticCreateHandle(int libCtxId)
{
	return SceNpWebApi_BED99F66(libCtxId);
}

int GcdServiceClient::StaticDeleteHandle(int libCtxId, int handleId)
{
	return SceNpWebApi_1D427258(libCtxId, handleId);
}

SceInt32 GcdServiceClient::Initialize()
{
	if (m_webApiInited)
		return SCE_OK;
	if (m_core == NULL)
		return gcd_core::kErrInvalidArg;

	m_libCtxId = SceNpWebApi_A11FBA1A(kWebApiPoolSize, g_webApiPool, "SceGameCustomDataDialog");
	if (m_libCtxId < 0)
		return -1;

	if (SceNpWebApi_C42F1E67(m_libCtxId) < 0)
		return -1;

	gcd_core::GcdWebApiOps ops;
	sce_paf_memset(&ops, 0, sizeof(ops));
	ops.createRequest = StaticCreateRequest;
	ops.createHandle = StaticCreateHandle;
	ops.deleteHandle = StaticDeleteHandle;

	SceInt32 ret = m_core->Initialize(m_libCtxId, &ops, StaticCoreCallback, this);
	if (ret == SCE_OK)
		m_webApiInited = true;
	return ret;
}

SceInt32 GcdServiceClient::FetchItemList(SceInt32 offset, SceInt32 limit)
{
	if (m_core == NULL)
		return gcd_core::kErrInvalidArg;

	if (GetApp() != NULL && GetApp()->GetDataMgr() != NULL && offset == 0)
		GetApp()->GetDataMgr()->MarkAllListItemsDeleted();

	m_reqMgr.GetLock().Lock();
	SceInt32 reqId = m_core->RequestList(GetApp()->GetCommIdStr().c_str(), offset, limit);
	if (reqId < 0) {
		m_reqMgr.GetLock().Unlock();
		return reqId;
	}
	++m_activeCount;
	IntrusivePtr<GcdReqWaiter> waiter = m_reqMgr.Register(reqId);
	m_reqMgr.GetLock().Unlock();

	if (waiter.Get() == NULL)
		return gcd_core::kErrInvalidArg;

	SceInt32 ret = m_reqMgr.WaitAndRemove(waiter);
	--m_activeCount;
	if (ret == (SceInt32)0x80552909u)
		return gcd_core::kErrRequestBusy;
	return ret;
}

SceInt32 GcdServiceClient::SendItem(const gcd_core::IGcdSendParam *param, bool withToken)
{
	if (m_core == NULL || param == NULL)
		return gcd_core::kErrInvalidArg;

	m_reqMgr.GetLock().Lock();
	SceInt32 reqId = m_core->RequestSend(param, withToken);
	if (reqId < 0) {
		m_reqMgr.GetLock().Unlock();
		return reqId;
	}
	++m_activeCount;
	IntrusivePtr<GcdReqWaiter> waiter = m_reqMgr.Register(reqId);
	m_reqMgr.GetLock().Unlock();

	if (waiter.Get() == NULL)
		return gcd_core::kErrInvalidArg;

	SceInt32 ret = m_reqMgr.WaitAndRemove(waiter);
	--m_activeCount;
	if (ret == (SceInt32)0x80552909u)
		return gcd_core::kErrRequestBusy;
	return ret;
}

SceInt32 GcdServiceClient::FetchItemDetail(const char *itemId, SceUInt32 fieldsMask)
{
	if (m_core == NULL || itemId == NULL)
		return gcd_core::kErrInvalidArg;

	m_reqMgr.GetLock().Lock();
	SceInt32 reqId = m_core->RequestDetail(itemId, fieldsMask);
	if (reqId < 0) {
		m_reqMgr.GetLock().Unlock();
		return reqId;
	}
	++m_activeCount;
	IntrusivePtr<GcdReqWaiter> waiter = m_reqMgr.Register(reqId);
	m_reqMgr.GetLock().Unlock();

	if (waiter.Get() == NULL)
		return gcd_core::kErrInvalidArg;

	SceInt32 ret = m_reqMgr.WaitAndRemove(waiter);
	--m_activeCount;
	if (ret == (SceInt32)0x80552909u)
		return gcd_core::kErrRequestBusy;
	return ret;
}

SceInt32 GcdServiceClient::UpdateItemFlag(const char *itemId, SceUInt32 flagsMask)
{
	if (m_core == NULL || itemId == NULL)
		return gcd_core::kErrInvalidArg;

	m_reqMgr.GetLock().Lock();
	SceInt32 reqId = m_core->RequestUpdateFlag(itemId, flagsMask);
	if (reqId < 0) {
		m_reqMgr.GetLock().Unlock();
		return reqId;
	}
	++m_activeCount;
	IntrusivePtr<GcdReqWaiter> waiter = m_reqMgr.Register(reqId);
	m_reqMgr.GetLock().Unlock();

	if (waiter.Get() == NULL)
		return gcd_core::kErrInvalidArg;

	SceInt32 ret = m_reqMgr.WaitAndRemove(waiter);
	--m_activeCount;
	return ret;
}

SceInt32 GcdServiceClient::DeleteItem(const char *itemId)
{
	if (m_core == NULL || itemId == NULL)
		return gcd_core::kErrInvalidArg;

	m_reqMgr.GetLock().Lock();
	SceInt32 reqId = m_core->RequestDelete(itemId);
	if (reqId < 0) {
		m_reqMgr.GetLock().Unlock();
		return reqId;
	}
	++m_activeCount;
	IntrusivePtr<GcdReqWaiter> waiter = m_reqMgr.Register(reqId);
	m_reqMgr.GetLock().Unlock();

	if (waiter.Get() == NULL)
		return gcd_core::kErrInvalidArg;

	SceInt32 ret = m_reqMgr.WaitAndRemove(waiter);
	--m_activeCount;
	return ret;
}

SceInt32 GcdServiceClient::FetchIndexIcon(const char *itemId)
{
	if (m_core == NULL || itemId == NULL)
		return gcd_core::kErrInvalidArg;

	m_reqMgr.GetLock().Lock();
	SceInt32 reqId = m_core->RequestIndexIcon(itemId);
	if (reqId < 0) {
		m_reqMgr.GetLock().Unlock();
		return reqId;
	}
	++m_activeCount;
	IntrusivePtr<GcdReqWaiter> waiter = m_reqMgr.Register(reqId);
	m_reqMgr.GetLock().Unlock();

	if (waiter.Get() == NULL)
		return gcd_core::kErrInvalidArg;

	SceInt32 ret = m_reqMgr.WaitAndRemove(waiter);
	--m_activeCount;
	return ret;
}

SceInt32 GcdServiceClient::FetchThumbnail(const char *itemId)
{
	if (m_core == NULL || itemId == NULL)
		return gcd_core::kErrInvalidArg;

	m_reqMgr.GetLock().Lock();
	SceInt32 reqId = m_core->RequestThumbnail(itemId);
	if (reqId < 0) {
		m_reqMgr.GetLock().Unlock();
		return reqId;
	}
	++m_activeCount;
	IntrusivePtr<GcdReqWaiter> waiter = m_reqMgr.Register(reqId);
	m_reqMgr.GetLock().Unlock();

	if (waiter.Get() == NULL)
		return gcd_core::kErrInvalidArg;

	SceInt32 ret = m_reqMgr.WaitAndRemove(waiter);
	--m_activeCount;
	return ret;
}

SceInt32 GcdServiceClient::GetSendProgress(SceSize *outSent, SceSize *outTotal)
{
	if (m_core == NULL)
		return -1;
	return m_core->GetSendProgress(outSent, outTotal);
}

void GcdServiceClient::StaticCoreCallback(const gcd_core::GcdCallbackEvent *ev, void *userData)
{
	GcdServiceClient *client = static_cast<GcdServiceClient *>(userData);
	if (client != NULL && ev != NULL)
		client->OnCoreCallback(ev);
}

void GcdServiceClient::OnListCallback(const gcd_core::GcdCallbackEvent *ev)
{
	if (ev->result == gcd_core::kErrStreamItem) {
		if (ev->item != NULL && GetApp() != NULL && GetApp()->GetDataMgr() != NULL) {
			IntrusivePtr<GcdItemEntry> entry(new GcdItemEntry(ev->item, false));
			GetApp()->GetDataMgr()->AddOrUpdateListItem(entry);
		}
	} else {
		SceNpWebApi_C42F1E67(m_libCtxId);
		if (GetApp() != NULL && GetApp()->GetDataMgr() != NULL)
			GetApp()->GetDataMgr()->FinalizeListRefresh(ev->result == SCE_OK);
	}
}

void GcdServiceClient::OnSendCallback(const gcd_core::GcdCallbackEvent *ev)
{
	(void)ev;
}

void GcdServiceClient::OnDetailCallback(const gcd_core::GcdCallbackEvent *ev)
{
	if (ev->item != NULL && GetApp() != NULL && GetApp()->GetDataMgr() != NULL) {
		IntrusivePtr<GcdItemEntry> entry(new GcdItemEntry(ev->item, true));
		GetApp()->GetDataMgr()->SetDetailItem(entry);
	}
}

void GcdServiceClient::OnIndexIconCallback(const gcd_core::GcdCallbackEvent *ev)
{
	if (ev->result == SCE_OK && ev->file != NULL && GetApp() != NULL) {
		SceInt32 err = 0;
		paf::intrusive_ptr<paf::graph::Surface> surf =
			DecodeSurfaceFromFile(*ev->file, GetApp()->GetPlugin(), &err, 0, 3);
		IntrusivePtr<IconEntry> icon(
			new IconEntry(GetApp()->GetTitleId().c_str(), surf, paf::string()));
		GetApp()->GetDataMgr()->SetIndexIcon(icon);
	}
}

void GcdServiceClient::OnThumbnailCallback(const gcd_core::GcdCallbackEvent *ev)
{
	if (ev->result == SCE_OK && ev->file != NULL && GetApp() != NULL) {
		SceInt32 err = 0;
		paf::intrusive_ptr<paf::graph::Surface> surf =
			DecodeSurfaceFromFile(*ev->file, GetApp()->GetPlugin(), &err, 0, 2);
		IntrusivePtr<IconEntry> icon(
			new IconEntry(GetApp()->GetTitleId().c_str(), surf, paf::string()));
		GetApp()->GetDataMgr()->SetThumbnail(icon);
	}
}

void GcdServiceClient::OnCoreCallback(const gcd_core::GcdCallbackEvent *ev)
{
	switch (ev->kind) {
	case gcd_core::GCD_REQ_LIST:
		OnListCallback(ev);
		break;
	case gcd_core::GCD_REQ_SEND:
		OnSendCallback(ev);
		break;
	case gcd_core::GCD_REQ_DETAIL:
		OnDetailCallback(ev);
		break;
	case gcd_core::GCD_REQ_INDEX_ICON:
		OnIndexIconCallback(ev);
		break;
	case gcd_core::GCD_REQ_THUMBNAIL:
	case gcd_core::GCD_REQ_GAME_DATA:
		OnThumbnailCallback(ev);
		break;
	default:
		break;
	}

	if (ev->result != gcd_core::kErrStreamItem) {
		m_reqMgr.GetLock().Lock();
		m_reqMgr.NotifyResult(ev->reqId, ev->result);
		m_reqMgr.GetLock().Unlock();
	}
}

} /* namespace gcd_dlg */
