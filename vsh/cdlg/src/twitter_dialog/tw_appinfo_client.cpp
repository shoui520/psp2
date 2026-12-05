/*
 * SceTwitterDialogPlugin: SceShellSvc AppInfo high-level get/set client.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <buffer/buffer.h>
#include "tw_appinfo.h"

extern "C" {
void *SceShellSvc_B31E7F1C(void);
void SceShellSvc_A0B067AC(TwAppInfoEventFlag *evf, SceInt32 flag);
SceInt32 SceShellSvc_8D4F9F2E(SceInt32 flag, SceInt32 arg);
}

using namespace paf;

static const char s_emptyAppInfoStr[] = "";

__attribute__((noinline)) SceInt32 TwAppInfoSetValueImpl(const string &titleId, SceUInt32 keyId,
							 const TwAppInfoValue &value, SceInt32 flag)
{
	(void)flag;
	SceInt32 reqId = -1;
	TwAppInfoEventFlag evf;
	void *client = SceShellSvc_B31E7F1C();

	SceShellSvc_A0B067AC(&evf, 2);

	SceInt64 intVal = (value.type == 0) ? value.data.intVal : 0;
	const char *strVal = (value.type == 1 && value.data.strVal != NULL)
				     ? value.data.strVal->c_str()
				     : s_emptyAppInfoStr;
	SceInt32 ret = TwAppInfoIpcSetBegin(client, &reqId, &evf, titleId.c_str(), keyId,
					    value.type, intVal, strVal);

	if (ret == 0) {
		ret = SceShellSvc_8D4F9F2E(2, 0);
		if (ret == 0)
			ret = TwAppInfoIpcSetEnd(SceShellSvc_B31E7F1C(), reqId);
	}
	return ret;
}

SceInt32 TwAppInfoSetValue(const string &titleId, SceUInt32 keyId,
			   const TwAppInfoValue &value)
{
	return TwAppInfoSetValueImpl(titleId, keyId, value, 1);
}

SceInt32 TwAppInfoGetValue(const string &titleId, SceUInt32 keyId,
			   TwAppInfoValue &outValue)
{
	SceInt32 reqId = -1;
	SceInt32 valType = 0;
	SceInt64 intVal = 0;
	TwAppInfoEventFlag evf;
	common::SharedPtr<MallocBuffer> strBuf = MallocBuffer::Allocate(2049);
	char *bufPtr = (char *)strBuf->GetAddr();

	bufPtr[2048] = '\0';

	void *client = SceShellSvc_B31E7F1C();

	SceShellSvc_A0B067AC(&evf, 2);

	SceInt32 ret = TwAppInfoIpcGetBegin(client, &reqId, &evf, titleId.c_str(), keyId);

	if (ret == 0) {
		ret = SceShellSvc_8D4F9F2E(2, 0);
		if (ret == 0) {
			ret = TwAppInfoIpcGetEnd(SceShellSvc_B31E7F1C(), reqId, &valType, &intVal,
						 bufPtr);
			if (ret == 0) {
				if (valType == 0) {
					outValue.Clear();
					outValue.data.intVal = intVal;
					outValue.type = 0;
				} else if (valType == 1) {
					if (outValue.type == 1 && outValue.data.strVal != NULL) {
						outValue.data.strVal->assign(
							bufPtr, sce_paf_strlen(bufPtr));
					} else {
						string *s = new string();

						if (s != NULL)
							s->assign(bufPtr, sce_paf_strlen(bufPtr));
						outValue.data.strVal = s;
					}
					outValue.type = 1;
				}
			}
		}
	}
	return ret;
}
