/*
 * SceNpTrophy runtime: heap allocator, LwMutex, Mspace, BlockingIpc client
 * lifecycle, sync IPC helpers, and AsyncOp wait guard.
 */
#include "np_trophy_internal.h"

static int s_runtimeRefCount = 0;
static int s_debugMode = 0;
static int s_heapRefCount = 0;
static TrophyMspace s_heapMspace;

BlockingIpc::Client *g_trophyIpcClient = NULL;

static void *heapAllocCb(SceSize size, void *userdata)
{
	(void)userdata;
	return s_heapMspace.alloc(size);
}

static void *heapReallocCb(void *ptr, SceSize size, void *userdata)
{
	(void)userdata;
	return s_heapMspace.realloc(ptr, size);
}

static void heapFreeCb(void *ptr, void *userdata)
{
	(void)userdata;
	s_heapMspace.free(ptr);
}

static TrophyAllocator s_trophyAllocator = {
	heapAllocCb,
	heapReallocCb,
	heapFreeCb,
	NULL
};

/* 0x8100C7C4 */
int npTrophyRuntimeInit(void *base, SceSize size)
{
	if (s_runtimeRefCount != 0)
		return NP_TROPHY_ERR_ALREADY_INIT;

	int ret = npTrophyHeapInit(base, size);
	if (ret < 0)
		return ret;

#if FW_TYPE_TOOL
	s_debugMode = 1;
#else
	if (sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "debug_mode", &s_debugMode) != 0)
		s_debugMode = 0;
#endif

	++s_runtimeRefCount;
	return 0;
}

/* 0x8100C82A */
int npTrophyRuntimeTerm(void)
{
	if (s_runtimeRefCount == 0)
		return NP_TROPHY_ERR_NOT_INIT;

	--s_runtimeRefCount;
	npTrophyHeapTerm();
	return 0;
}

/* 0x8100C858 */
int npTrophyHeapInit(void *base, SceSize size)
{
	if (s_heapRefCount == 0) {
#if defined(NP_TROPHY_NAMED_HEAP)
		int ret = s_heapMspace.create(base, size, "SceNpTrophyHeap");
#else
		int ret = s_heapMspace.create(base, size);
#endif
		if (ret < 0)
			return ret;
	}
	++s_heapRefCount;
	return 0;
}

/* 0x8100C89E */
int npTrophyHeapTerm(void)
{
	if (s_heapRefCount != 0) {
		--s_heapRefCount;
		if (s_heapRefCount == 0)
			s_heapMspace.destroy();
	}
	return 0;
}

/* 0x8100C8C0 */
void *npTrophyHeapAlloc(SceSize size)
{
	return s_heapMspace.alloc(size);
}

/* 0x8100C8D6 */
void npTrophyHeapFree(void *ptr)
{
	s_heapMspace.free(ptr);
}

/* 0x8100C8EA */
const TrophyAllocator *npTrophyGetAllocator(void)
{
	return &s_trophyAllocator;
}

/* 0x8100C934 */
void *TrophyHeapObject::operator new(size_t size, const TrophyAllocator *alloc)
{
	void **raw = static_cast<void **>(alloc->mallocFn(size + 16, alloc->userdata));
	if (raw == NULL)
		return NULL;
	raw[0] = const_cast<TrophyAllocator *>(alloc);
	return raw + 4;
}

/* 0x8100C950 */
void TrophyHeapObject::operator delete(void *ptr)
{
	void **raw = static_cast<void **>(ptr) - 4;
	const TrophyAllocator *alloc = static_cast<const TrophyAllocator *>(raw[0]);
	alloc->freeFn(raw, alloc->userdata);
}

/* 0x8100C960 */
TrophyCommId::~TrophyCommId()
{
}

/* 0x8100C964 */
TrophyCommId::TrophyCommId(const TrophyCommId &other)
{
	data[0] = other.data[0];
	data[1] = other.data[1];
	data[2] = other.data[2];
	data[3] = other.data[3];
	data[4] = other.data[4];
	data[5] = other.data[5];
	data[6] = other.data[6];
	data[7] = other.data[7];
	data[8] = other.data[8];
	data[9] = other.data[9];
	data[10] = other.data[10];
	data[11] = other.data[11];
}

/* 0x8100C9AC */
bool TrophyCommId::equals(const TrophyCommId &other) const
{
	if (sceClibMemcmp(data, other.data, 9) == 0)
		return data[10] == other.data[10];
	return false;
}

/* 0x8100C9CC */
TrophyLwMutex::TrophyLwMutex()
{
	sceClibMemset(&m_work, 0, sizeof(m_work));
}

/* 0x8100C9DC */
void TrophyLwMutex::term()
{
	SceKernelLwMutexWork zero;
	sceClibMemset(&zero, 0, sizeof(zero));
	if (sceClibMemcmp(&m_work, &zero, sizeof(m_work)) != 0) {
		sceKernelDeleteLwMutex(&m_work);
		sceClibMemset(&m_work, 0, sizeof(m_work));
	}
}

/* 0x8100CA2A */
TrophyLwMutex::~TrophyLwMutex()
{
	SceKernelLwMutexWork zero;
	sceClibMemset(&zero, 0, sizeof(zero));
	if (sceClibMemcmp(&m_work, &zero, sizeof(m_work)) != 0) {
		sceKernelDeleteLwMutex(&m_work);
		sceClibMemset(&m_work, 0, sizeof(m_work));
	}
}

/* 0x8100CA7A */
int TrophyLwMutex::init(const char *name, int flags)
{
	SceKernelLwMutexWork zero;
	sceClibMemset(&zero, 0, sizeof(zero));
	if (sceClibMemcmp(&m_work, &zero, sizeof(m_work)) != 0)
		return NP_TROPHY_ERR_ALREADY_INIT;

	SceUInt32 attr = 0x2000U;
	if ((flags & 1) != 0)
		attr = 0x2002U;

	int ret = sceKernelCreateLwMutex(&m_work, name, attr, 0, NULL);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100CAF0 */
void TrophyLwMutex::lock()
{
	if (sceKernelLockLwMutex(&m_work, 1, NULL) < 0) {
		SceKernelLwMutexInfo info;
		info.size = sizeof(info);
		sceKernelGetLwMutexInfo(&m_work, &info);
	}
}

/* 0x8100CB2C */
void TrophyLwMutex::unlock()
{
	if (sceKernelUnlockLwMutex(&m_work, 1) < 0) {
		SceKernelLwMutexInfo info;
		info.size = sizeof(info);
		sceKernelGetLwMutexInfo(&m_work, &info);
	}
}

/* 0x8100CB68 */
int npTrophyCountBits(const void *flagBits)
{
	const SceUInt32 *words = static_cast<const SceUInt32 *>(flagBits);
	int count = 0;
	for (int i = 0; i < 128; ++i) {
		if ((words[i >> 5] & (1U << (i & 31))) != 0)
			++count;
	}
	return count;
}

/* 0x8100CB94 */
#if defined(NP_TROPHY_NAMED_HEAP)
int TrophyMspace::create(void *memblock, SceSize size, const char *)
#else
int TrophyMspace::create(void *memblock, SceSize size)
#endif
{
	void *ms = sceClibMspaceCreate(memblock, size);
	if (ms == NULL)
		return NP_TROPHY_ERR_UNKNOWN;
	m_mspace = ms;
	return 0;
}

/* 0x8100CBB6 */
void TrophyMspace::destroy()
{
	if (m_mspace != NULL) {
		sceClibMspaceDestroy(m_mspace);
		m_mspace = NULL;
	}
}

/* 0x8100CBC8 */
void *TrophyMspace::alloc(SceSize size)
{
	return sceClibMspaceMalloc(m_mspace, size);
}

/* 0x8100CBD2 */
void *TrophyMspace::realloc(void *ptr, SceSize size)
{
	return sceClibMspaceRealloc(m_mspace, ptr, size);
}

/* 0x8100CBDC */
void TrophyMspace::free(void *ptr)
{
	sceClibMspaceFree(m_mspace, ptr);
}

/* 0x8100CBE8 */
int npTrophyIpcCreateContext(int *outCtxId, int mode, const void *commId,
			     const void *commSign, SceUInt64 options)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	if (commSign != NULL) {
		ret = npTrophyRpcCreateContext(npTrophyIpcGetClient(), outCtxId, mode,
					       commId, 160, commSign, options);
	} else {
		ret = npTrophyRpcCreateContext(npTrophyIpcGetClient(), outCtxId, mode,
					       commId, 0, NULL, options);
	}
	if (ret >= 0)
		return 0;
	*outCtxId = -1;
	return ret;
}

/* 0x8100CC56 */
int npTrophyIpcDestroyContext(int ctxId)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;
	return npTrophyRpcDestroyContext(npTrophyIpcGetClient(), ctxId);
}

/* 0x8100CC70 */
int npTrophyIpcRegisterContextData(const char *key, const void *buf, SceSize size)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;
	ret = npTrophyRpcRegisterContextData(npTrophyIpcGetClient(), key, buf, size);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100CC98 */
int npTrophyIpcReadContextData(const char *key, void *outBuf, SceSize size)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;
	ret = npTrophyRpcReadContextData(npTrophyIpcGetClient(), key, outBuf, size);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100CCC0 */
int npTrophyIpcUpdateContextData(int ctxId, const void *buf, SceSize size)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;
	ret = npTrophyRpcUpdateContextData(npTrophyIpcGetClient(), ctxId, buf, size);
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100CCE8 */
int npTrophyIpcCreateHandle(int kind, int *outHandleId)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	int reqParam;
	int reqId;
	sceClibMemset(&reqParam, 0, sizeof(reqParam));
	reqParam = kind;

	ret = _ZN11BlockingIpc6Client13createRequestEPiPKvj(g_trophyIpcClient, &reqId, &reqParam, sizeof(reqParam));
	if (ret < 0) {
		*outHandleId = -1;
		return ret;
	}
	*outHandleId = reqId;
	return 0;
}

/* 0x8100CD4C */
int npTrophyIpcDestroyHandle(int handleId)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	ret = _ZN11BlockingIpc6Client14destroyRequestEi(g_trophyIpcClient, handleId);
	if (ret < 0) {
		switch (ret) {
		case BLOCKING_IPC_ERROR_REQUEST_NOT_FOUND:
			return NP_TROPHY_ERR_INVALID_HANDLE;
		case BLOCKING_IPC_ERROR_REQUEST_BUSY:
			return NP_TROPHY_ERR_BUSY;
		default:
			return ret;
		}
	}
	return ret;
}

/* 0x8100CDA8 */
int npTrophyIpcAbortHandle(int handleId)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;

	ret = _ZN11BlockingIpc6Client12abortRequestEi(g_trophyIpcClient, handleId);
	if (ret == BLOCKING_IPC_ERROR_REQUEST_NOT_FOUND)
		return NP_TROPHY_ERR_INVALID_HANDLE;
	return ret;
}

/* 0x8100CDDA */
int npTrophyIpcGetHandleProgress(int handleId, int *outProgress)
{
	int ret = npTrophyIpcCheckInit();
	if (ret < 0)
		return ret;
	return npTrophyRpcGetHandleProgress(npTrophyIpcGetClient(), handleId, outProgress);
}

/* 0x8100CDF8 */
static int npTrophyIpcConnect(void)
{
	if (g_trophyIpcClient != NULL)
		return NP_TROPHY_ERR_ALREADY_INIT;

	BlockingIpc::Client *client = NULL;
	BlockingIpc::Client::Config cfg;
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

	SceSize bufSize = SceIpmi_296D44D4(&cfg);
	void *mem = npTrophyHeapAlloc(bufSize);
	int ret;
	if (mem == NULL) {
		ret = NP_TROPHY_ERR_OUT_OF_MEMORY;
	} else {
		ret = _ZN11BlockingIpc6Client6createEPPS0_PKNS0_6ConfigEPv(&client, &cfg, mem);
		if (ret < 0) {
			npTrophyHeapFree(mem);
			return ret;
		}
		int connRet = _ZN11BlockingIpc6Client7connectEv(client);
		if (connRet >= 0) {
			g_trophyIpcClient = client;
			return connRet;
		}
		ret = NP_TROPHY_ERR_UNKNOWN;
	}

	if (client != NULL) {
		_ZN11BlockingIpc6Client7destroyEv(client);
		npTrophyHeapFree(mem);
	}
	return ret;
}

/* 0x8100CF44 */
int npTrophyIpcInit(void)
{
	int ret = npTrophyIpcConnect();
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100CF56 */
int npTrophyIpcTerm(void)
{
	if (g_trophyIpcClient == NULL)
		return NP_TROPHY_ERR_NOT_INIT;

	int ret = _ZN11BlockingIpc6Client10disconnectEv(g_trophyIpcClient);
	if (ret == IPMI_ERR_SESSION_BUSY)
		return NP_TROPHY_ERR_BUSY;
	if (ret < 0)
		return ret;

	_ZN11BlockingIpc6Client7destroyEv(g_trophyIpcClient);
	npTrophyHeapFree(g_trophyIpcClient);
	g_trophyIpcClient = NULL;
	return 0;
}

/* 0x8100CFB2 */
AsyncOp::AsyncOp()
	: requestId(-1)
{
}

/* 0x8100CFBC */
int AsyncOp::end(int handleId, int *progressOut)
{
	(void)handleId;
	if (requestId != -1) {
		int ret = _ZN11BlockingIpc6Client14endBlockingIpcEi(g_trophyIpcClient, requestId);
		if (ret < 0)
			return ret;
		if (progressOut != NULL)
			*progressOut = 100;
		requestId = -1;
	}
	return 0;
}

/* 0x8100CFF2 */
AsyncOp::~AsyncOp()
{
	if (requestId != -1) {
		if (_ZN11BlockingIpc6Client14endBlockingIpcEi(g_trophyIpcClient, requestId) >= 0)
			requestId = -1;
	}
}

/* 0x8100D024 */
int AsyncOp::begin(int handleId)
{
	int ret = SceIpmi_7C002FEC(g_trophyIpcClient, handleId, &ipcHandle);
	if (ret != 0) {
		switch (ret) {
		case BLOCKING_IPC_ERROR_REQUEST_NOT_FOUND:
			return NP_TROPHY_ERR_INVALID_HANDLE;
		case BLOCKING_IPC_ERROR_REQUEST_BUSY:
			return NP_TROPHY_ERR_BUSY;
		case BLOCKING_IPC_ERROR_REQUEST_ABORTED:
			return NP_TROPHY_ERR_ABORT;
		default:
			return NP_TROPHY_ERR_UNKNOWN;
		}
	}
	requestId = handleId;
	return 0;
}

/* 0x8100D0A2 */
int AsyncOp::wait(int handleId, int *progressOut)
{
	int ret;
	if (progressOut != NULL) {
		while (true) {
			SceUInt32 timeout = 100000;
			ret = SceIpmi_7E079E19(g_trophyIpcClient, &ipcHandle, &timeout);
			if (ret != BLOCKING_IPC_ERROR_TIMEOUT)
				break;
			ret = npTrophyIpcGetHandleProgress(handleId, progressOut);
			if (ret < 0)
				return ret;
		}
		return (ret >= 0) ? 0 : ret;
	}

	ret = SceIpmi_7E079E19(g_trophyIpcClient, &ipcHandle, NULL);
	if (ret == BLOCKING_IPC_ERROR_TIMEOUT) {
		_ZN11BlockingIpc6Client12abortRequestEi(g_trophyIpcClient, handleId);
		return NP_TROPHY_ERR_UNKNOWN;
	}
	return (ret >= 0) ? 0 : ret;
}

/* 0x8100D14C */
int npTrophyIpcCheckInit(void)
{
	return (g_trophyIpcClient != NULL) ? 0 : NP_TROPHY_ERR_NOT_INIT;
}

/* 0x8100D166 */
IPMI::Client *npTrophyIpcGetClient(void)
{
	return SceIpmi_1372C7B7(g_trophyIpcClient);
}
