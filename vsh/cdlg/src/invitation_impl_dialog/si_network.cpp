/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * NetworkManager (SceSessionInvitationDlgNetworkManager) for NP profiles,
 * NP ID lookup, block checks, TMDB title icons, and HTTP image decoding.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <file/httpfile.h>
#include <graphics/surface/surface.h>
#include <np/np_lookup.h>
#include <np/np_utility/np_utility_internal.h>
#include <np_community.h>
#include "si_common.h"

namespace si_dlg {

namespace {

static const SceSize kAvatarBufSize = 0x32000u;
static const SceSize kPanelBufSize  = 0x32000u;

} /* namespace */

NetworkManager::NetworkManager()
	: paf::thread::Thread(0x10000102, 0x4000, "SceSessionInvitationDlgNetworkManager", NULL),
	  m_queueLock("SceSessionInvitationDlgNetwork", 0),
	  m_queueSema("SceSessionInvitationDlgNetwork", 0, 0x7FFFFFFF, 0),
	  m_titleCtxId(-1),
	  m_transCtxId(-1),
	  m_running(false),
	  m_profileInited(false)
{
}

NetworkManager::~NetworkManager()
{
	Stop();
}

SceInt32 NetworkManager::Start()
{
	if (m_running)
		return SCE_OK;

	m_running = true;
	return paf::thread::Thread::Start();
}

void NetworkManager::Stop()
{
	if (!m_running)
		return;

	m_running = false;

	if (m_httpFile.get() != NULL)
		m_httpFile->Abort();

	Cancel();
	m_queueSema.Release();
	Join();

	m_queueLock.Lock();
	m_queue.clear();
	m_queueLock.Unlock();

	if (m_transCtxId >= 0) {
		npCommunityDeleteRequest(m_transCtxId);
		m_transCtxId = -1;
	}
	if (m_titleCtxId >= 0) {
		npCommunityDeleteTitleCtx(m_titleCtxId);
		m_titleCtxId = -1;
	}
	m_profileInited = false;
}

void NetworkManager::OnEvent(const IntrusivePtr<DialogEvent> &ev)
{
	if (ev.Get() == NULL || !m_running)
		return;

	switch (ev->m_id) {
	case EV_NET_FETCH_PROFILE:
	case EV_NET_LOOKUP_NPIDS:
	case EV_NET_CHECK_BLOCKED:
	case EV_NET_FETCH_TITLE_ICON:
	case EV_NET_LOAD_IMAGE:
		m_queueLock.Lock();
		m_queue.push_back(ev);
		m_queueLock.Unlock();
		m_queueSema.Release();
		break;
	default:
		break;
	}
}

class MemoryImageFile : public paf::File {
public:
	MemoryImageFile(const void *data, SceSize size)
		: m_data(static_cast<const SceUInt8 *>(data)),
		  m_size(size),
		  m_pos(0),
		  m_opened(data != NULL && size > 0) {}

	virtual ~MemoryImageFile() {}
	virtual SceInt32 GetFileType() const { return 1; }
	virtual SceInt32 GetCapability() const { return 1; }
	virtual SceInt64 GetFileSize() const { return static_cast<SceInt64>(m_size); }
	virtual SceInt32 Open(const paf::File::OpenArg *arg) { (void)arg; return SCE_OK; }
	virtual SceInt32 Close() { m_opened = false; return SCE_OK; }
	virtual bool IsOpened() const { return m_opened; }
	virtual bool IsEof() { return !m_opened || m_pos >= m_size; }
	virtual SceInt32 Abort() { m_opened = false; return SCE_OK; }
	virtual SceInt32 Read(void *buf, SceSize nbyte)
	{
		if (!m_opened || buf == NULL)
			return -1;
		SceSize avail = (m_pos < m_size) ? (m_size - m_pos) : 0;
		SceSize take = (nbyte < avail) ? nbyte : avail;
		if (take > 0) {
			sce_paf_memcpy(buf, m_data + m_pos, take);
			m_pos += take;
		}
		return static_cast<SceInt32>(take);
	}
	virtual SceInt32 Write(const void *buf, SceSize nbyte) { (void)buf; (void)nbyte; return -1; }
	virtual SceInt64 Seek(SceOff offset, SceInt32 whence)
	{
		SceInt64 next = static_cast<SceInt64>(m_pos);
		if (whence == 0)
			next = offset;
		else if (whence == 1)
			next += offset;
		else if (whence == 2)
			next = static_cast<SceInt64>(m_size) + offset;
		if (next < 0)
			next = 0;
		if (next > static_cast<SceInt64>(m_size))
			next = static_cast<SceInt64>(m_size);
		m_pos = static_cast<SceSize>(next);
		return next;
	}
	virtual SceInt32 Flush() { return -1; }
	virtual SceInt32 OpenAsync(const paf::File::OpenArg *arg) { (void)arg; return -1; }
	virtual SceInt32 CloseAsync() { return -1; }
	virtual SceInt32 ReadAsync(void *buf, SceSize nbyte) { (void)buf; (void)nbyte; return -1; }
	virtual SceInt32 WriteAsync(const void *buf, SceSize nbyte) { (void)buf; (void)nbyte; return -1; }
	virtual SceInt32 SeekAsync(SceOff offset, SceInt32 whence) { (void)offset; (void)whence; return -1; }
	virtual SceInt32 FlushAsync() { return -1; }
	virtual SceInt32 WaitAsync(SceInt64 *result) { (void)result; return -1; }
	virtual SceInt32 PollAsync(SceInt64 *result) { (void)result; return -1; }
	virtual bool IsAsync() const { return false; }

private:
	const SceUInt8 *m_data;
	SceSize m_size;
	SceSize m_pos;
	bool m_opened;
};

paf::intrusive_ptr<paf::graph::Surface> NetworkManager::DecodeImageBuffer(
	const void *data, SceSize size, SceInt32 imageType)
{
	paf::intrusive_ptr<paf::graph::Surface> surf;
	if (data == NULL || size == 0 || GetApp() == NULL || GetApp()->GetPlugin() == NULL)
		return surf;

	paf::common::SharedPtr<paf::File> memFile(new MemoryImageFile(data, size));
	SceInt32 err = 0;
	return DecodeSurfaceFromFile(memFile, GetApp()->GetPlugin(), &err, imageType, 1);
}

paf::intrusive_ptr<paf::graph::Surface> NetworkManager::LoadHttpImage(
	const char *url, SceInt32 imageType)
{
	paf::intrusive_ptr<paf::graph::Surface> surf;
	if (url == NULL || url[0] == '\0')
		return surf;

	paf::HttpFile::OpenArg arg;
	arg.ParseUrl(url);

	paf::common::SharedPtr<paf::HttpFile> http(new paf::HttpFile());
	if (!http || http->Open(&arg) < 0)
		return surf;

	SceInt32 err = 0;
	m_httpFile = http;
	surf = DecodeSurfaceFromFile(m_httpFile, GetApp()->GetPlugin(), &err, imageType, 1);
	m_httpFile.reset();
	return surf;
}

void NetworkManager::HandleFetchProfiles(const IntrusivePtr<DialogEvent> &ev)
{
	UserListPayload *payload = static_cast<UserListPayload *>(ev->m_obj.Get());
	if (payload == NULL)
		return;

	if (m_titleCtxId < 0) {
		SceNpId selfNpId;
		sce_paf_memset(&selfNpId, 0, sizeof(selfNpId));
		if (sceNpManagerGetNpId(&selfNpId) >= 0) {
			m_titleCtxId = npCommunityCreateTitleCtx(&GetApp()->GetCommId(), &selfNpId);
			if (m_titleCtxId >= 0)
				m_transCtxId = npCommunityCreateRequest(m_titleCtxId);
		}
	}

	if (m_transCtxId >= 0) {
		void *avatarBuf = sce_paf_malloc(kAvatarBufSize);
		void *panelBuf = sce_paf_malloc(kPanelBufSize);

		for (SceSize i = 0; i < payload->m_users.size() && m_running && !IsCanceled(); ++i) {
			IntrusivePtr<UserItem> user = payload->m_users[i];
			if (user.Get() == NULL || user->IsProfileLoaded())
				continue;

			if (!user->HasNpId()) {
				SceNpOnlineId oid;
				sce_paf_memset(&oid, 0, sizeof(oid));
				sce_paf_strncpy(oid.data, user->GetOnlineId().c_str(), sizeof(oid.data) - 1);
				SceNpId resolved;
				sce_paf_memset(&resolved, 0, sizeof(resolved));
				if (npCommunityLookupNpId(m_transCtxId, &oid, &resolved, NULL) >= 0)
					user->SetNpId(resolved);
			}

			if (!user->HasNpId())
				continue;

			NpLookupProfile prof;
			sce_paf_memset(&prof, 0, sizeof(prof));
			SceSize avatarSz = 0;
			SceSize panelSz = 0;
			if (npCommunityGetUserProfile(m_transCtxId, 1, 1, &user->GetNpId(), &prof,
						      avatarBuf, avatarBuf != NULL ? kAvatarBufSize : 0, &avatarSz,
						      panelBuf, panelBuf != NULL ? kPanelBufSize : 0, &panelSz,
						      NULL) >= 0) {
				if (avatarBuf != NULL && avatarSz > 0) {
					paf::intrusive_ptr<paf::graph::Surface> av =
						DecodeImageBuffer(avatarBuf, avatarSz, 0);
					if (av.get() != NULL)
						user->SetAvatarSurface(av);
				}
				if (panelBuf != NULL && panelSz > 0) {
					paf::intrusive_ptr<paf::graph::Surface> pn =
						DecodeImageBuffer(panelBuf, panelSz, 1);
					if (pn.get() != NULL)
						user->SetPanelSurface(pn);
				}
				user->SetProfileLoaded(true);
			}
		}

		if (avatarBuf != NULL)
			sce_paf_free(avatarBuf);
		if (panelBuf != NULL)
			sce_paf_free(panelBuf);
	}

	GetApp()->GetEventMgr().PostMainEvent(EV_NET_FETCH_PROFILE_DONE, 0, 0, ev->m_obj);
}

void NetworkManager::EntryFunction()
{
	while (m_running && !IsCanceled()) {
		m_queueSema.Acquire();
		if (!m_running || IsCanceled())
			break;

		IntrusivePtr<DialogEvent> ev;
		m_queueLock.Lock();
		if (m_queue.size() > 0) {
			ev = m_queue.front();
			m_queue.pop_front();
		}
		m_queueLock.Unlock();

		if (ev.Get() == NULL || ev->IsCanceled())
			continue;

		switch (ev->m_id) {
		case EV_NET_FETCH_PROFILE:
			HandleFetchProfiles(ev);
			break;
		case EV_NET_LOOKUP_NPIDS: {
			StringListPayload *payload =
				static_cast<StringListPayload *>(ev->m_obj.Get());
			if (payload == NULL)
				break;
			if (m_titleCtxId < 0) {
				SceNpId selfNpId;
				sce_paf_memset(&selfNpId, 0, sizeof(selfNpId));
				if (sceNpManagerGetNpId(&selfNpId) >= 0) {
					m_titleCtxId = npCommunityCreateTitleCtx(
						&GetApp()->GetCommId(), &selfNpId);
					if (m_titleCtxId >= 0)
						m_transCtxId = npCommunityCreateRequest(m_titleCtxId);
				}
			}
			IntrusivePtr<UserListPayload> resultUsers(new UserListPayload());
			SceInt32 ret = SCE_OK;
			if (m_transCtxId >= 0 && !payload->m_strings.empty()) {
				for (SceSize i = 0; i < payload->m_strings.size() &&
				     i < SCE_INVITATION_DIALOG_ADDRESS_USER_LIST_MAX_NUMBER; ++i) {
					SceNpOnlineId oid;
					SceNpId resolved;
					sce_paf_memset(&oid, 0, sizeof(oid));
					sce_paf_memset(&resolved, 0, sizeof(resolved));
					sce_paf_strncpy(oid.data, payload->m_strings[i].c_str(),
							sizeof(oid.data) - 1);
					ret = npCommunityLookupNpId(m_transCtxId, &oid, &resolved, NULL);
					if (ret >= 0) {
						IntrusivePtr<UserItem> u =
							GetApp()->GetDataMgr()->GetOrCreateUser(
								resolved.handle.data, &resolved);
						resultUsers->m_users.push_back(u);
					}
				}
			} else if (m_transCtxId < 0) {
				ret = kErrNotSignedIn;
			}
			GetApp()->GetEventMgr().PostMainEvent(
				EV_NET_LOOKUP_NPIDS_DONE, ret, ev->m_valueA,
				IntrusivePtr<RefObj>(resultUsers.Get()));
			break;
		}
		case EV_NET_CHECK_BLOCKED: {
			UserItem *user = static_cast<UserItem *>(ev->m_obj.Get());
			if (user == NULL)
				break;
			SceBool isBlocked = SCE_FALSE;
			SceInt32 ret = sceNpBasicCheckIfPlayerIsBlocked(&user->GetNpId(), &isBlocked);
			if (ret >= 0)
				user->SetBlocked(isBlocked != SCE_FALSE);
			GetApp()->GetEventMgr().PostMainEvent(EV_NET_CHECK_BLOCKED_DONE, ret,
							      isBlocked ? 1 : 0, ev->m_obj);
			break;
		}
		case EV_NET_FETCH_TITLE_ICON: {
			StringPayload *payload = static_cast<StringPayload *>(ev->m_obj.Get());
			if (payload == NULL)
				break;
			paf::string titleId = payload->m_str;
			paf::intrusive_ptr<paf::graph::Surface> iconSurf;
			if (!titleId.empty()) {
				char tmdbId[32];
				sce_paf_snprintf(tmdbId, sizeof(tmdbId), "%s_00", titleId.c_str());
				NpCommunityTitleInfo titleInfo;
				sce_paf_memset(&titleInfo, 0, sizeof(titleInfo));
				if (m_transCtxId >= 0 &&
				    npCommunityGetTitleInfo(m_transCtxId, tmdbId, 1, &titleInfo) >= 0 &&
				    titleInfo.iconUrl[0] != '\0') {
					iconSurf = LoadHttpImage(titleInfo.iconUrl, 2);
					if (iconSurf.get() != NULL) {
						IntrusivePtr<IconEntry> entry(
							new IconEntry(titleId.c_str(), iconSurf,
								      paf::string(titleInfo.iconUrl)));
						GetApp()->GetDataMgr()->PutTitleIcon(titleId, entry);
					}
				}
			}
			IntrusivePtr<SurfacePayload> out(new SurfacePayload(titleId, iconSurf));
			GetApp()->GetEventMgr().PostMainEvent(
				EV_NET_FETCH_TITLE_ICON_DONE,
				iconSurf.get() != NULL ? 0 : -1,
				ev->m_valueA,
				IntrusivePtr<RefObj>(out.Get()));
			break;
		}
		case EV_NET_LOAD_IMAGE: {
			StringPayload *payload = static_cast<StringPayload *>(ev->m_obj.Get());
			if (payload == NULL)
				break;
			paf::intrusive_ptr<paf::graph::Surface> surf =
				LoadHttpImage(payload->m_str.c_str(),
					      static_cast<SceInt32>(ev->m_valueB));
			IntrusivePtr<SurfacePayload> out(new SurfacePayload(payload->m_str, surf));
			GetApp()->GetEventMgr().PostMainEvent(
				EV_NET_LOAD_IMAGE_DONE,
				surf.get() != NULL ? 0 : -1,
				ev->m_valueA,
				IntrusivePtr<RefObj>(out.Get()));
			break;
		}
		default:
			break;
		}
	}
}

} /* namespace si_dlg */
