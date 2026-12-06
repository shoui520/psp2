/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * UserItem, IconEntry, SiDataManager, and SiServiceClient.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/algorithm>
#include <std/string.h>
#include <activity_drawobj.h>
#include "si_common.h"

namespace si_dlg {

namespace {

static const SceSize kWebApiPoolSize = 0x10000u;
static SceUInt8 g_webApiPool[kWebApiPoolSize];

static bool CompareInvitationEntries(const IntrusivePtr<SiInvitationEntry> &lhs,
				     const IntrusivePtr<SiInvitationEntry> &rhs)
{
	if (lhs.Get() == NULL || lhs->GetInvitation() == NULL)
		return false;
	if (rhs.Get() == NULL || rhs->GetInvitation() == NULL)
		return true;
	return lhs->GetInvitation()->GetReceivedDateTick() >
	       rhs->GetInvitation()->GetReceivedDateTick();
}

} /* namespace */

/* --- UserItem --- */

UserItem::UserItem()
	: m_hasNpId(false),
	  m_profileLoaded(false),
	  m_blocked(false),
	  m_panelColor(0xFF404040u)
{
	sce_paf_memset(&m_npId, 0, sizeof(m_npId));
}

UserItem::UserItem(const char *onlineId, const SceNpId *npId)
	: m_onlineId(onlineId != NULL ? onlineId : ""),
	  m_hasNpId(false),
	  m_profileLoaded(false),
	  m_blocked(false),
	  m_panelColor(0xFF404040u)
{
	sce_paf_memset(&m_npId, 0, sizeof(m_npId));
	if (npId != NULL)
		SetNpId(*npId);
}

UserItem::~UserItem()
{
}

void UserItem::SetNpId(const SceNpId &npId)
{
	sce_paf_memcpy(&m_npId, &npId, sizeof(m_npId));
	m_hasNpId = true;
	if (m_onlineId.empty() && npId.handle.data[0] != '\0')
		m_onlineId = npId.handle.data;
}

paf::intrusive_ptr<paf::graph::Surface> UserItem::GetAvatarSurface()
{
	return m_avatar;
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
	if (widget == NULL)
		return;
	if (m_avatar.get() != NULL) {
		paf::common::SharedPtr<ActivityDrawObj> drawObj(new ActivityDrawObj());
		if (drawObj.get() != NULL) {
			drawObj->SetTexture(m_avatar, 0);
			paf::common::SharedPtr<paf::graph::DrawObj> baseObj(drawObj);
			widget->SwapDrawObj(baseObj, 0);
		} else {
			widget->SetTexture(m_avatar);
		}
	}
}

/* --- IconEntry --- */

IconEntry::IconEntry(const char *key, const paf::intrusive_ptr<paf::graph::Surface> &surf,
		     const paf::string &url)
	: m_key(key != NULL ? key : ""),
	  m_url(url),
	  m_surface(surf)
{
}

IconEntry::~IconEntry()
{
}

/* --- SiDataManager --- */

SiDataManager::SiDataManager()
	: m_userLock("SceSessionInvitationDlgUseMapLock", 0),
	  m_itemLock("SceSessionInvitationDlgInvitationListLock", 0),
	  m_iconLock("SceSessionInvitationDlgIconLock", 0)
{
}

SiDataManager::~SiDataManager()
{
	ClearAll();
}

void SiDataManager::ClearAll()
{
	m_userLock.Lock();
	m_users.clear();
	m_userLock.Unlock();

	m_itemLock.Lock();
	m_items.clear();
	m_detailItem.Reset(NULL);
	m_currentSession.Reset(NULL);
	m_itemLock.Unlock();

	m_iconLock.Lock();
	m_indexIcon.Reset(NULL);
	m_sessionImage.Reset(NULL);
	m_titleIcons.clear();
	m_iconLock.Unlock();
}

IntrusivePtr<UserItem> SiDataManager::GetOrCreateUser(const char *onlineId, const SceNpId *npId)
{
	if (onlineId == NULL || onlineId[0] == '\0')
		return IntrusivePtr<UserItem>();

	paf::string key(onlineId);
	m_userLock.Lock();
	paf::map<paf::string, IntrusivePtr<UserItem> >::iterator it = m_users.find(key);
	if (it != m_users.end() && it->second.Get() != NULL) {
		IntrusivePtr<UserItem> found = it->second;
		if (npId != NULL && !found->HasNpId())
			found->SetNpId(*npId);
		m_userLock.Unlock();
		return found;
	}

	IntrusivePtr<UserItem> created(new UserItem(onlineId, npId));
	m_users[key] = created;
	m_userLock.Unlock();
	return created;
}

IntrusivePtr<UserItem> SiDataManager::FindUser(const char *onlineId)
{
	if (onlineId == NULL || onlineId[0] == '\0')
		return IntrusivePtr<UserItem>();
	paf::string key(onlineId);
	m_userLock.Lock();
	paf::map<paf::string, IntrusivePtr<UserItem> >::iterator it = m_users.find(key);
	IntrusivePtr<UserItem> res = (it != m_users.end()) ? it->second : IntrusivePtr<UserItem>();
	m_userLock.Unlock();
	return res;
}

void SiDataManager::MarkAllListItemsDeleted()
{
	m_itemLock.Lock();
	for (SceSize i = 0; i < m_items.size(); ++i) {
		if (m_items[i].Get() != NULL)
			m_items[i]->SetMarkedDeleted(true);
	}
	m_itemLock.Unlock();
}

void SiDataManager::AddOrUpdateListItem(const IntrusivePtr<SiInvitationEntry> &entry)
{
	if (entry.Get() == NULL || entry->GetInvitation() == NULL)
		return;

	const paf::string &invId = entry->GetInvitation()->GetInvitationId();
	m_itemLock.Lock();
	for (SceSize i = 0; i < m_items.size(); ++i) {
		if (m_items[i].Get() != NULL && m_items[i]->GetInvitation() != NULL &&
		    m_items[i]->GetInvitation()->GetInvitationId() == invId) {
			m_items[i] = entry;
			m_items[i]->SetMarkedDeleted(false);
			m_itemLock.Unlock();
			return;
		}
	}
	if (m_items.size() < 100u)
		m_items.push_back(entry);
	m_itemLock.Unlock();
}

void SiDataManager::FinalizeListRefresh(bool pruneDeleted)
{
	m_itemLock.Lock();
	if (pruneDeleted) {
		for (paf::vector<IntrusivePtr<SiInvitationEntry> >::iterator it = m_items.begin();
		     it != m_items.end(); ) {
			if (it->Get() == NULL || (*it)->IsMarkedDeleted())
				it = m_items.erase(it);
			else
				++it;
		}
	}
	if (m_items.size() > 1)
		paf::sort(m_items.begin(), m_items.end(), CompareInvitationEntries);
	m_itemLock.Unlock();
}

void SiDataManager::RemoveListItemById(const paf::string &invId)
{
	m_itemLock.Lock();
	for (paf::vector<IntrusivePtr<SiInvitationEntry> >::iterator it = m_items.begin();
	     it != m_items.end(); ++it) {
		if (it->Get() != NULL && (*it)->GetInvitation() != NULL &&
		    (*it)->GetInvitation()->GetInvitationId() == invId) {
			m_items.erase(it);
			break;
		}
	}
	m_itemLock.Unlock();
}

paf::vector<IntrusivePtr<SiInvitationEntry> > SiDataManager::GetListSnapshot()
{
	m_itemLock.Lock();
	paf::vector<IntrusivePtr<SiInvitationEntry> > copy(m_items);
	m_itemLock.Unlock();
	return copy;
}

SceSize SiDataManager::GetListCount()
{
	m_itemLock.Lock();
	SceSize n = m_items.size();
	m_itemLock.Unlock();
	return n;
}

IntrusivePtr<SiInvitationEntry> SiDataManager::GetDetailItem()
{
	m_itemLock.Lock();
	IntrusivePtr<SiInvitationEntry> cur = m_detailItem;
	m_itemLock.Unlock();
	return cur;
}

void SiDataManager::SetDetailItem(const IntrusivePtr<SiInvitationEntry> &entry)
{
	m_itemLock.Lock();
	m_detailItem = entry;
	m_itemLock.Unlock();
}

IntrusivePtr<si_core::SiSession> SiDataManager::GetCurrentSession()
{
	m_itemLock.Lock();
	IntrusivePtr<si_core::SiSession> cur = m_currentSession;
	m_itemLock.Unlock();
	return cur;
}

void SiDataManager::SetCurrentSession(const IntrusivePtr<si_core::SiSession> &sess)
{
	m_itemLock.Lock();
	m_currentSession = sess;
	m_itemLock.Unlock();
}

IntrusivePtr<IconEntry> SiDataManager::GetIndexIcon()
{
	m_iconLock.Lock();
	IntrusivePtr<IconEntry> cur = m_indexIcon;
	m_iconLock.Unlock();
	return cur;
}

void SiDataManager::SetIndexIcon(const IntrusivePtr<IconEntry> &icon)
{
	m_iconLock.Lock();
	m_indexIcon = icon;
	m_iconLock.Unlock();
}

IntrusivePtr<IconEntry> SiDataManager::GetSessionImage()
{
	m_iconLock.Lock();
	IntrusivePtr<IconEntry> cur = m_sessionImage;
	m_iconLock.Unlock();
	return cur;
}

void SiDataManager::SetSessionImage(const IntrusivePtr<IconEntry> &icon)
{
	m_iconLock.Lock();
	m_sessionImage = icon;
	m_iconLock.Unlock();
}

IntrusivePtr<IconEntry> SiDataManager::FindTitleIcon(const paf::string &titleId)
{
	m_iconLock.Lock();
	paf::map<paf::string, IntrusivePtr<IconEntry> >::iterator it = m_titleIcons.find(titleId);
	IntrusivePtr<IconEntry> res = (it != m_titleIcons.end()) ? it->second : IntrusivePtr<IconEntry>();
	m_iconLock.Unlock();
	return res;
}

void SiDataManager::PutTitleIcon(const paf::string &titleId, const IntrusivePtr<IconEntry> &icon)
{
	m_iconLock.Lock();
	m_titleIcons[titleId] = icon;
	m_iconLock.Unlock();
}

/* --- SiServiceClient --- */

SiServiceClient::SiServiceClient()
	: m_core(NULL),
	  m_libCtxId(-1),
	  m_coreInited(false)
{
}

SiServiceClient::~SiServiceClient()
{
	DestroyCore();
}

SceInt32 SiServiceClient::CreateCore()
{
	if (m_core != NULL)
		return SCE_OK;
	return si_core::CreateSiCore(&m_core, 0x10000100, 0x10000u);
}

void SiServiceClient::DestroyCore()
{
	AbortAll();
	if (m_core != NULL) {
		if (m_coreInited) {
			m_core->Terminate();
			m_coreInited = false;
		}
		si_core::DestroySiCore(&m_core);
		m_core = NULL;
	}
	if (m_libCtxId >= 0) {
		SceNpWebApi_66CEC1A6(m_libCtxId);
		SceNpWebApi_B280EA3D(m_libCtxId);
		m_libCtxId = -1;
	}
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

void SiServiceClient::StaticCoreCallback(const si_core::SiCallbackEvent *ev, void *userData)
{
	SiServiceClient *self = static_cast<SiServiceClient *>(userData);
	if (self != NULL && ev != NULL)
		self->OnCoreCallback(ev);
}

SceInt32 SiServiceClient::Initialize()
{
	if (m_coreInited)
		return SCE_OK;

	SceInt32 ret = CreateCore();
	if (ret < 0)
		return ret;

	m_libCtxId = SceNpWebApi_A11FBA1A(kWebApiPoolSize, g_webApiPool, "SceInvitationDialog");
	if (m_libCtxId < 0)
		return m_libCtxId;

	if (SceNpWebApi_C42F1E67(m_libCtxId) < 0) {
		SceNpWebApi_B280EA3D(m_libCtxId);
		m_libCtxId = -1;
		return si_core::kErrCoreNotInit;
	}

	si_core::SiWebApiOps ops;
	sce_paf_memset(&ops, 0, sizeof(ops));
	ops.createRequest = StaticCreateRequest;
	ops.createHandle = StaticCreateHandle;
	ops.deleteHandle = StaticDeleteHandle;

	ret = m_core->Initialize(m_libCtxId, &ops, StaticCoreCallback, this);
	if (ret >= 0)
		m_coreInited = true;
	return ret;
}

SceInt32 SiServiceClient::FetchInvitationList(const char *sinceDate, SceInt32 seenFilter)
{
	if (!m_coreInited || m_core == NULL)
		return si_core::kErrCoreNotInit;

	if (GetApp()->GetDataMgr() != NULL)
		GetApp()->GetDataMgr()->MarkAllListItemsDeleted();

	m_reqMgr.GetLock().Lock();
	SceInt32 reqId = m_core->RequestInvitationList(sinceDate, seenFilter);
	IntrusivePtr<SiReqWaiter> w;
	if (reqId >= 0)
		w = m_reqMgr.Register(reqId);
	m_reqMgr.GetLock().Unlock();

	if (reqId < 0)
		return reqId;
	SceInt32 ret = m_reqMgr.WaitAndRemove(w);
	if (ret >= 0 && GetApp()->GetDataMgr() != NULL)
		GetApp()->GetDataMgr()->FinalizeListRefresh(true);
	return ret;
}

SceInt32 SiServiceClient::FetchInvitationDetail(const char *invId, SceUInt32 fieldsMask)
{
	if (!m_coreInited || m_core == NULL)
		return si_core::kErrCoreNotInit;
	if (invId == NULL || invId[0] == '\0')
		return si_core::kErrCoreInvalidArg;

	m_reqMgr.GetLock().Lock();
	SceInt32 reqId = m_core->RequestInvitationDetail(invId, fieldsMask);
	IntrusivePtr<SiReqWaiter> w;
	if (reqId >= 0)
		w = m_reqMgr.Register(reqId);
	m_reqMgr.GetLock().Unlock();

	if (reqId < 0)
		return reqId;
	return m_reqMgr.WaitAndRemove(w);
}

SceInt32 SiServiceClient::FetchSessionInfo(const char *sessionId, SceUInt32 fieldsMask)
{
	if (!m_coreInited || m_core == NULL)
		return si_core::kErrCoreNotInit;
	if (sessionId == NULL || sessionId[0] == '\0')
		return si_core::kErrCoreInvalidArg;

	m_reqMgr.GetLock().Lock();
	SceInt32 reqId = m_core->RequestSessionInfo(sessionId, fieldsMask);
	IntrusivePtr<SiReqWaiter> w;
	if (reqId >= 0)
		w = m_reqMgr.Register(reqId);
	m_reqMgr.GetLock().Unlock();

	if (reqId < 0)
		return reqId;
	return m_reqMgr.WaitAndRemove(w);
}

SceInt32 SiServiceClient::SendInvitation(const si_core::SiSendInvitationParam *param, bool withToken)
{
	if (!m_coreInited || m_core == NULL)
		return si_core::kErrCoreNotInit;
	if (param == NULL)
		return si_core::kErrCoreInvalidArg;

	m_reqMgr.GetLock().Lock();
	SceInt32 reqId = m_core->RequestSendInvitation(param, withToken);
	IntrusivePtr<SiReqWaiter> w;
	if (reqId >= 0)
		w = m_reqMgr.Register(reqId);
	m_reqMgr.GetLock().Unlock();

	if (reqId < 0)
		return reqId;
	return m_reqMgr.WaitAndRemove(w);
}

SceInt32 SiServiceClient::UpdateInvitationFlag(const char *invId, SceUInt32 flagsMask)
{
	if (!m_coreInited || m_core == NULL)
		return si_core::kErrCoreNotInit;
	if (invId == NULL || invId[0] == '\0')
		return si_core::kErrCoreInvalidArg;

	m_reqMgr.GetLock().Lock();
	SceInt32 reqId = m_core->RequestUpdateInvitationFlag(invId, flagsMask);
	IntrusivePtr<SiReqWaiter> w;
	if (reqId >= 0)
		w = m_reqMgr.Register(reqId);
	m_reqMgr.GetLock().Unlock();

	if (reqId < 0)
		return reqId;
	return m_reqMgr.WaitAndRemove(w);
}

SceInt32 SiServiceClient::DeleteInvitation(const char *invId)
{
	if (!m_coreInited || m_core == NULL)
		return si_core::kErrCoreNotInit;
	if (invId == NULL || invId[0] == '\0')
		return si_core::kErrCoreInvalidArg;

	m_reqMgr.GetLock().Lock();
	SceInt32 reqId = m_core->RequestDeleteInvitation(invId);
	IntrusivePtr<SiReqWaiter> w;
	if (reqId >= 0)
		w = m_reqMgr.Register(reqId);
	m_reqMgr.GetLock().Unlock();

	if (reqId < 0)
		return reqId;
	SceInt32 ret = m_reqMgr.WaitAndRemove(w);
	if (ret >= 0 && GetApp()->GetDataMgr() != NULL)
		GetApp()->GetDataMgr()->RemoveListItemById(paf::string(invId));
	return ret;
}

SceInt32 SiServiceClient::FetchIndexIcon(const char *invId)
{
	if (!m_coreInited || m_core == NULL)
		return si_core::kErrCoreNotInit;
	if (invId == NULL || invId[0] == '\0')
		return si_core::kErrCoreInvalidArg;

	m_reqMgr.GetLock().Lock();
	SceInt32 reqId = m_core->RequestIndexIcon(invId);
	IntrusivePtr<SiReqWaiter> w;
	if (reqId >= 0)
		w = m_reqMgr.Register(reqId);
	m_reqMgr.GetLock().Unlock();

	if (reqId < 0)
		return reqId;
	return m_reqMgr.WaitAndRemove(w);
}

SceInt32 SiServiceClient::FetchSessionImage(const char *sessionId)
{
	if (!m_coreInited || m_core == NULL)
		return si_core::kErrCoreNotInit;
	if (sessionId == NULL || sessionId[0] == '\0')
		return si_core::kErrCoreInvalidArg;

	m_reqMgr.GetLock().Lock();
	SceInt32 reqId = m_core->RequestSessionImage(sessionId);
	IntrusivePtr<SiReqWaiter> w;
	if (reqId >= 0)
		w = m_reqMgr.Register(reqId);
	m_reqMgr.GetLock().Unlock();

	if (reqId < 0)
		return reqId;
	return m_reqMgr.WaitAndRemove(w);
}

SceInt32 SiServiceClient::JoinSession(const char *sessionId)
{
	if (!m_coreInited || m_core == NULL)
		return si_core::kErrCoreNotInit;
	if (sessionId == NULL || sessionId[0] == '\0')
		return si_core::kErrCoreInvalidArg;

	m_reqMgr.GetLock().Lock();
	SceInt32 reqId = m_core->RequestJoinSession(sessionId);
	IntrusivePtr<SiReqWaiter> w;
	if (reqId >= 0)
		w = m_reqMgr.Register(reqId);
	m_reqMgr.GetLock().Unlock();

	if (reqId < 0)
		return reqId;
	return m_reqMgr.WaitAndRemove(w);
}

SceInt32 SiServiceClient::LeaveSession(const char *sessionId, const char *onlineId)
{
	if (!m_coreInited || m_core == NULL)
		return si_core::kErrCoreNotInit;
	if (sessionId == NULL || onlineId == NULL)
		return si_core::kErrCoreInvalidArg;

	m_reqMgr.GetLock().Lock();
	SceInt32 reqId = m_core->RequestLeaveSession(sessionId, onlineId);
	IntrusivePtr<SiReqWaiter> w;
	if (reqId >= 0)
		w = m_reqMgr.Register(reqId);
	m_reqMgr.GetLock().Unlock();

	if (reqId < 0)
		return reqId;
	return m_reqMgr.WaitAndRemove(w);
}

void SiServiceClient::AbortAll()
{
	if (m_core != NULL)
		m_core->AbortAll();
	m_reqMgr.CancelAll();
}

SceInt32 SiServiceClient::GetSendProgress(SceSize *outSent, SceSize *outTotal)
{
	if (m_core == NULL)
		return si_core::kErrCoreNotInit;
	return m_core->GetSendProgress(outSent, outTotal);
}

void SiServiceClient::OnListCallback(const si_core::SiCallbackEvent *ev)
{
	if (ev->invitation != NULL && GetApp()->GetDataMgr() != NULL) {
		IntrusivePtr<SiInvitationEntry> entry(
			new SiInvitationEntry(ev->invitation, false));
		GetApp()->GetDataMgr()->AddOrUpdateListItem(entry);
	}
}

void SiServiceClient::OnDetailCallback(const si_core::SiCallbackEvent *ev)
{
	if (ev->invitation != NULL && GetApp()->GetDataMgr() != NULL) {
		IntrusivePtr<SiInvitationEntry> entry(
			new SiInvitationEntry(ev->invitation, true));
		GetApp()->GetDataMgr()->SetDetailItem(entry);
		if (ev->invitation->GetSession().Get() != NULL)
			GetApp()->GetDataMgr()->SetCurrentSession(ev->invitation->GetSession());
	}
}

void SiServiceClient::OnSessionInfoCallback(const si_core::SiCallbackEvent *ev)
{
	if (ev->session != NULL && GetApp()->GetDataMgr() != NULL) {
		IntrusivePtr<si_core::SiSession> sess(ev->session);
		GetApp()->GetDataMgr()->SetCurrentSession(sess);
	}
}

void SiServiceClient::OnIndexIconCallback(const si_core::SiCallbackEvent *ev)
{
	if (ev->result >= 0 && ev->streamFile.get() != NULL && GetApp()->GetDataMgr() != NULL) {
		SceInt32 err = 0;
		paf::intrusive_ptr<paf::graph::Surface> surf =
			DecodeSurfaceFromFile(ev->streamFile, GetApp()->GetPlugin(), &err, 2, 1);
		if (surf.get() != NULL) {
			IntrusivePtr<IconEntry> icon(new IconEntry("indexIcon", surf));
			GetApp()->GetDataMgr()->SetIndexIcon(icon);
		}
	}
}

void SiServiceClient::OnSessionImageCallback(const si_core::SiCallbackEvent *ev)
{
	if (ev->result >= 0 && ev->streamFile.get() != NULL && GetApp()->GetDataMgr() != NULL) {
		SceInt32 err = 0;
		paf::intrusive_ptr<paf::graph::Surface> surf =
			DecodeSurfaceFromFile(ev->streamFile, GetApp()->GetPlugin(), &err, 2, 1);
		if (surf.get() != NULL) {
			IntrusivePtr<IconEntry> icon(new IconEntry("sessionImage", surf));
			GetApp()->GetDataMgr()->SetSessionImage(icon);
		}
	}
}

void SiServiceClient::OnCoreCallback(const si_core::SiCallbackEvent *ev)
{
	switch (ev->kind) {
	case si_core::SI_REQ_LIST:
		OnListCallback(ev);
		break;
	case si_core::SI_REQ_DETAIL:
		OnDetailCallback(ev);
		break;
	case si_core::SI_REQ_SESSION_INFO:
		OnSessionInfoCallback(ev);
		break;
	case si_core::SI_REQ_INDEX_ICON:
		OnIndexIconCallback(ev);
		break;
	case si_core::SI_REQ_SESSION_IMAGE:
		OnSessionImageCallback(ev);
		break;
	default:
		break;
	}

	if (ev->result != si_core::kErrCoreStreamItem) {
		m_reqMgr.GetLock().Lock();
		m_reqMgr.NotifyResult(ev->reqId, ev->result);
		m_reqMgr.GetLock().Unlock();
	}
}

} /* namespace si_dlg */
