/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * IconEntry, UserItem, GcdItemEntry, GcdDataManager, and GcdServiceClient.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <rtc/rtc.h>
#include <activity_drawobj.h>
#include <graphics/drawobj/draw_obj.h>
#include "gcd_common.h"

namespace gcd_dlg {

static SceUInt8 *s_webApiPool = NULL;

static paf::math::v4 rgbaToColor(SceUInt32 rgba)
{
	float r = static_cast<float>(rgba & 0xFFu) / 255.0f;
	float g = static_cast<float>((rgba >> 8) & 0xFFu) / 255.0f;
	float b = static_cast<float>((rgba >> 16) & 0xFFu) / 255.0f;
	float a = static_cast<float>((rgba >> 24) & 0xFFu) / 255.0f;
	return paf::math::v4(r, g, b, a);
}

static __attribute__((always_inline)) inline SceUInt32 colorToRgba(const paf::math::v4 &c)
{
	SceUInt32 r = static_cast<SceUInt32>(c.extract_x() * 255.0f) & 0xFFu;
	SceUInt32 g = static_cast<SceUInt32>(c.extract_y() * 255.0f) & 0xFFu;
	SceUInt32 b = static_cast<SceUInt32>(c.extract_z() * 255.0f) & 0xFFu;
	SceUInt32 a = static_cast<SceUInt32>(c.extract_w() * 255.0f) & 0xFFu;
	return r | (g << 8) | (b << 16) | (a << 24);
}

/* --- IconEntry --- */

IconEntry::~IconEntry()
{
}

/* --- GcdItemEntry --- */

GcdItemEntry::GcdItemEntry(gcd_core::GcdItem *item, bool isDetail)
	: m_item(item),
	  m_isDetail(isDetail),
	  m_reserved(false),
	  m_stale(false)
{
	if (item != NULL) {
		m_sender = GetApp()->GetDataMgr()->GetOrCreateUser(
			item->GetFromOnlineId());
	}
}

GcdItemEntry::~GcdItemEntry()
{
}

bool GcdItemEntry::IsExpired() const
{
	if (m_item.Get() == NULL)
		return false;
	const gcd_core::GcdGameDataDetail *gd = m_item->GetGameDataDetail();
	if (gd == NULL)
		return false;
	SceUInt64 expireTick = gd->GetExpiredDateTick();
	if (expireTick == 0)
		return false;
	SceUInt64 nowTick = 0;
	paf::rtc::GetCurrentTick(&nowTick);
	return nowTick > expireTick;
}

bool GcdItemEntry::HasVitaPlatform() const
{
	if (m_item.Get() == NULL)
		return false;
	const gcd_core::GcdGameDataDetail *gd = m_item->GetGameDataDetail();
	if (gd == NULL)
		return false;
	return (gd->GetPlatformMask() & gcd_core::PLATFORM_PSVITA) != 0;
}

bool GcdItemEntry::IsVitaSupported() const
{
	return HasVitaPlatform() && !IsExpired();
}

bool GcdItemEntry::HasPs4Platform() const
{
	if (m_item.Get() == NULL)
		return false;
	const gcd_core::GcdGameDataDetail *gd = m_item->GetGameDataDetail();
	if (gd == NULL)
		return false;
	return (gd->GetPlatformMask() & gcd_core::PLATFORM_PS4) != 0;
}

/* --- UserItem --- */

UserItem::UserItem(const char *onlineId, bool isSelf)
	: m_flags(isSelf ? 1u : 0u),
	  m_onlineId(onlineId != NULL ? onlineId : ""),
	  m_panelColor(0),
	  m_plusFlag(0)
{
	sce_paf_memset(&m_npId, 0, sizeof(m_npId));
}

UserItem::~UserItem()
{
}

paf::wstring UserItem::GetOnlineIdWide() const
{
	return gcd_core::Utf8ToUtf16(m_onlineId);
}

void UserItem::SetNpId(const SceNpId &npId)
{
	m_npId = npId;
	m_onlineId = m_npId.handle.data;
}

bool UserItem::HasResolvedNpId() const
{
	return sce_paf_strncmp(m_npId.handle.data, m_onlineId.c_str(), 16) == 0;
}

bool UserItem::UpdateProfile(const char *avatarUrl, const char *panelUrl,
			     const SceUInt32 *panelColor, const SceUInt8 *plusFlag)
{
	bool changed = false;

	if (avatarUrl != NULL && sce_paf_strcmp(m_avatarUrl.c_str(), avatarUrl) != 0) {
		m_avatarUrl = avatarUrl;
		changed = true;
	}
	if (panelUrl != NULL && sce_paf_strcmp(m_panelUrl.c_str(), panelUrl) != 0) {
		m_panelUrl = panelUrl;
		changed = true;
	}
	if (panelColor != NULL && *panelColor != m_panelColor) {
		m_panelColor = *panelColor;
		m_flags |= 2u;
	}
	if (plusFlag != NULL && *plusFlag != m_plusFlag)
		m_plusFlag = *plusFlag;

	paf::common::SharedPtr<ProfileTextures> tex(m_textures);
	if (!tex)
		changed = true;

	return changed;
}

void UserItem::ApplyToWidgets(paf::Plugin *plugin, paf::ui::Widget *avatarWidget,
			      paf::ui::Widget *panelWidget, paf::ui::Widget *bannerWidget,
			      paf::ui::Widget *colorWidget)
{
	paf::common::SharedPtr<ProfileTextures> tex(m_textures);

	if (avatarWidget != NULL) {
		if (!m_avatarUrl.empty() && tex) {
			avatarWidget->SetTexture(tex->avatar);
		} else {
			paf::intrusive_ptr<paf::graph::Surface> defAvatar =
				plugin->GetTexture(paf::IDParam(0xAA3E58D1u));
			avatarWidget->SetTexture(defAvatar);
		}
	}

	if (panelWidget != NULL) {
		if (m_panelUrl.empty()) {
			paf::intrusive_ptr<paf::graph::Surface> emptySurf;
			panelWidget->SetTexture(emptySurf, 0, 2);
		} else if (tex && tex->panel.get() != NULL) {
			paf::graph::DrawObj *drawObj = panelWidget->GetDrawObj(0);
			if (drawObj != NULL) {
				static_cast<ActivityDrawObj *>(drawObj)->SetMode(1);
				paf::intrusive_ptr<paf::graph::Surface> maskTex =
					GetApp()->GetPlugin()->GetTexture(
						paf::IDParam(0x62D04031u));
				panelWidget->SetTexture(maskTex, 0, 1);
				panelWidget->SetTexture(tex->panel, 0, 2);
			}
		} else {
			paf::intrusive_ptr<paf::graph::Surface> emptySurf;
			panelWidget->SetTexture(emptySurf, 0, 2);
		}

		paf::graph::DrawObj *drawObj = panelWidget->GetDrawObj(0);
		if (drawObj != NULL) {
			if ((m_flags & 2u) != 0)
				drawObj->m_color = m_panelColor;
			else
				drawObj->m_color = colorToRgba(kDefaultGrayColor);
		}
	}

	if (bannerWidget != NULL) {
		if (tex && tex->panel.get() != NULL) {
			bannerWidget->SetTexture(tex->panel, 0, 0);
			paf::intrusive_ptr<paf::graph::Surface> bannerMask =
				plugin->GetTexture(paf::IDParam(0xA48A22AAu));
			bannerWidget->SetTexture(bannerMask, 0, 1);
			bannerWidget->Show(0xff, NULL, NULL, 0.0f);
		} else {
			bannerWidget->Hide(0xff, NULL, NULL, 0.0f);
		}
	}

	if (colorWidget != NULL) {
		if ((m_flags & 2u) != 0) {
			colorWidget->SetColor(rgbaToColor(m_panelColor), NULL, 0x10001, 0, 0.0f,
					      NULL, NULL);
		} else {
			colorWidget->SetColor(kDefaultGrayColor, NULL, 0x10001, 0, 0.0f, NULL,
					      NULL);
		}
	}

	if (!tex) {
		IntrusivePtr<RefObj> selfObj(this);
		GetApp()->GetEventMgr().PostSub(EV_NET_FETCH_PROFILE, 0, 0, selfObj);
	}
}

void UserItem::SetTextures(const paf::common::WeakPtr<ProfileTextures> &textures)
{
	m_textures = textures;
}

void UserItem::ApplyPanelColor(paf::ui::Widget *widget, bool brighten)
{
	if (widget == NULL)
		return;
	paf::graph::DrawObj *drawObj = widget->GetDrawObj(0);
	if (drawObj == NULL)
		return;

	paf::math::v4 color = ((m_flags & 2u) != 0) ? rgbaToColor(m_panelColor) : kDefaultGrayColor;
	if (brighten) {
		color.set_x(color.extract_x() + 0.1f);
		color.set_y(color.extract_y() + 0.1f);
		color.set_z(color.extract_z() + 0.1f);
	}
	drawObj->m_color = colorToRgba(color);
}

/* --- GcdDataManager --- */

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
	for (SceSize i = 0; i < m_items.size(); ++i)
		m_items[i]->SetStale(stale);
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

/* --- GcdServiceClient --- */

GcdServiceClient::GcdServiceClient()
	: m_coreCreated(false),
	  m_initialized(false),
	  m_libCtxId(0),
	  m_core(NULL)
{
	s_webApiPool = new SceUInt8[0x4000];
}

GcdServiceClient::~GcdServiceClient()
{
	SceNpWebApi_66CEC1A6(m_libCtxId);
	delete[] s_webApiPool;
	s_webApiPool = NULL;
}

SceInt32 GcdServiceClient::CreateCore()
{
	gcd_core::CreateGcdCore(&m_core, 0x100000FB, 0x8000);
	if (m_core == NULL)
		return -1;
	m_coreCreated = true;
	return 0;
}

void GcdServiceClient::DestroyCore()
{
	if (!m_coreCreated)
		return;
	if (m_core != NULL) {
		m_core->Terminate();
		gcd_core::DestroyGcdCore(&m_core);
	}
	SceNpWebApi_B280EA3D(m_libCtxId);
}

void GcdServiceClient::AbortCurrent()
{
	SceInt32 reqId = m_reqMgr.GetActiveReqId();
	if (reqId > 0 && m_core != NULL)
		m_core->AbortRequest(reqId);
}

SceInt32 GcdServiceClient::Initialize()
{
	m_libCtxId = SceNpWebApi_A11FBA1A(0x4000, s_webApiPool, "SceGameCustomDataDialog");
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
	if (ret == 0) {
		m_initialized = true;
		return 0;
	}
	return ret;
}

SceInt32 GcdServiceClient::SendItem()
{
	if (m_core == NULL)
		return gcd_core::kErrOutOfMemory;

	GcdSendParamWrapper wrapper;
	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestSend(&wrapper, true);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<GcdReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return gcd_core::kErrOutOfMemory;
	}
	lock.Unlock();

	SceInt32 res = m_reqMgr.Wait(waiter);
	if (res == (SceInt32)0x80552909u)
		return gcd_core::kErrCanceled;
	return res;
}

SceInt32 GcdServiceClient::FetchItemList()
{
	if (m_core == NULL)
		return gcd_core::kErrOutOfMemory;
	if (SceNpWebApi_B280EA3D(m_libCtxId) < 0)
		return -1;

	GetApp()->GetDataMgr()->SetAllStale(true);

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestList(100, 0, 790);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<GcdReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return gcd_core::kErrOutOfMemory;
	}
	lock.Unlock();
	return m_reqMgr.Wait(waiter);
}

SceInt32 GcdServiceClient::FetchItemDetail(const char *itemId)
{
	if (m_core == NULL)
		return gcd_core::kErrOutOfMemory;

	GetApp()->GetDataMgr()->SetDetailItem(IntrusivePtr<GcdItemEntry>());

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestDetail(itemId, 886);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<GcdReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return gcd_core::kErrOutOfMemory;
	}
	lock.Unlock();
	return m_reqMgr.Wait(waiter);
}

SceInt32 GcdServiceClient::FetchIndexIcon(const char *itemId)
{
	if (m_core == NULL)
		return gcd_core::kErrOutOfMemory;

	GetApp()->GetDataMgr()->SetIndexIcon(IntrusivePtr<IconEntry>());

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestIndexIcon(itemId, NULL);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<GcdReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return gcd_core::kErrOutOfMemory;
	}
	lock.Unlock();
	return m_reqMgr.Wait(waiter);
}

SceInt32 GcdServiceClient::FetchThumbnail(const char *itemId)
{
	if (m_core == NULL)
		return gcd_core::kErrOutOfMemory;

	GetApp()->GetDataMgr()->SetThumbnail(IntrusivePtr<IconEntry>());

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestThumbnail(itemId, NULL);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<GcdReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return gcd_core::kErrOutOfMemory;
	}
	lock.Unlock();
	return m_reqMgr.Wait(waiter);
}

SceInt32 GcdServiceClient::UpdateItemFlag(const char *itemId, SceInt32 flagKind)
{
	if (m_core == NULL)
		return gcd_core::kErrOutOfMemory;

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestUpdateFlag(itemId, flagKind);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<GcdReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return gcd_core::kErrOutOfMemory;
	}
	lock.Unlock();
	return m_reqMgr.Wait(waiter);
}

__attribute__((noinline)) void GcdServiceClient::OnSendProgress(const gcd_core::GcdCallbackEvent *ev)
{
	if (ev->result == gcd_core::kErrStreamItem) {
		SceInt32 percent = static_cast<SceInt32>(
			reinterpret_cast<intptr_t>(ev->argA));
		GetApp()->GetEventMgr().PostMain(EV_SEND_PROGRESS, percent);
	}
}

void GcdServiceClient::OnIndexIconCallback(const gcd_core::GcdCallbackEvent *ev)
{
	if (ev->result == 0 && ev->argB != NULL) {
		paf::common::SharedPtr<paf::File> fp =
			*static_cast<paf::common::SharedPtr<paf::File> *>(ev->argB);
		SceInt32 err = 0;
		paf::intrusive_ptr<paf::graph::Surface> surf =
			DecodeSurfaceFromFile(fp, GetApp()->GetPlugin(), &err, NULL, 2);
		IntrusivePtr<IconEntry> icon(
			new IconEntry(GetApp()->GetTitleIdStr().c_str(), surf, paf::string("")));
		GetApp()->GetDataMgr()->SetIndexIcon(icon);
	}
}

void GcdServiceClient::OnThumbnailCallback(const gcd_core::GcdCallbackEvent *ev)
{
	if (ev->result == 0 && ev->argB != NULL) {
		paf::common::SharedPtr<paf::File> fp =
			*static_cast<paf::common::SharedPtr<paf::File> *>(ev->argB);
		SceInt32 err = 0;
		paf::intrusive_ptr<paf::graph::Surface> surf =
			DecodeSurfaceFromFile(fp, GetApp()->GetPlugin(), &err, NULL, 3);
		IntrusivePtr<IconEntry> icon(
			new IconEntry(GetApp()->GetTitleIdStr().c_str(), surf, paf::string("")));
		GetApp()->GetDataMgr()->SetThumbnail(icon);
	}
}

void GcdServiceClient::OnDetailCallback(const gcd_core::GcdCallbackEvent *ev)
{
	gcd_core::GcdItem *item = static_cast<gcd_core::GcdItem *>(ev->argA);
	if (item != NULL) {
		IntrusivePtr<GcdItemEntry> entry(new GcdItemEntry(item, true));
		GetApp()->GetDataMgr()->SetDetailItem(entry);
	}
}

void GcdServiceClient::OnListCallback(const gcd_core::GcdCallbackEvent *ev)
{
	if (ev->result == gcd_core::kErrStreamItem) {
		gcd_core::GcdItem *item = static_cast<gcd_core::GcdItem *>(ev->argA);
		if (item != NULL) {
			IntrusivePtr<GcdItemEntry> entry(new GcdItemEntry(item, false));
			GetApp()->GetDataMgr()->AddOrUpdateListItem(entry);
		}
	} else {
		SceNpWebApi_C42F1E67(m_libCtxId);
		GetApp()->GetDataMgr()->FinalizeListRefresh(ev->result == 0);
	}
}

void GcdServiceClient::OnCoreCallback(const gcd_core::GcdCallbackEvent *ev)
{
	switch (ev->kind) {
	case gcd_core::GCD_REQ_LIST:
		OnListCallback(ev);
		break;
	case gcd_core::GCD_REQ_SEND:
		OnSendProgress(ev);
		break;
	case gcd_core::GCD_REQ_DETAIL:
		OnDetailCallback(ev);
		break;
	case gcd_core::GCD_REQ_THUMBNAIL:
		OnThumbnailCallback(ev);
		break;
	case gcd_core::GCD_REQ_INDEX_ICON:
		OnIndexIconCallback(ev);
		break;
	default:
		break;
	}

	if (ev->result != gcd_core::kErrStreamItem) {
		paf::thread::RMutex &lock = m_reqMgr.GetLock();
		lock.Lock();
		m_reqMgr.NotifyResult(ev->reqId, ev->result);
		lock.Unlock();
	}
}

void GcdServiceClient::StaticCoreCallback(const gcd_core::GcdCallbackEvent *ev, void *userData)
{
	if (userData != NULL)
		static_cast<GcdServiceClient *>(userData)->OnCoreCallback(ev);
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

} /* namespace gcd_dlg */
