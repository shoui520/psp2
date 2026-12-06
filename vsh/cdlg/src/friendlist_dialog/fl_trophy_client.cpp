/*
 * SceFriendListDialogPlugin (vs0:sys/external/libcdlg_friendlist.suprx):
 * Embedded SceNpTrophy client IPC + SceNpTrophyNet handle/context pool layer
 * (0x810363c8..0x81037fe0 & 0x81043b2c..0x81043d64).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/sysmem.h>
#include <libkernel/libkernel.h>
#include <np/np_common.h>
#include <blocking_ipc/blocking_ipc_client.h>
#include <nptrophy_runtime.h>
#include <nptrophy_io.h>
#include <nptrophy_net.h>
#include "fl_common.h"

namespace fl_dlg {

namespace {

static const SceInt32 kTrophyErrUnknown       = static_cast<SceInt32>(0x80551600u);
static const SceInt32 kTrophyErrNotInit       = static_cast<SceInt32>(0x80551601u);
static const SceInt32 kTrophyErrAlreadyInit   = static_cast<SceInt32>(0x80551602u);
static const SceInt32 kTrophyErrOutOfMemory   = static_cast<SceInt32>(0x80551603u);
static const SceInt32 kTrophyErrInvalidArg    = static_cast<SceInt32>(0x80551604u);
static const SceInt32 kTrophyErrExceedsMax    = static_cast<SceInt32>(0x80551606u);
static const SceInt32 kTrophyErrAborted       = static_cast<SceInt32>(0x80551607u);
static const SceInt32 kTrophyErrNotStarted    = static_cast<SceInt32>(0x8055169Cu);
static const SceInt32 kTrophyErrBusy          = static_cast<SceInt32>(0x8055169Fu);
static const SceInt32 kTrophyNetErrNotInit    = static_cast<SceInt32>(0x80551701u);
static const SceInt32 kTrophyNetErrAlready    = static_cast<SceInt32>(0x80551702u);
static const SceInt32 kTrophyNetErrBadHandle  = static_cast<SceInt32>(0x80551710u);
static const SceInt32 kTrophyNetErrBadCtx     = static_cast<SceInt32>(0x80551711u);
static const SceInt32 kTrophyNetErrMaxReached = static_cast<SceInt32>(0x80551712u);
static const SceInt32 kIpmiErrSessionBusy     = static_cast<SceInt32>(0x8002050Au);

/* --- TrophyNetClientSession (0x81043b2c..0x81043d64) --- */

class MultiUserTrophyRpcParser : public TrophyXmlResponseParserBase {
public:
	MultiUserTrophyRpcParser()
		: m_level(0), m_progress(0), m_bronze(0), m_silver(0), m_gold(0), m_platinum(0),
		  m_curField(0), m_userCount(0), m_inInfo(false) {}
	virtual ~MultiUserTrophyRpcParser() {}

	virtual int OnStartElement(const char *name, int length, const BxceAttributeList *attrs)
	{
		if (name != NULL && length > 0) {
			if (sceClibStrncmp(name, "info", length) == 0)
				m_inInfo = true;
			else if (sceClibStrncmp(name, "point", length) == 0)
				m_curField = 1;
			else if (sceClibStrncmp(name, "types", length) == 0)
				m_curField = 2;
			else if (sceClibStrncmp(name, "base", length) == 0)
				m_curField = 3;
			else if (sceClibStrncmp(name, "next", length) == 0)
				m_curField = 4;
			else if (sceClibStrncmp(name, "progress", length) == 0)
				m_curField = 5;
			if (m_userCount > 100)
				return kTrophyErrExceedsMax;
		}
		return CheckResultAttribute(attrs);
	}
	virtual int OnEndElement(const char *name, int length)
	{
		if (name != NULL && length > 0 && sceClibStrncmp(name, "info", length) == 0) {
			m_inInfo = false;
			++m_userCount;
		}
		m_curField = 0;
		return 0;
	}
	virtual int OnCharacters(const char *chars, int length)
	{
		if (chars != NULL && length > 0 && m_curField == 5) {
			unsigned int val = 0;
			if (npTrophyParseUint(chars, &val) == SCE_OK)
				m_progress = static_cast<SceInt32>(val);
		}
		return 0;
	}

	SceInt32 m_level;
	SceInt32 m_progress;
	SceInt32 m_bronze;
	SceInt32 m_silver;
	SceInt32 m_gold;
	SceInt32 m_platinum;
	SceInt32 m_curField;
	SceInt32 m_userCount;
	bool m_inInfo;
};

class MultiUserTrophyRpc : public TrophyXmlRpcBase {
public:
	int Run(TrophyHandle *handle, TrophyNetClient *client, const SceNpId *npId,
		MultiUserTrophyRpcParser *parser)
	{
		int ret = BeginRequestDoc(handle, npId);
		if (ret < 0)
			return ret;
		ret = SendRequestDoc(handle, client, "/trophy/sec/get_multi_user_info_privacy",
				     true);
		if (ret < 0)
			return ret;
		return ReceiveAndParseResponse(handle, parser);
	}
};

class TrophyNetSession : public TrophyHeapObject {
public:
	TrophyNetSession() : m_netClient(NULL), m_connPool(NULL) {}

	virtual ~TrophyNetSession()
	{
		Stop();
	}

	int Start()
	{
		m_netClient = new TrophyNetClient();
		if (m_netClient == NULL)
			return kTrophyErrOutOfMemory;

		int ret = m_netClient->Init();
		if (ret < 0) {
			Stop();
			return ret;
		}

		m_connPool = new TrophyHttpConnPool();
		if (m_connPool == NULL) {
			Stop();
			return kTrophyErrOutOfMemory;
		}

		ret = m_connPool->Init(10);
		if (ret < 0) {
			Stop();
			return ret;
		}
		return SCE_OK;
	}

	bool IsStarted() const { return m_netClient != NULL; }

	void Stop()
	{
		if (m_connPool != NULL) {
			delete m_connPool;
			m_connPool = NULL;
		}
		if (m_netClient != NULL) {
			delete m_netClient;
			m_netClient = NULL;
		}
	}

	int GetMultiUserInfo(TrophyHandle *handle, const SceNpId *npId,
			     SceInt32 *outLevel, SceInt32 *outProgress)
	{
		if (m_netClient == NULL || handle == NULL || npId == NULL)
			return kTrophyErrInvalidArg;

		MultiUserTrophyRpcParser parser;
		int ret = parser.InitParser();
		if (ret < 0)
			return ret;

		MultiUserTrophyRpc rpc;
		ret = rpc.Run(handle, m_netClient, npId, &parser);
		if (ret >= 0) {
			if (outLevel != NULL)
				*outLevel = parser.m_level;
			if (outProgress != NULL)
				*outProgress = parser.m_progress;
		}
		return ret;
	}

private:
	TrophyNetClient *m_netClient;
	TrophyHttpConnPool *m_connPool;
};

/* --- Pooled Handle & Context objects (0x810377d8..0x810379e0) --- */

class TrophyPooledItem : public TrophyHeapObject {
public:
	TrophyPooledItem()
		: m_id(0), m_inPool(false), m_refCount(0), m_lock(NULL), m_slot(NULL) {}
	virtual ~TrophyPooledItem()
	{
		if (m_slot != NULL) {
			*m_slot = NULL;
			m_slot = NULL;
		}
	}

	virtual void OnAdded() {}
	virtual void OnRemoved() {}

	SceInt32 m_id;
	bool m_inPool;
	SceInt32 m_refCount;
	TrophyLwMutex *m_lock;
	TrophyPooledItem **m_slot;
};

class TrophyNetHandleObj : public TrophyPooledItem {
public:
	TrophyNetHandleObj() : m_handle(NULL) {}
	virtual ~TrophyNetHandleObj()
	{
		if (m_handle != NULL) {
			m_handle->Term();
			delete m_handle;
			m_handle = NULL;
		}
	}

	int Init()
	{
		m_handle = new TrophyHandle();
		if (m_handle == NULL)
			return kTrophyErrOutOfMemory;
		int ret = m_handle->Init();
		if (ret < 0) {
			delete m_handle;
			m_handle = NULL;
		}
		return ret;
	}

	TrophyHandle *GetHandle() const { return m_handle; }

private:
	TrophyHandle *m_handle;
};

class TrophyNetContextObj : public TrophyPooledItem {
public:
	TrophyNetContextObj() : m_session(NULL) {}
	virtual ~TrophyNetContextObj()
	{
		if (m_session != NULL) {
			m_session->Stop();
			delete m_session;
			m_session = NULL;
		}
	}

	int Init()
	{
		m_session = new TrophyNetSession();
		if (m_session == NULL)
			return kTrophyErrOutOfMemory;
		return SCE_OK;
	}

	int Start()
	{
		if (m_session == NULL)
			return kTrophyErrNotInit;
		return m_session->Start();
	}

	int Stop()
	{
		if (m_session == NULL || !m_session->IsStarted())
			return kTrophyErrNotStarted;
		m_session->Stop();
		return SCE_OK;
	}

	TrophyNetSession *GetSession() const { return m_session; }

private:
	TrophyNetSession *m_session;
};

/* --- NpTrophyNetManager (0x81037068..0x8103778a) --- */

class NpTrophyNetManager : public TrophyHeapObject {
public:
	static const SceUInt32 kMaxHandles  = 16u;
	static const SceUInt32 kMaxContexts = 4u;

	NpTrophyNetManager()
		: m_inited(0), m_handleCount(0), m_ctxCount(0), m_nextHandleId(1), m_nextCtxId(1)
	{
		sceClibMemset(m_handles, 0, sizeof(m_handles));
		sceClibMemset(m_contexts, 0, sizeof(m_contexts));
	}

	virtual ~NpTrophyNetManager()
	{
		for (SceUInt32 i = 0; i < kMaxContexts; ++i) {
			if (m_contexts[i] != NULL) {
				delete m_contexts[i];
				m_contexts[i] = NULL;
			}
		}
		for (SceUInt32 i = 0; i < kMaxHandles; ++i) {
			if (m_handles[i] != NULL) {
				delete m_handles[i];
				m_handles[i] = NULL;
			}
		}
	}

	int Init()
	{
		if (m_inited != 0)
			return kTrophyErrAlreadyInit;
		int ret = m_mutex.Init("SceNpTrophyNet", true);
		if (ret < 0)
			return ret;
		m_inited = 1;
		return SCE_OK;
	}

	int Term()
	{
		if (m_inited == 0)
			return kTrophyErrNotInit;
		m_mutex.Term();
		m_inited = 0;
		return SCE_OK;
	}

	int CreateHandle(SceInt32 *outId)
	{
		if (outId == NULL)
			return kTrophyErrInvalidArg;
		TrophyNetHandleObj *obj = new TrophyNetHandleObj();
		if (obj == NULL)
			return kTrophyErrOutOfMemory;
		int ret = obj->Init();
		if (ret < 0) {
			delete obj;
			return ret;
		}
		m_mutex.Lock();
		SceUInt32 slot = kMaxHandles;
		for (SceUInt32 i = 0; i < kMaxHandles; ++i) {
			if (m_handles[i] == NULL) {
				slot = i;
				break;
			}
		}
		if (slot >= kMaxHandles) {
			m_mutex.Unlock();
			delete obj;
			return kTrophyNetErrMaxReached;
		}
		SceInt32 id = (m_nextHandleId++ & 0x0013FFFF) | 1;
		obj->m_id = id;
		obj->m_inPool = true;
		obj->m_lock = &m_mutex;
		obj->m_slot = reinterpret_cast<TrophyPooledItem **>(&m_handles[slot]);
		m_handles[slot] = obj;
		++m_handleCount;
		*outId = id;
		m_mutex.Unlock();
		return SCE_OK;
	}

	TrophyNetHandleObj *FindHandleLocked(SceInt32 handleId)
	{
		for (SceUInt32 i = 0; i < kMaxHandles; ++i) {
			if (m_handles[i] != NULL && m_handles[i]->m_id == handleId &&
			    m_handles[i]->m_inPool) {
				return m_handles[i];
			}
		}
		return NULL;
	}

	int DestroyHandle(SceInt32 handleId)
	{
		m_mutex.Lock();
		TrophyNetHandleObj *obj = FindHandleLocked(handleId);
		if (obj == NULL) {
			m_mutex.Unlock();
			return kTrophyNetErrBadHandle;
		}
		obj->m_inPool = false;
		if (m_handleCount > 0)
			--m_handleCount;
		delete obj;
		m_mutex.Unlock();
		return SCE_OK;
	}

	int AbortHandle(SceInt32 handleId)
	{
		m_mutex.Lock();
		TrophyNetHandleObj *obj = FindHandleLocked(handleId);
		if (obj == NULL) {
			m_mutex.Unlock();
			return kTrophyNetErrBadHandle;
		}
		if (obj->GetHandle() != NULL)
			obj->GetHandle()->Cancel(kTrophyErrAborted);
		m_mutex.Unlock();
		return SCE_OK;
	}

	int CreateContext(SceInt32 *outCtxId)
	{
		if (outCtxId == NULL)
			return kTrophyErrInvalidArg;
		TrophyNetContextObj *obj = new TrophyNetContextObj();
		if (obj == NULL)
			return kTrophyErrOutOfMemory;
		int ret = obj->Init();
		if (ret < 0) {
			delete obj;
			return ret;
		}
		m_mutex.Lock();
		SceUInt32 slot = kMaxContexts;
		for (SceUInt32 i = 0; i < kMaxContexts; ++i) {
			if (m_contexts[i] == NULL) {
				slot = i;
				break;
			}
		}
		if (slot >= kMaxContexts) {
			m_mutex.Unlock();
			delete obj;
			return kTrophyNetErrMaxReached;
		}
		SceInt32 id = (m_nextCtxId++ & 0x0017FFFF) | 1;
		obj->m_id = id;
		obj->m_inPool = true;
		obj->m_lock = &m_mutex;
		obj->m_slot = reinterpret_cast<TrophyPooledItem **>(&m_contexts[slot]);
		m_contexts[slot] = obj;
		++m_ctxCount;
		m_mutex.Unlock();

		ret = obj->Start();
		if (ret < 0) {
			DestroyContext(id);
			return ret;
		}
		*outCtxId = id;
		return SCE_OK;
	}

	TrophyNetContextObj *FindContextLocked(SceInt32 ctxId)
	{
		for (SceUInt32 i = 0; i < kMaxContexts; ++i) {
			if (m_contexts[i] != NULL && m_contexts[i]->m_id == ctxId &&
			    m_contexts[i]->m_inPool) {
				return m_contexts[i];
			}
		}
		return NULL;
	}

	int DestroyContext(SceInt32 ctxId)
	{
		m_mutex.Lock();
		TrophyNetContextObj *obj = FindContextLocked(ctxId);
		if (obj == NULL) {
			m_mutex.Unlock();
			return kTrophyNetErrBadCtx;
		}
		obj->Stop();
		obj->m_inPool = false;
		if (m_ctxCount > 0)
			--m_ctxCount;
		delete obj;
		m_mutex.Unlock();
		return SCE_OK;
	}

	int GetMultiUserInfo(SceInt32 ctxId, SceInt32 handleId, const SceNpId *npId,
			     SceInt32 *outLevel, SceInt32 *outProgress)
	{
		m_mutex.Lock();
		TrophyNetHandleObj *hObj = FindHandleLocked(handleId);
		if (hObj == NULL) {
			m_mutex.Unlock();
			return kTrophyNetErrBadHandle;
		}
		TrophyNetContextObj *cObj = FindContextLocked(ctxId);
		if (cObj == NULL) {
			m_mutex.Unlock();
			return kTrophyNetErrBadCtx;
		}
		TrophyHandle *handle = hObj->GetHandle();
		TrophyNetSession *session = cObj->GetSession();
		m_mutex.Unlock();
		if (handle == NULL || session == NULL)
			return kTrophyErrNotInit;
		return session->GetMultiUserInfo(handle, npId, outLevel, outProgress);
	}

private:
	SceInt32 m_inited;
	TrophyLwMutex m_mutex;
	TrophyNetHandleObj *m_handles[kMaxHandles];
	SceUInt32 m_handleCount;
	TrophyNetContextObj *m_contexts[kMaxContexts];
	SceUInt32 m_ctxCount;
	SceInt32 m_nextHandleId;
	SceInt32 m_nextCtxId;
};

/* --- NpTrophyClientManager & IPC client (0x810379e2..0x81037fe0) --- */

class NpTrophyClientManager : public TrophyHeapObject {
public:
	static const SceUInt32 kMaxHandles  = 16u;
	static const SceUInt32 kMaxContexts = 4u;

	NpTrophyClientManager() : m_inited(0), m_handleCount(0), m_ctxCount(0)
	{
		sceClibMemset(m_handles, 0, sizeof(m_handles));
		sceClibMemset(m_contexts, 0, sizeof(m_contexts));
	}

	virtual ~NpTrophyClientManager()
	{
		for (SceUInt32 i = 0; i < kMaxContexts; ++i) {
			if (m_contexts[i] != NULL) {
				delete m_contexts[i];
				m_contexts[i] = NULL;
			}
		}
		for (SceUInt32 i = 0; i < kMaxHandles; ++i) {
			if (m_handles[i] != NULL) {
				delete m_handles[i];
				m_handles[i] = NULL;
			}
		}
	}

	int Init()
	{
		if (m_inited != 0)
			return kTrophyErrAlreadyInit;
		int ret = m_mutex.Init("SceNpTrophyClient", true);
		if (ret < 0)
			return ret;
		m_inited = 1;
		return SCE_OK;
	}

	int Term()
	{
		if (m_inited == 0)
			return kTrophyErrNotInit;
		m_mutex.Lock();
		for (SceUInt32 i = 0; i < kMaxHandles; ++i) {
			if (m_handles[i] != NULL && m_handles[i]->m_refCount > 0) {
				m_mutex.Unlock();
				return kTrophyErrBusy;
			}
		}
		for (SceUInt32 i = 0; i < kMaxContexts; ++i) {
			if (m_contexts[i] != NULL && m_contexts[i]->m_refCount > 0) {
				m_mutex.Unlock();
				return kTrophyErrBusy;
			}
		}
		for (SceUInt32 i = 0; i < kMaxContexts; ++i) {
			if (m_contexts[i] != NULL) {
				delete m_contexts[i];
				m_contexts[i] = NULL;
			}
		}
		for (SceUInt32 i = 0; i < kMaxHandles; ++i) {
			if (m_handles[i] != NULL) {
				delete m_handles[i];
				m_handles[i] = NULL;
			}
		}
		m_handleCount = 0;
		m_ctxCount = 0;
		m_mutex.Unlock();
		m_mutex.Term();
		m_inited = 0;
		return SCE_OK;
	}

private:
	SceInt32 m_inited;
	TrophyLwMutex m_mutex;
	TrophyPooledItem *m_handles[kMaxHandles];
	SceUInt32 m_handleCount;
	TrophyPooledItem *m_contexts[kMaxContexts];
	SceUInt32 m_ctxCount;
};

static SceUID s_trophyMemId = -1;
static SceUInt32 s_trophyInitState = 0;
static NpTrophyClientManager *s_trophyClientMgr = NULL;
static BlockingIpc::Client *s_trophyIpcClient = NULL;

static SceUID s_trophyNetMemId = -1;
static SceUInt32 s_trophyNetInitState = 0;
static NpTrophyNetManager *s_trophyNetMgr = NULL;

static int NpTrophyIpcConnect()
{
	if (s_trophyIpcClient != NULL)
		return kTrophyErrAlreadyInit;

	BlockingIpc::Client *client = NULL;
	BlockingIpc::Client::Config cfg;
	sceClibMemset(&cfg, 0, sizeof(cfg));
	cfg.budget = 2;
	sceClibStrncpy(cfg.name, "SceNpTrophy", 16);
	cfg.slotCount = 32;
	cfg.blockingIpcCount = 4;
	cfg.maxBlockingInSize = 4096;
	cfg.maxBlockingOutSize = 4096;
	cfg.asyncCallCount = 4;
	cfg.maxAsyncCallInSize = 4096;
	cfg.maxAsyncCallOutSize = 4096;
	cfg.syncCallCount = 4;
	cfg.maxSyncCallInSize = 4096;
	cfg.maxSyncCallOutSize = 4096;
	cfg.msgQueueCount = 1;
	cfg.msgQueue[0].msgSize = 256;
	cfg.msgQueue[0].msgCount = 32;

	SceSize bufSize = BlockingIpc::Client::getBufferSize(&cfg);
	void *mem = npTrophyHeapAlloc(bufSize);
	if (mem == NULL)
		return kTrophyErrOutOfMemory;

	int ret = BlockingIpc::Client::create(&client, &cfg, mem);
	if (ret < 0) {
		npTrophyHeapFree(mem);
		return ret;
	}

	int connRet = client->connect();
	if (connRet >= 0) {
		s_trophyIpcClient = client;
		return connRet;
	}

	if (client != NULL)
		client->destroy();
	npTrophyHeapFree(mem);
	return kTrophyErrUnknown;
}

static int NpTrophyIpcTerm()
{
	if (s_trophyIpcClient == NULL)
		return kTrophyErrNotInit;

	int ret = s_trophyIpcClient->disconnect();
	if (ret == kIpmiErrSessionBusy)
		return kTrophyErrBusy;
	if (ret < 0)
		return ret;

	s_trophyIpcClient->destroy();
	npTrophyHeapFree(s_trophyIpcClient);
	s_trophyIpcClient = NULL;
	return SCE_OK;
}

static int NpTrophyNetCheckInit()
{
	return (s_trophyNetInitState != 0) ? SCE_OK : kTrophyNetErrNotInit;
}

} /* namespace */

/* --- Public embedded Trophy / TrophyNet client entry points --- */

SceInt32 TrophyClientInit(const void *opt)
{
	if (s_trophyInitState != 0)
		return kTrophyErrAlreadyInit;
	if (opt != NULL)
		return kTrophyErrInvalidArg;

	SceUID memId = sceKernelAllocMemBlock(
		"SceNpTrophy", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, 0x80000u, NULL);
	if (memId < 0)
		return memId;

	void *base = NULL;
	int ret = sceKernelGetMemBlockBase(memId, &base);
	if (ret < 0) {
		sceKernelFreeMemBlock(memId);
		return ret;
	}

	ret = npTrophyMspaceInit(base, 0x80000u);
	if (ret < 0) {
		sceKernelFreeMemBlock(memId);
		return ret;
	}

	ret = NpTrophyIpcConnect();
	if (ret < 0) {
		npTrophyMspaceTerm();
		sceKernelFreeMemBlock(memId);
		return ret;
	}

	NpTrophyClientManager *mgr = new NpTrophyClientManager();
	if (mgr == NULL) {
		NpTrophyIpcTerm();
		npTrophyMspaceTerm();
		sceKernelFreeMemBlock(memId);
		return kTrophyErrOutOfMemory;
	}

	ret = mgr->Init();
	if (ret < 0) {
		delete mgr;
		NpTrophyIpcTerm();
		npTrophyMspaceTerm();
		sceKernelFreeMemBlock(memId);
		return ret;
	}

	s_trophyMemId = memId;
	s_trophyClientMgr = mgr;
	s_trophyInitState = 0x01000003u;
	return SCE_OK;
}

SceInt32 TrophyClientTerm()
{
	if (s_trophyInitState == 0)
		return kTrophyErrNotInit;

	int ret = s_trophyClientMgr->Term();
	if (ret < 0)
		return ret;

	ret = NpTrophyIpcTerm();
	if (ret < 0)
		return ret;

	delete s_trophyClientMgr;
	s_trophyClientMgr = NULL;

	npTrophyMspaceTerm();

	if (s_trophyMemId >= 0) {
		sceKernelFreeMemBlock(s_trophyMemId);
		s_trophyMemId = -1;
	}
	s_trophyInitState = 0;
	return SCE_OK;
}

SceInt32 TrophyNetInit(const void *opt)
{
	(void)opt;
	if (s_trophyNetInitState != 0)
		return kTrophyNetErrAlready;

	bool ownHeap = false;
	SceUID memId = -1;
	if (npTrophyHeapGetContext() == NULL) {
		memId = sceKernelAllocMemBlock(
			"SceNpTrophyNet", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, 0x40000u, NULL);
		if (memId < 0)
			return memId;
		void *base = NULL;
		int ret = sceKernelGetMemBlockBase(memId, &base);
		if (ret < 0 || npTrophyMspaceInit(base, 0x40000u) < 0) {
			sceKernelFreeMemBlock(memId);
			return (ret < 0) ? ret : kTrophyErrOutOfMemory;
		}
		ownHeap = true;
	}

	NpTrophyNetManager *mgr = new NpTrophyNetManager();
	if (mgr == NULL) {
		if (ownHeap) {
			npTrophyMspaceTerm();
			sceKernelFreeMemBlock(memId);
		}
		return kTrophyErrOutOfMemory;
	}

	int ret = mgr->Init();
	if (ret < 0) {
		delete mgr;
		if (ownHeap) {
			npTrophyMspaceTerm();
			sceKernelFreeMemBlock(memId);
		}
		return ret;
	}

	s_trophyNetMemId = memId;
	s_trophyNetMgr = mgr;
	s_trophyNetInitState = 0x01000000u | (ownHeap ? 1u : 0u);
	return SCE_OK;
}

SceInt32 TrophyNetTerm()
{
	int ret = NpTrophyNetCheckInit();
	if (ret < 0)
		return ret;

	ret = s_trophyNetMgr->Term();
	if (ret < 0)
		return ret;

	delete s_trophyNetMgr;
	s_trophyNetMgr = NULL;

	if ((s_trophyNetInitState & 1u) != 0)
		npTrophyMspaceTerm();

	if (s_trophyNetMemId >= 0) {
		sceKernelFreeMemBlock(s_trophyNetMemId);
		s_trophyNetMemId = -1;
	}
	s_trophyNetInitState = 0;
	return SCE_OK;
}

SceInt32 TrophyNetCreateContext(SceInt32 *outCtxId)
{
	int ret = NpTrophyNetCheckInit();
	if (ret < 0)
		return ret;
	return s_trophyNetMgr->CreateContext(outCtxId);
}

SceInt32 TrophyNetDestroyContext(SceInt32 ctxId)
{
	int ret = NpTrophyNetCheckInit();
	if (ret < 0)
		return ret;
	return s_trophyNetMgr->DestroyContext(ctxId);
}

SceInt32 TrophyNetCreateHandle(SceInt32 *outHandleId)
{
	int ret = NpTrophyNetCheckInit();
	if (ret < 0)
		return ret;
	return s_trophyNetMgr->CreateHandle(outHandleId);
}

SceInt32 TrophyNetDestroyHandle(SceInt32 handleId)
{
	int ret = NpTrophyNetCheckInit();
	if (ret < 0)
		return ret;
	return s_trophyNetMgr->DestroyHandle(handleId);
}

SceInt32 TrophyNetAbortHandle(SceInt32 handleId)
{
	int ret = NpTrophyNetCheckInit();
	if (ret < 0)
		return ret;
	return s_trophyNetMgr->AbortHandle(handleId);
}

SceInt32 TrophyNetGetMultiUserInfo(SceInt32 ctxId, SceInt32 handleId, const SceNpId *npId,
				   SceInt32 *outLevel, SceInt32 *outProgress)
{
	int ret = NpTrophyNetCheckInit();
	if (ret < 0)
		return ret;
	return s_trophyNetMgr->GetMultiUserInfo(ctxId, handleId, npId, outLevel, outProgress);
}

SceInt32 TrophyNetCheckNpEnv(bool *outValid)
{
	if (outValid == NULL)
		return kTrophyErrInvalidArg;
	*outValid = false;
	char envBuf[20];
	int ret = npTrophyGetNpEnvironment(envBuf);
	if (ret < 0)
		return ret;
	*outValid = npTrophyIsValidNpEnvironment(envBuf);
	return SCE_OK;
}

} /* namespace fl_dlg */
