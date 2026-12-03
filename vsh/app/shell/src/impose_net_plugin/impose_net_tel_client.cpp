/*
 * SceImposeNet (vs0:vsh/shell/impose_net_plugin.suprx):
 * SceTelephony IPMI client helpers (0x050004 GetGeneralLogicState,
 * 0x050009 GetEnableWwan).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/map>
#include <thread/thread.h>
#include <ipmi/client.h>
#include "impose_net_plugin.h"

extern "C" {
IPMI::Client *SceShellSvc_B31E7F1C(void);
}

namespace {

static const int32_t kTelErrInvalidPointer = (int32_t)0x80102809; /* -2146424823 */

typedef void (*TelGeneralEventCb)(int32_t, void *);
typedef void (*TelSmsEventCb)(int32_t, int32_t, void *);

static paf::thread::Mutex s_clientMutex("SceTelephonyClientMutex", 0);
static paf::map<int32_t, TelGeneralEventCb> s_generalEventCallbacks;
static paf::map<int32_t, TelSmsEventCb> s_smsEventCallbacks;

static __attribute__((noinline)) int32_t telInvokeGetGeneralLogicState(
	IPMI::Client *client, const void *headerBuf, int32_t *outState)
{
	int32_t retVal = 0;
	IPMI::DataInfo inInfo;

	inInfo.pData = headerBuf;
	inInfo.dataSize = 8;

	IPMI::BufferInfo outInfo;

	outInfo.pBuffer = outState;
	outInfo.bufferSize = sizeof(int32_t);
	outInfo.outSize = 0;

	int32_t err = client->invokeSyncMethod(0x050004, &inInfo, 1, &retVal, &outInfo, 1);

	return (err == 0) ? retVal : err;
}

static __attribute__((noinline)) int32_t telInvokeGetEnableWwan(
	IPMI::Client *client, const void *headerBuf, int32_t *outEnabled)
{
	int32_t retVal = 0;
	IPMI::DataInfo inInfo;

	inInfo.pData = headerBuf;
	inInfo.dataSize = 8;

	IPMI::BufferInfo outInfo;

	outInfo.pBuffer = outEnabled;
	outInfo.bufferSize = sizeof(int32_t);
	outInfo.outSize = 0;

	int32_t err = client->invokeSyncMethod(0x050009, &inInfo, 1, &retVal, &outInfo, 1);

	return (err == 0) ? retVal : err;
}

} /* namespace */

int32_t ImposeNetTelGetGeneralLogicState(int32_t *outState)
{
	uint8_t header[8];

	sce_paf_memset(header, 0, sizeof(header));
	IPMI::Client *client = SceShellSvc_B31E7F1C();

	return telInvokeGetGeneralLogicState(client, header, outState);
}

int32_t ImposeNetTelGetEnableWwan(int32_t *outEnabled)
{
	if (outEnabled == NULL)
		return kTelErrInvalidPointer;

	uint8_t header[8];

	sce_paf_memset(header, 0, sizeof(header));
	IPMI::Client *client = SceShellSvc_B31E7F1C();

	return telInvokeGetEnableWwan(client, header, outEnabled);
}
