/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * NetworkManager background worker: NP community profiles, title icon info,
 * HTTP image loading, NP ID lookup, and blocked-player checks.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <file/httpfile.h>
#include <graphics/surface/surface.h>
#include <np/np_community/np_community.h>
#include <np/np_utility/np_utility_internal.h>
#include "si_common.h"

namespace si_dlg {

bool NetworkManager::s_aborted = false;

static SceUInt32 bswap32(SceUInt32 v)
{
	return ((v & 0x000000FFu) << 24) |
	       ((v & 0x0000FF00u) << 8)  |
	       ((v & 0x00FF0000u) >> 8)  |
	       ((v & 0xFF000000u) >> 24);
}

NetworkManager::NetworkManager()
	: paf::thread::Thread(0x10000102, 0x4000, "SceSessionInvitationDlgNetworkManager", NULL),
	  m_titleCtxId(-1),
	  m_started(false)
{
	m_sema.Create("SceSessionInvitationDlgNetwork", 0, 256);
	m_mutex.Create("SceSessionInvitationDlgNetwork");
	m_httpFile = paf::common::SharedPtr<paf::HttpFile>(new paf::HttpFile());
}

NetworkManager::~NetworkManager()
{
	m_sema.Destroy();
}

SceInt32 NetworkManager::Start()
{
	IntrusivePtr<UserItem> selfUser = GetApp()->GetDataMgr()->GetSelfUser();
	if (selfUser.Get() == NULL)
		return 0;

	GetApp()->GetEventMgr().AddListener(this);
	if (paf::thread::Thread::Start() != 0) {
		GetApp()->GetEventMgr().RemoveListener(this);
		return -1;
	}

	m_titleCtxId = npCommunityCreateTitleCtx(&GetApp()->GetCommId(), &selfUser->m_npId);
	if (m_titleCtxId < 0) {
		GetApp()->GetEventMgr().RemoveListener(this);
		Cancel();
		m_sema.Signal();
		Join();
		return -1;
	}

	m_started = true;
	return 0;
}

void NetworkManager::Stop()
{
	if (!m_started)
		return;

	s_aborted = true;
	if (m_httpFile.get() != NULL) {
		m_httpFile->Abort();
		m_httpFile.reset();
	}

	npCommunityDeleteTitleCtx(m_titleCtxId);
	GetApp()->GetEventMgr().RemoveListener(this);
	Cancel();
	m_sema.Signal();
	Join();
}

SceInt32 NetworkManager::OnEvent(IntrusivePtr<DialogEvent> ev)
{
	switch (ev->m_id) {
	case EV_NET_FETCH_PROFILE: {
		IntrusivePtr<UserItem> user(static_cast<UserItem *>(ev->m_obj.Get()));
		si_core::ScopedLock lock(&m_mutex);

		if (m_activeEvent.Get() != NULL &&
		    m_activeEvent->m_id == EV_NET_FETCH_PROFILE) {
			if (m_activeEvent->m_obj.Get() == user.Get())
				return 0;
		}
		for (SceSize i = 0; i < m_pendingUsers.size(); ++i) {
			if (m_pendingUsers[i].Get() == user.Get())
				return 0;
		}
		if (user.Get() == NULL)
			return 0;

		m_pendingUsers.push_back(user);
		if (m_pendingUsers.size() > 1)
			return 0;

		m_queue.push_back(ev);
		m_sema.Signal();
		return 1;
	}
	case EV_NET_LOOKUP_NPIDS:
	case EV_NET_CHECK_BLOCKED:
	case EV_NET_FETCH_TITLE_ICON:
	case EV_NET_LOAD_IMAGE: {
		si_core::ScopedLock lock(&m_mutex);
		m_queue.push_back(ev);
		m_sema.Signal();
		return 1;
	}
	default:
		return 0;
	}
}

paf::intrusive_ptr<paf::graph::Surface> NetworkManager::LoadHttpImage(
	paf::common::SharedPtr<paf::HttpFile> file, const char *url,
	paf::Plugin *plugin, SceInt32 *outErr, void *cancelCtx, SceInt32 mode)
{
	paf::intrusive_ptr<paf::graph::Surface> result;
	if (s_aborted) {
		if (outErr != NULL)
			*outErr = -1;
		return result;
	}

	if (file.get() == NULL)
		return result;

	if (url == NULL || sce_paf_strlen(url) == 0) {
		if (outErr != NULL)
			*outErr = 0;
		return result;
	}

	paf::HttpFile::OpenArg openArg;
	openArg.ParseUrl(url);
	if (file->Open(&openArg) < 0)
		return result;

	paf::graph::Surface::LoadOption opt;
	opt.cancel_userdata = cancelCtx;
	opt.keep_aspect = true;
	opt.resize_type = paf::image::ImageResizeType_Linear;
	if (mode == 0) {
		opt.scale.w = 64;
		opt.scale.h = 64;
		opt.resize_type = static_cast<paf::image::ImageResizeType>(2);
	} else if (mode == 1) {
		opt.scale.w = 400;
		opt.scale.h = 80;
		opt.resize_type = static_cast<paf::image::ImageResizeType>(2);
	} else if (mode == 2) {
		opt.scale.w = 96;
		opt.scale.h = 96;
	}

	SceInt32 err = -1;
	if (!s_aborted) {
		paf::common::SharedPtr<paf::File> baseFile(file);
		result = paf::graph::Surface::Load(plugin->m_surface_pool, baseFile, &opt);
		err = opt.error;
	}

	if (outErr != NULL)
		*outErr = err;
	file->Close();
	file.reset();
	return result;
}

void NetworkManager::HandleFetchProfiles(const paf::vector<IntrusivePtr<UserItem> > &users)
{
	for (SceSize i = 0; i < users.size(); ++i) {
		if (s_aborted)
			break;

		IntrusivePtr<UserItem> user = users[i];
		if (!user->HasResolvedNpId()) {
			SceNpOnlineId onlineId;
			SceNpId resolved;
			sce_paf_memset(&onlineId, 0, sizeof(onlineId));
			sce_paf_memset(&resolved, 0, sizeof(resolved));
			sce_paf_strncpy(onlineId.data, user->m_onlineId.c_str(), 16);
			SceInt32 reqId = npCommunityCreateRequest(m_titleCtxId);
			if (reqId >= 0) {
				SceInt32 lret = npCommunityLookupNpId(reqId, &onlineId, &resolved, NULL);
				npCommunityDeleteRequest(reqId);
				if (lret < 0)
					continue;
				user->SetNpId(resolved);
			}
		}

		NpLookupProfile profile;
		sce_paf_memset(&profile, 0, sizeof(profile));
		SceSize avatarSize = 0;
		SceInt32 reqId = npCommunityCreateRequest(m_titleCtxId);
		if (reqId >= 0) {
			SceInt32 pret = npCommunityGetUserProfile(
				reqId, 3, 2, &user->m_npId, &profile,
				NULL, 10240, &avatarSize, NULL, 0, NULL, NULL);
			if (pret >= 0) {
				SceUInt32 color = bswap32(profile.panel.color.panel.bgColor);
				SceUInt8 plusFlag = (profile.plusIcon != 0) ? 1 : 0;
				if (user->UpdateProfile(profile.icon.data, profile.panel.panelUrl,
							&color, &plusFlag)) {
					paf::Plugin *plugin = GetApp()->GetPlugin();
					SceInt32 err = 0;
					paf::intrusive_ptr<paf::graph::Surface> avatarSurf =
						LoadHttpImage(m_httpFile, profile.icon.data,
							      plugin, &err, this, 0);
					if (err == 0) {
						paf::intrusive_ptr<paf::graph::Surface> panelSurf =
							LoadHttpImage(m_httpFile, profile.panel.panelUrl,
								      plugin, &err, this, 1);
						if (err == 0) {
							ProfileTextures *pair = new ProfileTextures();
							if (pair != NULL) {
								pair->avatar = avatarSurf;
								pair->panel = panelSurf;
							}
							paf::common::SharedPtr<ProfileTextures> sp(pair);
							m_profileCache.push_back(sp);
							user->SetTextures(paf::common::WeakPtr<ProfileTextures>(sp));
							if (m_profileCache.size() == 6)
								m_profileCache.pop_front();
						}
					}
				}
				GetApp()->GetEventMgr().PostMain(
					EV_NET_FETCH_PROFILE_DONE, 0, 0,
					IntrusivePtr<RefObj>(user.Get()));
			}
			npCommunityDeleteRequest(reqId);
		}
	}
}

void NetworkManager::EntryFunction()
{
	IntrusivePtr<IconEntry> cachedTitleIcon;

	for (;;) {
		m_sema.Wait(NULL);
		if (IsCanceled())
			break;

		paf::vector<IntrusivePtr<UserItem> > batchUsers;
		{
			si_core::ScopedLock lock(&m_mutex);
			if (m_queue.size() == 0)
				continue;
			m_activeEvent = m_queue.front();
			if (m_activeEvent->m_id == EV_NET_FETCH_PROFILE)
				batchUsers.swap(m_pendingUsers);
			m_queue.pop_front();
		}

		if (m_activeEvent.Get() == NULL || s_aborted)
			continue;

		switch (m_activeEvent->m_id) {
		case EV_NET_FETCH_PROFILE:
			HandleFetchProfiles(batchUsers);
			break;

		case EV_NET_LOOKUP_NPIDS: {
			IntrusivePtr<UserItemListPayload> listObj(
				static_cast<UserItemListPayload *>(m_activeEvent->m_obj.Get()));
			SceInt32 ret = 0;
			if (listObj.Get() != NULL) {
				for (SceSize i = 0; i < listObj->m_items.size(); ++i) {
					UserItem *user = listObj->m_items[i].Get();
					SceNpOnlineId onlineId;
					SceNpId npId;
					sce_paf_memset(&onlineId, 0, sizeof(onlineId));
					sce_paf_memset(&npId, 0, sizeof(npId));
					sce_paf_strncpy(onlineId.data, user->m_onlineId.c_str(), 16);
					SceInt32 reqId = npCommunityCreateRequest(m_titleCtxId);
					ret = reqId;
					if (reqId >= 0) {
						ret = npCommunityLookupNpId(reqId, &onlineId, &npId, NULL);
						if (ret >= 0) {
							ret = 0;
							user->SetNpId(npId);
						}
						npCommunityDeleteRequest(reqId);
					}
				}
			}
			GetApp()->GetEventMgr().PostMain(
				EV_NET_LOOKUP_NPIDS_DONE, ret, m_activeEvent->m_valueA,
				m_activeEvent->m_obj);
			break;
		}

		case EV_NET_CHECK_BLOCKED: {
			IntrusivePtr<UserItem> user(
				static_cast<UserItem *>(m_activeEvent->m_obj.Get()));
			SceBool blocked = SCE_FALSE;
			if (user.Get() != NULL)
				sceNpBasicCheckIfPlayerIsBlocked(&user->m_npId, &blocked);
			GetApp()->GetEventMgr().PostMain(
				EV_NET_CHECK_BLOCKED_DONE, blocked ? 1 : 0, 0,
				IntrusivePtr<RefObj>(user.Get()));
			break;
		}

		case EV_NET_FETCH_TITLE_ICON: {
			SceInt32 err = 0;
			if (cachedTitleIcon.Get() == NULL) {
				SceInt32 reqId = npCommunityCreateRequest(m_titleCtxId);
				err = reqId;
				if (reqId >= 0) {
					NpCommunityTitleInfo info;
					sce_paf_memset(&info, 0, sizeof(info));
					char titleIdVer[13];
					sce_paf_snprintf(titleIdVer, sizeof(titleIdVer), "%s_00",
							 GetApp()->GetTitleIdStr().c_str());
					paf::Plugin *plugin = GetApp()->GetPlugin();
					err = npCommunityGetTitleInfo(
						reqId, titleIdVer, plugin->m_locale, &info);
					if (err >= 0) {
						paf::intrusive_ptr<paf::graph::Surface> surf =
							LoadHttpImage(m_httpFile, info.iconUrl,
								      plugin, &err, this, 2);
						cachedTitleIcon = new IconEntry(
							titleIdVer, surf, paf::string(""));
					}
					npCommunityDeleteRequest(reqId);
				}
			}
			GetApp()->GetEventMgr().PostMain(
				EV_NET_FETCH_TITLE_ICON_DONE, err, 0,
				IntrusivePtr<RefObj>(cachedTitleIcon.Get()));
			break;
		}

		case EV_NET_LOAD_IMAGE: {
			SceInt32 err = 0;
			paf::Plugin *plugin = GetApp()->GetPlugin();
			IntrusivePtr<StringPayload> req(
				static_cast<StringPayload *>(m_activeEvent->m_obj.Get()));
			paf::string urlStr;
			if (req.Get() != NULL)
				urlStr = req->m_str;
			paf::intrusive_ptr<paf::graph::Surface> surf =
				LoadHttpImage(m_httpFile, urlStr.c_str(), plugin, &err, this, 2);
			IntrusivePtr<IconEntry> entry(
				new IconEntry(GetApp()->GetTitleIdStr().c_str(), surf, urlStr));
			GetApp()->GetEventMgr().PostMain(
				EV_NET_LOAD_IMAGE_DONE, err, 0,
				IntrusivePtr<RefObj>(entry.Get()));
			break;
		}

		default:
			break;
		}

		{
			si_core::ScopedLock lock(&m_mutex);
			m_activeEvent.Reset(NULL);
		}
	}

	si_core::ScopedLock lock(&m_mutex);
	for (paf::list<IntrusivePtr<DialogEvent> >::iterator it = m_queue.begin();
	     it != m_queue.end(); ++it) {
		(*it)->Cancel();
	}
	m_queue.clear();
}

} /* namespace si_dlg */
