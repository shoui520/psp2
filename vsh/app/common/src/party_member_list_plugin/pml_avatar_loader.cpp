/*
 * ScePmlJobAvatarImageLoad & ScePmlDialogAvatarImageQueue: background job queue
 * fetching user profiles via NP Community and decoding avatar/panel textures.
 */
#include "../np/np_utility/np_utility_internal.h"
#include "../np/np_community/np_community.h"
#include "party_member_list_internal.h"

using namespace paf;
using namespace paf::common;
using namespace paf::graph;
using namespace paf::job;

PmlAvatarJob::PmlAvatarJob(const char *onlineId)
	: SlotJobItem("ScePmlJobAvatarImageLoad", NULL),
	  m_onlineId(onlineId),
	  m_avatarSurface(),
	  m_httpFile(),
	  m_panelBgColor(0),
	  m_panelSurface(),
	  m_finishCb(NULL),
	  m_finishArg(NULL),
	  m_selfRef(),
	  m_communityReqId(0)
{
}

void PmlAvatarJob::ClearSelfRef()
{
	m_selfRef.reset();
}

PmlAvatarJob::~PmlAvatarJob()
{
	ClearSelfRef();
}

void PmlAvatarJob::Cancel()
{
	if (m_communityReqId != 0)
		npCommunityAbortRequest(m_communityReqId);
	JobItem::Cancel();
	if (m_httpFile.get() != NULL && m_httpFile->IsOpened())
		m_httpFile->Abort();
}

void PmlAvatarJob::SetFinishCallback(FinishCallback cb, void *userArg)
{
	m_finishCb = cb;
	m_finishArg = userArg;
}

void PmlAvatarJob::NotifyFinish(SceInt32 result)
{
	if (m_finishCb != NULL)
		m_finishCb(result, m_selfRef, m_finishArg);
}

void PmlAvatarJob::SetSelfRef(SharedPtr<PmlAvatarJob> &self)
{
	m_selfRef = self;
}

intrusive_ptr<Surface> PmlAvatarJob::LoadSurfaceFromUrl(const char *url, SurfacePool *pool)
{
	int32_t err = 0;
	m_httpFile = HttpFile::Open(url, &err, 0);
	if (m_httpFile.get() == NULL)
		return intrusive_ptr<Surface>();

	intrusive_ptr<Surface> surface;
	Surface::LoadOption opt;
	opt.cancel_userdata = this;
	opt.resize_type = image::ImageResizeType_Linear;

	if (!IsCanceled())
		surface = Surface::Load(pool, m_httpFile, &opt);

	if (m_httpFile.get() != NULL) {
		m_httpFile->Close();
		m_httpFile.reset();
	}
	return surface;
}

intrusive_ptr<Surface> PmlAvatarJob::LoadAvatarAndPanel(const char *onlineId, SurfacePool *pool)
{
	if (IsCanceled())
		return intrusive_ptr<Surface>();

	SceNpId selfNpId;
	if (sceNpManagerGetNpId(&selfNpId) < 0)
		return intrusive_ptr<Surface>();

	SceNpId copiedSelfId = selfNpId;
	SceNpOnlineId targetOnlineId;
	sce_paf_strncpy(targetOnlineId.data, onlineId, 16);
	targetOnlineId.term = '\0';
	targetOnlineId.dummy[0] = '\0';

	m_communityReqId = 0;
	SceNpCommunicationId commId;
	SceInt32 titleCtxId = npCommunityCreateTitleCtx(&commId, &copiedSelfId);
	if (titleCtxId < 0)
		return intrusive_ptr<Surface>();

	SceInt32 reqId = npCommunityCreateRequest(titleCtxId);
	m_communityReqId = reqId;
	if (reqId < 0)
		return intrusive_ptr<Surface>();

	SceNpId targetNpId;
	if (npCommunityLookupNpId(reqId, &targetOnlineId, &targetNpId, NULL) < 0) {
		npCommunityDeleteRequest(m_communityReqId);
		npCommunityDeleteTitleCtx(titleCtxId);
		return intrusive_ptr<Surface>();
	}

	if (npCommunityDeleteRequest(m_communityReqId) < 0) {
		npCommunityDeleteTitleCtx(titleCtxId);
		return intrusive_ptr<Surface>();
	}

	reqId = npCommunityCreateRequest(titleCtxId);
	m_communityReqId = reqId;
	if (reqId < 0)
		return intrusive_ptr<Surface>();

	NpLookupProfile profile;
	SceSize outSize = 0;
	if (npCommunityGetUserProfile(reqId, 3, 2, &targetNpId, &profile,
				      NULL, 0, &outSize, NULL, 0, &outSize, NULL) < 0) {
		npCommunityDeleteRequest(m_communityReqId);
		npCommunityDeleteTitleCtx(titleCtxId);
		return intrusive_ptr<Surface>();
	}

	m_panelBgColor = profile.panel.color.panel.bgColor;
	if (m_panelBgColor == 0)
		m_panelBgColor = 0x999999FFU;

	if (npCommunityDeleteRequest(m_communityReqId) < 0) {
		npCommunityDeleteTitleCtx(titleCtxId);
		return intrusive_ptr<Surface>();
	}

	npCommunityDeleteTitleCtx(titleCtxId);

	if (IsCanceled())
		return intrusive_ptr<Surface>();

	intrusive_ptr<Surface> avatar;
	const char *iconUrl = profile.icon.data;
	if (iconUrl != NULL)
		avatar = LoadSurfaceFromUrl(iconUrl, pool);

	if (IsCanceled())
		return intrusive_ptr<Surface>();

	const char *panelUrl = profile.panel.panelUrl;
	if (panelUrl != NULL)
		m_panelSurface = LoadSurfaceFromUrl(panelUrl, pool);

	return avatar;
}

int PmlAvatarJob::Run()
{
	Plugin *plugin = Plugin::Find("party_memberlist_plugin");
	if (plugin != NULL) {
		m_avatarSurface = LoadAvatarAndPanel(m_onlineId.c_str(), plugin->m_surface_pool);
	}
	return 0;
}

void PmlAvatarJob::Finish(int result)
{
	NotifyFinish(result);
}

/* ---- PmlAvatarQueue ---- */

PmlAvatarQueue *PmlAvatarQueue::s_instance = NULL;

int PmlAvatarQueue::Create()
{
	if (s_instance == NULL) {
		s_instance = new PmlAvatarQueue();
		if (s_instance == NULL)
			return 0;
	}
	JobQueue::Option opt;
	opt.numThreads = 1;
	opt.priority = 0x100000FB;
	opt.stackSize = 0x4000;
	s_instance->m_queue = new JobQueue("ScePmlDialogAvatarImageQueue", &opt);
	return 0;
}

int PmlAvatarQueue::Destroy()
{
	PmlAvatarQueue *instance = s_instance;
	if (instance != NULL) {
		if (instance->m_queue != NULL) {
			instance->m_queue->CancelAllItems();
			instance->m_queue->WaitEmpty();
			delete instance->m_queue;
			instance->m_queue = NULL;
		}
		delete s_instance;
		s_instance = NULL;
	}
	return 0;
}

void PmlAvatarQueue::CancelAll()
{
	if (s_instance != NULL && s_instance->m_queue != NULL)
		s_instance->m_queue->CancelAllItems();
}
