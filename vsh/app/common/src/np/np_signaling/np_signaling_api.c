/*
 * np_signaling_api.c: public SceNpSignaling exports, memory pool, and global accessors.
 */
#include "np_signaling_internal.h"

static SceInt32 s_sigInitialized;
static SceUID s_sigMemBlock = -1;
static SceClibMspace s_sigMspace;
static SceUInt8 s_sigMemInit;
SceUInt16 g_sigDefaultPort = NP_SIG_DEFAULT_PORT;

NpSigGlobal g_sigGlobal;

int sceNpSignalingInit(SceSize poolSize, SceInt32 threadPriority, SceInt32 cpuAffinityMask,
		       SceSize threadStackSize)
{
	int ret;

	if (s_sigInitialized > 0)
		return SCE_NP_SIGNALING_ERROR_ALREADY_INITIALIZED;

	if (poolSize == 0)
		poolSize = SCE_NP_SIGNALING_POOLSIZE_DEFAULT;

	ret = sigMemInit(poolSize);
	if (ret >= 0) {
		ret = sigImpsInit(sigOnImpsEvent);
		if (ret >= 0) {
			SceInt32 prio = threadPriority;
			if (prio == 0)
				prio = SCE_NP_SIGNALING_THREAD_PRIORITY_DEFAULT;
			SceSize stack = threadStackSize;
			if (stack == 0)
				stack = SCE_NP_SIGNALING_THREAD_STACK_SIZE_DEFAULT;
			ret = _sce_net_i5_signaling_init(prio, cpuAffinityMask, stack);
			if (ret >= 0) {
				ret = sigCoreStartEchoThread();
				if (ret >= 0) {
					s_sigInitialized = 1;
					return 0;
				}
				_sce_net_i5_signaling_term();
			}
			sigImpsTerm();
		}
		sigMemTerm();
	}
	return ret;
}

int sceNpSignalingTerm(void)
{
	if (s_sigInitialized == 0)
		return SCE_NP_SIGNALING_ERROR_NOT_INITIALIZED;

	_sce_net_i5_signaling_term();
	sigImpsTerm();
	sigMemTerm();
	s_sigInitialized = 0;
	return 0;
}

int sceNpSignalingCreateCtx(const SceNpId *npId, SceNpSignalingHandler handler, void *arg,
			    SceUInt32 *ctxId)
{
	SceNpId localId;
	int ret;

	if (s_sigInitialized == 0)
		return SCE_NP_SIGNALING_ERROR_NOT_INITIALIZED;
	if (npId == NULL || ctxId == NULL)
		return SCE_NP_SIGNALING_ERROR_INVALID_ARGUMENT;

	sceClibMemcpy_safe(&localId, npId, sizeof(localId));
	ret = SceNpCommon_256670D6(&localId, 0);
	if (ret >= 0)
		ret = _sce_net_i5_signaling_create_ctx(&localId, handler, arg, ctxId);
	return ret;
}

int sceNpSignalingDestroyCtx(SceUInt32 ctxId)
{
	if (s_sigInitialized == 0)
		return SCE_NP_SIGNALING_ERROR_NOT_INITIALIZED;
	return _sce_net_i5_signaling_destroy_ctx(ctxId);
}

int sceNpSignalingActivateConnection(SceUInt32 ctxId, const SceNpId *npId, SceUInt32 *connId)
{
	SceNpId localId;
	int ret;

	if (s_sigInitialized == 0)
		return SCE_NP_SIGNALING_ERROR_NOT_INITIALIZED;
	if (npId == NULL || connId == NULL)
		return SCE_NP_SIGNALING_ERROR_INVALID_ARGUMENT;

	sceClibMemcpy_safe(&localId, npId, sizeof(localId));
	ret = SceNpCommon_256670D6(&localId, 0);
	if (ret >= 0)
		ret = sigCoreActivateConnection(ctxId, &localId, connId);
	return ret;
}

int sceNpSignalingDeactivateConnection(SceUInt32 ctxId, SceUInt32 connId)
{
	if (s_sigInitialized == 0)
		return SCE_NP_SIGNALING_ERROR_NOT_INITIALIZED;
	return sigCoreDeactivateConnection(ctxId, connId);
}

int sceNpSignalingTerminateConnection(SceUInt32 ctxId, SceUInt32 connId)
{
	if (s_sigInitialized == 0)
		return SCE_NP_SIGNALING_ERROR_NOT_INITIALIZED;
	return _sce_net_i5_signaling_terminate_connection(ctxId, connId);
}

int sceNpSignalingGetConnectionStatus(SceUInt32 ctxId, SceUInt32 connId, int *connStatus,
				      SceNetInAddr *peerAddr, SceNetInPort_t *peerPort)
{
	if (s_sigInitialized == 0)
		return SCE_NP_SIGNALING_ERROR_NOT_INITIALIZED;
	if (connStatus == NULL)
		return SCE_NP_SIGNALING_ERROR_INVALID_ARGUMENT;
	return sigCoreGetConnectionStatus(ctxId, connId, connStatus, peerAddr, peerPort);
}

int sceNpSignalingGetConnectionInfo(SceUInt32 ctxId, SceUInt32 connId, int code,
				    SceNpSignalingConnectionInfo *info)
{
	if (s_sigInitialized == 0)
		return SCE_NP_SIGNALING_ERROR_NOT_INITIALIZED;
	if (info == NULL)
		return SCE_NP_SIGNALING_ERROR_INVALID_ARGUMENT;
	return sigCoreGetConnectionInfo(ctxId, connId, code, info);
}

int sceNpSignalingGetConnectionFromNpId(SceUInt32 ctxId, const SceNpId *npId, SceUInt32 *connId)
{
	SceNpId localId;
	int ret;

	if (s_sigInitialized == 0)
		return SCE_NP_SIGNALING_ERROR_NOT_INITIALIZED;
	if (npId == NULL || connId == NULL)
		return SCE_NP_SIGNALING_ERROR_INVALID_ARGUMENT;

	sceClibMemcpy_safe(&localId, npId, sizeof(localId));
	ret = SceNpCommon_256670D6(&localId, 0);
	if (ret >= 0)
		ret = sigCoreGetConnectionFromNpId(ctxId, &localId, connId);
	return ret;
}

int sceNpSignalingGetConnectionFromPeerAddress(SceUInt32 ctxId, SceNetInAddr peerAddr,
					       SceNetInPort_t peerPort, SceUInt32 *connId)
{
	if (s_sigInitialized == 0)
		return SCE_NP_SIGNALING_ERROR_NOT_INITIALIZED;
	if (connId == NULL)
		return SCE_NP_SIGNALING_ERROR_INVALID_ARGUMENT;
	return sigCoreGetConnectionFromPeerAddr(ctxId, peerAddr, peerPort, connId);
}

int sceNpSignalingSetCtxOpt(SceUInt32 ctxId, int optname, int optval)
{
	if (s_sigInitialized == 0)
		return SCE_NP_SIGNALING_ERROR_NOT_INITIALIZED;
	return sigCoreSetCtxOpt(ctxId, optname, optval);
}

int sceNpSignalingGetCtxOpt(SceUInt32 ctxId, int optname, int *optval)
{
	if (s_sigInitialized == 0)
		return SCE_NP_SIGNALING_ERROR_NOT_INITIALIZED;
	if (optval == NULL)
		return SCE_NP_SIGNALING_ERROR_INVALID_ARGUMENT;
	return sigCoreGetCtxOpt(ctxId, optname, optval);
}

int sceNpSignalingGetLocalNetInfo(SceUInt32 ctxId, SceNpSignalingNetInfo *netinfo)
{
	if (s_sigInitialized == 0)
		return SCE_NP_SIGNALING_ERROR_NOT_INITIALIZED;
	if (netinfo == NULL)
		return SCE_NP_SIGNALING_ERROR_INVALID_ARGUMENT;
	return sigCoreGetLocalNetInfo(ctxId, netinfo);
}

int sceNpSignalingGetPeerNetInfo(SceUInt32 ctxId, const SceNpId *npId, SceUInt32 *reqId)
{
	SceNpId localId;
	int ret;

	if (s_sigInitialized == 0)
		return SCE_NP_SIGNALING_ERROR_NOT_INITIALIZED;
	if (npId == NULL || reqId == NULL)
		return SCE_NP_SIGNALING_ERROR_INVALID_ARGUMENT;

	sceClibMemcpy_safe(&localId, npId, sizeof(localId));
	ret = SceNpCommon_256670D6(&localId, 0);
	if (ret >= 0)
		ret = sigCoreGetPeerNetInfo(ctxId, &localId, reqId);
	return ret;
}

int sceNpSignalingCancelPeerNetInfo(SceUInt32 ctxId, SceUInt32 reqId)
{
	if (s_sigInitialized == 0)
		return SCE_NP_SIGNALING_ERROR_NOT_INITIALIZED;
	return sigCoreCancelPeerNetInfo(ctxId, reqId);
}

int sceNpSignalingGetPeerNetInfoResult(SceUInt32 ctxId, SceUInt32 reqId,
				       SceNpSignalingNetInfo *netinfo)
{
	if (s_sigInitialized == 0)
		return SCE_NP_SIGNALING_ERROR_NOT_INITIALIZED;
	if (netinfo == NULL)
		return SCE_NP_SIGNALING_ERROR_INVALID_ARGUMENT;
	return sigCoreGetPeerNetInfoResult(ctxId, reqId, netinfo);
}

int sceNpSignalingGetMemoryInfo(SceNpSignalingMemoryInfo *memInfo)
{
	if (s_sigInitialized == 0)
		return SCE_NP_SIGNALING_ERROR_NOT_INITIALIZED;
	if (memInfo == NULL)
		return SCE_NP_SIGNALING_ERROR_INVALID_ARGUMENT;
	return sigMemGetInfo(memInfo);
}

int sigMemGetInfo(SceNpSignalingMemoryInfo *memInfo)
{
	struct MspaceStats stats;
	int ret;

	if (memInfo == NULL)
		return SCE_NP_SIGNALING_ERROR_INVALID_ARGUMENT;

	ret = sceClibMspaceMallocStats(s_sigMspace, &stats);
	if (ret >= 0) {
		memInfo->totalMemSize = stats.capacity;
		memInfo->curMemUsage = stats.currentInUse;
		memInfo->maxMemUsage = stats.peakInUse;
		ret = 0;
	}
	return ret;
}

int sigMemInit(SceSize size)
{
	void *base;
	SceUID uid;
	int ret;

	if (s_sigMemInit == 1)
		return NP_SIG_ERR_MEM_STATE;
	if (size == 0)
		return NP_SIG_ERR_MEM_STATE;

	uid = sceKernelAllocMemBlock("SceNpSignaling", 0x0C20D060u, size, NULL);
	if (uid == -1) {
		ret = SCE_NP_SIGNALING_ERROR_OUT_OF_MEMORY;
	} else if (uid >= 0) {
		ret = sceKernelGetMemBlockBase(uid, &base);
		if (ret >= 0) {
			SceClibMspace ms = sceClibMspaceCreate(base, size);
			if (ms != NULL) {
				s_sigMemBlock = uid;
				s_sigMspace = ms;
				s_sigMemInit = 1;
				return 0;
			}
			ret = SCE_NP_SIGNALING_ERROR_OUT_OF_MEMORY;
		}
	} else {
		ret = uid;
	}

	if (uid != -1)
		sceKernelFreeMemBlock(uid);
	return ret;
}

int sigMemTerm(void)
{
	struct MspaceStats stats;

	if (s_sigMemInit == 0)
		return NP_SIG_ERR_MEM_STATE;

	s_sigMemInit = 0;
	if (s_sigMspace != NULL) {
		if (sceClibMspaceIsHeapEmpty(s_sigMspace) == 0)
			sceClibMspaceMallocStats(s_sigMspace, &stats);
		sceClibMspaceDestroy(s_sigMspace);
		s_sigMspace = NULL;
	}
	if (s_sigMemBlock != -1) {
		sceKernelFreeMemBlock(s_sigMemBlock);
		s_sigMemBlock = -1;
	}
	return 0;
}

void *sigMemAlloc(SceSize size)
{
	if (s_sigMemInit != 0)
		return sceClibMspaceMalloc(s_sigMspace, size);
	return NULL;
}

void sigMemFree(void *ptr)
{
	if (s_sigMemInit != 0)
		sceClibMspaceFree(s_sigMspace, ptr);
}

NpSigGlobal *sigGetGlobal(void)
{
	return &g_sigGlobal;
}

SceUInt16 sigGetDefaultPort(void)
{
	return g_sigDefaultPort;
}
