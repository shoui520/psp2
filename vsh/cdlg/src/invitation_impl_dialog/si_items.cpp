/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * IconEntry, SiTitleInfo, SiMemberInfo, SiSessionEntry, SiInvitationEntry,
 * UserItem, SiDataManager, SiSendParamWrapper, and SiServiceClient.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/algorithm>
#include <std/string.h>
#include <rtc/rtc.h>
#include <activity_drawobj.h>
#include <graphics/drawobj/draw_obj.h>
#include "si_common.h"

namespace si_dlg {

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

/* --- SiMemberInfo --- */

SiMemberInfo::SiMemberInfo(const char *onlineId, SceInt32 platform)
	: m_onlineId(onlineId != NULL ? onlineId : ""),
	  m_platform(platform)
{
}

/* --- SiSessionEntry --- */

SiSessionEntry::SiSessionEntry(IntrusivePtr<si_core::SiSession> session)
	: m_session(session)
{
	if (session.Get() == NULL)
		return;

	if (session->GetCreatorOnlineId() != NULL)
		m_creator = GetApp()->GetDataMgr()->GetOrCreateUser(session->GetCreatorOnlineId());

	if (session->GetNpTitleDetail() != NULL)
		m_titleInfo = new SiTitleInfo(session->GetNpTitleDetail());

	GetApp()->GetDataMgr()->ClearSessionMembers();
	SceSize count = session->GetMemberCount();
	for (SceSize i = 0; i < count; ++i) {
		IntrusivePtr<SiMemberInfo> info(
			new SiMemberInfo(session->GetMemberOnlineId(i),
					 session->GetMemberPlatform(i)));
		if (info.Get() == NULL)
			break;
		GetApp()->GetDataMgr()->AddSessionMember(info);
	}
}

SiSessionEntry::~SiSessionEntry()
{
}

/* --- SiInvitationEntry --- */

SiInvitationEntry::SiInvitationEntry(IntrusivePtr<si_core::SiInvitation> inv)
	: m_platformMask(0),
	  m_stale(false),
	  m_sessionId("")
{
	m_invitation = inv;
	if (inv.Get() == NULL)
		return;

	const char *sid = inv->GetSessionId();
	m_sessionId = (sid != NULL) ? sid : "";

	if (IsExpired())
		GetApp()->GetDataMgr()->ClearSessionMembers();

	if (inv->GetSession() != NULL) {
		IntrusivePtr<si_core::SiSession> sess(inv->GetSession());
		m_sessionEntry = new SiSessionEntry(sess);
	}

	if (inv->GetFromOnlineId() != NULL)
		m_sender = GetApp()->GetDataMgr()->GetOrCreateUser(inv->GetFromOnlineId());

	if (inv->GetNpTitleDetail() != NULL) {
		if (m_sessionEntry.Get() != NULL)
			m_titleInfo = m_sessionEntry->GetTitleInfo();
		else
			m_titleInfo = new SiTitleInfo(inv->GetNpTitleDetail());
	}

	m_platformMask = inv->GetPlatformMask();
}

SiInvitationEntry::~SiInvitationEntry()
{
}

void SiInvitationEntry::SetInvitation(IntrusivePtr<si_core::SiInvitation> inv)
{
	m_invitation = inv;
}

bool SiInvitationEntry::IsExpired() const
{
	if (m_invitation.Get() == NULL)
		return false;
	if (m_invitation->IsInvalid())
		return true;
	if (m_invitation->GetPostType() == 0 && m_invitation->GetExpiredDateTick() != 0) {
		SceUInt64 nowTick = 0;
		paf::rtc::GetCurrentTick(&nowTick);
		if (m_invitation->GetExpiredDateTick() < nowTick)
			return true;
	}
	return false;
}

bool SiInvitationEntry::HasVitaPlatform() const
{
	return (m_platformMask & 1u) != 0;
}

bool SiInvitationEntry::IsVitaSupported() const
{
	if ((m_platformMask & 1u) != 0)
		return !IsExpired();
	return false;
}

bool SiInvitationEntry::HasPs4Platform() const
{
	return (m_platformMask & 2u) != 0;
}

/* --- UserItem --- */

UserItem::UserItem(const char *onlineId, bool isSelf)
	: m_flags(isSelf ? 1u : 0u),
	  m_onlineId(onlineId != NULL ? onlineId : ""),
	  m_panelColor(0),
	  m_plusFlag(0),
	  m_memberRoleFlags(0)
{
	sce_paf_memset(&m_npId, 0, sizeof(m_npId));
}

UserItem::~UserItem()
{
}

paf::wstring UserItem::GetOnlineIdWide() const
{
	return si_core::Utf8ToUtf16(m_onlineId);
}

void UserItem::SetNpId(const SceNpId &npId)
{
	m_npId = npId;
	m_onlineId = m_npId.handle.data;
}

bool UserItem::HasResolvedNpId() const
{
	if (sce_paf_strlen(m_npId.handle.data) == 0 || m_onlineId.empty())
		return false;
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

void UserItem::SetMemberRole(SceUInt32 roleMask)
{
	m_memberRoleFlags |= roleMask;
	if (roleMask == 0)
		m_memberRoleFlags = 0;
}

/* --- SiDataManager --- */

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
	for (SceSize i = 0; i < m_items.size(); ++i)
		m_items[i]->SetStale(stale);
	m_itemLock.Unlock();
}

void SiDataManager::FinalizeListRefresh(bool pruneStale)
{
	m_itemLock.Lock();
	if (pruneStale) {
		for (paf::vector<IntrusivePtr<SiInvitationEntry> >::iterator it = m_items.begin();
		     it != m_items.end(); ) {
			if ((*it)->IsStale())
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

/* --- SiSendParamWrapper --- */

SiSendParamWrapper::SiSendParamWrapper()
{
	m_dataSource.type = si_core::DATA_SOURCE_MEMORY;
	m_dataSource.ptr = NULL;
	m_dataSource.size = 0;
}

SiSendParamWrapper::~SiSendParamWrapper()
{
}

/* --- SiServiceClient --- */

SiServiceClient::SiServiceClient()
	: m_initialized(false),
	  m_coreCreated(false),
	  m_libCtxId(0),
	  m_core(NULL)
{
	s_webApiPool = new SceUInt8[0x4000];
}

SiServiceClient::~SiServiceClient()
{
	SceNpWebApi_66CEC1A6(m_libCtxId);
	delete[] s_webApiPool;
	s_webApiPool = NULL;
}

SceInt32 SiServiceClient::CreateCore()
{
	si_core::CreateSiCore(&m_core);
	if (m_core == NULL)
		return -1;
	m_coreCreated = true;
	return 0;
}

void SiServiceClient::DestroyCore()
{
	if (!m_coreCreated)
		return;
	if (m_core != NULL) {
		m_core->Terminate();
		si_core::DestroySiCore(&m_core);
	}
	SceNpWebApi_B280EA3D(m_libCtxId);
}

void SiServiceClient::AbortCurrent()
{
	SceInt32 reqId = m_reqMgr.GetActiveReqId();
	if (reqId > 0 && m_core != NULL)
		m_core->AbortRequest(reqId);
}

SceInt32 SiServiceClient::Initialize()
{
	m_libCtxId = SceNpWebApi_A11FBA1A(0x4000, s_webApiPool, "SceInvitationDialog");
	if (m_libCtxId < 0)
		return -1;
	if (SceNpWebApi_C42F1E67(m_libCtxId) < 0)
		return -1;

	si_core::SiWebApiOps ops;
	sce_paf_memset(&ops, 0, sizeof(ops));
	ops.createRequest = StaticCreateRequest;
	ops.createHandle = StaticCreateHandle;
	ops.deleteHandle = StaticDeleteHandle;

	SceInt32 ret = m_core->Initialize(m_libCtxId, &ops, StaticCoreCallback, this);
	if (ret >= 0) {
		m_initialized = true;
		return 0;
	}
	return ret;
}

SceInt32 SiServiceClient::SendInvitation()
{
	SendState copy = GetApp()->GetSendState();
	SiSendParamWrapper wrapper;
	wrapper.m_message = si_core::Utf16ToUtf8(copy.m_body);

	for (SceSize i = 0; i < copy.m_recipients.size(); ++i)
		wrapper.m_recipients.push_back(copy.m_recipients[i]->GetOnlineId());

	if (ValidateSendParam(&wrapper) != 0)
		return -1;
	if (m_core == NULL)
		return si_core::kErrOutOfMemory;

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestSendInvitation(copy.m_sessionId.c_str(), &wrapper, true);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<SiReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return si_core::kErrOutOfMemory;
	}
	lock.Unlock();

	SceInt32 res = m_reqMgr.Wait(waiter);
	if (res == static_cast<SceInt32>(0x80552909u))
		return si_core::kErrCanceled;
	return res;
}

SceInt32 SiServiceClient::FetchInvitationList()
{
	if (m_core == NULL)
		return si_core::kErrOutOfMemory;
	if (SceNpWebApi_B280EA3D(m_libCtxId) < 0)
		return -1;

	GetApp()->GetDataMgr()->SetAllStale(true);

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestInvitationList(9712, 0, 0);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<SiReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return si_core::kErrOutOfMemory;
	}
	lock.Unlock();
	return m_reqMgr.Wait(waiter);
}

SceInt32 SiServiceClient::FetchSessionInfo(const char *sessionId)
{
	if (sessionId == NULL)
		return -1;
	if (m_core == NULL)
		return si_core::kErrOutOfMemory;

	GetApp()->GetDataMgr()->SetSessionInfo(IntrusivePtr<SiSessionEntry>());

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestSessionInfo(sessionId, 16392);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<SiReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return si_core::kErrOutOfMemory;
	}
	lock.Unlock();
	return m_reqMgr.Wait(waiter);
}

SceInt32 SiServiceClient::FetchInvitationDetail(const char *invitationId)
{
	if (invitationId == NULL)
		return -1;
	if (m_core == NULL)
		return si_core::kErrOutOfMemory;

	GetApp()->GetDataMgr()->SetDetailItem(IntrusivePtr<SiInvitationEntry>());

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestInvitationDetail(invitationId, 30734);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<SiReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return si_core::kErrOutOfMemory;
	}
	lock.Unlock();
	return m_reqMgr.Wait(waiter);
}

SceInt32 SiServiceClient::FetchIndexIcon(const char *invitationId)
{
	if (invitationId == NULL)
		return -1;
	if (m_core == NULL)
		return si_core::kErrOutOfMemory;

	GetApp()->GetDataMgr()->SetIndexIcon(IntrusivePtr<IconEntry>());

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestIndexIcon(invitationId, NULL);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<SiReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return si_core::kErrOutOfMemory;
	}
	lock.Unlock();
	return m_reqMgr.Wait(waiter);
}

SceInt32 SiServiceClient::FetchSessionImage(const char *sessionId)
{
	if (sessionId == NULL)
		return -1;
	if (m_core == NULL)
		return si_core::kErrOutOfMemory;

	GetApp()->GetDataMgr()->SetSessionImage(IntrusivePtr<IconEntry>());

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestSessionImage(sessionId, NULL);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<SiReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return si_core::kErrOutOfMemory;
	}
	lock.Unlock();
	return m_reqMgr.Wait(waiter);
}

SceInt32 SiServiceClient::UpdateInvitationFlag(const char *invitationId, SceUInt32 flagMask)
{
	if (invitationId == NULL)
		return -1;
	if (m_core == NULL)
		return si_core::kErrOutOfMemory;

	paf::thread::RMutex &lock = m_reqMgr.GetLock();
	lock.Lock();
	SceInt32 reqId = m_core->RequestUpdateInvitationFlag(invitationId, flagMask);
	if (reqId < 0) {
		lock.Unlock();
		return reqId;
	}
	IntrusivePtr<SiReqWaiter> waiter = m_reqMgr.Register(reqId);
	if (waiter.Get() == NULL) {
		lock.Unlock();
		return si_core::kErrOutOfMemory;
	}
	lock.Unlock();
	return m_reqMgr.Wait(waiter);
}

void SiServiceClient::OnSessionImageCallback(const si_core::SiCallbackEvent *ev)
{
	if (ev->result == 0 && ev->argB != NULL) {
		paf::common::SharedPtr<paf::File> fp =
			*static_cast<paf::common::SharedPtr<paf::File> *>(ev->argB);
		SceInt32 err = 0;
		paf::intrusive_ptr<paf::graph::Surface> surf =
			DecodeSurfaceFromFile(fp, GetApp()->GetPlugin(), &err, NULL, 3);
		IntrusivePtr<IconEntry> icon(
			new IconEntry(GetApp()->GetTitleIdStr().c_str(), surf, paf::string("")));
		GetApp()->GetDataMgr()->SetSessionImage(icon);
	}
}

void SiServiceClient::OnIndexIconCallback(const si_core::SiCallbackEvent *ev)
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

void SiServiceClient::OnSessionInfoCallback(const si_core::SiCallbackEvent *ev)
{
	si_core::SiSession *sess = static_cast<si_core::SiSession *>(ev->argA);
	if (sess != NULL) {
		IntrusivePtr<SiSessionEntry> entry(
			new SiSessionEntry(IntrusivePtr<si_core::SiSession>(sess)));
		GetApp()->GetDataMgr()->SetSessionInfo(entry);
	}
}

void SiServiceClient::OnDetailCallback(const si_core::SiCallbackEvent *ev)
{
	si_core::SiInvitation *inv = static_cast<si_core::SiInvitation *>(ev->argA);
	if (inv != NULL) {
		IntrusivePtr<si_core::SiInvitation> invPtr(inv);
		IntrusivePtr<SiInvitationEntry> entry(new SiInvitationEntry(invPtr));
		GetApp()->GetDataMgr()->SetDetailItem(entry);
		GetApp()->GetDataMgr()->AddOrUpdateListItem(invPtr);
	}
}

void SiServiceClient::OnListCallback(const si_core::SiCallbackEvent *ev)
{
	if (ev->result == si_core::kErrStreamItem) {
		si_core::SiInvitation *inv = static_cast<si_core::SiInvitation *>(ev->argA);
		if (inv != NULL)
			GetApp()->GetDataMgr()->AddOrUpdateListItem(
				IntrusivePtr<si_core::SiInvitation>(inv));
	} else {
		SceNpWebApi_C42F1E67(m_libCtxId);
		GetApp()->GetDataMgr()->FinalizeListRefresh(ev->result == 0);
	}
}

void SiServiceClient::OnSendProgressCallback(const si_core::SiCallbackEvent *ev)
{
	if (ev->result == si_core::kErrStreamItem) {
		SceInt32 progress = static_cast<SceInt32>(
			reinterpret_cast<intptr_t>(ev->argA));
		GetApp()->GetEventMgr().PostSub(EV_SEND_PROGRESS, progress);
	}
}

void SiServiceClient::OnCoreCallback(const si_core::SiCallbackEvent *ev)
{
	switch (ev->kind) {
	case si_core::SI_REQ_SESSION_INFO:
		OnSessionInfoCallback(ev);
		break;
	case si_core::SI_REQ_SESSION_IMAGE:
		OnSessionImageCallback(ev);
		break;
	case si_core::SI_REQ_SEND_INVITATION:
		OnSendProgressCallback(ev);
		break;
	case si_core::SI_REQ_INVITATION_LIST:
		OnListCallback(ev);
		break;
	case si_core::SI_REQ_INVITATION_DETAIL:
		OnDetailCallback(ev);
		break;
	case si_core::SI_REQ_INDEX_ICON:
		OnIndexIconCallback(ev);
		break;
	case si_core::SI_REQ_PUSH:
	case 21:
		return;
	default:
		break;
	}

	if (ev->result != si_core::kErrStreamItem) {
		paf::thread::RMutex &lock = m_reqMgr.GetLock();
		lock.Lock();
		m_reqMgr.NotifyResult(ev->reqId, ev->result);
		lock.Unlock();
	}
}

void SiServiceClient::StaticCoreCallback(const si_core::SiCallbackEvent *ev, void *userData)
{
	if (userData != NULL)
		static_cast<SiServiceClient *>(userData)->OnCoreCallback(ev);
}

int SiServiceClient::StaticCreateRequest(int libCtxId, const char *apiGroup, const char *path,
					 SceNpWebApiHttpMethod method,
					 const SceNpWebApiContentParameter *content,
					 const void *extraData, SceInt64 *outReqId)
{
	return SceNpWebApi_0D910413(libCtxId, apiGroup, path, method, content, extraData, outReqId);
}

int SiServiceClient::StaticCreateHandle(int libCtxId)
{
	return SceNpWebApi_BED99F66(libCtxId);
}

int SiServiceClient::StaticDeleteHandle(int libCtxId, int handleId)
{
	return SceNpWebApi_1D427258(libCtxId, handleId);
}

} /* namespace si_dlg */
