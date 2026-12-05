/*
 * SceTwitterDialogPlugin: SceShellSvc AppInfo low-level IPMI async RPC marshalling.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include "tw_appinfo.h"

namespace {

struct IpmiAsyncClient {
	typedef SceInt32 (*TryInvokeAsyncFn)(void *client, SceUInt32 methodId,
					     const TwShellSvcIpcBuf *inBufs, SceUInt32 inCount,
					     SceInt32 *outReqId, const TwAppInfoEventFlag *evf,
					     SceInt32 flags);
	typedef SceInt32 (*TryGetResultFn)(void *client, SceUInt32 methodId, SceInt32 reqId,
					   SceInt32 *outResult, TwShellSvcOutBuf *outBufs,
					   SceUInt32 outCount);

	void **vtable;

	SceInt32 InvokeAsync(SceUInt32 methodId, const TwShellSvcIpcBuf *inBufs, SceUInt32 inCount,
			     SceInt32 *outReqId, const TwAppInfoEventFlag *evf, SceInt32 flags)
	{
		TryInvokeAsyncFn fn = (TryInvokeAsyncFn)vtable[7];

		return fn(this, methodId, inBufs, inCount, outReqId, evf, flags);
	}

	SceInt32 GetResult(SceUInt32 methodId, SceInt32 reqId, SceInt32 *outResult,
			   TwShellSvcOutBuf *outBufs, SceUInt32 outCount)
	{
		TryGetResultFn fn = (TryGetResultFn)vtable[9];

		return fn(this, methodId, reqId, outResult, outBufs, outCount);
	}
};

struct AppInfoSetHeader {
	SceUInt32 keyId;
	SceInt32 type;
	SceInt64 intVal;
	SceUInt64 reserved;
};

static SceSize StrLenPlusNull(const char *s)
{
	SceSize len = 0;

	while (s[len] != '\0')
		++len;
	return len + 1;
}

} /* namespace */

SceInt32 TwAppInfoIpcGetBegin(void *clientPtr, SceInt32 *outReqId, const TwAppInfoEventFlag *evf,
			      const char *titleId, SceUInt32 keyId)
{
	IpmiAsyncClient *client = (IpmiAsyncClient *)clientPtr;
	SceUInt32 keyBuf = keyId;
	TwShellSvcIpcBuf inBufs[2];

	inBufs[0].data = &keyBuf;
	inBufs[0].size = sizeof(keyBuf);
	inBufs[1].data = titleId;
	inBufs[1].size = StrLenPlusNull(titleId);
	return client->InvokeAsync(0x90000U, inBufs, 2, outReqId, evf, 0);
}

SceInt32 TwAppInfoIpcGetEnd(void *clientPtr, SceInt32 reqId, SceInt32 *outType,
			    SceInt64 *outIntVal, char *outStrBuf)
{
	IpmiAsyncClient *client = (IpmiAsyncClient *)clientPtr;
	SceInt32 result = 0;
	TwShellSvcOutBuf outBufs[3];

	outBufs[0].data = outType;
	outBufs[0].size = sizeof(SceInt32);
	outBufs[0].outSize = 0;
	outBufs[1].data = outIntVal;
	outBufs[1].size = sizeof(SceInt64);
	outBufs[1].outSize = 0;
	outBufs[2].data = outStrBuf;
	outBufs[2].size = 2048;
	outBufs[2].outSize = 0;

	SceInt32 ret = client->GetResult(0x90001U, reqId, &result, outBufs, 3);

	if (ret == 0)
		ret = result;
	return ret;
}

SceInt32 TwAppInfoIpcSetBegin(void *clientPtr, SceInt32 *outReqId, const TwAppInfoEventFlag *evf,
			      const char *titleId, SceUInt32 keyId, SceInt32 type,
			      SceInt64 intVal, const char *strVal)
{
	IpmiAsyncClient *client = (IpmiAsyncClient *)clientPtr;
	AppInfoSetHeader hdr;
	TwShellSvcIpcBuf inBufs[3];

	hdr.keyId = keyId;
	hdr.type = type;
	hdr.intVal = intVal;
	hdr.reserved = 0;

	inBufs[0].data = &hdr;
	inBufs[0].size = sizeof(hdr);
	inBufs[1].data = titleId;
	inBufs[1].size = StrLenPlusNull(titleId);
	inBufs[2].data = strVal;
	inBufs[2].size = StrLenPlusNull(strVal);
	return client->InvokeAsync(0x90004U, inBufs, 3, outReqId, evf, 0);
}

SceInt32 TwAppInfoIpcSetEnd(void *clientPtr, SceInt32 reqId)
{
	IpmiAsyncClient *client = (IpmiAsyncClient *)clientPtr;
	SceInt32 result = 0;
	SceInt32 ret = client->GetResult(0x90005U, reqId, &result, NULL, 0);

	if (ret == 0)
		ret = result;
	return ret;
}
