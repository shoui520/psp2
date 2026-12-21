/*
 * np_sns_fb_dispatch.cpp
 * BlockingIpc sync/async dispatchers and async response helpers for SceNpSnsFb
 * (3.650.011-CEX: 0x813417CC..0x81341E44).
 */
#include "np_sns_fb_internal.h"
#include <blocking_ipc/blocking_ipc_server.h>

#define NP_SNS_FB_ERR_NOT_SUPPORTED	(-2147351103)	/* 0x800205C1 */

/* Sync handlers (0x8133FB50..0x81340B9A) */
extern int npSnsFbSyncStartSession(IPMI::Session *session, const SceUInt32 *mode);
extern int npSnsFbSyncStopSession(IPMI::Session *session, const SceUInt32 *mode);
extern int npSnsFbSyncGetAccessToken(IPMI::Session *session, void *outBuf);
extern int npSnsFbSyncGetSessionInfo(IPMI::Session *session, void *outBuf);
extern int npSnsFbSyncGetShareSettings(IPMI::Session *session,
				       SceUInt32 hasTrophy, void *outTrophy,
				       SceUInt32 hasPurchase, void *outPurchase,
				       SceUInt32 hasRating, void *outRating,
				       SceUInt32 hasGameInt, void *outGameInt);
extern int npSnsFbSyncSetShareSettings(IPMI::Session *session,
				       SceUInt32 hasTrophy, SceUInt32 shareTrophy,
				       SceUInt32 hasPurchase, SceUInt32 sharePurchase,
				       SceUInt32 hasRating, SceUInt32 shareRating,
				       SceUInt32 hasGameInt, SceUInt32 gameInt);
extern int npSnsFbSyncResetAll(IPMI::Session *session);
extern int npSnsFbSyncResetSession(IPMI::Session *session);
extern int npSnsFbSyncResetShareSettings(IPMI::Session *session);
extern int npSnsFbSyncIsShareTrophyEnabled(IPMI::Session *session, void *outEnabled);
extern int npSnsFbSyncIsSharePurchaseEnabled(IPMI::Session *session, void *outEnabled);
extern int npSnsFbSyncIsShareRatingEnabled(IPMI::Session *session, void *outEnabled);

/* Async handlers (0x8133FBDE..0x813408E5) */
extern int npSnsFbAsync02(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId);
extern int npSnsFbAsync04(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
			  const void *strA, const void *strB);
extern int npSnsFbAsync06(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
			  const void *strA, const void *strB, const void *strC,
			  SceUInt32 valueLo, SceUInt32 valueHi);
extern int npSnsFbAsync08(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
			  SceUInt32 option, const void *strA, const void *strB,
			  SceUInt32 count, const void *strC,
			  SceUInt32 startIndex, SceUInt32 maxCount);
extern int npSnsFbAsync0A(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
			  SceUInt32 option, const void *strA, const void *strB,
			  SceUInt32 count);
extern int npSnsFbAsync0C(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
			  SceUInt32 option, const void *inData, const void *inStr);
extern int npSnsFbAsync0E(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
			  const void *inData, const void *inStr);
extern int npSnsFbAsync10(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
			  const void *strA, const void *strB, const void *strC);
extern int npSnsFbAsync12(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
			  const void *strA, const void *strB, const void *strC);
extern int npSnsFbAsync1E(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
			  const void *strA, const void *strB, const void *strC);
extern int npSnsFbAsync20(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
			  const void *strA, const void *strB, const void *strC);

static int sendAsync1(IPMI::Session *session, SceUInt32 methodId, SceUInt32 reqId,
		      int result, const void *data, SceSize size)
{
	IPMI::DataInfo info;
	info.pData = data;
	info.dataSize = size;
	return session->respondToAsyncMethodRequest(methodId, reqId, result, &info, 1);
}

static int sendAsync2(IPMI::Session *session, SceUInt32 methodId, SceUInt32 reqId,
		      int result, const void *statusData, SceSize statusSize,
		      const void *outData, SceSize outSize)
{
	IPMI::DataInfo info[2];
	info[0].pData = statusData;
	info[0].dataSize = statusSize;
	info[1].pData = outData;
	info[1].dataSize = outSize;
	return session->respondToAsyncMethodRequest(methodId, reqId, result, info, 2);
}

int npSnsFbReplyAsync03(IPMI::Session *session, SceUInt32 reqId, int result, const void *data)
{
	return sendAsync1(session, 0x10010003U, reqId, result, data, 12);
}

int npSnsFbReplyAsync05(IPMI::Session *session, SceUInt32 reqId, int result, const void *data)
{
	return sendAsync1(session, 0x10010005U, reqId, result, data, 4);
}

int npSnsFbReplyAsync07(IPMI::Session *session, SceUInt32 reqId, int result, const void *data)
{
	return sendAsync1(session, 0x10010007U, reqId, result, data, 8);
}

int npSnsFbReplyAsync09(IPMI::Session *session, SceUInt32 reqId, int result, const void *data)
{
	return sendAsync1(session, 0x10010009U, reqId, result, data, 8);
}

int npSnsFbReplyAsync0B(IPMI::Session *session, SceUInt32 reqId, int result, const void *data)
{
	return sendAsync1(session, 0x1001000BU, reqId, result, data, 8);
}

int npSnsFbReplyAsync0D(IPMI::Session *session, SceUInt32 reqId, int result, const void *data)
{
	return sendAsync1(session, 0x1001000DU, reqId, result, data, 0x1814);
}

int npSnsFbReplyAsync0F(IPMI::Session *session, SceUInt32 reqId, int result, const void *data)
{
	return sendAsync1(session, 0x1001000FU, reqId, result, data, 0x208);
}

int npSnsFbReplyAsync11(IPMI::Session *session, SceUInt32 reqId, int result, const void *data)
{
	return sendAsync1(session, 0x10010011U, reqId, result, data, 0x110);
}

int npSnsFbReplyAsync13(IPMI::Session *session, SceUInt32 reqId, int result, const void *data)
{
	return sendAsync1(session, 0x10010013U, reqId, result, data, 0x110);
}

int npSnsFbReplyAsync1F(IPMI::Session *session, SceUInt32 reqId, int result,
			const void *statusData, const void *outData)
{
	return sendAsync2(session, 0x1001001FU, reqId, result, statusData, 4, outData, 4);
}

int npSnsFbReplyAsync21(IPMI::Session *session, SceUInt32 reqId, int result,
			const void *statusData, const void *outData)
{
	return sendAsync2(session, 0x10010021U, reqId, result, statusData, 4, outData, 4);
}

int npSnsFbOnSyncDispatch(IPMI::Session *session, SceUInt32 methodId,
			  const IPMI::DataInfo *inList, SceUInt32 inCount,
			  IPMI::BufferInfo *outList, SceUInt32 outCount)
{
	(void)inCount;
	int ret;

	switch (methodId) {
	case 0x10010000U:
		ret = npSnsFbSyncStartSession(session, static_cast<const SceUInt32 *>(inList[0].pData));
		return session->respondToSyncMethodRequest(ret, outList, outCount);
	case 0x10010001U:
		ret = npSnsFbSyncStopSession(session, static_cast<const SceUInt32 *>(inList[0].pData));
		return session->respondToSyncMethodRequest(ret, outList, outCount);
	case 0x10010014U:
		ret = npSnsFbSyncGetAccessToken(session, outList[0].pBuffer);
		outList[0].outSize = 320;
		return session->respondToSyncMethodRequest(ret, outList, outCount);
	case 0x10010015U:
		ret = npSnsFbSyncGetSessionInfo(session, outList[0].pBuffer);
		outList[0].outSize = 205;
		return session->respondToSyncMethodRequest(ret, outList, outCount);
	case 0x10010016U: {
		const SceUInt32 *in = static_cast<const SceUInt32 *>(inList[0].pData);
		ret = npSnsFbSyncGetShareSettings(session,
						  in[0], outList[0].pBuffer,
						  in[1], outList[1].pBuffer,
						  in[2], outList[2].pBuffer,
						  in[3], outList[3].pBuffer);
		outList[0].outSize = 4;
		outList[1].outSize = 4;
		outList[2].outSize = 4;
		outList[3].outSize = 4;
		return session->respondToSyncMethodRequest(ret, outList, outCount);
	}
	case 0x10010017U: {
		const SceUInt32 *in = static_cast<const SceUInt32 *>(inList[0].pData);
		ret = npSnsFbSyncSetShareSettings(session,
						  in[0], in[1],
						  in[2], in[3],
						  in[4], in[5],
						  in[6], in[7]);
		return session->respondToSyncMethodRequest(ret, outList, outCount);
	}
	case 0x10010018U:
		ret = npSnsFbSyncResetAll(session);
		return session->respondToSyncMethodRequest(ret, outList, outCount);
	case 0x10010019U:
		ret = npSnsFbSyncResetSession(session);
		return session->respondToSyncMethodRequest(ret, outList, outCount);
	case 0x1001001AU:
		ret = npSnsFbSyncResetShareSettings(session);
		return session->respondToSyncMethodRequest(ret, outList, outCount);
	case 0x1001001BU:
		ret = npSnsFbSyncIsShareTrophyEnabled(session, outList[0].pBuffer);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(ret, outList, outCount);
	case 0x1001001CU:
		ret = npSnsFbSyncIsSharePurchaseEnabled(session, outList[0].pBuffer);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(ret, outList, outCount);
	case 0x1001001DU:
		ret = npSnsFbSyncIsShareRatingEnabled(session, outList[0].pBuffer);
		outList[0].outSize = 4;
		return session->respondToSyncMethodRequest(ret, outList, outCount);
	default:
		return NP_SNS_FB_ERR_NOT_SUPPORTED;
	}
}

int npSnsFbOnAsyncDispatch(IPMI::Session *session, SceUInt32 requestId,
			   SceUInt32 methodId, const IPMI::DataInfo *inList,
			   SceUInt32 inCount)
{
	(void)inCount;
	const SceUInt32 *inHeader = static_cast<const SceUInt32 *>(inList[0].pData);

	switch (methodId) {
	case 0x10010002U:
		return npSnsFbAsync02(session, requestId, inHeader[0]);
	case 0x10010004U:
		return npSnsFbAsync04(session, requestId, inHeader[0], inList[1].pData, inList[2].pData);
	case 0x10010006U:
		return npSnsFbAsync06(session, requestId, inHeader[0], inList[1].pData, inList[2].pData,
				      inList[3].pData, inHeader[2], inHeader[3]);
	case 0x10010008U:
		return npSnsFbAsync08(session, requestId, inHeader[0], inHeader[1], inList[1].pData,
				      inList[2].pData, inHeader[2], inList[3].pData, inHeader[3], inHeader[4]);
	case 0x1001000AU:
		return npSnsFbAsync0A(session, requestId, inHeader[0], inHeader[1], inList[1].pData,
				      inList[2].pData, inHeader[2]);
	case 0x1001000CU:
		return npSnsFbAsync0C(session, requestId, inHeader[0], inHeader[1], inList[1].pData,
				      inList[2].pData);
	case 0x1001000EU:
		return npSnsFbAsync0E(session, requestId, inHeader[0], inList[1].pData, inList[2].pData);
	case 0x10010010U:
		return npSnsFbAsync10(session, requestId, inHeader[0], inList[1].pData, inList[2].pData,
				      inList[3].pData);
	case 0x10010012U:
		return npSnsFbAsync12(session, requestId, inHeader[0], inList[1].pData, inList[2].pData,
				      inList[3].pData);
	case 0x1001001EU:
		return npSnsFbAsync1E(session, requestId, inHeader[0], inList[1].pData, inList[2].pData,
				      inList[3].pData);
	case 0x10010020U:
		return npSnsFbAsync20(session, requestId, inHeader[0], inList[1].pData, inList[2].pData,
				      inList[3].pData);
	default:
		return NP_SNS_FB_ERR_NOT_SUPPORTED;
	}
}
