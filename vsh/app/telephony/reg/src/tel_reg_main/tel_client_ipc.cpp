/*
 * SceTelephony IPMI client helpers used by SceTelRegMain (0x050020
 * GetProductTargetOperator and 0x050050 StartApnListDownload).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/map>
#include <thread/thread.h>
#include <ipmi/client.h>
#include "tel_reg_main.h"

extern "C" {
IPMI::Client *SceShellSvc_B31E7F1C(void);
}

namespace {

static const int kErrInvalidPointer = -2146424823; /* 0x80102009 */

typedef void (*TelGeneralEventCb)(int, void *);
typedef void (*TelSmsEventCb)(int, int, void *);

static paf::thread::Mutex s_clientMutex("SceTelephonyClientMutex", 0);
static paf::map<int, TelGeneralEventCb> s_generalEventCallbacks;
static paf::map<int, TelSmsEventCb> s_smsEventCallbacks;

static __attribute__((noinline)) int telClientInvokeGetProductTargetOperator(
	IPMI::Client *client, const void *headerBuf, int *outOperator)
{
	int retVal = 0;
	IPMI::DataInfo inInfo;
	inInfo.pData = headerBuf;
	inInfo.dataSize = 8;

	IPMI::BufferInfo outInfo;
	outInfo.pBuffer = outOperator;
	outInfo.bufferSize = sizeof(int);
	outInfo.outSize = 0;

	int err = client->invokeSyncMethod(0x050020, &inInfo, 1, &retVal, &outInfo, 1);
	return (err == 0) ? retVal : err;
}

static __attribute__((noinline)) int telClientInvokeStartApnListDownload(
	IPMI::Client *client, const void *headerBuf)
{
	int retVal = 0;
	IPMI::DataInfo inInfo;
	inInfo.pData = headerBuf;
	inInfo.dataSize = 8;

	int err = client->invokeSyncMethod(0x050050, &inInfo, 1, &retVal, NULL, 0);
	return (err == 0) ? retVal : err;
}

} /* namespace */

int telClientGetProductTargetOperator(int *outOperator)
{
	if (outOperator == NULL)
		return kErrInvalidPointer;

	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	IPMI::Client *client = SceShellSvc_B31E7F1C();
	return telClientInvokeGetProductTargetOperator(client, header, outOperator);
}

int telClientStartApnListDownload(void)
{
	uint8_t header[8];
	sce_paf_memset(header, 0, sizeof(header));
	IPMI::Client *client = SceShellSvc_B31E7F1C();
	return telClientInvokeStartApnListDownload(client, header);
}
