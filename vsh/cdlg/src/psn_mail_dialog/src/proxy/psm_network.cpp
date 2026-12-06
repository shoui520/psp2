/*
 * NpMessageDialogNetwork: background worker for NP community profile fetches,
 * title icon XML retrieval, local/StreamFile image decoding, NP ID lookup,
 * and blocked-player checks.
 */
#include <stddef.h>
#include <scetypes.h>
#include <libsysmodule.h>
#include <libkernel/libkernel.h>
#include <std/stdio.h>
#include <std/string.h>
#include <file/httpfile.h>
#include <file/localfile.h>
#include <graphics/surface/surface.h>
#include <np/np_community/np_community.h>
#include <np/np_utility/np_utility_internal.h>
#include "psm_proxy_common.h"

namespace psm_proxy {

static SceUInt32 bswap32(SceUInt32 v)
{
	return ((v & 0x000000FFu) << 24) |
	       ((v & 0x0000FF00u) << 8)  |
	       ((v & 0x00FF0000u) >> 8)  |
	       ((v & 0xFF000000u) >> 24);
}

NpMessageDialogNetwork::NpMessageDialogNetwork()
	: paf::thread::Thread(0x10000102, 0x4000, "NpMessageDialogNetwork", NULL),
	  m_titleCtxId(-1)
{
	m_sema.Create("NpMessageDialogNetwork", 0, 256);
	m_mutex.Create("NpMessageDialogNetwork");
}

NpMessageDialogNetwork::~NpMessageDialogNetwork()
{
}

void NpMessageDialogNetwork::Register()
{
	GetApp()->GetEventBus().AddListener(this);
	msg_api::IntrusivePtr<UserItem> selfUser = GetApp()->GetTaskMgr()->GetSelfUser();
	if (selfUser) {
		Start();
		m_titleCtxId = npCommunityCreateTitleCtx(&GetApp()->GetCommId(), &selfUser->m_npId);
	}
}

void NpMessageDialogNetwork::Unregister()
{
	GetApp()->GetEventBus().RemoveListener(this);
	Cancel();
	m_sema.Signal();
	Join();
	if (m_titleCtxId >= 0) {
		npCommunityDeleteTitleCtx(m_titleCtxId);
		m_titleCtxId = -1;
	}
}

SceInt32 NpMessageDialogNetwork::OnEvent(msg_api::IntrusivePtr<DialogEvent> ev)
{
	switch (ev->m_id) {
	case EV_NET_FETCH_PROFILE: {
		msg_api::IntrusivePtr<UserItem> user(
			static_cast<UserItem *>(ev->m_obj.Get()));
		msg_api::ScopedLock lock(&m_mutex);

		if (m_activeEvent && m_activeEvent->m_id == EV_NET_FETCH_PROFILE) {
			if (m_activeEvent->m_obj.Get() == user.Get())
				return 0;
		}
		for (SceSize i = 0; i < m_pendingUsers.size(); ++i) {
			if (m_pendingUsers[i].Get() == user.Get())
				return 0;
		}
		if (!user)
			return 0;

		m_pendingUsers.push_back(user);
		if (m_pendingUsers.size() > 1)
			return 0;

		m_queue.push_back(ev);
		m_sema.Signal();
		return 1;
	}
	case EV_NET_FETCH_TITLE_ICON:
	case EV_NET_LOAD_IMAGE:
	case EV_NET_LOOKUP_NPIDS:
	case EV_NET_CHECK_BLOCKED: {
		msg_api::ScopedLock lock(&m_mutex);
		m_queue.push_back(ev);
		m_sema.Signal();
		return 1;
	}
	default:
		return 0;
	}
}

paf::intrusive_ptr<paf::graph::Surface> NpMessageDialogNetwork::LoadSurfaceFromFile(
	paf::common::SharedPtr<paf::File> file, paf::Plugin *plugin, SceInt32 *outErr)
{
	paf::intrusive_ptr<paf::graph::Surface> result;
	if (!file)
		return result;

	paf::graph::Surface::LoadOption opt;
	opt.cancel_userdata = this;
	opt.keep_aspect = true;
	opt.resize_type = paf::image::ImageResizeType_Linear;

	result = paf::graph::Surface::Load(plugin->m_surface_pool, file, &opt);
	file->Close();
	if (outErr != NULL)
		*outErr = opt.error;
	return result;
}

paf::intrusive_ptr<paf::graph::Surface> NpMessageDialogNetwork::LoadSurfaceFromPath(
	const char *path, paf::Plugin *plugin, SceInt32 *outErr)
{
	paf::intrusive_ptr<paf::graph::Surface> result;
	if (path == NULL || sce_paf_strlen(path) == 0) {
		if (outErr != NULL)
			*outErr = 0;
		return result;
	}

	SceInt32 openErr = 0;
	paf::common::SharedPtr<paf::File> file = paf::LocalFile::Open(path, 1, 0, &openErr);
	if (outErr != NULL)
		*outErr = openErr;
	if (!file)
		return result;

	return LoadSurfaceFromFile(file, plugin, outErr);
}

paf::intrusive_ptr<paf::graph::Surface> NpMessageDialogNetwork::LoadSurfaceFromUrl(
	const char *url, paf::Plugin *plugin, SceInt32 *outErr)
{
	paf::intrusive_ptr<paf::graph::Surface> result;
	if (url == NULL || sce_paf_strlen(url) == 0) {
		if (outErr != NULL)
			*outErr = 0;
		return result;
	}

	SceInt32 openErr = 0;
	paf::common::SharedPtr<paf::HttpFile> file = paf::HttpFile::Open(url, &openErr, 0);
	if (outErr != NULL)
		*outErr = openErr;
	if (!file)
		return result;

	paf::common::SharedPtr<paf::File> baseFile(file);
	return LoadSurfaceFromFile(baseFile, plugin, outErr);
}

void NpMessageDialogNetwork::EntryFunction()
{
	for (;;) {
		m_sema.Wait(NULL);
		if (IsCanceled())
			break;

		paf::vector<msg_api::IntrusivePtr<UserItem> > batchUsers;
		{
			msg_api::ScopedLock lock(&m_mutex);
			if (m_queue.size() == 0)
				continue;
			m_activeEvent = m_queue.front();
			if (m_activeEvent->m_id == EV_NET_FETCH_PROFILE)
				batchUsers.swap(m_pendingUsers);
			m_queue.pop_front();
		}

		if (!m_activeEvent)
			continue;

		switch (m_activeEvent->m_id) {
		case EV_NET_FETCH_PROFILE: {
			for (SceSize i = 0; i < batchUsers.size(); ++i) {
				msg_api::IntrusivePtr<UserItem> user = batchUsers[i];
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
								LoadSurfaceFromUrl(profile.icon.data, plugin, &err);
							if (err == 0) {
								paf::intrusive_ptr<paf::graph::Surface> panelSurf =
									LoadSurfaceFromUrl(profile.panel.panelUrl, plugin, &err);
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
						GetApp()->GetEventBus().PostMain(
							EV_NET_FETCH_PROFILE_DONE, 0, 0,
							msg_api::IntrusivePtr<msg_api::RefObj>(user.Get()));
					}
					npCommunityDeleteRequest(reqId);
				}
			}
			break;
		}
		case EV_NET_FETCH_TITLE_ICON: {
			NpMessageDialogApp *app = GetApp();
			if (m_titleIconPayload) {
				GetApp()->GetEventBus().PostMain(
					EV_NET_FETCH_TITLE_ICON_DONE, 0, 0,
					msg_api::IntrusivePtr<msg_api::RefObj>(m_titleIconPayload.Get()));
				break;
			}
			SceInt32 reqId = npCommunityCreateRequest(m_titleCtxId);
			if (reqId >= 0) {
				NpCommunityTitleInfo info;
				sce_paf_memset(&info, 0, sizeof(info));
				char titleIdVer[13];
				sce_paf_snprintf(titleIdVer, sizeof(titleIdVer), "%s_00",
						 app->GetTitleIdStr().c_str());
				SceInt32 ret = npCommunityGetTitleInfo(
					reqId, titleIdVer, app->GetPlugin()->m_locale, &info);
				if (ret >= 0) {
					SceInt32 err = 0;
					paf::intrusive_ptr<paf::graph::Surface> surf =
						LoadSurfaceFromUrl(info.iconUrl, app->GetPlugin(), &err);
					m_titleIconPayload = new ImagePayload(app->GetTitleIdStr().c_str(), surf);
					GetApp()->GetEventBus().PostMain(
						EV_NET_FETCH_TITLE_ICON_DONE, err, 0,
						msg_api::IntrusivePtr<msg_api::RefObj>(m_titleIconPayload.Get()));
				}
				npCommunityDeleteRequest(reqId);
			}
			break;
		}
		case EV_NET_LOAD_IMAGE: {
			if ((m_activeEvent->m_valueA & 2) != 0) {
				msg_api::IntrusivePtr<MessageItem> msg(
					static_cast<MessageItem *>(m_activeEvent->m_obj.Get()));
				if (msg && (msg->m_states & 2) != 0) {
					paf::common::SharedPtr<paf::File> file =
						GetApp()->GetTaskMgr()->OpenIndexIcon(msg.Get());
					if (file) {
						SceInt32 err = 0;
						paf::intrusive_ptr<paf::graph::Surface> surf =
							LoadSurfaceFromFile(file, GetApp()->GetPlugin(), &err);
						MessageImageCacheEntry *entry = new MessageImageCacheEntry();
						if (entry != NULL) {
							entry->groupId = 0;
							entry->messageId = msg->m_titleId;
							entry->surface = surf;
						}
						paf::common::SharedPtr<MessageImageCacheEntry> sp(entry);
						m_lastMsgImage = sp;
						msg->SetImageCache(paf::common::WeakPtr<MessageImageCacheEntry>(sp));
						GetApp()->GetEventBus().PostMain(
							EV_NET_LOAD_IMAGE_DONE, err, 2,
							msg_api::IntrusivePtr<msg_api::RefObj>(msg.Get()));
					}
				}
			} else {
				msg_api::IntrusivePtr<LocalImageRequestPayload> req(
					static_cast<LocalImageRequestPayload *>(m_activeEvent->m_obj.Get()));
				if (req && !req->m_path.empty()) {
					SceInt32 err = 0;
					paf::intrusive_ptr<paf::graph::Surface> surf =
						LoadSurfaceFromPath(req->m_path.c_str(), GetApp()->GetPlugin(), &err);
					msg_api::IntrusivePtr<ImagePayload> payload(
						new ImagePayload(req->m_key.c_str(), surf));
					GetApp()->GetEventBus().PostMain(
						EV_NET_LOAD_IMAGE_DONE, err, 0,
						msg_api::IntrusivePtr<msg_api::RefObj>(payload.Get()));
				}
			}
			break;
		}
		case EV_NET_LOOKUP_NPIDS: {
			msg_api::IntrusivePtr<UserItemListPayload> listObj(
				static_cast<UserItemListPayload *>(m_activeEvent->m_obj.Get()));
			SceInt32 ret = 0;
			if (listObj) {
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
			GetApp()->GetEventBus().PostMain(
				EV_NET_LOOKUP_NPIDS_DONE, ret, m_activeEvent->m_valueA,
				m_activeEvent->m_obj);
			break;
		}
		case EV_NET_CHECK_BLOCKED: {
			msg_api::IntrusivePtr<UserItem> user(
				static_cast<UserItem *>(m_activeEvent->m_obj.Get()));
			SceBool blocked = SCE_FALSE;
			if (sceSysmoduleIsLoaded(SCE_SYSMODULE_NP_BASIC) != 0) {
				if (sceAppMgrIsDevelopmentMode() != 0) {
					sceClibPrintf("\n");
					sceClibPrintf("********************************************************************************\n");
					sceClibPrintf("[SceNpMessageDialog] <<<<< WARNING >>>>> SCE_SYSMODULE_NP_BASIC is not loaded.\n");
					sceClibPrintf("********************************************************************************\n");
					sceClibPrintf("Limitations\n");
					sceClibPrintf("NP Message Dialog library must load SCE_SYSMODULE_NP_BASIC.\n");
					sceClibPrintf("********************************************************************************\n");
					sceClibPrintf("\n");
				}
			} else if (user) {
				if (sceNpBasicCheckIfPlayerIsBlocked(&user->m_npId, &blocked) == (SceInt32)0x80551D04u)
					blocked = SCE_FALSE;
			}
			GetApp()->GetEventBus().PostMain(
				EV_NET_CHECK_BLOCKED_DONE, blocked ? 1 : 0, 0,
				msg_api::IntrusivePtr<msg_api::RefObj>(user.Get()));
			break;
		}
		default:
			break;
		}

		{
			msg_api::ScopedLock lock(&m_mutex);
			m_activeEvent.Reset(NULL);
		}
	}

	msg_api::ScopedLock lock(&m_mutex);
	for (paf::list<msg_api::IntrusivePtr<DialogEvent> >::iterator it = m_queue.begin();
	     it != m_queue.end(); ++it) {
		(*it)->Cancel();
	}
	m_queue.clear();
}

} /* namespace psm_proxy */
