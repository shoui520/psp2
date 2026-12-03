/*
 * av_media_service.cpp: SceAvMediaService entry point, main event loop,
 * IPMI server ("SceAvMediaSrv"), session pool, and service dispatchers.
 */
#include "av_media_service.h"

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <file/localfile.h>
#include <kernel/iofilemgr.h>
#include <kernel/libkernel.h>
#include <kernel/modulemgr.h>
#include <kernel/threadmgr.h>
#include <sysmodule/sysmodule.h>
#include <sysmodule/sysmodule_ids.h>
#include <dbutil/dcn_client.h>

extern "C" {
extern const char sceUserMainThreadName[] = "SceAvMediaServiceMain";
extern const int sceUserMainThreadPriority = 0x100000F3;
extern const unsigned int sceUserMainThreadStackSize = 0x4000;
extern const char sceProcessName[] = "SceAvMediaService";
extern const unsigned int sce_process_preload_disabled = 0x01B10000;
}

#define SCE_APPMGR_EVENT_EXIT		0x20000001
#define SCE_APPMGR_EVENT_APP_PARAM	0x20000004
#define SCE_IPMI_ERROR_FULL		((int)0x8002050C)

namespace {

struct AppLoopContext {
	AppLoopContext()
		: exitFlag(false), tickCb(NULL), tickArg(NULL),
		  mainPriority(0x100000F3), jobPriority(0x100000F3)
	{
	}

	bool exitFlag;
	void (*tickCb)(void *arg, AppLoopContext *loop);
	void *tickArg;
	int mainPriority;
	int jobPriority;
};

static bool s_destroyRequested = false;
static AvMediaService *s_instance = NULL;

} /* namespace */

/* ---- AvMediaSessionPool ---- */

AvMediaSessionPool::~AvMediaSessionPool()
{
	for (int i = 0; i < AV_MEDIA_MAX_SESSIONS; ++i) {
		AvMediaSession *s = m_sessions[i];
		if (s == NULL)
			continue;

		if (s->entryCount != 0) {
			for (int j = 0; j < s->entryCount && j < AV_MEDIA_MAX_ENTRIES; ++j) {
				if (s->photos[j].fd != -1) {
					sceIoClose(s->photos[j].fd);
					s->photos[j].fd = -1;
				}
				if (!s->photos[j].promoted && !s->photos[j].filePath.empty()) {
					paf::LocalFile::RemoveFile(s->photos[j].filePath.c_str());
					paf::LocalFile::RemoveFile(s->photos[j].metadataPath.c_str());
					s->photos[j].promoted = true;
				}
			}
		} else {
			if (s->photos[0].fd != -1) {
				sceIoClose(s->photos[0].fd);
				s->photos[0].fd = -1;
			}
			if (!s->photos[0].promoted && !s->photos[0].filePath.empty()) {
				paf::LocalFile::RemoveFile(s->photos[0].filePath.c_str());
				paf::LocalFile::RemoveFile(s->photos[0].metadataPath.c_str());
				s->photos[0].promoted = true;
			}
		}

		delete s;
		m_sessions[i] = NULL;
	}
}

int AvMediaSessionPool::Allocate(AvMediaSession **outSession)
{
	int slot = 0;
	while (slot < AV_MEDIA_MAX_SESSIONS) {
		if (m_sessions[slot] == NULL)
			break;
		++slot;
	}
	if (slot >= AV_MEDIA_MAX_SESSIONS)
		return AV_MEDIA_ERR_SESSION_FULL;

	AvMediaSession *session = new AvMediaSession();
	if (session == NULL)
		return AV_MEDIA_ERR_NO_MEMORY;

	m_sessions[slot] = session;
	*outSession = session;
	return 0;
}

void AvMediaSessionPool::Release(AvMediaSession *session)
{
	int idx = 0;
	for (; idx < AV_MEDIA_MAX_SESSIONS; ++idx) {
		if (m_sessions[idx] == session)
			break;
	}
	if (idx >= AV_MEDIA_MAX_SESSIONS)
		return;

	if (session->entryCount != 0) {
		for (int j = 0; j < session->entryCount && j < AV_MEDIA_MAX_ENTRIES; ++j) {
			if (session->photos[j].fd != -1) {
				sceIoClose(session->photos[j].fd);
				session->photos[j].fd = -1;
			}
			if (!session->photos[j].promoted && !session->photos[j].filePath.empty()) {
				paf::LocalFile::RemoveFile(session->photos[j].filePath.c_str());
				paf::LocalFile::RemoveFile(session->photos[j].metadataPath.c_str());
				session->photos[j].promoted = true;
			}
		}
	} else {
		if (session->photos[0].fd != -1) {
			sceIoClose(session->photos[0].fd);
			session->photos[0].fd = -1;
		}
		if (!session->photos[0].promoted && !session->photos[0].filePath.empty()) {
			paf::LocalFile::RemoveFile(session->photos[0].filePath.c_str());
			paf::LocalFile::RemoveFile(session->photos[0].metadataPath.c_str());
			session->photos[0].promoted = true;
		}
	}

	delete session;
	m_sessions[idx] = NULL;
}

/* ---- AvMediaIpmiServer ---- */

int AvMediaIpmiServer::Initialize()
{
	if (m_server != NULL)
		return AV_MEDIA_ERR_ALREADY_INIT;

	m_sessionPool = new AvMediaSessionPool();
	if (m_sessionPool == NULL)
		return AV_MEDIA_ERR_NO_MEMORY;

	IPMI::Server::Config cfg;
	sce_paf_strncpy(cfg.serviceName, "SceAvMediaSrv", sizeof(cfg.serviceName));
	cfg.maxMessageSize = 20640;
	cfg.pEventHandler = this;
	cfg.budget = 2;

	m_workBufferSize = IPMI::Server::getWorkBufferSize(&cfg);
	void *serverMem = sce_paf_malloc(0x100);
	m_workBuffer = sce_paf_memalign(0x10, m_workBufferSize);
	if (serverMem == NULL || m_workBuffer == NULL) {
		sce_paf_free(serverMem);
		sce_paf_free(m_workBuffer);
		return AV_MEDIA_ERR_NO_MEMORY;
	}

	int ret = IPMI::Server::create(&m_server, &cfg, this, serverMem);
	if (ret != 0) {
		sce_paf_free(serverMem);
		sce_paf_free(m_workBuffer);
	}
	return ret;
}

int AvMediaIpmiServer::Finalize()
{
	if (m_server == NULL || m_sessionPool == NULL)
		return AV_MEDIA_ERR_NOT_INIT;

	m_server->destroy();
	sce_paf_free(m_server);
	m_server = NULL;
	sce_paf_free(m_workBuffer);
	m_workBuffer = NULL;
	delete m_sessionPool;
	m_sessionPool = NULL;
	return 0;
}

int AvMediaIpmiServer::TryDispatch()
{
	if (m_server == NULL)
		return AV_MEDIA_ERR_NOT_INIT;
	return m_server->tryDispatch(m_workBuffer, m_workBufferSize);
}

AvMediaSession *AvMediaIpmiServer::FindSession(IPMI::Session *ipmiSession)
{
	if (m_sessionPool == NULL)
		return NULL;
	for (int i = 0; i < AV_MEDIA_MAX_SESSIONS; ++i) {
		AvMediaSession *s = m_sessionPool->m_sessions[i];
		if (s != NULL && s->ipmiSession == ipmiSession)
			return s;
	}
	return NULL;
}

bool AvMediaIpmiServer::IsSessionValid(AvMediaSession *session)
{
	if (m_sessionPool == NULL || session == NULL)
		return false;
	for (int i = 0; i < AV_MEDIA_MAX_SESSIONS; ++i) {
		AvMediaSession *s = m_sessionPool->m_sessions[i];
		if (s != NULL && s == session && s->ipmiSession != NULL)
			return true;
	}
	return false;
}

void AvMediaIpmiServer::ReleaseIfPending(AvMediaSession *session)
{
	if (session == NULL)
		return;
	if (!IsSessionValid(session))
		return;
	if (session->killed) {
		session->ipmiSession->destroy();
		sce_paf_free(session->ipmiSession);
		m_sessionPool->Release(session);
	}
}

bool AvMediaIpmiServer::HasActiveSessions()
{
	if (m_sessionPool == NULL)
		return false;
	int count = 0;
	for (int i = 0; i < AV_MEDIA_MAX_SESSIONS; ++i) {
		if (m_sessionPool->m_sessions[i] != NULL)
			++count;
	}
	return count != 0;
}

void AvMediaIpmiServer::onSyncMethodDispatch(IPMI::Session *pSession, SceUInt32 methodId,
					     const IPMI::DataInfo *pInList, SceUInt32 inCount,
					     IPMI::BufferInfo *pOutList, SceUInt32 outCount)
{
	avMediaDispatchSync(pSession, methodId, pInList, inCount, pOutList, outCount);
}

void AvMediaIpmiServer::onAsyncMethodDispatch(IPMI::Session *pSession, SceUInt32 requestId,
					      SceUInt32 methodId, const IPMI::DataInfo *pInList,
					      SceUInt32 inCount)
{
	avMediaDispatchAsync(pSession, requestId, methodId, pInList, inCount);
}

int AvMediaIpmiServer::onNewClient(IPMI::Server *pServer, const IPMI::Session::Config *pConfig,
				   const void *pParam, SceSize paramSize)
{
	(void)pParam;
	(void)paramSize;

	if (pServer != m_server)
		return AV_MEDIA_ERR_INVALID_SESSION;
	if (m_sessionPool == NULL)
		return AV_MEDIA_ERR_NOT_INIT;

	void *sessionMem = sce_paf_malloc(pConfig->bufferSize);
	if (sessionMem == NULL)
		return AV_MEDIA_ERR_NO_MEMORY;

	AvMediaSession *session = NULL;
	int ret = m_sessionPool->Allocate(&session);
	if (ret != 0) {
		sce_paf_free(sessionMem);
		return ret;
	}

	if (pServer->createSession(&session->ipmiSession, this, sessionMem) == SCE_IPMI_ERROR_FULL) {
		sce_paf_free(sessionMem);
		m_sessionPool->Release(session);
		return AV_MEDIA_ERR_INVALID_SESSION;
	}

	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc != NULL)
		svc->m_idleCount = 0;
	return 0;
}

void AvMediaIpmiServer::onSessionClosedByClient(IPMI::Session *pSession)
{
	if (m_sessionPool == NULL)
		return;

	AvMediaSession *session = NULL;
	for (int i = 0; i < AV_MEDIA_MAX_SESSIONS; ++i) {
		AvMediaSession *s = m_sessionPool->m_sessions[i];
		if (s != NULL && s->ipmiSession == pSession) {
			session = s;
			break;
		}
	}
	if (session == NULL)
		return;

	if (session->ipmiSession != NULL) {
		session->ipmiSession->destroy();
		sce_paf_free(session->ipmiSession);
	}
	if (session->activeJob.get() != NULL)
		session->activeJob->Cancel();

	for (int i = 0; i < session->entryCount; ++i) {
		if (session->photos[i].fd != -1) {
			sceIoClose(session->photos[i].fd);
			session->photos[i].fd = -1;
		}
		if (!session->photos[i].promoted && !session->photos[i].filePath.empty()) {
			paf::LocalFile::RemoveFile(session->photos[i].filePath.c_str());
			session->photos[i].promoted = true;
		}
	}

	m_sessionPool->Release(session);
}

void AvMediaIpmiServer::onSessionKilled(IPMI::Session *pSession)
{
	if (m_sessionPool == NULL)
		return;

	AvMediaSession *session = NULL;
	for (int i = 0; i < AV_MEDIA_MAX_SESSIONS; ++i) {
		AvMediaSession *s = m_sessionPool->m_sessions[i];
		if (s != NULL && s->ipmiSession == pSession) {
			session = s;
			break;
		}
	}
	if (session == NULL)
		return;

	if (session->activeJob.get() == NULL) {
		onSessionClosedByClient(pSession);
		return;
	}

	session->activeJob->Cancel();
	session->killed = true;
}

/* ---- Main loop & tick ---- */

static void avMediaServiceTick(void *arg, AppLoopContext *loop)
{
	(void)arg;
	int eventNum = 0;
	sceAppMgrReceiveEventNum(&eventNum);
	if (eventNum > 0) {
		for (int i = 0; i < eventNum; ++i) {
			int ev[17];
			sceAppMgrReceiveEvent(ev);
			if (ev[0] == SCE_APPMGR_EVENT_EXIT) {
				loop->exitFlag = true;
			} else if (ev[0] == SCE_APPMGR_EVENT_APP_PARAM && !s_destroyRequested) {
				char appParam[1024];
				appParam[0] = '\0';
				sce_paf_memset(appParam + 1, 0, sizeof(appParam) - 1);
				if (sceAppMgrGetAppParam(appParam) == 0)
					appParam[1023] = '\0';
			}
		}
	}

	if (!s_destroyRequested) {
		AvMediaService *svc = AvMediaService::GetInstance();
		if (svc != NULL) {
			if (svc->m_ipmiServer->TryDispatch() != 0 && !s_destroyRequested) {
				sceAppMgrDestroyAppByAppId(-2);
				s_destroyRequested = true;
			}

			SceUInt32 idle = 0;
			if (paf::job::JobQueue::default_queue->NumItems() == 0)
				idle = svc->m_idleCount + 1;
			svc->m_idleCount = idle;
			if (idle > AV_MEDIA_IDLE_FRAME_LIMIT) {
				if (svc->HasActiveSessions()) {
					svc->m_idleCount = 0;
				} else if (!s_destroyRequested) {
					sceAppMgrDestroyAppByAppId(-2);
					s_destroyRequested = true;
				}
			}
		}
	}
}

int main(int argc, char *argv[])
{
	(void)argc;
	(void)argv;

	sceKernelGetProcessTimeWide();

	SceUInt32 modules[4];
	modules[0] = SCE_SYSMODULE_INTERNAL_BXCE;
	modules[1] = SCE_SYSMODULE_INTERNAL_SQLITE_VSH;
	modules[2] = SCE_SYSMODULE_INTERNAL_DBUTIL;
	modules[3] = SCE_SYSMODULE_INTERNAL_DB_RECOVERY_UTILITY;

	int ret = 0;
	for (int i = 0; i < 4; ++i)
		ret = sceSysmoduleLoadModuleInternal(modules[i]);

	int status = 0;
	SceUID metaGenUid = sceKernelLoadStartModule("vs0:vsh/common/mms/meta_gen.suprx",
						     0, NULL, 0, NULL, &status);
	if (metaGenUid >= 0) {
		AppLoopContext *loop = new AppLoopContext();
		int initRet = AvMediaService::CreateInstance();
		if (loop == NULL || initRet != 0) {
			if (!s_destroyRequested) {
				sceAppMgrDestroyAppByAppId(-2);
				s_destroyRequested = true;
			}
			bool waiting = true;
			do {
				int eventNum = 0;
				sceAppMgrReceiveEventNum(&eventNum);
				for (int i = 0; i < eventNum; ++i) {
					int ev[16];
					sceAppMgrReceiveEvent(ev);
					if (ev[0] == SCE_APPMGR_EVENT_EXIT)
						waiting = false;
				}
			} while (waiting);
		} else {
			loop->tickArg = NULL;
			loop->tickCb = avMediaServiceTick;

			paf::job::JobQueue::Option jqOpt;
			jqOpt.numThreads = 1;
			jqOpt.priority = loop->jobPriority;
			jqOpt.stackSize = 0x4000;
			paf::job::JobQueue::Init(&jqOpt);

			sceKernelChangeThreadPriority(0, loop->mainPriority);

			while (!loop->exitFlag ||
			       paf::job::JobQueue::NumQueues() != 0 ||
			       paf::job::JobQueue::default_queue->NumItems() != 0) {
				paf::job::JobQueue::CheckAllQueues();
				if (loop->tickCb != NULL)
					loop->tickCb(loop->tickArg, loop);
				paf::thread::Sleep(16);
			}

			paf::job::JobQueue::Exit();
			loop->tickCb = NULL;
			loop->tickArg = NULL;
		}

		AvMediaService::DestroyInstance();
		delete loop;

		sceKernelStopUnloadModule(metaGenUid, 0, NULL, 0, NULL, &status);
		for (int i = 3; i >= 0; --i)
			ret = sceSysmoduleUnloadModuleInternal(modules[i]);
	}
	return ret;
}

/* ---- AvMediaService ---- */

int AvMediaService::NotifyPhotoDone(AvMediaSession *session, int result, int *count,
				    AvMediaPromoteResultItem *items)
{
	if (!m_ipmiServer->IsSessionValid(session))
		return 0;
	if (session->killed) {
		m_ipmiServer->ReleaseIfPending(session);
		return 0;
	}
	avMediaRespondPhotoPromote(session->ipmiSession, session->asyncRequestId,
				   result, count, items);
	session->activeJob.reset();
	return 0;
}

int AvMediaService::NotifyVideoDone(AvMediaSession *session, int result, int *count,
				    AvMediaPromoteResultItem *items)
{
	if (!m_ipmiServer->IsSessionValid(session))
		return 0;
	if (session->killed) {
		m_ipmiServer->ReleaseIfPending(session);
		return 0;
	}
	avMediaRespondVideoPromote(session->ipmiSession, session->asyncRequestId,
				   result, count, items);
	session->activeJob.reset();
	return 0;
}

int AvMediaService::NotifyMusicDone(AvMediaSession *session, int result, int *count,
				    AvMediaPromoteResultItem *items)
{
	if (!m_ipmiServer->IsSessionValid(session))
		return 0;
	if (session->killed) {
		m_ipmiServer->ReleaseIfPending(session);
		return 0;
	}
	avMediaRespondMusicPromote(session->ipmiSession, session->asyncRequestId,
				   result, count, items);
	session->activeJob.reset();
	return 0;
}

int AvMediaService::NotifyCommonDone(AvMediaSession *session, int result, int *count,
				     SceInt64 *mrids)
{
	if (!m_ipmiServer->IsSessionValid(session))
		return 0;
	if (session->killed) {
		m_ipmiServer->ReleaseIfPending(session);
		return 0;
	}
	avMediaRespondCommonPromote(session->ipmiSession, session->asyncRequestId,
				    result, count, mrids);
	session->activeJob.reset();
	return 0;
}

int AvMediaService::SetEntryDone(AvMediaSession *session, int index, bool done)
{
	if (m_ipmiServer == NULL)
		return AV_MEDIA_ERR_NOT_INIT;
	if (!m_ipmiServer->IsSessionValid(session))
		return AV_MEDIA_ERR_INVALID_SESSION;
	session->photos[index].promoted = done;
	return 0;
}

int AvMediaService::IncrementProgress(AvMediaSession *session)
{
	if (m_ipmiServer == NULL)
		return AV_MEDIA_ERR_NOT_INIT;
	if (!m_ipmiServer->IsSessionValid(session))
		return AV_MEDIA_ERR_INVALID_SESSION;
	++session->progress;
	return 0;
}

int AvMediaService::SetProgress(AvMediaSession *session, int progress)
{
	if (m_ipmiServer == NULL)
		return AV_MEDIA_ERR_NOT_INIT;
	if (!m_ipmiServer->IsSessionValid(session))
		return AV_MEDIA_ERR_INVALID_SESSION;
	session->progress = progress;
	return 0;
}

bool AvMediaService::HasActiveSessions()
{
	return m_ipmiServer != NULL && m_ipmiServer->HasActiveSessions();
}

int AvMediaService::Initialize()
{
	uint8_t initParam[0x40];
	uint8_t bootParam[0x28];
	sceClibMemset(initParam, 0, sizeof(initParam));
	sceClibMemset(bootParam, 0, sizeof(bootParam));
	if (sceAppUtilInit(initParam, bootParam) < 0)
		return AV_MEDIA_ERR_INTERNAL;

	dbutil::DCNClient::Initialize(NULL);

	m_metaGen = new metagen::MDGenerator(1);
	if (m_metaGen == NULL)
		return AV_MEDIA_ERR_NO_MEMORY;

	m_photoService = new PhotoPromoteService(m_metaGen, m_allocator);
	if (m_photoService != NULL) {
		m_photoService->Init();
		m_photoService->MountAndOpen();
	}

	m_videoService = new VideoPromoteService(m_metaGen, m_allocator);
	if (m_videoService != NULL) {
		m_videoService->Init();
		m_videoService->MountAndOpen();
	}

	m_musicService = new MusicPromoteService(m_metaGen, m_allocator);
	if (m_musicService != NULL) {
		m_musicService->Init();
		m_musicService->MountAndOpen();
	}

	m_ipmiServer = new AvMediaIpmiServer();
	if (m_ipmiServer == NULL)
		return AV_MEDIA_ERR_NO_MEMORY;

	int ret = m_ipmiServer->Initialize();
	if (ret == 0)
		m_idleCount = 0;
	return ret;
}

int AvMediaService::CreateInstance()
{
	if (s_instance != NULL)
		return AV_MEDIA_ERR_ALREADY_INIT;

	s_instance = new AvMediaService();
	if (s_instance == NULL)
		return AV_MEDIA_ERR_NO_MEMORY;
	return s_instance->Initialize();
}

void AvMediaService::Finalize()
{
	if (m_ipmiServer != NULL) {
		m_ipmiServer->Finalize();
		delete m_ipmiServer;
		m_ipmiServer = NULL;
	}
	if (m_musicService != NULL) {
		m_musicService->CloseAndUmount();
		m_musicService->Term();
		delete m_musicService;
		m_musicService = NULL;
	}
	if (m_videoService != NULL) {
		m_videoService->CloseAndUmount();
		m_videoService->Term();
		delete m_videoService;
		m_videoService = NULL;
	}
	if (m_photoService != NULL) {
		m_photoService->CloseAndUmount();
		m_photoService->Term();
		delete m_photoService;
		m_photoService = NULL;
	}
	if (m_metaGen != NULL) {
		delete m_metaGen;
		m_metaGen = NULL;
	}
	dbutil::DCNClient::Finalize(false);
	sceAppUtilShutdown();

	if (m_allocator != NULL) {
		delete m_allocator;
		m_allocator = NULL;
	}
	if (m_heapMem != NULL) {
		sce_paf_free(m_heapMem);
		m_heapMem = NULL;
	}
}

void AvMediaService::DestroyInstance()
{
	if (s_instance != NULL) {
		s_instance->Finalize();
		delete s_instance;
		s_instance = NULL;
	}
}

AvMediaService *AvMediaService::GetInstance()
{
	return s_instance;
}

int AvMediaService::ResetIdleCount()
{
	m_idleCount = 0;
	return 0;
}

int AvMediaService::PhotoSaveChunk(IPMI::Session *ipmiSession, const void *data, SceSize dataSize,
				   SceUInt32 chunkIndex, bool isLast, SceInt64 totalSize,
				   int targetFolder, const char *ext, int overwriteMode,
				   const char *title, const char *album, const char *comment,
				   const char *fileName)
{
	if (m_ipmiServer == NULL)
		return AV_PHOTO_ERR_INTERNAL;
	AvMediaSession *session = m_ipmiServer->FindSession(ipmiSession);
	if (session == NULL)
		return AV_PHOTO_ERR_INTERNAL;

	m_idleCount = 0;

	AvMediaPhotoSaveChunkParam param;
	param.data = data;
	param.dataSize = dataSize;
	param.chunkIndex = chunkIndex;
	param.isLast = isLast ? 1 : 0;
	param.totalSize = totalSize;
	param.overwriteMode = overwriteMode;
	param.targetFolder = targetFolder;
	if (ext != NULL)
		param.ext.assign(ext, sce_paf_strlen(ext));
	if (title != NULL)
		param.title.assign(title, sce_paf_strlen(title));
	if (album != NULL)
		param.album.assign(album, sce_paf_strlen(album));
	if (comment != NULL)
		param.comment.assign(comment, sce_paf_strlen(comment));
	if (fileName != NULL)
		param.fileName.assign(fileName, sce_paf_strlen(fileName));

	return m_photoService->SaveChunk(session, &param);
}

int AvMediaService::PhotoPromote(IPMI::Session *ipmiSession, SceUInt32 reqId, SceUInt32 count,
				 const AvMediaPhotoPromoteItem *items)
{
	if (m_ipmiServer == NULL)
		return AV_PHOTO_ERR_INTERNAL;
	AvMediaSession *session = m_ipmiServer->FindSession(ipmiSession);
	if (session == NULL)
		return AV_PHOTO_ERR_INTERNAL;

	session->asyncRequestId = reqId;
	return m_photoService->StartPromote(session, count, items);
}

int AvMediaService::PhotoCancel(IPMI::Session *ipmiSession)
{
	if (m_ipmiServer == NULL)
		return AV_PHOTO_ERR_INTERNAL;
	AvMediaSession *session = m_ipmiServer->FindSession(ipmiSession);
	if (session == NULL)
		return AV_PHOTO_ERR_INTERNAL;
	return m_photoService->CancelPromote(session);
}

int AvMediaService::PhotoGetProgress(IPMI::Session *ipmiSession, int *outProgress)
{
	if (m_ipmiServer == NULL)
		return AV_MEDIA_ERR_INTERNAL;
	AvMediaSession *session = m_ipmiServer->FindSession(ipmiSession);
	if (session == NULL)
		return AV_MEDIA_ERR_INTERNAL;
	*outProgress = session->progress;
	return 0;
}

int AvMediaService::PhotoSetMetadataPath(IPMI::Session *ipmiSession, SceUInt32 index,
					 const char *path)
{
	if (m_ipmiServer == NULL)
		return AV_MEDIA_ERR_INTERNAL;
	AvMediaSession *session = m_ipmiServer->FindSession(ipmiSession);
	if (session == NULL)
		return AV_MEDIA_ERR_INTERNAL;
	return m_photoService->SetMetadataPath(session, index, path);
}

int AvMediaService::VideoPromote(IPMI::Session *ipmiSession, SceUInt32 reqId, int count,
				 const AvMediaVideoPromoteItem *items, int overwriteMode)
{
	if (m_ipmiServer == NULL)
		return AV_MEDIA_ERR_INTERNAL;
	AvMediaSession *session = m_ipmiServer->FindSession(ipmiSession);
	if (session == NULL)
		return AV_MEDIA_ERR_INTERNAL;
	session->asyncRequestId = reqId;
	return m_videoService->StartPromote(session, count, items, overwriteMode);
}

int AvMediaService::VideoCancel(IPMI::Session *ipmiSession)
{
	if (m_ipmiServer == NULL)
		return AV_MEDIA_ERR_INTERNAL;
	AvMediaSession *session = m_ipmiServer->FindSession(ipmiSession);
	if (session == NULL)
		return AV_MEDIA_ERR_INTERNAL;
	return m_videoService->CancelPromote(session);
}

int AvMediaService::VideoGetProgress(IPMI::Session *ipmiSession, int *outProgress)
{
	if (m_ipmiServer == NULL)
		return AV_MEDIA_ERR_INTERNAL;
	AvMediaSession *session = m_ipmiServer->FindSession(ipmiSession);
	if (session == NULL)
		return AV_MEDIA_ERR_INTERNAL;
	*outProgress = session->progress;
	return 0;
}

int AvMediaService::MusicSaveChunk(IPMI::Session *ipmiSession, const void *data, SceSize dataSize,
				   SceUInt32 chunkIndex, bool isLast, SceInt64 totalSize,
				   const char *ext, int overwriteMode, const char *fileName)
{
	if (m_ipmiServer == NULL)
		return AV_MUSIC_ERR_INTERNAL;
	AvMediaSession *session = m_ipmiServer->FindSession(ipmiSession);
	if (session == NULL)
		return AV_MUSIC_ERR_INTERNAL;

	m_idleCount = 0;

	AvMediaMusicSaveChunkParam param;
	param.data = data;
	param.dataSize = dataSize;
	param.chunkIndex = chunkIndex;
	param.isLast = isLast ? 1 : 0;
	param.totalSize = totalSize;
	param.overwriteMode = overwriteMode;
	if (ext != NULL)
		param.ext.assign(ext, sce_paf_strlen(ext));
	if (fileName != NULL)
		param.fileName.assign(fileName, sce_paf_strlen(fileName));

	return m_musicService->SaveChunk(session, &param);
}

int AvMediaService::MusicPromote(IPMI::Session *ipmiSession, SceUInt32 reqId, int count,
				 const AvMediaMusicPromoteItem *items, int overwriteMode)
{
	if (m_ipmiServer == NULL)
		return AV_MEDIA_ERR_INTERNAL;
	AvMediaSession *session = m_ipmiServer->FindSession(ipmiSession);
	if (session == NULL)
		return AV_MEDIA_ERR_INTERNAL;
	session->asyncRequestId = reqId;
	return m_musicService->StartPromote(session, count, items, overwriteMode);
}

int AvMediaService::MusicCancel(IPMI::Session *ipmiSession)
{
	if (m_ipmiServer == NULL)
		return AV_MEDIA_ERR_INTERNAL;
	AvMediaSession *session = m_ipmiServer->FindSession(ipmiSession);
	if (session == NULL)
		return AV_MEDIA_ERR_INTERNAL;
	return m_musicService->CancelPromote(session);
}

int AvMediaService::MusicGetProgress(IPMI::Session *ipmiSession, int *outProgress)
{
	if (m_ipmiServer == NULL)
		return AV_MEDIA_ERR_INTERNAL;
	AvMediaSession *session = m_ipmiServer->FindSession(ipmiSession);
	if (session == NULL)
		return AV_MEDIA_ERR_INTERNAL;
	*outProgress = session->progress;
	return 0;
}

int AvMediaService::CommonPromote(IPMI::Session *ipmiSession, SceUInt32 reqId, int promoteType,
				  SceUInt32 count, const AvMediaCommonPromoteItem *items)
{
	if (m_ipmiServer == NULL)
		return AV_MEDIA_ERR_INTERNAL;
	AvMediaSession *session = m_ipmiServer->FindSession(ipmiSession);
	if (session == NULL)
		return AV_MEDIA_ERR_INTERNAL;

	session->asyncRequestId = reqId;
	switch (promoteType) {
	case 1:
	case 4:
		return m_photoService->StartCommonPromote(session, promoteType, count, items);
	case 2:
		return m_videoService->StartCommonPromote(session, promoteType, count, items);
	case 3:
		return m_musicService->StartCommonPromote(session, promoteType, count, items);
	default:
		return 0;
	}
}

int AvMediaService::CommonCancel(IPMI::Session *ipmiSession)
{
	if (m_ipmiServer == NULL)
		return AV_MEDIA_ERR_INTERNAL;
	AvMediaSession *session = m_ipmiServer->FindSession(ipmiSession);
	if (session == NULL)
		return AV_MEDIA_ERR_INTERNAL;
	if (session->activeJob.get() != NULL)
		session->activeJob->Cancel();
	return 0;
}

int AvMediaService::CommonGetProgress(IPMI::Session *ipmiSession, int *outProgress)
{
	if (m_ipmiServer == NULL)
		return AV_MEDIA_ERR_INTERNAL;
	AvMediaSession *session = m_ipmiServer->FindSession(ipmiSession);
	if (session == NULL)
		return AV_MEDIA_ERR_INTERNAL;
	*outProgress = session->progress;
	return 0;
}

/* ---- Global dispatch wrappers called by ipmi_handler.cpp ---- */

int avMediaPhotoSaveChunk(IPMI::Session *session, const void *data, SceSize dataSize,
			  SceUInt32 chunkIndex, bool isLast, SceInt64 totalSize,
			  int targetFolder, const char *ext, int overwriteMode,
			  const char *title, const char *album, const char *comment,
			  const char *fileName)
{
	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc == NULL)
		return AV_MEDIA_ERR_NO_INSTANCE;
	return svc->PhotoSaveChunk(session, data, dataSize, chunkIndex, isLast, totalSize,
				   targetFolder, ext, overwriteMode, title, album, comment,
				   fileName);
}

int avMediaPhotoPromote(IPMI::Session *session, SceUInt32 reqId, SceUInt32 count,
			const AvMediaPhotoPromoteItem *items)
{
	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc == NULL)
		return AV_MEDIA_ERR_NO_INSTANCE;
	return svc->PhotoPromote(session, reqId, count, items);
}

int avMediaPhotoCancel(IPMI::Session *session)
{
	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc == NULL)
		return AV_MEDIA_ERR_NO_INSTANCE;
	return svc->PhotoCancel(session);
}

int avMediaKeepAlive(IPMI::Session *session)
{
	(void)session;
	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc == NULL)
		return AV_MEDIA_ERR_NO_INSTANCE;
	return svc->ResetIdleCount();
}

int avMediaPhotoGetProgress(IPMI::Session *session, int *outProgress)
{
	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc == NULL)
		return AV_MEDIA_ERR_NO_INSTANCE;
	return svc->PhotoGetProgress(session, outProgress);
}

int avMediaPhotoSetMetadataPath(IPMI::Session *session, SceUInt32 index, const char *path)
{
	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc == NULL)
		return AV_MEDIA_ERR_NO_INSTANCE;
	return svc->PhotoSetMetadataPath(session, index, path);
}

int avMediaVideoPromote(IPMI::Session *session, SceUInt32 reqId, int count,
			const AvMediaVideoPromoteItem *items, int overwriteMode)
{
	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc == NULL)
		return AV_MEDIA_ERR_NO_INSTANCE;
	return svc->VideoPromote(session, reqId, count, items, overwriteMode);
}

int avMediaVideoCancel(IPMI::Session *session)
{
	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc == NULL)
		return AV_MEDIA_ERR_NO_INSTANCE;
	return svc->VideoCancel(session);
}

int avMediaVideoGetProgress(IPMI::Session *session, int *outProgress)
{
	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc == NULL)
		return AV_MEDIA_ERR_NO_INSTANCE;
	return svc->VideoGetProgress(session, outProgress);
}

int avMediaMusicPromote(IPMI::Session *session, SceUInt32 reqId, int count,
			const AvMediaMusicPromoteItem *items, int overwriteMode)
{
	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc == NULL)
		return AV_MEDIA_ERR_NO_INSTANCE;
	return svc->MusicPromote(session, reqId, count, items, overwriteMode);
}

int avMediaMusicCancel(IPMI::Session *session)
{
	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc == NULL)
		return AV_MEDIA_ERR_NO_INSTANCE;
	return svc->MusicCancel(session);
}

int avMediaMusicGetProgress(IPMI::Session *session, int *outProgress)
{
	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc == NULL)
		return AV_MEDIA_ERR_NO_INSTANCE;
	return svc->MusicGetProgress(session, outProgress);
}

int avMediaMusicSaveChunk(IPMI::Session *session, const void *data, SceSize dataSize,
			  SceUInt32 chunkIndex, bool isLast, SceInt64 totalSize,
			  const char *ext, int overwriteMode, const char *fileName)
{
	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc == NULL)
		return AV_MEDIA_ERR_NO_INSTANCE;
	return svc->MusicSaveChunk(session, data, dataSize, chunkIndex, isLast, totalSize,
				   ext, overwriteMode, fileName);
}

int avMediaCommonPromote(IPMI::Session *session, SceUInt32 reqId, int promoteType,
			 SceUInt32 count, const AvMediaCommonPromoteItem *items)
{
	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc == NULL)
		return AV_MEDIA_ERR_NO_INSTANCE;
	return svc->CommonPromote(session, reqId, promoteType, count, items);
}

int avMediaCommonCancel(IPMI::Session *session)
{
	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc == NULL)
		return AV_MEDIA_ERR_NO_INSTANCE;
	return svc->CommonCancel(session);
}

int avMediaCommonGetProgress(IPMI::Session *session, int *outProgress)
{
	AvMediaService *svc = AvMediaService::GetInstance();
	if (svc == NULL)
		return AV_MEDIA_ERR_NO_INSTANCE;
	return svc->CommonGetProgress(session, outProgress);
}
