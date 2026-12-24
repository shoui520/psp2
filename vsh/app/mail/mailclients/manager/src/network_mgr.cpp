/*
 * NetworkManager implementation (0x8104BF08..0x8104E398).
 */
#include "manager/include/network_mgr.h"

#include <std/stdio.h>
#include <std/string.h>
#include <libnetctl.h>
#include <np.h>
#include <np/np_basic.h>
#include <file/localfile.h>
#include <framework.h>
#include <graphics/surface/surface.h>
#include <graphics/gutil.h>
#include <image/image.h>

#include "common/include/mail_types.h"
#include "controller/include/mail_plugin.h"
#include "manager/include/account.h"
#include "manager/include/group_info.h"
#include "manager/include/ui_db.h"
#include "np/np_community/np_community.h"
#include "np/np_utility/np_utility_internal.h"
#include "psn_mail_main/psn_mail_plugin.h"

extern "C" {
SceInt32 sceNpBasicCheckIfPlayerIsBlocked(const SceNpId *npId, bool *isBlocked);
}

namespace mail {

NetworkManager::NetworkManager()
	: paf::thread::Thread(0x10000104, 0x4000, "SceGrpMsgNetworkManager", NULL)
	, m_requests()
	, m_currentRequest()
	, m_mutex("SceGrpMsgRequestList", 0)
	, m_sem("SceGrpMsgRequestList", 0, 256, NULL)
	, m_netState(0)
	, m_npState(0)
	, m_uiDb(NULL)
{
}

NetworkManager::~NetworkManager()
{
}

int32_t NetworkManager::Initialize()
{
	m_uiDb = new UiDb();
	UiDb::OpenDefault(m_uiDb);
	Start();
	return 0;
}

int32_t NetworkManager::Finalize()
{
	Cancel();
	m_sem.Release();
	Join();
	UiDb::CloseDefault(m_uiDb);
	m_uiDb = NULL;
	return 0;
}

void NetworkManager::CheckCallbacks()
{
	sceNetCtlCheckCallback();
	sceNpCheckCallback();
}

bool NetworkManager::IsNetConnected() const
{
	return m_netState == 3;
}

bool NetworkManager::IsSignedIn() const
{
	if (m_netState == 3) {
		if (m_npState == 2 || m_npState == 3)
			return true;
	}
	return false;
}

paf::intrusive_ptr<NetworkRequest> NetworkManager::RequestLookupNpId(
	paf::intrusive_ptr<Address> addr, bool urgent)
{
	NetworkRequest *request = new NetworkRequest(NetworkRequest::REQ_LOOKUP_NPID);
	if (request == NULL)
		return paf::intrusive_ptr<NetworkRequest>(NULL);
	paf::intrusive_ptr<NetworkRequest> req(request);
	req->SetObjArg(0, addr);
	req->m_flags |= urgent ? 1 : 0;
	paf::thread::MutexLock lock(&m_mutex);
	m_requests.push_front(req);
	m_sem.Release();
	return req;
}

paf::intrusive_ptr<NetworkRequest> NetworkManager::RequestCheckRecipientsInternal(
	const paf::vector<paf::string> &onlineIds, bool urgent, int32_t reqType)
{
	NetworkRequest *request = new NetworkRequest(reqType);
	if (request == NULL)
		return paf::intrusive_ptr<NetworkRequest>(NULL);
	paf::intrusive_ptr<NetworkRequest> req(request);
	ValueBox<paf::vector<paf::string> > *box =
		new ValueBox<paf::vector<paf::string> >(onlineIds);
	if (box == NULL)
		return paf::intrusive_ptr<NetworkRequest>(NULL);
	req->SetObjArg(0, paf::intrusive_ptr<paf::common::RefObj>(box));
	req->m_flags |= urgent ? 1 : 0;
	paf::thread::MutexLock lock(&m_mutex);
	m_requests.push_front(req);
	m_sem.Release();
	return req;
}

paf::intrusive_ptr<NetworkRequest> NetworkManager::RequestCheckSingleRecipient(
	const paf::string &onlineId, bool urgent)
{
	paf::vector<paf::string> list;
	list.push_back(onlineId);
	return RequestCheckRecipientsInternal(list, urgent, NetworkRequest::REQ_CHECK_RECIPIENT);
}

paf::intrusive_ptr<NetworkRequest> NetworkManager::RequestCheckRecipients(
	const paf::vector<paf::string> &onlineIds, bool urgent)
{
	return RequestCheckRecipientsInternal(onlineIds, urgent, NetworkRequest::REQ_CHECK_RECIPIENTS);
}

paf::intrusive_ptr<NetworkRequest> NetworkManager::RequestFetchAvatar(
	paf::intrusive_ptr<Address> addr, bool urgent)
{
	if (addr.get() == NULL || addr->m_avatarState != 0)
		return paf::intrusive_ptr<NetworkRequest>(NULL);
	NetworkRequest *request = new NetworkRequest(NetworkRequest::REQ_FETCH_AVATAR);
	if (request == NULL)
		return paf::intrusive_ptr<NetworkRequest>(NULL);
	paf::intrusive_ptr<NetworkRequest> req(request);
	req->SetObjArg(0, addr);
	req->m_flags |= urgent ? 1 : 0;
	addr->m_avatarState = 1;
	paf::thread::MutexLock lock(&m_mutex);
	m_requests.push_back(req);
	m_sem.Release();
	return req;
}

paf::intrusive_ptr<NetworkRequest> NetworkManager::RequestFetchGroupAvatars(
	paf::intrusive_ptr<GroupInfo> group, bool urgent, int32_t maxCount)
{
	if (group.get() == NULL)
		return paf::intrusive_ptr<NetworkRequest>(NULL);
	paf::vector<paf::intrusive_ptr<Address> > members = group->GetMembers();
	paf::vector<paf::intrusive_ptr<Address> > pending;
	for (int32_t i = 0; i < static_cast<int32_t>(members.size()); ++i) {
		if (maxCount > 0 && i >= maxCount)
			break;
		paf::intrusive_ptr<Address> addr = members[i];
		if (addr->m_avatarState == 0 || addr->m_avatarState == 5) {
			pending.push_back(addr);
			addr->m_avatarState = 1;
		}
	}
	if (pending.empty())
		return paf::intrusive_ptr<NetworkRequest>(NULL);

	NetworkRequest *request = new NetworkRequest(NetworkRequest::REQ_FETCH_GROUP_AVATARS);
	if (request == NULL)
		return paf::intrusive_ptr<NetworkRequest>(NULL);
	paf::intrusive_ptr<NetworkRequest> req(request);
	ValueBox<paf::vector<paf::intrusive_ptr<Address> > > *box =
		new ValueBox<paf::vector<paf::intrusive_ptr<Address> > >(pending);
	req->SetObjArg(0, paf::intrusive_ptr<paf::common::RefObj>(box));
	req->SetObjArg(1, group);
	req->m_flags |= urgent ? 1 : 0;
	paf::thread::MutexLock lock(&m_mutex);
	m_requests.push_back(req);
	m_sem.Release();
	return req;
}

paf::intrusive_ptr<NetworkRequest> NetworkManager::RequestLoadThumbSurface(
	const paf::string &path, bool urgent)
{
	NetworkRequest *request = new NetworkRequest(NetworkRequest::REQ_LOAD_THUMB_SURFACE);
	if (request == NULL)
		return paf::intrusive_ptr<NetworkRequest>(NULL);
	paf::intrusive_ptr<NetworkRequest> req(request);
	req->SetStringArg(0, path);
	req->m_flags |= urgent ? 1 : 0;
	paf::thread::MutexLock lock(&m_mutex);
	m_requests.push_front(req);
	m_sem.Release();
	return req;
}

paf::intrusive_ptr<NetworkRequest> NetworkManager::RequestGetTitleInfo(
	const paf::string &titleId, bool urgent)
{
	NetworkRequest *request = new NetworkRequest(NetworkRequest::REQ_GET_TITLE_INFO);
	if (request == NULL)
		return paf::intrusive_ptr<NetworkRequest>(NULL);
	paf::intrusive_ptr<NetworkRequest> req(request);
	req->SetStringArg(0, titleId);
	req->m_flags |= urgent ? 1 : 0;
	paf::thread::MutexLock lock(&m_mutex);
	m_requests.push_front(req);
	m_sem.Release();
	return req;
}

typedef ValueBox<paf::vector<paf::string> > RecipientsBox;

/* walks the recipients of a cancelled request; the release build prints nothing */
static inline void DumpRecipients(paf::vector<paf::string> &onlineIds)
{
	for (paf::vector<paf::string>::iterator it = onlineIds.begin(); it != onlineIds.end(); ++it) {
	}
}

void NetworkManager::CancelRequests(int32_t reqType,
				    paf::intrusive_ptr<paf::common::RefObj> target)
{
	paf::thread::MutexLock lock(&m_mutex);
	for (paf::list<paf::intrusive_ptr<NetworkRequest> >::iterator it = m_requests.begin();
	     it != m_requests.end(); ) {
		NetworkRequest *req = it->get();
		if (req->m_reqType != reqType) {
			++it;
			continue;
		}
		switch (reqType) {
		case NetworkRequest::REQ_CHECK_RECIPIENT: {
			paf::intrusive_ptr<RecipientsBox> box = paf::static_pointer_cast<RecipientsBox>(req->GetObjArg(0));
			if (box.get() != NULL)
				DumpRecipients(box->m_value);
			it = m_requests.erase(it);
			break;
		}
		case NetworkRequest::REQ_FETCH_GROUP_AVATARS:
			if (target.get() != NULL && req->GetObjArg(1).get() == target.get())
				it = m_requests.erase(it);
			else
				++it;
			break;
		default:
			it = m_requests.erase(it);
			break;
		}
	}
	if (m_currentRequest.get() != NULL && m_currentRequest->m_reqType == reqType) {
		switch (reqType) {
		case NetworkRequest::REQ_CHECK_RECIPIENT: {
			paf::intrusive_ptr<RecipientsBox> box = paf::static_pointer_cast<RecipientsBox>(m_currentRequest->GetObjArg(0));
			if (box.get() != NULL)
				DumpRecipients(box->m_value);
			m_currentRequest->m_flags |= 2u;
			break;
		}
		case NetworkRequest::REQ_FETCH_GROUP_AVATARS:
			if (target.get() != NULL && m_currentRequest->GetObjArg(1).get() == target.get())
				m_currentRequest->m_flags |= 2u;
			break;
		default:
			m_currentRequest->m_flags |= 2u;
			break;
		}
	}
}

static inline int32_t LookupNpId(const SceNpId *selfNpId, const paf::string &onlineIdStr,
				 SceNpId *npId)
{
	SceNpOnlineId onlineId = { { 0 } };
	sce_paf_strncpy(onlineId.data, onlineIdStr.c_str(), SCE_NP_ONLINEID_MAX_LENGTH);

	int32_t ret = npCommunityCreateTitleCtx(NULL, selfNpId);
	if (ret >= 0) {
		int32_t titleCtx = ret;
		ret = npCommunityCreateRequest(titleCtx);
		if (ret >= 0) {
			int32_t reqId = ret;
			ret = npCommunityLookupNpId(reqId, &onlineId, npId, NULL);
			npCommunityDeleteRequest(reqId);
		}
		npCommunityDeleteTitleCtx(titleCtx);
	}
	return ret;
}

int32_t NetworkManager::ProcessRequest(paf::intrusive_ptr<NetworkRequest> req)
{
	int32_t ret = 0;
	int32_t titleCtx = 0;
	int32_t reqId = 0;

	switch (req->m_reqType) {
	case NetworkRequest::REQ_LOOKUP_NPID: {
		paf::intrusive_ptr<Address> selfAddr =
			PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress();
		paf::intrusive_ptr<Address> target = paf::static_pointer_cast<Address>(req->m_objArgs[0]);
		if (!target->IsOnlineIdEqualNpId()) {
			bool fromFriends = false;
			ret = UiDb::LoadAddressInfo(m_uiDb, target, &fromFriends);
			if (ret != 0) {
				SceNpId npId;
				ret = LookupNpId(&selfAddr->m_npId, target->m_onlineId, &npId);
				if (ret == 0) {
					target->SetNpId(&npId);
				} else if (m_netState != 3) {
					ret = MAIL_ERROR_NET_DISCONNECTED;
				}
			}
		}
		break;
	}
	case NetworkRequest::REQ_CHECK_RECIPIENT:
	case NetworkRequest::REQ_CHECK_RECIPIENTS: {
		paf::intrusive_ptr<ValueBox<paf::vector<paf::string> > > inBox(
			static_cast<ValueBox<paf::vector<paf::string> > *>(req->m_objArgs[0].get()));
		if (inBox.get() == NULL)
			break;
		paf::intrusive_ptr<Address> selfAddr =
			PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress();
		paf::vector<paf::string> failedList;
		for (size_t i = 0; i < inBox->m_value.size(); ++i) {
			SceNpId npId;
			int32_t lret = LookupNpId(&selfAddr->m_npId, inBox->m_value[i], &npId);
			if (lret != 0) {
				if (m_netState != 3) {
					ret = MAIL_ERROR_NET_DISCONNECTED;
					break;
				}
				ret = lret;
				failedList.push_back(inBox->m_value[i]);
			} else {
				bool isBlocked = false;
				sceNpBasicCheckIfPlayerIsBlocked(&npId, &isBlocked);
				if (isBlocked) {
					ret = MAIL_ERROR_BLOCKED_USER;
					failedList.push_back(inBox->m_value[i]);
				}
			}
		}
		if (!failedList.empty()) {
			paf::intrusive_ptr<ValueBox<paf::vector<paf::string> > > outBox(
				new ValueBox<paf::vector<paf::string> >(failedList));
			if (outBox.get() == NULL) {
				ret = MAIL_ERROR_OUT_OF_MEMORY;
				break;
			}
			req->SetObjArg(1, outBox);
		}
		break;
	}
	case NetworkRequest::REQ_FETCH_AVATAR: {
		paf::intrusive_ptr<Address> selfAddr =
			PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress();
		paf::intrusive_ptr<Address> target = paf::static_pointer_cast<Address>(req->m_objArgs[0]);
		bool fromFriends = false;
		ret = UiDb::LoadAddressInfo(m_uiDb, target, &fromFriends);
		if ((ret == 0 && fromFriends) || ((ret == 0 && !fromFriends) && m_netState != 3))
			break;
		SceNpId npId;
		if (target->IsOnlineIdEqualNpId()) {
			npId = target->m_npId;
		} else {
			int32_t lret = LookupNpId(&selfAddr->m_npId, target->m_onlineId, &npId);
			ret = lret;
			if (lret != 0) {
				target->m_avatarState = 5;
				break;
			}
			target->SetNpId(&npId);
		}

		int32_t newState = 3;
		ret = npCommunityCreateTitleCtx(NULL, &selfAddr->m_npId);
		if (ret >= 0) {
			titleCtx = ret;
			ret = npCommunityCreateRequest(titleCtx);
			if (ret >= 0) {
				reqId = ret;
				NpLookupProfile profile = { { { { 0 } } } };
				SceSize avatarSize = 0;
				ret = npCommunityGetUserProfile(
					reqId, 3, 2, &npId, &profile,
					NULL, 10240, &avatarSize,
					NULL, 0, NULL, NULL);
				if (ret < 0) {
					newState = 5;
				} else {
					target->UpdateProfile(
						profile.icon.data,
						&profile.panel,
						profile.plusIcon != 0);
					UiDb::SaveAddress(m_uiDb, target);
					newState = 2;
				}
				npCommunityDeleteRequest(reqId);
			}
			npCommunityDeleteTitleCtx(titleCtx);
		}
		target->m_avatarState = newState;
		break;
	}
	case NetworkRequest::REQ_FETCH_GROUP_AVATARS: {
		paf::intrusive_ptr<Address> selfAddr =
			PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress();
		paf::intrusive_ptr<ValueBox<paf::vector<paf::intrusive_ptr<Address> > > > inBox(
			static_cast<ValueBox<paf::vector<paf::intrusive_ptr<Address> > > *>(
				req->m_objArgs[0].get()));
		paf::vector<paf::intrusive_ptr<Address> > inputList = inBox->m_value;
		paf::vector<paf::intrusive_ptr<Address> > toFetch;
		bool allResolved = true;
		for (size_t i = 0; i < inputList.size(); ++i) {
			paf::intrusive_ptr<Address> addr = inputList[i];
			bool fromFriends = false;
			int32_t lret = UiDb::LoadAddressInfo(m_uiDb, addr, &fromFriends);
			ret = lret;
			if ((lret == 0 && fromFriends) || ((lret == 0 && !fromFriends) && m_netState != 3))
				continue;
			toFetch.push_back(addr);
			if (!addr->IsOnlineIdEqualNpId() && allResolved) {
				SceNpId npId;
				int32_t nret = LookupNpId(&selfAddr->m_npId, addr->m_onlineId, &npId);
				ret = nret;
				if (nret != 0)
					allResolved = false;
				else
					addr->SetNpId(&npId);
			}
		}

		if (toFetch.empty() || !allResolved) {
			for (size_t i = 0; i < toFetch.size(); ++i)
				toFetch[i]->m_avatarState = 5;
			break;
		}

		ret = npCommunityCreateTitleCtx(NULL, &selfAddr->m_npId);
		if (ret >= 0) {
			titleCtx = ret;
			ret = npCommunityCreateRequest(titleCtx);
			if (ret >= 0) {
				reqId = ret;
				size_t count = toFetch.size();
				SceNpId npIds[count];
				NpLookupProfile profiles[count];
				SceInt32 results[count];
				for (size_t i = 0; i < count; ++i)
					npIds[i] = toFetch[i]->m_npId;
				ret = npCommunityGetUserProfiles(
					reqId, 3, 2, npIds, static_cast<SceUInt32>(count),
					profiles, results);
				if (ret >= 0) {
					for (size_t i = 0; i < count; ++i) {
						for (paf::vector<paf::intrusive_ptr<Address> >::iterator it =
							     toFetch.begin();
						     it != toFetch.end(); ++it) {
							if (sce_paf_strcasecmp(
								    (*it)->m_npId.handle.data,
								    profiles[i].npId.handle.data) == 0) {
								if (results[i] != 0) {
									(*it)->m_avatarState = 5;
									toFetch.erase(it);
								} else {
									(*it)->UpdateProfile(
										profiles[i].icon.data,
										&profiles[i].panel,
										profiles[i].plusIcon != 0);
								}
								break;
							}
						}
					}
					UiDb::SaveAddressList(m_uiDb, toFetch);
				}
				npCommunityDeleteRequest(reqId);
			}
			npCommunityDeleteTitleCtx(titleCtx);
		}
		break;
	}
	case NetworkRequest::REQ_LOAD_THUMB_SURFACE: {
		int32_t openErr = 0;
		paf::common::SharedPtr<paf::File> file =
			paf::LocalFile::Open(req->m_strArgs[0].c_str(), 0x10001u, 0, &openErr);
		if (file.get() == NULL) {
			ret = MAIL_ERROR_PLAY_IMAGE;
			break;
		}
		paf::graph::SurfacePool *pool = paf::gutil::GetDefaultSurfacePool();
		paf::graph::Surface::LoadOption opt;
		opt.scale.w = 96;
		opt.scale.h = 96;
		opt.resize_type = paf::image::ImageResizeType_NearestNeighbor;
		opt.keep_aspect = true;
		opt.image_order = ImageOrder_NONE;

		paf::common::SharedPtr<paf::image::Image> img =
			paf::image::Image::Open(req->m_strArgs[0].c_str(), NULL,
						paf::image::ImageFormat_None, 0, 0);
		if (img.get() == NULL) {
			ret = MAIL_ERROR_PLAY_IMAGE;
			break;
		}
		paf::image::ImageExtent ext = img->GetExtent();
		if (ext.h >= ext.w) {
			if (ext.h > ext.w) {
				opt.sub_rect.origin.x = 0;
				opt.sub_rect.origin.y = (ext.h - ext.w) / 2;
				opt.sub_rect.extent.w = ext.w;
				opt.sub_rect.extent.h = ext.w;
			}
		} else {
			opt.sub_rect.origin.x = (ext.w - ext.h) / 2;
			opt.sub_rect.origin.y = 0;
			opt.sub_rect.extent.w = ext.h;
			opt.sub_rect.extent.h = ext.h;
		}
		paf::intrusive_ptr<paf::graph::Surface> surf =
			paf::graph::Surface::Load(pool, file, &opt);
		if (surf.get() == NULL) {
			ret = MAIL_ERROR_PLAY_IMAGE;
			break;
		}
		paf::intrusive_ptr<ValueBox<paf::intrusive_ptr<paf::graph::Surface> > > box(
			new ValueBox<paf::intrusive_ptr<paf::graph::Surface> >(surf));
		if (box.get() == NULL) {
			ret = MAIL_ERROR_OUT_OF_MEMORY;
			break;
		}
		req->SetObjArg(1, box);
		break;
	}
	case NetworkRequest::REQ_GET_TITLE_INFO: {
		paf::string titleId = req->m_strArgs[0];
		ret = MAIL_ERROR_GENERIC;
		paf::intrusive_ptr<Address> selfAddr =
			PsnMailPlugin::GetInstance()->GetAccount()->GetSelfAddress();
		int32_t result = npCommunityCreateTitleCtx(NULL, &selfAddr->m_npId);
		if (result >= 0) {
			titleCtx = result;
			result = npCommunityCreateRequest(titleCtx);
			if (result >= 0) {
				reqId = result;
				NpCommunityTitleInfo info = { { 0 } };
				int32_t locale = 1;
				paf::Framework *framework = paf::Framework::Instance();
				if (framework != NULL)
					locale = framework->GetLocale();
				char commId[13];
				sce_paf_snprintf(commId, sizeof(commId), "%s_00", titleId.c_str());
				if (npCommunityGetTitleInfo(reqId, commId, locale, &info) >= 0) {
					req->SetStringArg(1, paf::string(info.name));
					ret = 0;
				}
				npCommunityDeleteRequest(reqId);
			}
			npCommunityDeleteTitleCtx(titleCtx);
		}
		break;
	}
	default:
		break;
	}

	if (reqId != 0)
		npCommunityDeleteRequest(reqId);
	if (titleCtx != 0)
		npCommunityDeleteTitleCtx(titleCtx);
	return ret;
}

void NetworkManager::EntryFunction()
{
	int32_t cid = -1;
	sceNetCtlInetRegisterCallback(&NetworkManager::OnNetCtlEvent, this, &cid);
	int32_t state = 0;
	if (sceNetCtlInetGetState(&state) == 0)
		m_netState = state;
	sceNpRegisterServiceStateCallback(&NetworkManager::OnNpServiceState, this);
	SceNpServiceState npState = SCE_NP_SERVICE_STATE_UNKNOWN;
	if (sceNpGetServiceState(&npState) == 0)
		m_npState = static_cast<int32_t>(npState);

	for (;;) {
		m_sem.Acquire();
		if (IsCanceled())
			break;
		m_mutex.Lock();
		if (m_requests.size() == 0) {
			m_mutex.Unlock();
			continue;
		}
		paf::intrusive_ptr<NetworkRequest> req = m_requests.front();
		m_requests.pop_front();
		m_currentRequest = req;
		m_mutex.Unlock();

		if (req.get() != NULL) {
			int32_t res = ProcessRequest(req);
			m_mutex.Lock();
			m_currentRequest = NULL;
			m_mutex.Unlock();
			req->SetResult(res);
			req->Notify();
			if ((req->m_flags & 1u) != 0) {
				PsnMailPlugin::GetInstance()->m_eventMgr.PostMainEvent(
					3, static_cast<uint32_t>(res), 0,
					req);
			} else {
				PsnMailPlugin::GetInstance()->m_eventMgr.PostBgEvent(
					3, static_cast<uint32_t>(res), 0,
					req);
			}
		}
	}

	sceNpUnregisterServiceStateCallback();
	sceNetCtlInetUnregisterCallback(cid);
}

void NetworkManager::OnNetCtlEvent(int32_t eventType, void *arg)
{
	NetworkManager *self = static_cast<NetworkManager *>(arg);
	int32_t prevState = self->m_netState;
	switch (eventType) {
	case SCE_NET_CTL_EVENT_TYPE_DISCONNECTED:
		self->m_netState = 0;
		break;
	case SCE_NET_CTL_EVENT_TYPE_DISCONNECT_REQ_FINISHED:
		self->m_netState = 0;
		break;
	case SCE_NET_CTL_EVENT_TYPE_IPOBTAINED:
		self->m_netState = SCE_NET_CTL_STATE_IPOBTAINED;
		break;
	}

	if (prevState != self->m_netState) {
		PsnMailPlugin::GetInstance()->m_eventMgr.PostBgEvent(
			45, self->m_netState,
			0, paf::intrusive_ptr<paf::common::RefObj>(NULL));
	}
}

void NetworkManager::OnNpServiceState(SceNpServiceState state, SceInt32 errCode, void *arg)
{
	(void)errCode;
	NetworkManager *self = static_cast<NetworkManager *>(arg);
	int32_t st = static_cast<int32_t>(state);
	if (self->m_npState != st) {
		self->m_npState = st;
		int64_t signedIn = (st == 2 || st == 3) ? 1LL : 0LL;
		PsnMailPlugin::GetInstance()->m_eventMgr.PostBgEvent(
			46, st,
			signedIn, paf::intrusive_ptr<paf::common::RefObj>(NULL));
	}
}

} /* namespace mail */
