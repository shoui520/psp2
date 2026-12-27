/*
 * SceFriend (vs0:app/NPXS10006/eboot.bin): data environment, JobQueue,
 * NpWebApi context setup (NPXS10006_00), NpBasic init/term, safe memory
 * flag, and base FriendWebApiJob.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/sysmodule_ids.h>
#include <std/new>
#include <std/string.h>
#include <job/job.h>
#include <allocator/heap_allocator.h>
#include "friend_internal.h"
#include "npp2_common.h"
#include "npp2_common.h"

extern "C" {
int sceAppMgrLoadSafeMemory(void *buf, SceSize len, SceOff offset, int flags);
int sceAppMgrSaveSafeMemory(const void *buf, SceSize len, SceOff offset, int flags);
int SceNpWebApi_4699EF17(const char *titleId, const void *titleSecret);
}

using namespace paf;

#define FRIEND_SYSMODULE_NP_WEBAPI  ((SceSysmoduleInternalModuleId)0x53)
#define FRIEND_WEBAPI_POOL_SIZE     0x4000
#define FRIEND_WEBAPI_READ_BUF_SIZE 0x4000
#define FRIEND_NP_PARSER_CTX_SIZE   0x740
#define FRIEND_SAFE_MEM_MAX_OFFSET  0xFFFF
#define FRIEND_ERR_WEBAPI_AUTH_0    ((int32_t)0x82200400)
#define FRIEND_ERR_WEBAPI_AUTH_1    ((int32_t)0x82200401)

namespace {

static memory::HeapAllocator *s_heap = NULL;
static graph::SurfacePool *s_surfacePool = NULL;
static job::JobQueue *s_jobQueue = NULL;

static void *s_webApiPool = NULL;
static bool s_webApiModLoaded = false;
static bool s_authRetryUsed = false;

static job::JobQueue *s_imgJobQueue = NULL;
static void *s_imgBuf = NULL;

static int32_t s_safeMemFlag = 1;
static const npp2::PanelGuideHooks s_safeMemHooks = {
	FriendSafeMemGetFlag,
	FriendSafeMemSetFlag
};

static const uint8_t kTitleSecret[0x80] = {
	0xac, 0xe8, 0x0c, 0x14, 0x93, 0x63, 0xa6, 0x96, 0x80, 0xe1, 0xe8, 0xe1, 0x3a, 0x75, 0x1f, 0x01,
	0x20, 0xce, 0xe7, 0xe5, 0x1d, 0x4e, 0x85, 0x0a, 0xb2, 0xfb, 0xfc, 0x18, 0xd3, 0xd1, 0xf1, 0x41,
	0xa3, 0xc7, 0x1d, 0xa0, 0x07, 0x5d, 0x6b, 0x80, 0x1e, 0x18, 0x41, 0x34, 0xa6, 0x79, 0x49, 0x67,
	0xf9, 0x38, 0x12, 0x30, 0xcf, 0x8f, 0x65, 0xc2, 0x5e, 0x27, 0xc6, 0x34, 0x83, 0xa7, 0x53, 0xeb,
	0x46, 0xe7, 0x58, 0x27, 0xfe, 0x0d, 0x18, 0x8c, 0x02, 0x05, 0xb5, 0xce, 0x77, 0x68, 0xc0, 0x80,
	0x4b, 0x7c, 0xf6, 0xd6, 0x48, 0x4a, 0x61, 0xf9, 0xea, 0xf8, 0x21, 0x62, 0x56, 0x6c, 0x9c, 0xba,
	0x5b, 0xdf, 0x21, 0x5e, 0xdb, 0x8f, 0xa6, 0xe2, 0x4d, 0xd5, 0x83, 0x5a, 0x01, 0x00, 0x8a, 0xc6,
	0xd5, 0x13, 0x65, 0xf7, 0x31, 0x6a, 0x49, 0xdb, 0xdb, 0x62, 0x3b, 0xc6, 0xee, 0xc9, 0xda, 0x83
};

static void FriendSafeMemClearTail(void)
{
	uint32_t zero = 0;
	for (SceOff off = 8; off < FRIEND_SAFE_MEM_MAX_OFFSET; off += 4) {
		if (sceAppMgrSaveSafeMemory(&zero, sizeof(zero), off, 0) < 0)
			break;
	}
}

} // namespace

void FriendDataFree(void *ptr)
{
	if (s_heap != NULL && ptr != NULL)
		s_heap->sce_paf_free(ptr);
}

void FriendImgCacheInit(job::JobQueue *queue)
{
	s_imgJobQueue = (queue != NULL) ? queue : FriendDataGetJobQueue();
	s_imgBuf = FriendDataAlloc(FRIEND_WEBAPI_POOL_SIZE);
	if (s_imgBuf == NULL) {
		if (s_imgJobQueue->NumItems() != 0)
			s_imgJobQueue->WaitEmpty();
		s_imgJobQueue = NULL;
	}
}

void FriendImgCacheTerm(void)
{
	if (s_imgBuf != NULL) {
		FriendDataFree(s_imgBuf);
		s_imgBuf = NULL;
	}
	if (s_imgJobQueue->NumItems() != 0)
		s_imgJobQueue->WaitEmpty();
	s_imgJobQueue = NULL;
}

void FriendNpBasicInit(void)
{
	int mode = 0;
	SceNpBasic_999CC1E9(&mode);
}

void FriendNpBasicTerm(void)
{
	sceNpBasicTerm();
}

void FriendDataEnvInit(void)
{
	Plugin *plugin = FriendGetPlugin();
	s_heap = plugin->m_private_heap;
	if (s_heap == NULL)
		s_heap = static_cast<memory::HeapAllocator *>(GetGlobalHeapAllocator());
	s_surfacePool = FriendGetPlugin()->m_surface_pool;
	s_jobQueue = new job::JobQueue("SceFriendJobQueue", NULL);
	FriendWebApiInit();
	FriendNpBasicInit();
	FriendSafeMemInit();
	FriendImgCacheInit(NULL);
}

void FriendDataEnvTerm(void)
{
	FriendImgCacheTerm();
	FriendSafeMemTerm();
	FriendNpBasicTerm();
	FriendWebApiTerm();
	if (s_jobQueue != NULL) {
		if (s_jobQueue->NumItems() != 0) {
			s_jobQueue->CancelAllItems();
			s_jobQueue->WaitEmpty();
		}
		delete s_jobQueue;
		s_jobQueue = NULL;
	}
	s_surfacePool = NULL;
	s_heap = NULL;
}

/* Keep helper functions reachable from FriendDataEnvInit/Term */

void *FriendDataAlloc(SceSize size)
{
	return s_heap->sce_paf_malloc(size);
}

job::JobQueue *FriendDataGetJobQueue(void)
{
	return s_jobQueue;
}

void FriendWebApiInit(void)
{
	int32_t res = -1;
	if (sceSysmoduleLoadModuleInternal(FRIEND_SYSMODULE_NP_WEBAPI) >= 0) {
		s_webApiModLoaded = true;
		s_webApiPool = FriendDataAlloc(FRIEND_WEBAPI_POOL_SIZE);
		if (s_webApiPool != NULL) {
			int32_t ctx = SceNpWebApi_A11FBA1A(
				FRIEND_WEBAPI_POOL_SIZE, s_webApiPool, "SceFriend");
			if (ctx >= 0) {
				g_friendWebApiCtx = ctx;
				char titleId[16];
				sce_paf_memset(titleId, 0, sizeof(titleId));
				sce_paf_strncpy(titleId, "NPXS10006_00", 12);
				uint8_t secret[sizeof(kTitleSecret)];
				sce_paf_memcpy(secret, kTitleSecret, sizeof(secret));
				res = SceNpWebApi_4699EF17(titleId, secret);
				if (res >= 0)
					g_friendWebApiReadBuf = FriendDataAlloc(FRIEND_WEBAPI_READ_BUF_SIZE);
			}
		}
	}
	if (res < 0 || g_friendWebApiReadBuf == NULL)
		FriendWebApiTerm();
}

void FriendWebApiTerm(void)
{
	if (g_friendWebApiReadBuf != NULL) {
		FriendDataFree(g_friendWebApiReadBuf);
		g_friendWebApiReadBuf = NULL;
	}
	if (g_friendWebApiCtx >= 0) {
		SceNpWebApi_66CEC1A6(g_friendWebApiCtx);
		g_friendWebApiCtx = -1;
	}
	if (s_webApiPool != NULL) {
		FriendDataFree(s_webApiPool);
		s_webApiPool = NULL;
	}
	if (s_webApiModLoaded) {
		sceSysmoduleUnloadModuleInternal(FRIEND_SYSMODULE_NP_WEBAPI);
		s_webApiModLoaded = false;
	}
}

void FriendSafeMemInit(void)
{
	s_safeMemFlag = 1;
	npp2::FriendLibSetPanelGuideHooks(&s_safeMemHooks);
	uint32_t header[2];
	if (sceAppMgrLoadSafeMemory(header, sizeof(header), 0, 0) < 0)
		return;
	if (header[0] > 1) {
		header[0] = 1;
		header[1] = 0;
		if (sceAppMgrSaveSafeMemory(header, sizeof(header), 0, 0) < 0)
			return;
		FriendSafeMemClearTail();
	} else if (header[0] == 0) {
		header[0] = 1;
		if (sceAppMgrSaveSafeMemory(header, sizeof(header), 0, 0) < 0)
			return;
		FriendSafeMemClearTail();
	}
	s_safeMemFlag = (header[1] != 0) ? 1 : 0;
}

void FriendSafeMemTerm(void)
{
	npp2::FriendLibSetPanelGuideHooks(NULL);
}

int32_t FriendSafeMemGetFlag(void)
{
	return s_safeMemFlag;
}

void FriendSafeMemSetFlag(int32_t val)
{
	s_safeMemFlag = val;
	uint32_t header[2];
	header[0] = 1;
	header[1] = (val != 0) ? 1 : 0;
	sceAppMgrSaveSafeMemory(header, sizeof(header), 0, 0);
}

FriendWebApiJob::FriendWebApiJob(Callback1<int32_t> *callback)
	: FriendLibQueuedTask(NULL, callback, "SceFriendWebApi"),
	  m_requestId(-1)
{
}

FriendWebApiJob::~FriendWebApiJob()
{
}

bool FriendSearchHasActiveJob(void)
{
	return (g_friendActiveSearchJob != NULL);
}

void FriendSearchCancelActiveJob(void)
{
	if (g_friendActiveSearchJob != NULL)
		g_friendActiveSearchJob->Cancel();
}

static void DeleteFriendSearchJob(job::JobItem *job)
{
	delete job;
}

void FriendSearchStartJob(job::JobItem *job)
{
	const int32_t noJobQueue = static_cast<int32_t>(0x80AF0001u);
	if (job == NULL)
		return;
	if (s_jobQueue == NULL) {
		job->Finish(noJobQueue);
		delete job;
		return;
	}
	if (g_friendActiveSearchJob != NULL) {
		job->Finish(kFriendErrNotFound);
		delete job;
		return;
	}
	g_friendActiveSearchJob = job;
	common::SharedPtr<job::JobItem> item(job, DeleteFriendSearchJob);
	s_jobQueue->Enqueue(item);
}

void FriendWebApiJob::Cancel()
{
	if (m_requestId >= 0)
		sceNpWebApiAbortRequest(m_requestId);
}

int32_t FriendWebApiJob::ExecuteRequest(const char *apiGroup, const char *path,
					FriendWebApiResponseHandler *handler,
					FriendWebApiRequestHook *hook)
{
	int32_t ret = 0;
	if (handler != NULL) {
		ret = SceNpWebApi_0D910413(
			g_friendWebApiCtx, apiGroup, path, 0, 0, 0, &m_requestId);
		if (ret >= 0) {
			if (IsCanceled()) {
				ret = -1;
			} else if (hook != NULL && (ret = hook->Apply(&m_requestId)) < 0) {
				/* hook failed */
			} else {
				ret = sceNpWebApiSendRequest(m_requestId, NULL, 0);
				if (ret < 0) {
					if ((ret == FRIEND_ERR_WEBAPI_AUTH_0 || ret == FRIEND_ERR_WEBAPI_AUTH_1) &&
					    !s_authRetryUsed) {
						s_authRetryUsed = true;
						ret = -4;
					}
				} else if (IsCanceled()) {
					ret = -1;
				} else {
					int status = 0;
					ret = sceNpWebApiGetHttpStatusCode(m_requestId, &status);
					if (ret >= 0) {
						if (status == 200) {
							void *parser = ::operator new(FRIEND_NP_PARSER_CTX_SIZE);
							if (parser == NULL) {
								ret = kFriendErrOutOfMemory;
							} else {
								ret = handler->InitParser(parser);
								while (ret >= 0) {
									if (IsCanceled()) {
										ret = -1;
										break;
									}
									ret = sceNpWebApiReadData(
										m_requestId, g_friendWebApiReadBuf,
										FRIEND_WEBAPI_READ_BUF_SIZE);
									if (ret <= 0)
										break;
									ret = SceNpCommonPs4_F5EE219F(
										parser, g_friendWebApiReadBuf,
										static_cast<SceSize>(ret));
								}
								::operator delete(parser);
							}
						} else {
							ret = sceNpWebApiReadData(
								m_requestId, g_friendWebApiReadBuf,
								FRIEND_WEBAPI_READ_BUF_SIZE);
							if (ret >= 0) {
								if (ret == 0)
									ret = kFriendErrNoBody;
								else
									ret = sceNpWebApiGetErrorCode(
										status, g_friendWebApiReadBuf,
										static_cast<SceSize>(ret));
							}
						}
					}
				}
			}
		}
	}

	if (m_requestId >= 0) {
		sceNpWebApiDeleteRequest(m_requestId);
		m_requestId = -1;
	}
	if (hook != NULL)
		delete hook;
	if (handler != NULL)
		delete handler;
	return ret;
}

int32_t g_friendWebApiCtx = -1;
void *g_friendWebApiReadBuf = NULL;
job::JobItem *g_friendActiveSearchJob = NULL;
