/*
 * np_tus_ipc_stub.cpp: IPMI synchronous call stubs for SceNpTus (methods 0x10020000..0x10020006).
 */
#include "np_tus_internal.h"

struct NpTusBindModeIn {
	SceInt32 reqId;
	SceInt32 bindMode;
};

struct NpTusWorkHeaderIn {
	SceUID processId;
	SceInt32 reqId;
	SceInt32 stage;
	SceInt32 opCode;
	SceSize inSize0A;
	SceSize inSize0B;
	SceSize inSize1A;
	SceSize inSize1B;
	SceSize inSize2A;
	SceSize inSize2B;
	SceSize outSize0Max;
	SceSize outSize1Max;
};

int tusIpcStubOpen(IPMI::Client *client, const SceUID *processId)
{
	int res = 0;
	IPMI::DataInfo inInfo[1];
	inInfo[0].pData = processId;
	inInfo[0].dataSize = sizeof(SceUID);

	int ret = client->invokeSyncMethod(NP_TUS_IPC_METHOD_OPEN, inInfo, 1, &res, NULL, 0);
	if (ret == 0)
		ret = res;
	return ret;
}

int tusIpcStubClose(IPMI::Client *client, const SceUID *processId)
{
	int res = 0;
	IPMI::DataInfo inInfo[1];
	inInfo[0].pData = processId;
	inInfo[0].dataSize = sizeof(SceUID);

	int ret = client->invokeSyncMethod(NP_TUS_IPC_METHOD_CLOSE, inInfo, 1, &res, NULL, 0);
	if (ret == 0)
		ret = res;
	return ret;
}

int tusIpcStubNotifyTitle(IPMI::Client *client, const NpTusTitleNotifyParam *param)
{
	int res = 0;
	IPMI::DataInfo inInfo[1];
	inInfo[0].pData = param;
	inInfo[0].dataSize = sizeof(NpTusTitleNotifyParam);

	int ret = client->invokeSyncMethod(NP_TUS_IPC_METHOD_NOTIFY_TITLE, inInfo, 1, &res,
					   NULL, 0);
	if (ret == 0)
		ret = res;
	return ret;
}

int tusIpcStubSetTimeout(IPMI::Client *client, int reqId, const NpTusTimeoutConfig *timeout)
{
	int res = 0;
	SceInt32 idVal = reqId;
	IPMI::DataInfo inInfo[2];
	inInfo[0].pData = &idVal;
	inInfo[0].dataSize = sizeof(idVal);
	inInfo[1].pData = timeout;
	inInfo[1].dataSize = sizeof(NpTusTimeoutConfig);

	int ret = client->invokeSyncMethod(NP_TUS_IPC_METHOD_SET_TIMEOUT, inInfo, 2, &res,
					   NULL, 0);
	if (ret == 0)
		ret = res;
	return ret;
}

int tusIpcStubChangeBindMode(IPMI::Client *client, int reqId, SceInt32 bindMode)
{
	int res = 0;
	NpTusBindModeIn param;
	param.reqId = reqId;
	param.bindMode = bindMode;

	IPMI::DataInfo inInfo[1];
	inInfo[0].pData = &param;
	inInfo[0].dataSize = sizeof(param);

	int ret = client->invokeSyncMethod(NP_TUS_IPC_METHOD_BIND_MODE, inInfo, 1, &res, NULL, 0);
	if (ret == 0)
		ret = res;
	return ret;
}

int tusIpcStubWork(IPMI::Client *client, SceUID processId, int reqId, SceInt32 stage,
		   SceInt32 opCode, SceSize inSize0A, SceSize inSize0B, const void *inBuf0,
		   SceSize inSize1A, SceSize inSize1B, const void *inBuf1,
		   SceSize inSize2A, SceSize inSize2B, const void *inBuf2,
		   SceSize outSize0Max, SceSize *outSize0Actual, void *outBuf0,
		   SceSize outSize1Max, SceSize *outSize1Actual, void *outBuf1)
{
	int res = 0;
	NpTusWorkHeaderIn hdr;
	hdr.processId = processId;
	hdr.reqId = reqId;
	hdr.stage = stage;
	hdr.opCode = opCode;
	hdr.inSize0A = inSize0A;
	hdr.inSize0B = inSize0B;
	hdr.inSize1A = inSize1A;
	hdr.inSize1B = inSize1B;
	hdr.inSize2A = inSize2A;
	hdr.inSize2B = inSize2B;
	hdr.outSize0Max = outSize0Max;
	hdr.outSize1Max = outSize1Max;

	IPMI::DataInfo inInfo[4];
	inInfo[0].pData = &hdr;
	inInfo[0].dataSize = sizeof(hdr);
	inInfo[1].pData = inBuf0;
	inInfo[1].dataSize = inSize0B;
	inInfo[2].pData = inBuf1;
	inInfo[2].dataSize = inSize1B;
	inInfo[3].pData = inBuf2;
	inInfo[3].dataSize = inSize2B;

	IPMI::BufferInfo outInfo[4];
	outInfo[0].pBuffer = outSize0Actual;
	outInfo[0].bufferSize = sizeof(SceSize);
	outInfo[1].pBuffer = outBuf0;
	outInfo[1].bufferSize = outSize0Max;
	outInfo[2].pBuffer = outSize1Actual;
	outInfo[2].bufferSize = sizeof(SceSize);
	outInfo[3].pBuffer = outBuf1;
	outInfo[3].bufferSize = outSize1Max;

	int ret = client->invokeSyncMethod(NP_TUS_IPC_METHOD_WORK, inInfo, 4, &res, outInfo, 4);
	if (ret == 0)
		ret = res;
	return ret;
}
