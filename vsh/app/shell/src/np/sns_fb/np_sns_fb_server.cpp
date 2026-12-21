/*
 * np_sns_fb_server.cpp
 * SceNpSnsFb lifecycle APIs and BlockingIpc server
 * (3.650.011-CEX: 0x81338ADC..0x81338C53, 0x8133F6B0..0x8133FBAC).
 */
#include "np_sns_fb_internal.h"
#include <libhttp.h>
#include <blocking_ipc/blocking_ipc_server.h>

extern void *npCommunityAlloc(SceSize size);
extern void npCommunityFree(void *ptr);

extern "C" int sceHttpSetAcceptEncodingGZIPEnabled(SceInt32 id, SceBool enable);

/* Sub-module init/term helpers (0x81339F80..0x8133C7E4) */
extern int npSnsFbSubInitA(int tmplId);
extern int npSnsFbSubInitB(void);
extern int npSnsFbSubInitC(int tmplId);
extern int npSnsFbSubTermA(void);
extern int npSnsFbSubTermB(void);
extern int npSnsFbSubTermC(void);

static int s_subDTmplId = 0;

static __attribute__((noinline)) int npSnsFbSubInitD(int tmplId)
{
	if (s_subDTmplId != 0) {
		return NP_SNS_FB_ERROR_ALREADY_INITIALIZED;
	}
	s_subDTmplId = tmplId;
	return 0;
}

static __attribute__((noinline)) int npSnsFbSubTermD(void)
{
	if (s_subDTmplId == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	s_subDTmplId = 0;
	return 0;
}

extern int npSnsFbCreateContextImpl(void);
extern int npSnsFbDestroyContextImpl(int ctxId);
extern int npSnsFbAbortRequestImpl(int reqId);
extern int npSnsFbCancelContextImpl(int ctxId);

/* BlockingIpc server callbacks (0x81340BE0, 0x81341AC2, 0x81341CAA) */
extern void npSnsFbOnSessionKilled(IPMI::Session *session);
extern int npSnsFbOnSyncDispatch(IPMI::Session *session, SceUInt32 methodId,
				 const IPMI::DataInfo *inList, SceUInt32 inCount,
				 IPMI::BufferInfo *outList, SceUInt32 outCount);
extern int npSnsFbOnAsyncDispatch(IPMI::Session *session, SceUInt32 requestId,
				  SceUInt32 methodId, const IPMI::DataInfo *inList,
				  SceUInt32 inCount);

namespace sce {
namespace Np {
namespace SnsFb {

class SnsFbClientList : public SnsFbHeapObject {
public:
	SnsFbClientList();
	virtual ~SnsFbClientList();
	int Init(SnsFbMutex *mutex);
	int AddClient(int sessionId, int appId, void (*cleanupCb)(int));
	int RemoveClient(int sessionId);
	int SetClientParam(int sessionId, int param);
	int HasClient(int sessionId);
	int AddContext(int sessionId, int ctxId);
	int RemoveContext(int sessionId, int ctxId);
	int SuspendApp(int appId);
	int ResumeApp(int appId);
	void CancelOtherApps(int appId);
};

class SnsFbJobQueue : public SnsFbHeapObject {
public:
	SnsFbJobQueue();
	virtual ~SnsFbJobQueue();
	int Init(const char *name, int priority, unsigned int stackSize, unsigned int attr);
	int Start(void);
	int Enqueue(int reqId, SnsFbJobBase *job);
	int CancelJob(int reqId, int err);
};

class SnsFbIpcRequest {
public:
	virtual ~SnsFbIpcRequest() {}
	virtual int Run(void) = 0;
	virtual int GetSessionId(void) = 0;
};

} /* namespace SnsFb */
} /* namespace Np */
} /* namespace sce */

SceUInt8 g_snsFbInitialized = 0;
static int s_httpTmplId = -1;

static BlockingIpc::Server *s_server = NULL;
static sce::Np::SnsFb::SnsFbJobQueue *s_jobQueue = NULL;
static sce::Np::SnsFb::SnsFbMutex *s_serverMutex = NULL;
static sce::Np::SnsFb::SnsFbClientList *s_clientList = NULL;

static __attribute__((noinline)) int npSnsFbHttpInit(void)
{
	if (g_snsFbInitialized != 0) {
		return NP_SNS_FB_ERROR_ALREADY_INITIALIZED;
	}
	int tmpl = sceHttpCreateTemplate("PSP2NpSnsFb-agent/1.0.0", 2, 1);
	int ret = tmpl;
	if (tmpl >= 0) {
		sceHttpSetAcceptEncodingGZIPEnabled(tmpl, 0);
		ret = npSnsFbSubInitA(tmpl);
		if (ret >= 0) {
			s_httpTmplId = tmpl;
			ret = npSnsFbSubInitB();
			if (ret >= 0) {
				ret = npSnsFbSubInitC(tmpl);
				if (ret >= 0) {
					ret = npSnsFbSubInitD(tmpl);
					if (ret >= 0) {
						g_snsFbInitialized = 1;
						return 0;
					}
					npSnsFbSubTermC();
				}
				npSnsFbSubTermB();
			}
			npSnsFbSubTermA();
		}
		if (tmpl > 0) {
			sceHttpDeleteTemplate(tmpl);
		}
	}
	return ret;
}

int npSnsFbUtilInit(void)
{
	if (g_snsFbInitialized != 0) {
		return NP_SNS_FB_ERROR_ALREADY_INITIALIZED;
	}
	sce::Np::SnsFb::snsFbHeapInitCallback(npCommunityAlloc, npCommunityFree);
	return npSnsFbHttpInit();
}

int npSnsFbUtilTerm(void)
{
	if (g_snsFbInitialized == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	npSnsFbSubTermD();
	npSnsFbSubTermC();
	npSnsFbSubTermB();
	npSnsFbSubTermA();
	sceHttpDeleteTemplate(s_httpTmplId);
	g_snsFbInitialized = 0;
	sce::Np::SnsFb::snsFbHeapTerm();
	return 0;
}

__attribute__((noinline)) int npSnsFbUtilIsInit(void)
{
	return g_snsFbInitialized;
}

__attribute__((noinline)) int npSnsFbCreateContext(void)
{
	if (g_snsFbInitialized == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	return npSnsFbCreateContextImpl();
}

__attribute__((noinline)) int npSnsFbDestroyContext(int ctxId)
{
	if (g_snsFbInitialized == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	return npSnsFbDestroyContextImpl(ctxId);
}

__attribute__((noinline)) int npSnsFbAbortRequest(int reqId)
{
	return npSnsFbAbortRequestImpl(reqId);
}

int npSnsFbCancelContext(int ctxId)
{
	return npSnsFbCancelContextImpl(ctxId);
}

static int onCreateRequest(IPMI::Session *session, const void *param, SceSize paramSize)
{
	(void)param;
	if (paramSize != 0) {
		return -2146429120;	/* 0x80101740 */
	}
	if (s_clientList == NULL) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (s_clientList->HasClient(reinterpret_cast<int>(session)) == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	int ctxId = npSnsFbCreateContext();
	if (ctxId > 0) {
		if (s_clientList->AddContext(reinterpret_cast<int>(session), ctxId) < 0) {
			npSnsFbDestroyContext(ctxId);
			return NP_SNS_FB_ERROR_INTERNAL;
		}
	}
	return ctxId;
}

static int onDestroyRequest(IPMI::Session *session, int ctxId)
{
	if (s_clientList == NULL) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (s_clientList->HasClient(reinterpret_cast<int>(session)) == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	if (s_clientList->RemoveContext(reinterpret_cast<int>(session), ctxId) < 0) {
		npSnsFbDestroyContext(ctxId);
		return NP_SNS_FB_ERROR_INTERNAL;
	}
	return npSnsFbDestroyContext(ctxId);
}

static int onAbortRequest(IPMI::Session *session, int reqId)
{
	if (s_clientList == NULL) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (s_clientList->HasClient(reinterpret_cast<int>(session)) == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	if (s_clientList == NULL) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	int ret = s_jobQueue->CancelJob(reqId, NP_SNS_FB_ERROR_ABORTED);
	if (ret == NP_SNS_FB_JOB_ERROR_NOT_FOUND) {
		return npSnsFbAbortRequest(reqId);
	}
	return ret;
}

static void onSessionCreated(IPMI::Session *session)
{
	if (s_clientList != NULL) {
		int processId = session->getProcessId();
		s_clientList->AddClient(reinterpret_cast<int>(session), processId,
					reinterpret_cast<void (*)(int)>(npSnsFbOnSessionKilled));
	}
}

static void onSessionClosed(IPMI::Session *session)
{
	if (s_clientList != NULL) {
		s_clientList->RemoveClient(reinterpret_cast<int>(session));
	}
}

int npSnsFbServerStart(void)
{
	BlockingIpc::Server::Config cfg;
	sceClibMemset(&cfg, 0, sizeof(cfg));
	cfg.name[0] = '\0';
	cfg.threadPriority = 80;
	cfg.threadStackSize = 0x10000;
	cfg.maxSessions = 16;
	cfg.syncCallCount = 1;
	cfg.maxSyncCallInSize = 0xF00;
	cfg.maxSyncCallOutSize = 0xF00;
	cfg.asyncCallCount = 0;
	cfg.maxAsyncCallInSize = 0xF00;
	cfg.maxAsyncCallOutSize = 0xF00;
	cfg.blockingIpcCount = 1;
	cfg.maxBlockingInSize = 0xF00;
	cfg.maxBlockingOutSize = 0xF00;
	cfg.eventFlagCount = 0;
	cfg.msgQueueCount = 1;
	for (int i = 0; i < 32; ++i) {
		cfg.msgQueue[i].msgSize = 256;
		cfg.msgQueue[i].msgCount = 8;
	}

	if (s_server != NULL) {
		return NP_SNS_FB_ERROR_ALREADY_INITIALIZED;
	}
	cfg.slotCount = 0;
	if (npSnsFbUtilIsInit() == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}

	int ret = NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	s_serverMutex = new sce::Np::SnsFb::SnsFbMutex("SceNpSnsFbServerMutex");
	if (s_serverMutex != NULL) {
		s_clientList = new sce::Np::SnsFb::SnsFbClientList();
		if (s_clientList != NULL) {
			ret = s_clientList->Init(s_serverMutex);
			if (ret >= 0) {
				sce::Np::SnsFb::SnsFbJobQueue *queue =
					new sce::Np::SnsFb::SnsFbJobQueue();
				if (queue != NULL) {
					ret = queue->Init("SceNpSnsFbServerJob",
							  0x10000100, 0x4000, 0);
					if (ret >= 0) {
						ret = queue->Start();
						if (ret >= 0) {
							sceClibStrlcpy(cfg.name, "SceNpSnsFb",
								       sizeof(cfg.name));
							cfg.threadStackSize = 0x4000;
							cfg.maxSessions = 8;
							cfg.syncCallCount = 4;
							cfg.maxSyncCallInSize = 0x2000;
							cfg.maxSyncCallOutSize = 0x2000;
							cfg.asyncCallCount = 4;
							cfg.maxAsyncCallInSize = 0x2000;
							cfg.maxAsyncCallOutSize = 0x2000;
							cfg.blockingIpcCount = 4;
							cfg.maxBlockingInSize = 0x2000;
							cfg.maxBlockingOutSize = 0x2000;
							cfg.msgQueueCount = 1;
							cfg.msgQueue[0].msgSize = 256;
							cfg.msgQueue[0].msgCount = 2;
							cfg.callbacks.createRequest = onCreateRequest;
							cfg.callbacks.destroyRequest = onDestroyRequest;
							cfg.callbacks.abortRequest = onAbortRequest;
							cfg.callbacks.onSessionCreated = onSessionCreated;
							cfg.callbacks.onSessionClosedByClient = onSessionClosed;
							cfg.callbacks.onSyncMethod = npSnsFbOnSyncDispatch;
							cfg.callbacks.onAsyncMethod = npSnsFbOnAsyncDispatch;
							cfg.callbacks.onSessionKilled = npSnsFbOnSessionKilled;
							SceSize bufSize = static_cast<SceSize>(
								BlockingIpc::Server::getBufferSize(&cfg));
							void *buf = sce::Np::SnsFb::snsFbMalloc(bufSize);
							if (buf == NULL) {
								return NP_SNS_FB_ERROR_OUT_OF_MEMORY;
							}
							ret = BlockingIpc::Server::create(&s_server, &cfg, buf);
							if (ret != 0) {
								sce::Np::SnsFb::snsFbFree(buf);
								return ret;
							}
							s_jobQueue = queue;
							return s_server->start();
						}
					}
					delete queue;
					s_jobQueue = NULL;
				}
			}
		}
	}

	if (s_server != NULL) {
		s_server->destroy();
		sce::Np::SnsFb::snsFbFree(NULL);
		s_server = NULL;
	}
	if (s_clientList != NULL) {
		delete s_clientList;
		s_clientList = NULL;
	}
	if (s_serverMutex != NULL) {
		delete s_serverMutex;
		s_serverMutex = NULL;
	}
	return ret;
}

int npSnsFbServerResume(int appId)
{
	if (s_clientList == NULL) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	return s_clientList->ResumeApp(appId);
}

int npSnsFbServerSuspend(int appId)
{
	if (s_clientList == NULL) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	return s_clientList->SuspendApp(appId);
}

/* Sync helpers (0x81339BFA..0x81339F25) */
extern int npSnsFbRegGetAccount(char *outBuf);
extern int npSnsFbRegGetSession(char *sessionKey, char *sessionSecret, char *uid);
extern int npSnsFbRegGetShareSettings(int *shareTrophy, int *sharePurchase,
				      int *shareRating, int *gameInt);
extern int npSnsFbRegSetShareSettings(const int *shareTrophy, const int *sharePurchase,
				      const int *shareRating, const int *gameInt);
extern int npSnsFbRegResetAll(void);
extern int npSnsFbRegResetSession(void);
extern int npSnsFbRegResetShareSettings(void);

__attribute__((noinline)) int npSnsFbGetAccessToken(char *outBuf, int outSize)
{
	if (g_snsFbInitialized == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (outBuf == NULL || outSize <= 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	char tmp[320];
	sceClibMemset(tmp, 0, sizeof(tmp));
	int ret = npSnsFbRegGetAccount(tmp);
	if (ret >= 0) {
		sceClibStrncpy(outBuf, tmp, static_cast<SceSize>(outSize));
		outBuf[outSize - 1] = '\0';
		return 0;
	}
	return ret;
}

__attribute__((noinline)) int npSnsFbGetSessionInfo(char *outBuf)
{
	if (g_snsFbInitialized == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (outBuf == NULL) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	sceClibMemset(outBuf, 0, 0xCD);
	int ret = npSnsFbRegGetSession(outBuf, outBuf + 151, outBuf + 184);
	if (ret >= 0) {
		return 0;
	}
	return ret;
}

__attribute__((noinline)) int npSnsFbGetShareSettings(int *shareTrophy, int *sharePurchase,
			    int *shareRating, int *gameInt)
{
	if (g_snsFbInitialized == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	int ret = npSnsFbRegGetShareSettings(shareTrophy, sharePurchase, shareRating, gameInt);
	if (ret >= 0) {
		return 0;
	}
	return ret;
}

__attribute__((noinline)) int npSnsFbSetShareSettings(const int *shareTrophy, const int *sharePurchase,
			    const int *shareRating, const int *gameInt)
{
	if (g_snsFbInitialized == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	int ret = npSnsFbRegSetShareSettings(shareTrophy, sharePurchase, shareRating, gameInt);
	if (ret >= 0) {
		return 0;
	}
	return ret;
}

__attribute__((noinline)) int npSnsFbResetAll(void)
{
	if (g_snsFbInitialized == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	int ret = npSnsFbRegResetAll();
	if (ret >= 0) {
		return 0;
	}
	return ret;
}

__attribute__((noinline)) int npSnsFbResetSession(void)
{
	if (g_snsFbInitialized == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	int ret = npSnsFbRegResetSession();
	if (ret >= 0) {
		return 0;
	}
	return ret;
}

__attribute__((noinline)) int npSnsFbResetShareSettings(void)
{
	if (g_snsFbInitialized == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	int ret = npSnsFbRegResetShareSettings();
	if (ret >= 0) {
		return 0;
	}
	return ret;
}

__attribute__((noinline)) int npSnsFbIsShareTrophyEnabled(int *outEnabled)
{
	if (g_snsFbInitialized == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (outEnabled == NULL) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	char token[320];
	sceClibMemset(token, 0, sizeof(token));
	if (npSnsFbRegGetAccount(token) >= 0 && token[0] != '\0') {
		int value = 0;
		int ret = npSnsFbRegGetShareSettings(&value, NULL, NULL, NULL);
		if (ret < 0) {
			*outEnabled = 0;
			return ret;
		}
		*outEnabled = (value != 0) ? 1 : 0;
		return 0;
	}
	*outEnabled = 0;
	return 0;
}

__attribute__((noinline)) int npSnsFbIsSharePurchaseEnabled(int *outEnabled)
{
	if (g_snsFbInitialized == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (outEnabled == NULL) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	char token[320];
	sceClibMemset(token, 0, sizeof(token));
	if (npSnsFbRegGetAccount(token) >= 0 && token[0] != '\0') {
		int value = 0;
		int ret = npSnsFbRegGetShareSettings(NULL, &value, NULL, NULL);
		if (ret < 0) {
			*outEnabled = 0;
			return ret;
		}
		*outEnabled = (value != 0) ? 1 : 0;
		return 0;
	}
	*outEnabled = 0;
	return 0;
}

__attribute__((noinline)) int npSnsFbIsShareRatingEnabled(int *outEnabled)
{
	if (g_snsFbInitialized == 0) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (outEnabled == NULL) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	char token[320];
	sceClibMemset(token, 0, sizeof(token));
	if (npSnsFbRegGetAccount(token) >= 0 && token[0] != '\0') {
		int value = 0;
		int ret = npSnsFbRegGetShareSettings(NULL, NULL, &value, NULL);
		if (ret < 0) {
			*outEnabled = 0;
			return ret;
		}
		*outEnabled = (value != 0) ? 1 : 0;
		return 0;
	}
	*outEnabled = 0;
	return 0;
}

/* Sync IPC handlers (0x8133FB50, 0x8133FBAE, 0x813408E6..0x81340BE0) */
int npSnsFbServerCheckClient(IPMI::Session *session)
{
	if (s_clientList == NULL) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (s_clientList->HasClient(reinterpret_cast<int>(session)) == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	return 0;
}

int npSnsFbServerEnqueueJob(IPMI::Session *session, SceUInt32 ctxId,
			    sce::Np::SnsFb::SnsFbJobBase *job)
{
	if (s_clientList == NULL) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	int ret = s_jobQueue->Enqueue(static_cast<int>(ctxId), job);
	if (ret < 0) {
		return NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	}
	s_clientList->AddContext(reinterpret_cast<int>(session), session->getProcessId());
	s_clientList->CancelOtherApps(session->getProcessId());
	return ret;
}

int npSnsFbSyncStartSession(IPMI::Session *session, const SceUInt32 *mode)
{
	if (s_clientList == NULL) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (s_clientList->HasClient(reinterpret_cast<int>(session)) == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	if (mode == NULL || *mode == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	s_clientList->SetClientParam(reinterpret_cast<int>(session), static_cast<int>(*mode));
	return 0;
}

int npSnsFbSyncStopSession(IPMI::Session *session, const SceUInt32 *mode)
{
	(void)mode;
	if (s_clientList == NULL) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (s_clientList->HasClient(reinterpret_cast<int>(session)) == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	return 0;
}

int npSnsFbSyncGetAccessToken(IPMI::Session *session, void *outBuf)
{
	if (s_clientList == NULL) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (s_clientList->HasClient(reinterpret_cast<int>(session)) == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	return npSnsFbGetAccessToken(static_cast<char *>(outBuf), 320);
}

int npSnsFbSyncGetSessionInfo(IPMI::Session *session, void *outBuf)
{
	if (s_clientList == NULL) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (s_clientList->HasClient(reinterpret_cast<int>(session)) == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	return npSnsFbGetSessionInfo(static_cast<char *>(outBuf));
}

int npSnsFbSyncGetShareSettings(IPMI::Session *session,
				SceUInt32 hasTrophy, void *outTrophy,
				SceUInt32 hasPurchase, void *outPurchase,
				SceUInt32 hasRating, void *outRating,
				SceUInt32 hasGameInt, void *outGameInt)
{
	if (s_clientList == NULL) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (s_clientList->HasClient(reinterpret_cast<int>(session)) == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	int *pTrophy = (hasTrophy == 1) ? static_cast<int *>(outTrophy) : NULL;
	int *pPurchase = (hasPurchase == 1) ? static_cast<int *>(outPurchase) : NULL;
	int *pRating = (hasRating == 1) ? static_cast<int *>(outRating) : NULL;
	int *pGameInt = (hasGameInt == 1) ? static_cast<int *>(outGameInt) : NULL;
	return npSnsFbGetShareSettings(pTrophy, pPurchase, pRating, pGameInt);
}

int npSnsFbSyncSetShareSettings(IPMI::Session *session,
				SceUInt32 hasTrophy, SceUInt32 shareTrophy,
				SceUInt32 hasPurchase, SceUInt32 sharePurchase,
				SceUInt32 hasRating, SceUInt32 shareRating,
				SceUInt32 hasGameInt, SceUInt32 gameInt)
{
	if (s_clientList == NULL) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (s_clientList->HasClient(reinterpret_cast<int>(session)) == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	int trophy = static_cast<int>(shareTrophy);
	int purchase = static_cast<int>(sharePurchase);
	int rating = static_cast<int>(shareRating);
	int game = static_cast<int>(gameInt);
	return npSnsFbSetShareSettings((hasTrophy == 1) ? &trophy : NULL,
				       (hasPurchase == 1) ? &purchase : NULL,
				       (hasRating == 1) ? &rating : NULL,
				       (hasGameInt == 1) ? &game : NULL);
}

int npSnsFbSyncResetAll(IPMI::Session *session)
{
	if (s_clientList == NULL) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (s_clientList->HasClient(reinterpret_cast<int>(session)) == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	return npSnsFbResetAll();
}

int npSnsFbSyncResetSession(IPMI::Session *session)
{
	if (s_clientList == NULL) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (s_clientList->HasClient(reinterpret_cast<int>(session)) == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	return npSnsFbResetSession();
}

int npSnsFbSyncResetShareSettings(IPMI::Session *session)
{
	if (s_clientList == NULL) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (s_clientList->HasClient(reinterpret_cast<int>(session)) == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	return npSnsFbResetShareSettings();
}

int npSnsFbSyncIsShareTrophyEnabled(IPMI::Session *session, void *outEnabled)
{
	if (s_clientList == NULL) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (s_clientList->HasClient(reinterpret_cast<int>(session)) == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	return npSnsFbIsShareTrophyEnabled(static_cast<int *>(outEnabled));
}

int npSnsFbSyncIsSharePurchaseEnabled(IPMI::Session *session, void *outEnabled)
{
	if (s_clientList == NULL) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (s_clientList->HasClient(reinterpret_cast<int>(session)) == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	return npSnsFbIsSharePurchaseEnabled(static_cast<int *>(outEnabled));
}

int npSnsFbSyncIsShareRatingEnabled(IPMI::Session *session, void *outEnabled)
{
	if (s_clientList == NULL) {
		return NP_SNS_FB_ERROR_NOT_INITIALIZED;
	}
	if (s_clientList->HasClient(reinterpret_cast<int>(session)) == 0) {
		return NP_SNS_FB_ERROR_INVALID_ARGUMENT;
	}
	return npSnsFbIsShareRatingEnabled(static_cast<int *>(outEnabled));
}

void npSnsFbOnSessionKilled(IPMI::Session *session)
{
	if (s_clientList != NULL) {
		s_clientList->RemoveClient(reinterpret_cast<int>(session));
	}
}
