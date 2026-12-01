/*
 * SceMtpClient remote SceNet RPC operations (MtpRpcNet*, funcId 1..21)
 * (0x810038BC..0x81007CDB).
 */
#include "mtp_client_internal.h"

#define MTP_RPC_DATA_OK		8193
#define MTP_RPC_DATA_FAIL	40964

static inline void mtpNetSignalDataPhase(MtpClient *self, int handle, int status)
{
	if (self->m_client != NULL) {
		int reqId;
		if (self->m_contexts.Get(handle, &reqId) >= 0) {
			self->m_ended = 1;
			mtpRpcSetDataPhaseResult(self->m_client, reqId, status);
		}
	}
}

/* 0x810038BC - funcId 1: MtpRpcNetSocket */
extern "C" int SceMtpClient_9500AEEB(MtpClient *self, const char *name, int family,
				     int type, int protocol)
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	int handle = 0;
	int reqId;
	int rpcRet = -1;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	MtpRpcParamSerializer codec;
	void *inBuf = NULL;
	void *outBuf = NULL;
	SceSize outSize = 0;

	ret = codec.writeU32(1U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding function Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetSocket", 2905, ret);
		goto cleanup;
	}
	if (name != NULL)
		ret = codec.writeArray(2, name, sce_paf_strlen(name) + 1U);
	else
		ret = codec.writeArray(2, NULL, 0U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding Socket name failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetSocket", 2915, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(family);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding family failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetSocket", 2921, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(type);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding type failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetSocket", 2927, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(protocol);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding protocol failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetSocket", 2933, ret);
		goto cleanup;
	}

	{
		SceSize inSize = codec.getWriteSize();
		inBuf = sce_paf_malloc(inSize);
		if (inBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = codec.copyWriteBuffer(inBuf);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec getting encoded data failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetSocket", 2946, ret);
			goto cleanup;
		}
		ret = mtpRpcBeginRpcNetOperation(self->m_client, &reqId, &ev, inBuf, inSize);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetSocket failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetSocket", 2953, ret);
			goto cleanup;
		}
		self->m_contexts.Set(handle, reqId);
		mtpNetSignalDataPhase(self, handle, MTP_RPC_DATA_OK);

		int waitReqId = -1;
		ret = self->m_contexts.WaitResult(self->m_client, handle, &waitReqId);
		if (ret < 0)
			goto cleanup;

		outBuf = sce_paf_malloc(1024U);
		if (outBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = mtpRpcEndRpcNetOperation(self->m_client, waitReqId, outBuf, &outSize);
		if (ret < 0) {
			if (ret != MTP_SERVICE_ERROR_8054001A)
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetSocket failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetSocket", 2980, ret);
			goto cleanup;
		}
		codec.setReadBuffer(outBuf, outSize);
		SceUInt32 recvFuncId = 0;
		ret = codec.readU32(&recvFuncId);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding function Id failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetSocket", 2991, ret);
			goto cleanup;
		}
		if (recvFuncId != 1U) {
			sceClibPrintf("[MTP %s] Error %s(%u): Function Ids conflict! [Sent Func Id: 0x%x, Recv Func Id: 0x%x]\n",
				      "CLIENT", "MtpRpcNetSocket", 2995, 1, recvFuncId);
			ret = MTP_CLIENT_ERROR_NOT_CONNECTED;
			goto cleanup;
		}
		ret = codec.readTaggedInt(&rpcRet);
		if (ret != 0)
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding return value failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetSocket", 3002, ret);
	}

cleanup:
	self->m_contexts.Delete(handle);
	if (inBuf != NULL)
		sce_paf_free(inBuf);
	if (outBuf != NULL)
		sce_paf_free(outBuf);
	if (ret >= 0)
		return rpcRet;
	return ret;
}

/* 0x81003C60 - funcId 2: MtpRpcNetConnect */
extern "C" int SceMtpClient_28F0B736(MtpClient *self, int sock, const void *addr,
				     SceUInt32 addrlen)
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	int handle = 0;
	int reqId;
	int rpcRet = -1;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	MtpRpcParamSerializer codec;
	void *inBuf = NULL;
	void *outBuf = NULL;
	SceSize outSize = 0;

	ret = codec.writeU32(2U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding function Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetConnect", 3049, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(sock);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding socket descriptor Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetConnect", 3055, ret);
		goto cleanup;
	}
	ret = codec.writeArray(2, addr, 16U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding address failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetConnect", 3061, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedUInt(addrlen);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding address size failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetConnect", 3067, ret);
		goto cleanup;
	}

	{
		SceSize inSize = codec.getWriteSize();
		inBuf = sce_paf_malloc(inSize);
		if (inBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = codec.copyWriteBuffer(inBuf);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec getting encoded data failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetConnect", 3080, ret);
			goto cleanup;
		}
		ret = mtpRpcBeginRpcNetOperation(self->m_client, &reqId, &ev, inBuf, inSize);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetConnect failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetConnect", 3087, ret);
			goto cleanup;
		}
		self->m_contexts.Set(handle, reqId);
		mtpNetSignalDataPhase(self, handle, MTP_RPC_DATA_OK);

		int waitReqId = -1;
		ret = self->m_contexts.WaitResult(self->m_client, handle, &waitReqId);
		if (ret < 0)
			goto cleanup;

		outBuf = sce_paf_malloc(1024U);
		if (outBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = mtpRpcEndRpcNetOperation(self->m_client, waitReqId, outBuf, &outSize);
		if (ret < 0) {
			if (ret != MTP_SERVICE_ERROR_8054001A)
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetConnect failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetConnect", 3114, ret);
			goto cleanup;
		}
		codec.setReadBuffer(outBuf, outSize);
		SceUInt32 recvFuncId = 0;
		ret = codec.readU32(&recvFuncId);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding function Id failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetConnect", 3125, ret);
			goto cleanup;
		}
		if (recvFuncId != 2U) {
			sceClibPrintf("[MTP %s] Error %s(%u): Function Ids conflict! [Sent Func Id: 0x%x, Recv Func Id: 0x%x]\n",
				      "CLIENT", "MtpRpcNetConnect", 3129, 2, recvFuncId);
			ret = MTP_CLIENT_ERROR_NOT_CONNECTED;
			goto cleanup;
		}
		ret = codec.readTaggedInt(&rpcRet);
		if (ret != 0)
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding return value failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetConnect", 3136, ret);
	}

cleanup:
	self->m_contexts.Delete(handle);
	if (inBuf != NULL)
		sce_paf_free(inBuf);
	if (outBuf != NULL)
		sce_paf_free(outBuf);
	if (ret >= 0)
		return rpcRet;
	return ret;
}

/* 0x81003FB6 - funcId 3: MtpRpcNetSend */
extern "C" int SceMtpClient_147CC515(MtpClient *self, int sock, const void *buf,
				     SceSize len, int flags)
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	int handle = 0;
	int reqId;
	int rpcRet = -1;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	MtpRpcParamSerializer codec;
	void *inBuf = NULL;
	void *outBuf = NULL;
	SceSize outSize = 0;

	ret = codec.writeU32(3U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding function Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetSend", 3192, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(sock);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding socket descriptor Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetSend", 3198, ret);
		goto cleanup;
	}
	ret = codec.writeArray(2, buf, len);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding send_buffer failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetSend", 3204, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedUInt(len);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding send_buffer length failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetSend", 3210, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(flags);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding flags failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetSend", 3216, ret);
		goto cleanup;
	}

	{
		SceSize inSize = codec.getWriteSize();
		inBuf = sce_paf_malloc(inSize);
		if (inBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = codec.copyWriteBuffer(inBuf);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec getting encoded data failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetSend", 3229, ret);
			goto cleanup;
		}
		ret = mtpRpcBeginRpcNetOperationSend(self->m_client, &reqId, &ev,
						     static_cast<int>(inSize));
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetSend failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetSend", 3235, ret);
			goto cleanup;
		}
		self->m_contexts.Set(handle, reqId);

		const SceUInt8 *ptr = static_cast<const SceUInt8 *>(inBuf);
		SceSize sent = 0;
		SceUInt64 rem = inSize;
		while (rem != 0) {
			ret = SceMtpClient_2E21C90B(self, handle, ptr, inSize, &sent, &rem);
			if (ret != 0) {
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetSend SendData failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetSend", 3250, ret);
				break;
			}
			ptr += sent;
		}

		mtpNetSignalDataPhase(self, handle, (ret != 0) ? MTP_RPC_DATA_FAIL : MTP_RPC_DATA_OK);

		int waitReqId = -1;
		ret = self->m_contexts.WaitResult(self->m_client, handle, &waitReqId);
		if (ret < 0)
			goto cleanup;

		outBuf = sce_paf_malloc(1024U);
		if (outBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = mtpRpcEndRpcNetOperationSend(self->m_client, waitReqId, outBuf, &outSize);
		if (ret < 0) {
			if (ret != MTP_SERVICE_ERROR_8054001A)
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetSend failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetSend", 3282, ret);
			goto cleanup;
		}
		codec.setReadBuffer(outBuf, outSize);
		SceUInt32 recvFuncId = 0;
		ret = codec.readU32(&recvFuncId);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding function Id failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetSend", 3293, ret);
			goto cleanup;
		}
		if (recvFuncId != 3U) {
			sceClibPrintf("[MTP %s] Error %s(%u): Function Ids conflict! [Sent Func Id: 0x%x, Recv Func Id: 0x%x]\n",
				      "CLIENT", "MtpRpcNetSend", 3297, 3, recvFuncId);
			ret = MTP_CLIENT_ERROR_NOT_CONNECTED;
			goto cleanup;
		}
		ret = codec.readTaggedInt(&rpcRet);
		if (ret != 0)
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding return value failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetSend", 3304, ret);
	}

cleanup:
	self->m_contexts.Delete(handle);
	if (inBuf != NULL)
		sce_paf_free(inBuf);
	if (outBuf != NULL)
		sce_paf_free(outBuf);
	if (ret >= 0)
		return rpcRet;
	return ret;
}

/* 0x810043F0 - funcId 4: MtpRpcNetRecv */
extern "C" int SceMtpClient_59CBD28C(MtpClient *self, int sock, void *buf,
				     SceSize len, int flags)
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	int handle = 0;
	int reqId;
	int rpcRet = -1;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	MtpRpcParamSerializer codec;
	void *inBuf = NULL;
	void *outBuf = NULL;
	SceSize totalSize = 0;

	ret = codec.writeU32(4U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding function Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetRecv", 3356, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(sock);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding socket descriptor Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetRecv", 3362, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedUInt(len);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding recv_buffer length failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetRecv", 3368, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(flags);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding flags failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetRecv", 3374, ret);
		goto cleanup;
	}

	{
		SceSize inSize = codec.getWriteSize();
		inBuf = sce_paf_malloc(inSize);
		if (inBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = codec.copyWriteBuffer(inBuf);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec getting encoded data failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetRecv", 3387, ret);
			goto cleanup;
		}
		ret = mtpRpcBeginRpcNetOperationRecv(self->m_client, &reqId, &ev, inBuf, inSize);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetRecv failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetRecv", 3399, ret);
			goto cleanup;
		}
		self->m_contexts.Set(handle, reqId);

		SceUInt64 rem = 0;
		SceSize got = 0;
		int recvRet = SceMtpClient_C4CDB80A(self, handle, NULL, 0U, &got, &rem);
		if (recvRet != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): Error in getting the total size of data to be received: 0x%x\n",
				      "CLIENT", "MtpRpcNetRecv", 3417, recvRet);
		} else {
			totalSize = static_cast<SceSize>(rem);
			outBuf = sce_paf_malloc(totalSize);
			if (outBuf == NULL) {
				sceClibPrintf("[MTP %s] Error %s(%u): No memory! ret = 0x%x\n",
					      "CLIENT", "MtpRpcNetRecv", 3428, 0);
			} else {
				SceUInt8 *ptr = static_cast<SceUInt8 *>(outBuf);
				while (rem != 0) {
					recvRet = SceMtpClient_C4CDB80A(self, handle, ptr, totalSize,
									&got, &rem);
					if (recvRet != 0) {
						sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetRecv RecvData failed: 0x%x\n",
							      "CLIENT", "MtpRpcNetRecv", 3438, recvRet);
						break;
					}
					ptr += got;
				}
			}
		}

		mtpNetSignalDataPhase(self, handle,
				      (recvRet != 0) ? MTP_RPC_DATA_FAIL : MTP_RPC_DATA_OK);

		int waitReqId = -1;
		ret = self->m_contexts.WaitResult(self->m_client, handle, &waitReqId);
		if (ret < 0)
			goto cleanup;

		ret = mtpRpcEndRpcNetOperationRecv(self->m_client, waitReqId);
		if (ret < 0) {
			if (ret != MTP_SERVICE_ERROR_8054001A)
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetRecv failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetRecv", 3476, ret);
			goto cleanup;
		}

		codec.setReadBuffer(outBuf, totalSize);
		SceUInt32 recvFuncId = 0;
		ret = codec.readU32(&recvFuncId);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding function Id failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetRecv", 3492, ret);
			goto cleanup;
		}
		if (recvFuncId != 4U) {
			sceClibPrintf("[MTP %s] Error %s(%u): Function Ids conflict! [Sent Func Id: 0x%x, Recv Func Id: 0x%x]\n",
				      "CLIENT", "MtpRpcNetRecv", 3496, 4, recvFuncId);
			ret = MTP_CLIENT_ERROR_NOT_CONNECTED;
			goto cleanup;
		}
		ret = codec.readTaggedInt(&rpcRet);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding return value failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetRecv", 3503, ret);
			goto cleanup;
		}
		if (rpcRet > 0) {
			void *arrBuf = NULL;
			SceSize arrSize = 0;
			ret = codec.readArray(&arrBuf, &arrSize);
			if (ret != 0) {
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding recv_buffer failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetRecv", 3514, ret);
			} else {
				SceSize copyLen = (len > arrSize) ? arrSize : len;
				sce_paf_memcpy(buf, arrBuf, copyLen);
				sce_paf_free(arrBuf);
			}
		}
	}

cleanup:
	self->m_contexts.Delete(handle);
	if (inBuf != NULL)
		sce_paf_free(inBuf);
	if (outBuf != NULL)
		sce_paf_free(outBuf);
	if (ret >= 0)
		return rpcRet;
	return ret;
}

/* 0x810048AE - funcId 5: MtpRpcNetSocketClose */
extern "C" int SceMtpClient_9C9883FF(MtpClient *self, int sock)
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	int handle = 0;
	int reqId;
	int rpcRet = -1;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	MtpRpcParamSerializer codec;
	void *inBuf = NULL;
	void *outBuf = NULL;
	SceSize outSize = 0;

	ret = codec.writeU32(5U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding function Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetSocketClose", 3580, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(sock);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding socket descriptor Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetSocketClose", 3586, ret);
		goto cleanup;
	}

	{
		SceSize inSize = codec.getWriteSize();
		inBuf = sce_paf_malloc(inSize);
		if (inBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = codec.copyWriteBuffer(inBuf);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec getting encoded data failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetSocketClose", 3599, ret);
			goto cleanup;
		}
		ret = mtpRpcBeginRpcNetOperation(self->m_client, &reqId, &ev, inBuf, inSize);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetSocketClose failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetSocketClose", 3606, ret);
			goto cleanup;
		}
		self->m_contexts.Set(handle, reqId);
		mtpNetSignalDataPhase(self, handle, MTP_RPC_DATA_OK);

		int waitReqId = -1;
		ret = self->m_contexts.WaitResult(self->m_client, handle, &waitReqId);
		if (ret < 0)
			goto cleanup;

		outBuf = sce_paf_malloc(1024U);
		if (outBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = mtpRpcEndRpcNetOperation(self->m_client, waitReqId, outBuf, &outSize);
		if (ret < 0) {
			if (ret != MTP_SERVICE_ERROR_8054001A)
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetSocketClose failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetSocketClose", 3633, ret);
			goto cleanup;
		}
		codec.setReadBuffer(outBuf, outSize);
		SceUInt32 recvFuncId = 0;
		ret = codec.readU32(&recvFuncId);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding function Id failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetSocketClose", 3644, ret);
			goto cleanup;
		}
		if (recvFuncId != 5U) {
			sceClibPrintf("[MTP %s] Error %s(%u): Function Ids conflict! [Sent Func Id: 0x%x, Recv Func Id: 0x%x]\n",
				      "CLIENT", "MtpRpcNetSocketClose", 3648, 5, recvFuncId);
			ret = MTP_CLIENT_ERROR_NOT_CONNECTED;
			goto cleanup;
		}
		ret = codec.readTaggedInt(&rpcRet);
		if (ret != 0)
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding return value failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetSocketClose", 3655, ret);
	}

cleanup:
	self->m_contexts.Delete(handle);
	if (inBuf != NULL)
		sce_paf_free(inBuf);
	if (outBuf != NULL)
		sce_paf_free(outBuf);
	if (ret >= 0)
		return rpcRet;
	return ret;
}

/* 0x81004B8C - funcId 6: MtpRpcNetSocketAbort */
extern "C" int SceMtpClient_06E9025A(MtpClient *self, int sock, int flags)
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	int outVal = -1;
	int ret = mtpRpcCheckAborted(self->m_client, 6, sock, flags, &outVal);
	if (ret < 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetSocketAbort failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetSocketAbort", 3688, ret);
		return ret;
	}
	return outVal;
}

/* 0x81004BFE - funcId 7: MtpRpcNetSetsockopt */
extern "C" int SceMtpClient_52167E75(MtpClient *self, int sock, int level, int optname,
				     const void *optval, SceUInt32 optlen)
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	int handle = 0;
	int reqId;
	int rpcRet = -1;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	MtpRpcParamSerializer codec;
	void *inBuf = NULL;
	void *outBuf = NULL;
	SceSize outSize = 0;

	ret = codec.writeU32(7U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding function Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetSetsockopt", 3723, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(sock);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding socket descriptor Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetSetsockopt", 3729, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(level);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding socket option level failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetSetsockopt", 3735, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(optname);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding socket option name failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetSetsockopt", 3741, ret);
		goto cleanup;
	}
	ret = codec.writeArray(2, optval, optlen);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding socket option value failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetSetsockopt", 3747, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedUInt(optlen);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding socket option value size failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetSetsockopt", 3753, ret);
		goto cleanup;
	}

	{
		SceSize inSize = codec.getWriteSize();
		inBuf = sce_paf_malloc(inSize);
		if (inBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = codec.copyWriteBuffer(inBuf);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec getting encoded data failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetSetsockopt", 3766, ret);
			goto cleanup;
		}
		ret = mtpRpcBeginRpcNetOperation(self->m_client, &reqId, &ev, inBuf, inSize);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetSetsockopt failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetSetsockopt", 3773, ret);
			goto cleanup;
		}
		self->m_contexts.Set(handle, reqId);
		mtpNetSignalDataPhase(self, handle, MTP_RPC_DATA_OK);

		int waitReqId = -1;
		ret = self->m_contexts.WaitResult(self->m_client, handle, &waitReqId);
		if (ret < 0)
			goto cleanup;

		outBuf = sce_paf_malloc(1024U);
		if (outBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = mtpRpcEndRpcNetOperation(self->m_client, waitReqId, outBuf, &outSize);
		if (ret < 0) {
			if (ret != MTP_SERVICE_ERROR_8054001A)
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetSetsockopt failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetSetsockopt", 3800, ret);
			goto cleanup;
		}
		codec.setReadBuffer(outBuf, outSize);
		SceUInt32 recvFuncId = 0;
		ret = codec.readU32(&recvFuncId);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding function Id failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetSetsockopt", 3811, ret);
			goto cleanup;
		}
		if (recvFuncId != 7U) {
			sceClibPrintf("[MTP %s] Error %s(%u): Function Ids conflict! [Sent Func Id: 0x%x, Recv Func Id: 0x%x]\n",
				      "CLIENT", "MtpRpcNetSetsockopt", 3815, 7, recvFuncId);
			ret = MTP_CLIENT_ERROR_NOT_CONNECTED;
			goto cleanup;
		}
		ret = codec.readTaggedInt(&rpcRet);
		if (ret != 0)
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding return value failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetSetsockopt", 3822, ret);
	}

cleanup:
	self->m_contexts.Delete(handle);
	if (inBuf != NULL)
		sce_paf_free(inBuf);
	if (outBuf != NULL)
		sce_paf_free(outBuf);
	if (ret >= 0)
		return rpcRet;
	return ret;
}

/* 0x81004FBA - funcId 8: MtpRpcNetGetsockopt */
extern "C" int SceMtpClient_7B0C94E5(MtpClient *self, int sock, int level, int optname,
				     void *optval, SceUInt32 *optlen)
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	int handle = 0;
	int reqId;
	int rpcRet = -1;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	MtpRpcParamSerializer codec;
	void *inBuf = NULL;
	void *outBuf = NULL;
	void *arrBuf = NULL;
	SceSize arrSize = 0;
	SceSize outSize = 0;

	ret = codec.writeU32(8U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding function Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetGetsockopt", 3871, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(sock);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding socket descriptor Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetGetsockopt", 3877, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(level);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding socket option level failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetGetsockopt", 3883, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(optname);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding socket option name failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetGetsockopt", 3889, ret);
		goto cleanup;
	}

	{
		SceSize inSize = codec.getWriteSize();
		inBuf = sce_paf_malloc(inSize);
		if (inBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = codec.copyWriteBuffer(inBuf);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec getting encoded data failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetGetsockopt", 3902, ret);
			goto cleanup;
		}
		ret = mtpRpcBeginRpcNetOperation(self->m_client, &reqId, &ev, inBuf, inSize);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetGetsockopt failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetGetsockopt", 3909, ret);
			goto cleanup;
		}
		self->m_contexts.Set(handle, reqId);
		mtpNetSignalDataPhase(self, handle, MTP_RPC_DATA_OK);

		int waitReqId = -1;
		ret = self->m_contexts.WaitResult(self->m_client, handle, &waitReqId);
		if (ret < 0)
			goto cleanup;

		outBuf = sce_paf_malloc(1024U);
		if (outBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = mtpRpcEndRpcNetOperation(self->m_client, waitReqId, outBuf, &outSize);
		if (ret < 0) {
			if (ret != MTP_SERVICE_ERROR_8054001A)
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetGetsockopt failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetGetsockopt", 3936, ret);
			goto cleanup;
		}
		codec.setReadBuffer(outBuf, outSize);
		SceUInt32 recvFuncId = 0;
		ret = codec.readU32(&recvFuncId);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding function Id failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetGetsockopt", 3947, ret);
			goto cleanup;
		}
		if (recvFuncId != 8U) {
			sceClibPrintf("[MTP %s] Error %s(%u): Function Ids conflict! [Sent Func Id: 0x%x, Recv Func Id: 0x%x]\n",
				      "CLIENT", "MtpRpcNetGetsockopt", 3951, 8, recvFuncId);
			ret = MTP_CLIENT_ERROR_NOT_CONNECTED;
			goto cleanup;
		}
		ret = codec.readTaggedInt(&rpcRet);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding return value failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetGetsockopt", 3958, ret);
			goto cleanup;
		}
		if (rpcRet >= 0) {
			ret = codec.readArray(&arrBuf, &arrSize);
			if (ret != 0) {
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding socket option value failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetGetsockopt", 3967, ret);
				goto cleanup;
			}
			int sizeRet = codec.readTaggedUInt(optlen);
			if (sizeRet != 0) {
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding socket option value size failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetGetsockopt", 3973, sizeRet);
				ret = sizeRet;
				goto cleanup;
			}
			if (optlen != NULL && *optlen != arrSize) {
				sceClibPrintf("[MTP %s] Error %s(%u): Socket option value sizes are different! "
					      "[Socket option value size: 0x%x, Socket option value header size: 0x%x]\n",
					      "CLIENT", "MtpRpcNetGetsockopt", 3977, *optlen, arrSize);
				ret = MTP_CLIENT_ERROR_NOT_CONNECTED;
				goto cleanup;
			}
			if (optval != NULL && arrBuf != NULL)
				sce_paf_memcpy(optval, arrBuf, arrSize);
		}
	}

cleanup:
	self->m_contexts.Delete(handle);
	if (inBuf != NULL)
		sce_paf_free(inBuf);
	if (outBuf != NULL)
		sce_paf_free(outBuf);
	if (arrBuf != NULL)
		sce_paf_free(arrBuf);
	if (ret >= 0)
		return rpcRet;
	return ret;
}

/* 0x810053DA - funcId 9: MtpRpcNetResolverCreate */
extern "C" int SceMtpClient_CCB7C9B5(MtpClient *self, const char *name, const void *param,
				     int flags)
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	int handle = 0;
	int reqId;
	int rpcRet = -1;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	MtpRpcParamSerializer codec;
	void *inBuf = NULL;
	void *outBuf = NULL;
	SceSize outSize = 0;

	ret = codec.writeU32(9U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding function Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetResolverCreate", 4039, ret);
		goto cleanup;
	}
	if (name != NULL)
		ret = codec.writeArray(2, name, sce_paf_strlen(name) + 1U);
	else
		ret = codec.writeArray(2, NULL, 0U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding ResolverCreate name failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetResolverCreate", 4049, ret);
		goto cleanup;
	}
	ret = codec.writeArray(2, param, 12U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding ResolverCreate ResolverParam failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetResolverCreate", 4055, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(flags);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding ResolverCreate flags failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetResolverCreate", 4061, ret);
		goto cleanup;
	}

	{
		SceSize inSize = codec.getWriteSize();
		inBuf = sce_paf_malloc(inSize);
		if (inBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = codec.copyWriteBuffer(inBuf);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec getting encoded data failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetResolverCreate", 4074, ret);
			goto cleanup;
		}
		ret = mtpRpcBeginRpcNetOperation(self->m_client, &reqId, &ev, inBuf, inSize);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetResolverCreate failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetResolverCreate", 4081, ret);
			goto cleanup;
		}
		self->m_contexts.Set(handle, reqId);
		mtpNetSignalDataPhase(self, handle, MTP_RPC_DATA_OK);

		int waitReqId = -1;
		ret = self->m_contexts.WaitResult(self->m_client, handle, &waitReqId);
		if (ret < 0)
			goto cleanup;

		outBuf = sce_paf_malloc(1024U);
		if (outBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = mtpRpcEndRpcNetOperation(self->m_client, waitReqId, outBuf, &outSize);
		if (ret < 0) {
			if (ret != MTP_SERVICE_ERROR_8054001A)
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetResolverCreate failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetResolverCreate", 4108, ret);
			goto cleanup;
		}
		codec.setReadBuffer(outBuf, outSize);
		SceUInt32 recvFuncId = 0;
		ret = codec.readU32(&recvFuncId);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding function Id failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetResolverCreate", 4119, ret);
			goto cleanup;
		}
		if (recvFuncId != 9U) {
			sceClibPrintf("[MTP %s] Error %s(%u): Function Ids conflict! [Sent Func Id: 0x%x, Recv Func Id: 0x%x]\n",
				      "CLIENT", "MtpRpcNetResolverCreate", 4123, 9, recvFuncId);
			ret = MTP_CLIENT_ERROR_NOT_CONNECTED;
			goto cleanup;
		}
		ret = codec.readTaggedInt(&rpcRet);
		if (ret != 0)
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding return value failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetResolverCreate", 4130, ret);
	}

cleanup:
	self->m_contexts.Delete(handle);
	if (inBuf != NULL)
		sce_paf_free(inBuf);
	if (outBuf != NULL)
		sce_paf_free(outBuf);
	if (ret >= 0)
		return rpcRet;
	return ret;
}

/* 0x8100574A - funcId 10: MtpRpcNetResolverDestroy */
extern "C" int SceMtpClient_4CDABD3F(MtpClient *self, int rid)
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	int handle = 0;
	int reqId;
	int rpcRet = -1;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	MtpRpcParamSerializer codec;
	void *inBuf = NULL;
	void *outBuf = NULL;
	SceSize outSize = 0;

	ret = codec.writeU32(10U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding function Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetResolverDestroy", 4177, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(rid);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding socket descriptor Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetResolverDestroy", 4183, ret);
		goto cleanup;
	}

	{
		SceSize inSize = codec.getWriteSize();
		inBuf = sce_paf_malloc(inSize);
		if (inBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = codec.copyWriteBuffer(inBuf);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec getting encoded data failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetResolverDestroy", 4196, ret);
			goto cleanup;
		}
		ret = mtpRpcBeginRpcNetOperation(self->m_client, &reqId, &ev, inBuf, inSize);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetResolverDestroy failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetResolverDestroy", 4203, ret);
			goto cleanup;
		}
		self->m_contexts.Set(handle, reqId);
		mtpNetSignalDataPhase(self, handle, MTP_RPC_DATA_OK);

		int waitReqId = -1;
		ret = self->m_contexts.WaitResult(self->m_client, handle, &waitReqId);
		if (ret < 0)
			goto cleanup;

		outBuf = sce_paf_malloc(1024U);
		if (outBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = mtpRpcEndRpcNetOperation(self->m_client, waitReqId, outBuf, &outSize);
		if (ret < 0) {
			if (ret != MTP_SERVICE_ERROR_8054001A)
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetResolverDestroy failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetResolverDestroy", 4230, ret);
			goto cleanup;
		}
		codec.setReadBuffer(outBuf, outSize);
		SceUInt32 recvFuncId = 0;
		ret = codec.readU32(&recvFuncId);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding function Id failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetResolverDestroy", 4241, ret);
			goto cleanup;
		}
		if (recvFuncId != 10U) {
			sceClibPrintf("[MTP %s] Error %s(%u): Function Ids conflict! [Sent Func Id: 0x%x, Recv Func Id: 0x%x]\n",
				      "CLIENT", "MtpRpcNetResolverDestroy", 4245, 10, recvFuncId);
			ret = MTP_CLIENT_ERROR_NOT_CONNECTED;
			goto cleanup;
		}
		ret = codec.readTaggedInt(&rpcRet);
		if (ret != 0)
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding return value failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetResolverDestroy", 4252, ret);
	}

cleanup:
	self->m_contexts.Delete(handle);
	if (inBuf != NULL)
		sce_paf_free(inBuf);
	if (outBuf != NULL)
		sce_paf_free(outBuf);
	self->m_requests.erase(rid);
	if (ret >= 0)
		return rpcRet;
	return ret;
}

/* 0x81005A78 - funcId 11: MtpRpcNetResolverStartNtoa */
extern "C" int SceMtpClient_F28AF4A1(MtpClient *self, int rid, const char *hostname,
				     SceUInt32 *addr, int timeout, int retry, int flags)
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	int handle = 0;
	int reqId;
	int rpcRet = -1;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	MtpRpcParamSerializer codec;
	void *inBuf = NULL;
	void *outBuf = NULL;
	SceSize outSize = 0;

	ret = codec.writeU32(11U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding function Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetResolverStartNtoa", 4301, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(rid);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding ResolverStartNtoa id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetResolverStartNtoa", 4307, ret);
		goto cleanup;
	}
	ret = codec.writeArray(2, hostname, sce_paf_strlen(hostname) + 1U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding ResolverStartNtoa hostname failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetResolverStartNtoa", 4313, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(timeout);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding ResolverStartNtoa timeout failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetResolverStartNtoa", 4318, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(retry);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding ResolverStartNtoa retry failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetResolverStartNtoa", 4324, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(flags);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding ResolverStartNtoa flags failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetResolverStartNtoa", 4330, ret);
		goto cleanup;
	}

	{
		SceSize inSize = codec.getWriteSize();
		inBuf = sce_paf_malloc(inSize);
		if (inBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = codec.copyWriteBuffer(inBuf);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec getting encoded data failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetResolverStartNtoa", 4343, ret);
			goto cleanup;
		}
		ret = mtpRpcBeginRpcNetOperation(self->m_client, &reqId, &ev, inBuf, inSize);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetResolverStartNtoa failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetResolverStartNtoa", 4350, ret);
			goto cleanup;
		}
		self->m_contexts.Set(handle, reqId);
		mtpNetSignalDataPhase(self, handle, MTP_RPC_DATA_OK);

		int waitReqId = -1;
		ret = self->m_contexts.WaitResult(self->m_client, handle, &waitReqId);
		if (ret < 0)
			goto cleanup;

		outBuf = sce_paf_malloc(1024U);
		if (outBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = mtpRpcEndRpcNetOperation(self->m_client, waitReqId, outBuf, &outSize);
		if (ret < 0) {
			if (ret != MTP_SERVICE_ERROR_8054001A)
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetResolverStartNtoa failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetResolverStartNtoa", 4377, ret);
			goto cleanup;
		}
		codec.setReadBuffer(outBuf, outSize);
		SceUInt32 recvFuncId = 0;
		ret = codec.readU32(&recvFuncId);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding function Id failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetResolverStartNtoa", 4388, ret);
			goto cleanup;
		}
		if (recvFuncId != 11U) {
			sceClibPrintf("[MTP %s] Error %s(%u): Function Ids conflict! [Sent Func Id: 0x%x, Recv Func Id: 0x%x]\n",
				      "CLIENT", "MtpRpcNetResolverStartNtoa", 4392, 11, recvFuncId);
			ret = MTP_CLIENT_ERROR_NOT_CONNECTED;
			goto cleanup;
		}
		ret = codec.readTaggedInt(&rpcRet);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding return value failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetResolverStartNtoa", 4399, ret);
			goto cleanup;
		}
		if (rpcRet >= 0) {
			*addr = 0U;
			if (flags == 0) {
				ret = codec.readTaggedUInt(addr);
				if (ret != 0)
					sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding host address failed: 0x%x\n",
						      "CLIENT", "MtpRpcNetResolverStartNtoa", 4412, ret);
			} else if (flags == 1) {
				self->m_requests.insert(paf::pair<int, int>(
					rid, reinterpret_cast<int>(addr)));
			}
		}
	}

cleanup:
	self->m_contexts.Delete(handle);
	if (inBuf != NULL)
		sce_paf_free(inBuf);
	if (outBuf != NULL)
		sce_paf_free(outBuf);
	if (ret >= 0)
		return rpcRet;
	return ret;
}

/* 0x81005EAC - funcId 12: MtpRpcNetResolverGetError */
extern "C" int SceMtpClient_16C26F25(MtpClient *self, int rid, int *outErr)
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	int handle = 0;
	int reqId;
	int rpcRet = -1;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	MtpRpcParamSerializer codec;
	void *inBuf = NULL;
	void *outBuf = NULL;
	SceSize outSize = 0;

	ret = codec.writeU32(12U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding function Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetResolverGetError", 4462, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(rid);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding ResolverGetError resolver id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetResolverGetError", 4468, ret);
		goto cleanup;
	}

	{
		SceSize inSize = codec.getWriteSize();
		inBuf = sce_paf_malloc(inSize);
		if (inBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = codec.copyWriteBuffer(inBuf);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec getting encoded data failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetResolverGetError", 4481, ret);
			goto cleanup;
		}
		ret = mtpRpcBeginRpcNetOperation(self->m_client, &reqId, &ev, inBuf, inSize);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetResolverGetError failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetResolverGetError", 4488, ret);
			goto cleanup;
		}
		self->m_contexts.Set(handle, reqId);
		mtpNetSignalDataPhase(self, handle, MTP_RPC_DATA_OK);

		int waitReqId = -1;
		ret = self->m_contexts.WaitResult(self->m_client, handle, &waitReqId);
		if (ret < 0)
			goto cleanup;

		outBuf = sce_paf_malloc(1024U);
		if (outBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = mtpRpcEndRpcNetOperation(self->m_client, waitReqId, outBuf, &outSize);
		if (ret < 0) {
			if (ret != MTP_SERVICE_ERROR_8054001A)
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetResolverGetError failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetResolverGetError", 4515, ret);
			goto cleanup;
		}
		codec.setReadBuffer(outBuf, outSize);
		SceUInt32 recvFuncId = 0;
		ret = codec.readU32(&recvFuncId);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding function Id failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetResolverGetError", 4526, ret);
			goto cleanup;
		}
		if (recvFuncId != 12U) {
			sceClibPrintf("[MTP %s] Error %s(%u): Function Ids conflict! [Sent Func Id: 0x%x, Recv Func Id: 0x%x]\n",
				      "CLIENT", "MtpRpcNetResolverGetError", 4530, 12, recvFuncId);
			ret = MTP_CLIENT_ERROR_NOT_CONNECTED;
			goto cleanup;
		}
		ret = codec.readTaggedInt(&rpcRet);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding return value failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetResolverGetError", 4537, ret);
			goto cleanup;
		}
		if (rpcRet >= 0) {
			ret = codec.readTaggedInt(outErr);
			if (ret != 0)
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding resolver get error result failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetResolverGetError", 4546, ret);
		}
	}

cleanup:
	self->m_contexts.Delete(handle);
	if (inBuf != NULL)
		sce_paf_free(inBuf);
	if (outBuf != NULL)
		sce_paf_free(outBuf);
	if (ret >= 0)
		return rpcRet;
	return ret;
}

/* 0x810061C4 - funcId 13: MtpRpcNetResolverAbort */
extern "C" int SceMtpClient_14D0CACF(MtpClient *self, int rid, int flags)
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	int outVal = -1;
	int ret = mtpRpcCheckAborted(self->m_client, 13, rid, flags, &outVal);
	if (ret < 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetResolverAbort failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetResolverAbort", 4579, ret);
		return ret;
	}
	return outVal;
}

/* 0x81006236 - funcId 14: MtpRpcNetEpollCreate */
extern "C" int SceMtpClient_0F39461E(MtpClient *self, const char *name, int flags)
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	int handle = 0;
	int reqId;
	int rpcRet = -1;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	MtpRpcParamSerializer codec;
	void *inBuf = NULL;
	void *outBuf = NULL;
	SceSize outSize = 0;

	ret = codec.writeU32(14U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding function Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetEpollCreate", 4620, ret);
		goto cleanup;
	}
	if (name != NULL)
		ret = codec.writeArray(2, name, sce_paf_strlen(name) + 1U);
	else
		ret = codec.writeArray(2, NULL, 0U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding Epoll name failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetEpollCreate", 4630, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(flags);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding Epoll flags failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetEpollCreate", 4636, ret);
		goto cleanup;
	}

	{
		SceSize inSize = codec.getWriteSize();
		inBuf = sce_paf_malloc(inSize);
		if (inBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = codec.copyWriteBuffer(inBuf);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec getting encoded data failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetEpollCreate", 4649, ret);
			goto cleanup;
		}
		ret = mtpRpcBeginRpcNetOperation(self->m_client, &reqId, &ev, inBuf, inSize);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetEpollCreate failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetEpollCreate", 4656, ret);
			goto cleanup;
		}
		self->m_contexts.Set(handle, reqId);
		mtpNetSignalDataPhase(self, handle, MTP_RPC_DATA_OK);

		int waitReqId = -1;
		ret = self->m_contexts.WaitResult(self->m_client, handle, &waitReqId);
		if (ret < 0)
			goto cleanup;

		outBuf = sce_paf_malloc(1024U);
		if (outBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = mtpRpcEndRpcNetOperation(self->m_client, waitReqId, outBuf, &outSize);
		if (ret < 0) {
			if (ret != MTP_SERVICE_ERROR_8054001A)
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetEpollCreate failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetEpollCreate", 4683, ret);
			goto cleanup;
		}
		codec.setReadBuffer(outBuf, outSize);
		SceUInt32 recvFuncId = 0;
		ret = codec.readU32(&recvFuncId);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding function Id failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetEpollCreate", 4694, ret);
			goto cleanup;
		}
		if (recvFuncId != 14U) {
			sceClibPrintf("[MTP %s] Error %s(%u): Function Ids conflict! [Sent Func Id: 0x%x, Recv Func Id: 0x%x]\n",
				      "CLIENT", "MtpRpcNetEpollCreate", 4698, 14, recvFuncId);
			ret = MTP_CLIENT_ERROR_NOT_CONNECTED;
			goto cleanup;
		}
		ret = codec.readTaggedInt(&rpcRet);
		if (ret != 0)
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding return value failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetEpollCreate", 4705, ret);
	}

cleanup:
	self->m_contexts.Delete(handle);
	if (inBuf != NULL)
		sce_paf_free(inBuf);
	if (outBuf != NULL)
		sce_paf_free(outBuf);
	if (ret >= 0)
		return rpcRet;
	return ret;
}

/* 0x81006564 - funcId 15: MtpRpcNetEpollControl */
extern "C" int SceMtpClient_6B78A887(MtpClient *self, int eid, int op, int id,
				     const void *event)
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	int handle = 0;
	int reqId;
	int rpcRet = -1;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	MtpRpcParamSerializer codec;
	void *inBuf = NULL;
	void *outBuf = NULL;
	SceSize outSize = 0;

	ret = codec.writeU32(15U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding function Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetEpollControl", 4752, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(eid);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding Epoll Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetEpollControl", 4758, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(op);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding Epoll operation type failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetEpollControl", 4764, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(id);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding libnet Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetEpollControl", 4770, ret);
		goto cleanup;
	}
	ret = codec.writeArray(2, event, 32U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding Epoll event failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetEpollControl", 4776, ret);
		goto cleanup;
	}

	{
		SceSize inSize = codec.getWriteSize();
		inBuf = sce_paf_malloc(inSize);
		if (inBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = codec.copyWriteBuffer(inBuf);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec getting encoded data failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetEpollControl", 4789, ret);
			goto cleanup;
		}
		ret = mtpRpcBeginRpcNetOperation(self->m_client, &reqId, &ev, inBuf, inSize);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetEpollControl failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetEpollControl", 4796, ret);
			goto cleanup;
		}
		self->m_contexts.Set(handle, reqId);
		mtpNetSignalDataPhase(self, handle, MTP_RPC_DATA_OK);

		int waitReqId = -1;
		ret = self->m_contexts.WaitResult(self->m_client, handle, &waitReqId);
		if (ret < 0)
			goto cleanup;

		outBuf = sce_paf_malloc(1024U);
		if (outBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = mtpRpcEndRpcNetOperation(self->m_client, waitReqId, outBuf, &outSize);
		if (ret < 0) {
			if (ret != MTP_SERVICE_ERROR_8054001A)
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetEpollControl failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetEpollControl", 4823, ret);
			goto cleanup;
		}
		codec.setReadBuffer(outBuf, outSize);
		SceUInt32 recvFuncId = 0;
		ret = codec.readU32(&recvFuncId);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding function Id failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetEpollControl", 4834, ret);
			goto cleanup;
		}
		if (recvFuncId != 15U) {
			sceClibPrintf("[MTP %s] Error %s(%u): Function Ids conflict! [Sent Func Id: 0x%x, Recv Func Id: 0x%x]\n",
				      "CLIENT", "MtpRpcNetEpollControl", 4838, 15, recvFuncId);
			ret = MTP_CLIENT_ERROR_NOT_CONNECTED;
			goto cleanup;
		}
		ret = codec.readTaggedInt(&rpcRet);
		if (ret != 0)
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding return value failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetEpollControl", 4845, ret);
	}

cleanup:
	self->m_contexts.Delete(handle);
	if (inBuf != NULL)
		sce_paf_free(inBuf);
	if (outBuf != NULL)
		sce_paf_free(outBuf);
	if (ret >= 0)
		return rpcRet;
	return ret;
}

/* 0x810068E4 - funcId 16: MtpRpcNetEpollWait */
extern "C" int SceMtpClient_26C6AE43(MtpClient *self, int eid, void *events,
				     int maxevents, int timeout)
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	int handle = 0;
	int reqId;
	int rpcRet = -1;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	MtpRpcParamSerializer codec;
	void *inBuf = NULL;
	void *outBuf = NULL;
	void *arrBuf = NULL;
	SceSize arrSize = 0;
	SceSize outSize = 0;

	ret = codec.writeU32(16U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding function Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetEpollWait", 4894, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(eid);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding Epoll Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetEpollWait", 4900, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(maxevents);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding Epoll max_events failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetEpollWait", 4906, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(timeout);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding Epoll timeout failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetEpollWait", 4912, ret);
		goto cleanup;
	}

	{
		SceSize inSize = codec.getWriteSize();
		inBuf = sce_paf_malloc(inSize);
		if (inBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = codec.copyWriteBuffer(inBuf);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec getting encoded data failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetEpollWait", 4925, ret);
			goto cleanup;
		}
		ret = mtpRpcBeginRpcNetOperation(self->m_client, &reqId, &ev, inBuf, inSize);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetEpollWait failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetEpollWait", 4932, ret);
			goto cleanup;
		}
		self->m_contexts.Set(handle, reqId);
		mtpNetSignalDataPhase(self, handle, MTP_RPC_DATA_OK);

		int waitReqId = -1;
		ret = self->m_contexts.WaitResult(self->m_client, handle, &waitReqId);
		if (ret < 0)
			goto cleanup;

		outBuf = sce_paf_malloc(1024U);
		if (outBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = mtpRpcEndRpcNetOperation(self->m_client, waitReqId, outBuf, &outSize);
		if (ret < 0) {
			if (ret != MTP_SERVICE_ERROR_8054001A)
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetEpollWait failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetEpollWait", 4959, ret);
			goto cleanup;
		}
		codec.setReadBuffer(outBuf, outSize);
		SceUInt32 recvFuncId = 0;
		ret = codec.readU32(&recvFuncId);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding function Id failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetEpollWait", 4970, ret);
			goto cleanup;
		}
		if (recvFuncId != 16U) {
			sceClibPrintf("[MTP %s] Error %s(%u): Function Ids conflict! [Sent Func Id: 0x%x, Recv Func Id: 0x%x]\n",
				      "CLIENT", "MtpRpcNetEpollWait", 4974, 16, recvFuncId);
			ret = MTP_CLIENT_ERROR_NOT_CONNECTED;
			goto cleanup;
		}
		ret = codec.readTaggedInt(&rpcRet);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding return value failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetEpollWait", 4981, ret);
			goto cleanup;
		}
		if (rpcRet > 0) {
			ret = codec.readArray(&arrBuf, &arrSize);
			if (ret != 0) {
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding Epoll events failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetEpollWait", 4988, ret);
				goto cleanup;
			}
			sce_paf_memcpy(events, arrBuf, arrSize);

			SceUInt8 *evBytes = static_cast<SceUInt8 *>(events);
			int resErr = -1;
			for (int i = 0; i < rpcRet; ++i) {
				SceUInt32 evMask = *reinterpret_cast<SceUInt32 *>(evBytes + i * 32);
				if ((evMask & 0x10000U) != 0) {
					int rid = *reinterpret_cast<int *>(evBytes + i * 32 + 24);
					self->m_contexts.Delete(handle);
					ret = SceMtpClient_16C26F25(self, rid, &resErr);
					if ((resErr | ret) < 0) {
						self->m_requests.erase(rid);
					} else {
						paf::map<int, int>::iterator it =
							self->m_requests.find(rid);
						if (it != self->m_requests.end()) {
							SceUInt32 *outAddr =
								reinterpret_cast<SceUInt32 *>(it->second);
							ret = codec.readTaggedUInt(outAddr);
							if (ret != 0)
								sceClibPrintf(
									"[MTP %s] Error %s(%u): MtpRpcCodec decoding host address failed: 0x%x\n",
									"CLIENT", "MtpRpcNetEpollWait",
									5012, ret);
						}
						self->m_requests.erase(rid);
					}
					break;
				}
			}
		}
	}

cleanup:
	self->m_contexts.Delete(handle);
	if (inBuf != NULL)
		sce_paf_free(inBuf);
	if (outBuf != NULL)
		sce_paf_free(outBuf);
	if (arrBuf != NULL)
		sce_paf_free(arrBuf);
	if (ret >= 0)
		return rpcRet;
	return ret;
}

/* 0x81006E90 - funcId 17: MtpRpcNetEpollDestroy */
extern "C" int SceMtpClient_0CABBC43(MtpClient *self, int eid)
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	int handle = 0;
	int reqId;
	int rpcRet = -1;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	MtpRpcParamSerializer codec;
	void *inBuf = NULL;
	void *outBuf = NULL;
	SceSize outSize = 0;

	ret = codec.writeU32(17U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding function Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetEpollDestroy", 5065, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(eid);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding Epoll Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetEpollDestroy", 5071, ret);
		goto cleanup;
	}

	{
		SceSize inSize = codec.getWriteSize();
		inBuf = sce_paf_malloc(inSize);
		if (inBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = codec.copyWriteBuffer(inBuf);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec getting encoded data failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetEpollDestroy", 5084, ret);
			goto cleanup;
		}
		ret = mtpRpcBeginRpcNetOperation(self->m_client, &reqId, &ev, inBuf, inSize);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetEpollDestroy failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetEpollDestroy", 5091, ret);
			goto cleanup;
		}
		self->m_contexts.Set(handle, reqId);
		mtpNetSignalDataPhase(self, handle, MTP_RPC_DATA_OK);

		int waitReqId = -1;
		ret = self->m_contexts.WaitResult(self->m_client, handle, &waitReqId);
		if (ret < 0)
			goto cleanup;

		outBuf = sce_paf_malloc(1024U);
		if (outBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = mtpRpcEndRpcNetOperation(self->m_client, waitReqId, outBuf, &outSize);
		if (ret < 0) {
			if (ret != MTP_SERVICE_ERROR_8054001A)
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetEpollDestroy failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetEpollDestroy", 5118, ret);
			goto cleanup;
		}
		codec.setReadBuffer(outBuf, outSize);
		SceUInt32 recvFuncId = 0;
		ret = codec.readU32(&recvFuncId);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding function Id failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetEpollDestroy", 5129, ret);
			goto cleanup;
		}
		if (recvFuncId != 17U) {
			sceClibPrintf("[MTP %s] Error %s(%u): Function Ids conflict! [Sent Func Id: 0x%x, Recv Func Id: 0x%x]\n",
				      "CLIENT", "MtpRpcNetEpollDestroy", 5133, 17, recvFuncId);
			ret = MTP_CLIENT_ERROR_NOT_CONNECTED;
			goto cleanup;
		}
		ret = codec.readTaggedInt(&rpcRet);
		if (ret != 0)
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding return value failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetEpollDestroy", 5140, ret);
	}

cleanup:
	self->m_contexts.Delete(handle);
	if (inBuf != NULL)
		sce_paf_free(inBuf);
	if (outBuf != NULL)
		sce_paf_free(outBuf);
	if (ret >= 0)
		return rpcRet;
	return ret;
}

/* 0x8100716E - funcId 18: MtpRpcNetEpollAbort */
extern "C" int SceMtpClient_B62D1C94(MtpClient *self, int eid, int flags)
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	int outVal = -1;
	int ret = mtpRpcCheckAborted(self->m_client, 18, eid, flags, &outVal);
	if (ret < 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetEpollAbort failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetEpollAbort", 5173, ret);
		return ret;
	}
	return outVal;
}

/* 0x810071E0 - funcId 19: MtpRpcNetShutdown */
extern "C" int SceMtpClient_86B75542(MtpClient *self, int sock, int how)
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	int handle = 0;
	int reqId;
	int rpcRet = -1;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	MtpRpcParamSerializer codec;
	void *inBuf = NULL;
	void *outBuf = NULL;
	SceSize outSize = 0;

	ret = codec.writeU32(19U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding function Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetShutdown", 5208, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(sock);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding socket descriptor Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetShutdown", 5214, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(how);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding socket shutdown method failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetShutdown", 5220, ret);
		goto cleanup;
	}

	{
		SceSize inSize = codec.getWriteSize();
		inBuf = sce_paf_malloc(inSize);
		if (inBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = codec.copyWriteBuffer(inBuf);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec getting encoded data failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetShutdown", 5233, ret);
			goto cleanup;
		}
		ret = mtpRpcBeginRpcNetOperation(self->m_client, &reqId, &ev, inBuf, inSize);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetShutdown failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetShutdown", 5240, ret);
			goto cleanup;
		}
		self->m_contexts.Set(handle, reqId);
		mtpNetSignalDataPhase(self, handle, MTP_RPC_DATA_OK);

		int waitReqId = -1;
		ret = self->m_contexts.WaitResult(self->m_client, handle, &waitReqId);
		if (ret < 0)
			goto cleanup;

		outBuf = sce_paf_malloc(1024U);
		if (outBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = mtpRpcEndRpcNetOperation(self->m_client, waitReqId, outBuf, &outSize);
		if (ret < 0) {
			if (ret != MTP_SERVICE_ERROR_8054001A)
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetShutdown failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetShutdown", 5267, ret);
			goto cleanup;
		}
		codec.setReadBuffer(outBuf, outSize);
		SceUInt32 recvFuncId = 0;
		ret = codec.readU32(&recvFuncId);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding function Id failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetShutdown", 5278, ret);
			goto cleanup;
		}
		if (recvFuncId != 19U) {
			sceClibPrintf("[MTP %s] Error %s(%u): Function Ids conflict! [Sent Func Id: 0x%x, Recv Func Id: 0x%x]\n",
				      "CLIENT", "MtpRpcNetShutdown", 5282, 19, recvFuncId);
			ret = MTP_CLIENT_ERROR_NOT_CONNECTED;
			goto cleanup;
		}
		ret = codec.readTaggedInt(&rpcRet);
		if (ret != 0)
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding return value failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetShutdown", 5289, ret);
	}

cleanup:
	self->m_contexts.Delete(handle);
	if (inBuf != NULL)
		sce_paf_free(inBuf);
	if (outBuf != NULL)
		sce_paf_free(outBuf);
	if (ret >= 0)
		return rpcRet;
	return ret;
}

/* 0x810074F4 - funcId 20: MtpRpcNetGetErrorNo */
extern "C" int SceMtpClient_8760323B(MtpClient *self)
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	int handle = 0;
	int reqId;
	int rpcRet = -1;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	MtpRpcParamSerializer codec;
	void *inBuf = NULL;
	void *outBuf = NULL;
	SceSize outSize = 0;

	ret = codec.writeU32(20U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding function Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetGetErrorNo", 5336, ret);
		goto cleanup;
	}

	{
		SceSize inSize = codec.getWriteSize();
		inBuf = sce_paf_malloc(inSize);
		if (inBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = codec.copyWriteBuffer(inBuf);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec getting encoded data failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetGetErrorNo", 5349, ret);
			goto cleanup;
		}
		ret = mtpRpcBeginRpcNetOperation(self->m_client, &reqId, &ev, inBuf, inSize);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetGetErrorNo failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetGetErrorNo", 5356, ret);
			goto cleanup;
		}
		self->m_contexts.Set(handle, reqId);
		mtpNetSignalDataPhase(self, handle, MTP_RPC_DATA_OK);

		int waitReqId = -1;
		ret = self->m_contexts.WaitResult(self->m_client, handle, &waitReqId);
		if (ret < 0)
			goto cleanup;

		outBuf = sce_paf_malloc(1024U);
		if (outBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = mtpRpcEndRpcNetOperation(self->m_client, waitReqId, outBuf, &outSize);
		if (ret < 0) {
			if (ret != MTP_SERVICE_ERROR_8054001A)
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetGetErrorNo failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetGetErrorNo", 5383, ret);
			goto cleanup;
		}
		codec.setReadBuffer(outBuf, outSize);
		SceUInt32 recvFuncId = 0;
		ret = codec.readU32(&recvFuncId);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding function Id failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetGetErrorNo", 5394, ret);
			goto cleanup;
		}
		if (recvFuncId != 20U) {
			sceClibPrintf("[MTP %s] Error %s(%u): Function Ids conflict! [Sent Func Id: 0x%x, Recv Func Id: 0x%x]\n",
				      "CLIENT", "MtpRpcNetGetErrorNo", 5398, 20, recvFuncId);
			ret = MTP_CLIENT_ERROR_NOT_CONNECTED;
			goto cleanup;
		}
		ret = codec.readTaggedInt(&rpcRet);
		if (ret != 0)
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding return value failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetGetErrorNo", 5405, ret);
	}

cleanup:
	self->m_contexts.Delete(handle);
	if (inBuf != NULL)
		sce_paf_free(inBuf);
	if (outBuf != NULL)
		sce_paf_free(outBuf);
	if (ret >= 0)
		return rpcRet;
	return ret;
}

/* 0x8100779C - funcId 21: MtpRpcNetGetSockInfo */
extern "C" int SceMtpClient_D34C7B95(MtpClient *self, int sock, void *info,
				     int n, int flags)
{
	if (self->m_client == NULL)
		return MTP_CLIENT_ERROR_NOT_INITIALIZED;

	int handle = 0;
	int reqId;
	int rpcRet = -1;
	IPMI::EventFlagInfo ev;
	int ret = self->m_contexts.Create(&handle, &ev);
	if (ret < 0)
		return ret;

	MtpRpcParamSerializer codec;
	void *inBuf = NULL;
	void *outBuf = NULL;
	void *arrBuf = NULL;
	SceSize arrSize = 0;
	SceSize totalSize = 0;
	int hasInfo;

	ret = codec.writeU32(21U);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding GetSockInfo function Id failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetGetSockInfo", 5455, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(sock);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding GetSockInfo socket descriptor failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetGetSockInfo", 5461, ret);
		goto cleanup;
	}
	hasInfo = (info != NULL) ? 1 : 0;
	ret = codec.writeTaggedInt(hasInfo);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding GetSockInfo socket info pointer flag failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetGetSockInfo", 5472, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(n);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding GetSockInfo no of entries failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetGetSockInfo", 5478, ret);
		goto cleanup;
	}
	ret = codec.writeTaggedInt(flags);
	if (ret != 0) {
		sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec encoding GetSockInfo flags failed: 0x%x\n",
			      "CLIENT", "MtpRpcNetGetSockInfo", 5484, ret);
		goto cleanup;
	}

	{
		SceSize inSize = codec.getWriteSize();
		inBuf = sce_paf_malloc(inSize);
		if (inBuf == NULL) {
			ret = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
			goto cleanup;
		}
		ret = codec.copyWriteBuffer(inBuf);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec getting encoded data failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetGetSockInfo", 5497, ret);
			goto cleanup;
		}
		ret = mtpRpcBeginRpcNetOperationRecv(self->m_client, &reqId, &ev, inBuf, inSize);
		if (ret < 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetGetSockInfo failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetGetSockInfo", 5504, ret);
			goto cleanup;
		}
		self->m_contexts.Set(handle, reqId);

		SceUInt64 rem = 0;
		SceSize got = 0;
		int recvRet = SceMtpClient_C4CDB80A(self, handle, NULL, 0U, &got, &rem);
		if (recvRet != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): Error in getting the total size of data to be received: 0x%x\n",
				      "CLIENT", "MtpRpcNetGetSockInfo", 5516, recvRet);
		} else {
			totalSize = static_cast<SceSize>(rem);
			outBuf = sce_paf_malloc(totalSize);
			if (outBuf == NULL) {
				recvRet = MTP_CLIENT_ERROR_OUT_OF_MEMORY;
				sceClibPrintf("[MTP %s] Error %s(%u): No memory! ret = 0x%x\n",
					      "CLIENT", "MtpRpcNetGetSockInfo", 5524, recvRet);
			} else {
				SceUInt8 *ptr = static_cast<SceUInt8 *>(outBuf);
				while (rem != 0) {
					recvRet = SceMtpClient_C4CDB80A(self, handle, ptr, totalSize,
									&got, &rem);
					if (recvRet != 0) {
						sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetGetSockInfo RecvData failed: 0x%x\n",
							      "CLIENT", "MtpRpcNetGetSockInfo", 5532, recvRet);
						break;
					}
					ptr += got;
				}
			}
		}

		mtpNetSignalDataPhase(self, handle,
				      (recvRet != 0) ? MTP_RPC_DATA_FAIL : MTP_RPC_DATA_OK);

		int waitReqId = -1;
		ret = self->m_contexts.WaitResult(self->m_client, handle, &waitReqId);
		if (ret < 0)
			goto cleanup;

		ret = mtpRpcEndRpcNetOperationRecv(self->m_client, waitReqId);
		if (ret < 0) {
			if (ret != MTP_SERVICE_ERROR_8054001A)
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcNetGetSockInfo failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetGetSockInfo", 5558, ret);
			goto cleanup;
		}

		codec.setReadBuffer(outBuf, totalSize);
		SceUInt32 recvFuncId = 0;
		ret = codec.readU32(&recvFuncId);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding function Id failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetGetSockInfo", 5569, ret);
			goto cleanup;
		}
		if (recvFuncId != 21U) {
			sceClibPrintf("[MTP %s] Error %s(%u): Function Ids conflict! [Sent Func Id: 0x%x, Recv Func Id: 0x%x]\n",
				      "CLIENT", "MtpRpcNetGetSockInfo", 5573, 21, recvFuncId);
			ret = MTP_CLIENT_ERROR_NOT_CONNECTED;
			goto cleanup;
		}
		ret = codec.readTaggedInt(&rpcRet);
		if (ret != 0) {
			sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding return value failed: 0x%x\n",
				      "CLIENT", "MtpRpcNetGetSockInfo", 5580, ret);
			goto cleanup;
		}
		if (rpcRet >= 0 && hasInfo != 0) {
			ret = codec.readArray(&arrBuf, &arrSize);
			if (ret != 0) {
				sceClibPrintf("[MTP %s] Error %s(%u): MtpRpcCodec decoding GetSockInfo socket info failed: 0x%x\n",
					      "CLIENT", "MtpRpcNetGetSockInfo", 5590, ret);
			} else if (arrSize <= static_cast<SceSize>(108 * n)) {
				sce_paf_memcpy(info, arrBuf, arrSize);
			} else {
				sceClibPrintf("[MTP %s] Error %s(%u): Received SockInfo size [%u] exceeds allocated SockInfo size [%u] !\n",
					      "CLIENT", "MtpRpcNetGetSockInfo", 5594, arrSize, 108 * n);
			}
		}
	}

cleanup:
	self->m_contexts.Delete(handle);
	if (inBuf != NULL)
		sce_paf_free(inBuf);
	if (outBuf != NULL)
		sce_paf_free(outBuf);
	if (arrBuf != NULL)
		sce_paf_free(arrBuf);
	if (ret >= 0)
		return rpcRet;
	return ret;
}
