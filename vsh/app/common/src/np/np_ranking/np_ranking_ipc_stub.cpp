/*
 * np_ranking_ipc_stub.cpp: raw IPMI::Client sync method stubs for SceNpScore.
 */
#include "np_ranking_internal.h"

struct NpScoreBindModeMsg {
	SceInt32 reqId;
	SceInt32 bindMode;
};

struct NpScoreEnqueueWorkMsg {
	SceInt32 reqId;
	SceInt32 opCode;
	SceSize opSize;
	SceSize payloadSize;
};

struct NpScoreGetResultMsg {
	SceInt32 reqId;
	SceSize maxReadSize;
};

struct NpScoreGetResultRangeMsg {
	SceInt32 reqId;
	SceUInt32 readOffset;
	SceInt32 clearAfterRead;
	SceSize maxReadSize;
};

int scoreIpcStubOpen(IPMI::Client *client, const void *initFlag)
{
	int result = 0;
	IPMI::DataInfo in[1];

	in[0].pData = initFlag;
	in[0].dataSize = sizeof(SceUInt32);
	int ret = client->invokeSyncMethod(NP_SCORE_IPC_METHOD_OPEN, in, 1, &result, NULL, 0);
	if (ret == 0)
		ret = result;
	return ret;
}

int scoreIpcStubClose(IPMI::Client *client, const void *closeFlag)
{
	int result = 0;
	IPMI::DataInfo in[1];

	in[0].pData = closeFlag;
	in[0].dataSize = sizeof(SceUInt32);
	int ret = client->invokeSyncMethod(NP_SCORE_IPC_METHOD_CLOSE, in, 1, &result, NULL, 0);
	if (ret == 0)
		ret = result;
	return ret;
}

int scoreIpcStubNotifyTitle(IPMI::Client *client, const NpScoreTitleNotifyParam *param)
{
	int result = 0;
	IPMI::DataInfo in[1];

	in[0].pData = param;
	in[0].dataSize = sizeof(*param);
	int ret = client->invokeSyncMethod(NP_SCORE_IPC_METHOD_NOTIFY_TITLE, in, 1, &result, NULL,
					   0);
	if (ret == 0)
		ret = result;
	return ret;
}

int scoreIpcStubSetTimeout(IPMI::Client *client, int reqId, const NpScoreTimeoutConfig *timeout)
{
	int result = 0;
	int id = reqId;
	IPMI::DataInfo in[2];

	in[0].pData = &id;
	in[0].dataSize = sizeof(id);
	in[1].pData = timeout;
	in[1].dataSize = sizeof(*timeout);
	int ret = client->invokeSyncMethod(NP_SCORE_IPC_METHOD_SET_TIMEOUT, in, 2, &result, NULL,
					   0);
	if (ret == 0)
		ret = result;
	return ret;
}

int scoreIpcStubChangeBindMode(IPMI::Client *client, int reqId, SceInt32 bindMode)
{
	int result = 0;
	NpScoreBindModeMsg msg;
	IPMI::DataInfo in[1];

	msg.reqId = reqId;
	msg.bindMode = bindMode;
	in[0].pData = &msg;
	in[0].dataSize = sizeof(msg);
	int ret = client->invokeSyncMethod(NP_SCORE_IPC_METHOD_CHANGE_BIND_MODE, in, 1, &result,
					   NULL, 0);
	if (ret == 0)
		ret = result;
	return ret;
}

int scoreIpcStubEnqueueWork(IPMI::Client *client, int reqId, SceInt32 opCode, SceSize opSize,
			    SceSize payloadSize, const void *payload)
{
	int result = 0;
	NpScoreEnqueueWorkMsg msg;
	IPMI::DataInfo in[2];

	msg.reqId = reqId;
	msg.opCode = opCode;
	msg.opSize = opSize;
	msg.payloadSize = payloadSize;
	in[0].pData = &msg;
	in[0].dataSize = sizeof(msg);
	in[1].pData = payload;
	in[1].dataSize = payloadSize;
	int ret = client->invokeSyncMethod(NP_SCORE_IPC_METHOD_ENQUEUE_WORK, in, 2, &result, NULL,
					   0);
	if (ret == 0)
		ret = result;
	return ret;
}

int scoreIpcStubGetResult(IPMI::Client *client, int reqId, SceSize maxReadSize,
			  SceSize *actualReadSize, void *outBuf)
{
	int result = 0;
	NpScoreGetResultMsg msg;
	IPMI::DataInfo in[1];
	IPMI::BufferInfo out[2];

	msg.reqId = reqId;
	msg.maxReadSize = maxReadSize;
	in[0].pData = &msg;
	in[0].dataSize = sizeof(msg);
	out[0].pBuffer = actualReadSize;
	out[0].bufferSize = sizeof(SceSize);
	out[1].pBuffer = outBuf;
	out[1].bufferSize = maxReadSize;
	int ret = client->invokeSyncMethod(NP_SCORE_IPC_METHOD_GET_RESULT, in, 1, &result, out, 2);
	if (ret == 0)
		ret = result;
	return ret;
}

int scoreIpcStubGetResultRange(IPMI::Client *client, int reqId, SceUInt32 readOffset,
			       SceInt32 clearAfterRead, SceSize maxReadSize,
			       SceSize *actualReadSize, void *outBuf)
{
	int result = 0;
	NpScoreGetResultRangeMsg msg;
	IPMI::DataInfo in[1];
	IPMI::BufferInfo out[2];

	msg.reqId = reqId;
	msg.readOffset = readOffset;
	msg.clearAfterRead = clearAfterRead;
	msg.maxReadSize = maxReadSize;
	in[0].pData = &msg;
	in[0].dataSize = sizeof(msg);
	out[0].pBuffer = actualReadSize;
	out[0].bufferSize = sizeof(SceSize);
	out[1].pBuffer = outBuf;
	out[1].bufferSize = maxReadSize;
	int ret = client->invokeSyncMethod(NP_SCORE_IPC_METHOD_GET_RESULT_RANGE, in, 1, &result,
					   out, 2);
	if (ret == 0)
		ret = result;
	return ret;
}
