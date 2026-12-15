/*
 * np_tus_ipc_client.cpp: BlockingIpc client wrapper for SceNpTus.
 */
#include "np_tus_internal.h"

static BlockingIpc::Client *s_tusIpcClient = NULL;
static int s_tusIpcConnected = 0;
static int s_tusIpcSessionId = 0;
static SceUID s_tusIpcEventFlagId = 0;

int tusIpcOpen(const SceUID *processId)
{
	if (s_tusIpcClient != NULL)
		return SCE_NP_COMMUNITY_ERROR_ALREADY_INITIALIZED;

	BlockingIpc::Client::Config config;
	sceClibStrlcpy(config.name, "SceNpTus", 16);
	config.slotCount = 32;
	config.syncCallCount = 1;
	config.maxSyncCallInSize = NP_TUS_IPC_BUF_SIZE;
	config.maxSyncCallOutSize = NP_TUS_IPC_BUF_SIZE;
	config.blockingIpcCount = 1;
	config.maxBlockingInSize = NP_TUS_IPC_BUF_SIZE;
	config.maxBlockingOutSize = NP_TUS_IPC_BUF_SIZE;
	config.asyncCallCount = 0;
	config.maxAsyncCallInSize = 0;
	config.maxAsyncCallOutSize = 0;
	s_tusIpcSessionId = -1;
	s_tusIpcConnected = 0;
	config.msgQueueCount = 1;
	config.msgQueue[0].msgSize = 256;
	config.msgQueue[0].msgCount = 8;

	SceSize bufSize = SceIpmi_296D44D4(&config);
	void *mem = tusMemAlloc(bufSize);
	if (mem == NULL)
		return SCE_NP_COMMUNITY_ERROR_OUT_OF_MEMORY;

	int ret = _ZN11BlockingIpc6Client6createEPPS0_PKNS0_6ConfigEPv(&s_tusIpcClient, &config, mem);
	if (ret != 0) {
		tusMemFree(mem);
		return ret;
	}

	ret = _ZN11BlockingIpc6Client7connectEv(s_tusIpcClient);
	if (ret != 0) {
		switch (ret) {
		case NP_TUS_IPMI_ERR_UNAVAILABLE:
			ret = SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;
			break;
		case NP_TUS_IPMI_ERR_BUSY:
			ret = SCE_NP_COMMUNITY_ERROR_TOO_MANY_OBJECTS;
			break;
		default:
			break;
		}
		_ZN11BlockingIpc6Client7destroyEv(s_tusIpcClient);
		tusMemFree(mem);
		return ret;
	}

	ret = tusIpcStubOpen(SceIpmi_1372C7B7(s_tusIpcClient), processId);
	if (ret < 0) {
		_ZN11BlockingIpc6Client7destroyEv(s_tusIpcClient);
		tusMemFree(mem);
		s_tusIpcClient = NULL;
		return ret;
	}

	char evfName[32];
	sceClibMemset(evfName, 0, sizeof(evfName));
	sceClibSnprintf(evfName, sizeof(evfName) - 1, "%s_%08x", "SceNpTusIpc", *processId);
	SceUID evfId = sceKernelOpenEventFlag(evfName);
	if (evfId < 0) {
		_ZN11BlockingIpc6Client7destroyEv(s_tusIpcClient);
		tusMemFree(mem);
		s_tusIpcClient = NULL;
		return evfId;
	}

	s_tusIpcEventFlagId = evfId;
	return 0;
}

int tusIpcClose(void)
{
	if (s_tusIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	SceUID pid = sceKernelGetProcessId();
	sceKernelCloseEventFlag(s_tusIpcEventFlagId);
	tusIpcStubClose(SceIpmi_1372C7B7(s_tusIpcClient), &pid);

	int ret = _ZN11BlockingIpc6Client10disconnectEv(s_tusIpcClient);
	if (ret != NP_TUS_IPMI_ERR_NOT_CONNECTED) {
		_ZN11BlockingIpc6Client7destroyEv(s_tusIpcClient);
		tusMemFree(s_tusIpcClient);
		s_tusIpcClient = NULL;
		return 0;
	}
	return ret;
}

int tusIpcCreateRequest(int *reqIdOut, const NpTusCreateRequestParam *param)
{
	if (s_tusIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	int ret = _ZN11BlockingIpc6Client13createRequestEPiPKvj(s_tusIpcClient, reqIdOut, param,
				   sizeof(NpTusCreateRequestParam));
	if (ret == -2146429149) /* 0x80101723 */
		return SCE_NP_COMMUNITY_ERROR_TOO_MANY_OBJECTS;
	return ret;
}

int tusIpcDestroyRequest(int reqId)
{
	if (s_tusIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	int ret = _ZN11BlockingIpc6Client14destroyRequestEi(s_tusIpcClient, reqId);
	switch (ret) {
	case -2146429152: /* 0x80101720 */
	case -2146429151: /* 0x80101721 */
		return SCE_NP_COMMUNITY_ERROR_INVALID_ID;
	default:
		return ret;
	}
}

int tusIpcAbortRequest(int reqId)
{
	if (s_tusIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	int ret = _ZN11BlockingIpc6Client12abortRequestEi(s_tusIpcClient, reqId);
	if (ret == -2146429152) /* 0x80101720 */
		return SCE_NP_COMMUNITY_ERROR_INVALID_ID;
	return ret;
}

int tusIpcChangeBindMode(int reqId, SceInt32 bindMode)
{
	if (s_tusIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	return tusIpcStubChangeBindMode(SceIpmi_1372C7B7(s_tusIpcClient), reqId, bindMode);
}

int tusIpcSetTimeout(int reqId, const NpTusTimeoutConfig *timeout)
{
	if (s_tusIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	return tusIpcStubSetTimeout(SceIpmi_1372C7B7(s_tusIpcClient), reqId, timeout);
}

int tusIpcNotifyTitle(const NpTusTitleNotifyParam *param)
{
	if (s_tusIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	return tusIpcStubNotifyTitle(SceIpmi_1372C7B7(s_tusIpcClient), param);
}

int tusIpcDispatchWork(SceInt32 opCode, int reqId, const void *inBuf0, SceSize inSize0,
		       const void *inBuf1, SceSize inSize1, const void *inBuf2, SceSize inSize2)
{
	NpTusRequestCtx *req = NULL;
	int ret = 0;

	if (s_tusIpcClient == NULL)
		return SCE_NP_COMMUNITY_ERROR_NOT_INITIALIZED;

	SceUID pid = sceKernelGetProcessId();
	SceUInt8 scratchBuf1[4];
	SceUInt8 scratchBuf2[4];
	SceUInt8 scratchByte;

	const void *sendBuf1 = (inBuf1 != NULL) ? inBuf1 : scratchBuf1;
	const void *sendBuf2 = (inBuf2 != NULL) ? inBuf2 : scratchBuf2;

	switch (opCode) {
	case NP_TUS_WORK_GET_MULTI_USER_VAR:
	case NP_TUS_WORK_GET_MULTI_SLOT_VAR:
	case NP_TUS_WORK_GET_MULTI_USER_STATUS:
	case NP_TUS_WORK_GET_MULTI_SLOT_STATUS:
	case NP_TUS_WORK_DELETE_MULTI_SLOT_VAR:
	case NP_TUS_WORK_DELETE_MULTI_SLOT_DATA:
	case NP_TUS_WORK_SET_MULTI_SLOT_VAR:
	case NP_TUS_WORK_ADD_AND_GET_VAR:
	case NP_TUS_WORK_TRY_AND_SET_VAR:
	case NP_TUS_WORK_SET_DATA:
	case NP_TUS_WORK_GET_DATA:
	case NP_TUS_WORK_TSS_GET_DATA: {
		SceSize outSize0Tmp = 0;
		SceSize outSize1Tmp = 0;
		unsigned int outBits;

		ret = tusIpcStubWork(SceIpmi_1372C7B7(s_tusIpcClient), pid, reqId, 0, opCode,
				     inSize0, inSize0, inBuf0,
				     inSize1, inSize1, sendBuf1,
				     inSize2, inSize2, sendBuf2,
				     0, &outSize0Tmp, scratchBuf1,
				     0, &outSize1Tmp, scratchBuf2);
		if (ret < 0)
			break;

		ret = sceKernelWaitEventFlag(s_tusIpcEventFlagId, 1, 5, &outBits, NULL);
		if (ret < 0)
			break;

		if (req == NULL) {
			ret = tusLookupRequest(&req, reqId);
			if (ret < 0)
				break;
		}

		ret = sceKernelLockLwMutex(&req->deleteMutex, 1, NULL);
		if (ret < 0)
			break;

		if (req->aborted != 1) {
			switch (opCode) {
			case NP_TUS_WORK_DELETE_MULTI_SLOT_VAR:
			case NP_TUS_WORK_DELETE_MULTI_SLOT_DATA:
			case NP_TUS_WORK_SET_MULTI_SLOT_VAR:
			case NP_TUS_WORK_SET_DATA: {
				void *out0 = (req->outBuf0 != NULL) ? req->outBuf0 : &scratchByte;
				void *out1 = (req->outBuf1 != NULL) ? req->outBuf1 : scratchBuf1;
				ret = tusIpcStubWork(SceIpmi_1372C7B7(s_tusIpcClient), pid, reqId,
						     1, opCode,
						     inSize0, inSize0, inBuf0,
						     inSize1, inSize1, sendBuf1,
						     inSize2, inSize2, sendBuf2,
						     req->outSize0, &req->outSize0, out0,
						     req->outSize1, &req->outSize1, out1);
				req->asyncResult = ret;
				break;
			}
			case NP_TUS_WORK_GET_DATA:
			case NP_TUS_WORK_TSS_GET_DATA: {
				NpTusStreamHeader *hdr = (NpTusStreamHeader *)req->streamState;
				if (hdr->transferred != 0)
					req->outBuf1 = (SceUInt8 *)req->outBuf1 +
						       NP_TUS_DATA_CHUNK_SIZE;

				if (hdr->callCount == 1) {
					if (opCode == NP_TUS_WORK_GET_DATA) {
						NpTusDataStreamState *st =
							(NpTusDataStreamState *)hdr;
						ret = tusIpcStubWork(
							SceIpmi_1372C7B7(s_tusIpcClient), pid,
							reqId, 1, opCode,
							inSize0, inSize0, inBuf0,
							inSize1, inSize1, sendBuf1,
							inSize2, inSize2, sendBuf2,
							sizeof(SceNpTusDataStatus),
							&req->outSize0, &st->status,
							req->outSize1, &req->outSize1,
							req->outBuf1);
						++hdr->callCount;
					} else if (opCode == NP_TUS_WORK_TSS_GET_DATA) {
						NpTssStreamState *st = (NpTssStreamState *)hdr;
						ret = tusIpcStubWork(
							SceIpmi_1372C7B7(s_tusIpcClient), pid,
							reqId, 1, opCode,
							inSize0, inSize0, inBuf0,
							inSize1, inSize1, sendBuf1,
							inSize2, inSize2, sendBuf2,
							sizeof(SceNpTssDataStatus),
							&outSize0Tmp, &st->status,
							req->outSize1, &req->outSize1,
							req->outBuf1);
						++hdr->callCount;
					}
				} else {
					void *out0 = (req->outBuf0 != NULL) ? req->outBuf0
									    : &scratchByte;
					ret = tusIpcStubWork(SceIpmi_1372C7B7(s_tusIpcClient), pid,
							     reqId, 1, opCode,
							     inSize0, inSize0, inBuf0,
							     inSize1, inSize1, sendBuf1,
							     inSize2, inSize2, sendBuf2,
							     req->outSize0, &outSize0Tmp, out0,
							     req->outSize1, &req->outSize1,
							     req->outBuf1);
				}

				if (ret >= 0) {
					req->asyncResult = (SceInt32)req->outSize1;
					if (req->outBuf0 != NULL &&
					    opCode == NP_TUS_WORK_GET_DATA) {
						NpTusDataStreamState *st =
							(NpTusDataStreamState *)hdr;
						st->status.data = st->hdr.firstDataBuf;
						sceClibMemcpy_safe(req->outBuf0, &st->status,
								   sizeof(SceNpTusDataStatus));
					}
					if (opCode == NP_TUS_WORK_TSS_GET_DATA) {
						NpTssStreamState *st =
							(NpTssStreamState *)req->streamState;
						if (req->outBuf0 != NULL) {
							sceClibMemcpy_safe(
								req->outBuf0, &st->status,
								sizeof(SceNpTssDataStatus));
						}
						if (st->contentLengthOut != NULL) {
							*st->contentLengthOut =
								st->status.contentLength;
						}
					}
				} else {
					req->asyncResult = ret;
				}
				break;
			}
			default:
				ret = tusIpcStubWork(SceIpmi_1372C7B7(s_tusIpcClient), pid, reqId,
						     1, opCode,
						     inSize0, inSize0, inBuf0,
						     inSize1, inSize1, sendBuf1,
						     inSize2, inSize2, sendBuf2,
						     req->outSize0, &req->outSize0, req->outBuf0,
						     req->outSize1, &req->outSize1, req->outBuf1);
				req->asyncResult = ret;
				break;
			}
		}

		sceKernelUnlockLwMutex(&req->deleteMutex, 1);
		break;
	}
	default:
		break;
	}

	if (req != NULL)
		tusReleaseRequest(req);
	return ret;
}
