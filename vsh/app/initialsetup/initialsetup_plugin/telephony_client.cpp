/*
 * telephony_client: IPMI client for checking telephony availability via SceShellSvc
 * (0x8103bd88..0x8103bec0).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/map>
#include <thread/thread.h>
#include <shell_svc/shell_svc_client.h>

static const int32_t SCE_TELEPHONY_ERROR_INVALID_ARG = static_cast<int32_t>(0x80102809);

static paf::thread::Mutex s_telephonyMutex("SceTelephonyClientMutex", 0);
static paf::map<int32_t, void *> s_telephonyMapA;
static paf::map<uint32_t, void *> s_telephonyMapB;

int32_t telephonyIpcCheckAvailable(IPMI::Client *client, const void *inBuf, int32_t *available)
{
	int32_t outResult = 0;
	IPMI::DataInfo inInfo;
	IPMI::BufferInfo outInfo;

	inInfo.pData = inBuf;
	inInfo.dataSize = 8;
	outInfo.pBuffer = available;
	outInfo.bufferSize = sizeof(int32_t);

	int32_t ret = client->invokeSyncMethod(0x50037, &inInfo, 1, &outResult, &outInfo, 1);
	if (ret == 0)
		ret = outResult;
	return ret;
}

int32_t checkTelephonyAvailable(int32_t *available)
{
	if (available == NULL)
		return SCE_TELEPHONY_ERROR_INVALID_ARG;

	uint8_t inBuf[8];
	sce_paf_memset(inBuf, 0, sizeof(inBuf));
	return telephonyIpcCheckAvailable(SceShellSvc_B31E7F1C(), inBuf, available);
}
