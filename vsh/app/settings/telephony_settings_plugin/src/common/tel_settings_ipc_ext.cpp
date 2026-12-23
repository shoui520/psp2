#include "tel_settings_ipc_ext.h"

#include <stddef.h>
#include <std/string.h>
#include <ipmi/client.h>

extern "C" IPMI::Client *SceShellSvc_B31E7F1C(void);

namespace {

enum {
	TELEPHONY_METHOD_SET_FLIGHT_MODE = 0x050006,
	TELEPHONY_METHOD_CHANGE_SMS_MESSAGE_STATUS = 0x050017,
	TELEPHONY_METHOD_GET_COM_FIRM_REV = 0x050054,
	TELEPHONY_ERROR_INVALID_POINTER = (int)0x80102809
};

struct ChangeSmsMessageStatusReq {
	SceUInt64 messageId;
	int status;
	int reserved;
};

__attribute__((noinline)) int invokeSetFlightMode(IPMI::Client *client, const void *header,
						  int enable)
{
	int result = 0;
	int val = enable;
	IPMI::DataInfo in[2];
	in[0].pData = &val;
	in[0].dataSize = sizeof(val);
	in[1].pData = header;
	in[1].dataSize = 8;

	int err = client->invokeSyncMethod(TELEPHONY_METHOD_SET_FLIGHT_MODE, in, 2, &result,
					   NULL, 0);
	return (err == 0) ? result : err;
}

__attribute__((noinline)) int invokeChangeSmsMessageStatus(IPMI::Client *client,
							   const void *header,
							   SceUInt64 messageId, int status)
{
	int result = 0;
	ChangeSmsMessageStatusReq req;
	req.messageId = messageId;
	req.status = status;

	IPMI::DataInfo in[2];
	in[0].pData = &req;
	in[0].dataSize = sizeof(req);
	in[1].pData = header;
	in[1].dataSize = 8;

	int err = client->invokeSyncMethod(TELEPHONY_METHOD_CHANGE_SMS_MESSAGE_STATUS, in, 2,
					   &result, NULL, 0);
	return (err == 0) ? result : err;
}

__attribute__((noinline)) int invokeGetComFirmRev(IPMI::Client *client, const void *header,
						  void *rev)
{
	int result = 0;
	IPMI::DataInfo in;
	in.pData = header;
	in.dataSize = 8;

	IPMI::BufferInfo out;
	out.pBuffer = rev;
	out.bufferSize = 33;

	int err = client->invokeSyncMethod(TELEPHONY_METHOD_GET_COM_FIRM_REV, &in, 1, &result,
					   &out, 1);
	return (err == 0) ? result : err;
}

} // namespace

int sceTelephonyInternalSetFlightMode(int enable)
{
	SceUInt8 header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeSetFlightMode(SceShellSvc_B31E7F1C(), header, enable);
}

int sceTelephonyInternalChangeSmsMessageStatus(SceUInt64 messageId, int status)
{
	SceUInt8 header[8];
	sce_paf_memset(header, 0, sizeof(header));
	return invokeChangeSmsMessageStatus(SceShellSvc_B31E7F1C(), header, messageId, status);
}

int sceTelephonyInternalGetComFirmRev(char *rev)
{
	if (rev == NULL)
		return TELEPHONY_ERROR_INVALID_POINTER;
	SceUInt8 header[8];
	sce_paf_memset(header, 0, sizeof(header));
	int ret = invokeGetComFirmRev(SceShellSvc_B31E7F1C(), header, rev);
	if (ret != 0)
		sce_paf_memset(rev, 0, 33);
	return ret;
}
