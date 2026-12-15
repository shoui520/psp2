/*
 * shell_svc_telephony_client.cpp: In-process SceTelephony IPMI client helpers
 * and client-side synchronization state (3.650.011-CEX: 0x8126E1AE..0x8126E4EC,
 * 3.650.011-TOOL: __sti__ 0x81261D56).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/string.h>
#include <std/vector>
#include <std/map>
#include <scetypes.h>
#include <thread/thread.h>
#include <ipmi/client.h>
#include "../../telephony_plugin/src/general/tel_general_internal.h"

extern "C" {
IPMI::Client *SceShellSvc_B31E7F1C(void);
}

using namespace telephony;

namespace {

static const int kErrInvalidPointer = -2146424823;	/* 0x80102009 */
static const char *s_fallbackUpdateListUrl =
	"http://upd.bf1.jp/update3/psp2-updatelist-err.xml";

static paf::thread::Mutex s_clientMutex("SceTelephonyClientMutex", 0);
static paf::map<int, paf::vector<TelGeneralLegacyEventRecord> > s_clientGenEvents;
static paf::map<int, paf::vector<TelSmsLegacyEventRecord> > s_clientSmsEvents;

} /* namespace */

static __attribute__((noinline)) int telClientInvokeCheckDownload(IPMI::Client *client,
								  const void *headerBuf,
								  int serviceType)
{
	int retVal = 0;
	int svcTypeLocal = serviceType;
	IPMI::DataInfo inInfo[2];
	inInfo[0].pData = &svcTypeLocal;
	inInfo[0].dataSize = sizeof(svcTypeLocal);
	inInfo[1].pData = headerBuf;
	inInfo[1].dataSize = 8;

	int err = client->invokeSyncMethod(0x050051, inInfo, 2, &retVal, NULL, 0);
	return (err == 0) ? retVal : err;
}

#ifdef TEL_CLIENT_NOINLINE_GET_DOWNLOAD_LIMIT
static __attribute__((noinline)) int telClientInvokeGetDownloadLimit(
#else
static inline __attribute__((always_inline)) int telClientInvokeGetDownloadLimit(
#endif
	IPMI::Client *client, const void *headerBuf, int serviceType, SceInt64 *outLimit)
{
	int retVal = 0;
	int svcTypeLocal = serviceType;
	IPMI::DataInfo inInfo[2];
	inInfo[0].pData = &svcTypeLocal;
	inInfo[0].dataSize = sizeof(svcTypeLocal);
	inInfo[1].pData = headerBuf;
	inInfo[1].dataSize = 8;

	IPMI::BufferInfo outInfo;
	outInfo.pBuffer = outLimit;
	outInfo.bufferSize = sizeof(SceInt64);
	outInfo.outSize = 0;

	int err = client->invokeSyncMethod(0x050052, inInfo, 2, &retVal, &outInfo, 1);
	return (err == 0) ? retVal : err;
}

static __attribute__((noinline)) int telClientInvokeCheckRoamingDownload(IPMI::Client *client,
									 const void *headerBuf,
									 int serviceType)
{
	int retVal = 0;
	int svcTypeLocal = serviceType;
	IPMI::DataInfo inInfo[2];
	inInfo[0].pData = &svcTypeLocal;
	inInfo[0].dataSize = sizeof(svcTypeLocal);
	inInfo[1].pData = headerBuf;
	inInfo[1].dataSize = 8;

	int err = client->invokeSyncMethod(0x050053, inInfo, 2, &retVal, NULL, 0);
	return (err == 0) ? retVal : err;
}

static __attribute__((noinline)) int telClientInvokeGetUpdateUrl(IPMI::Client *client,
								 const void *headerBuf,
								 void *outUrlBuf)
{
	int retVal = 0;
	IPMI::DataInfo inInfo;
	inInfo.pData = headerBuf;
	inInfo.dataSize = 8;

	IPMI::BufferInfo outInfo;
	outInfo.pBuffer = outUrlBuf;
	outInfo.bufferSize = 128;
	outInfo.outSize = 0;

	int err = client->invokeSyncMethod(0x050055, &inInfo, 1, &retVal, &outInfo, 1);
	return (err == 0) ? retVal : err;
}

/* 0x8126E1AE */
inline __attribute__((always_inline)) int telClientGetUpdateListUrl(char *outUrlBuf)
{
	if (outUrlBuf == NULL)
		return kErrInvalidPointer;

	SceUInt8 header[8];
	sce_paf_memset(header, 0, sizeof(header));
	IPMI::Client *client = SceShellSvc_B31E7F1C();
	int err = telClientInvokeGetUpdateUrl(client, header, outUrlBuf);
	if (err != 0) {
		sce_paf_memset(outUrlBuf, 0, 128);
		sce_paf_strncpy(outUrlBuf, s_fallbackUpdateListUrl, 127);
		return 0;
	}
	return err;
}

/* 0x8126E216 */
int telClientCheckContentDownloadAllowed(int serviceType)
{
	SceUInt8 header[8];
	sce_paf_memset(header, 0, sizeof(header));
	IPMI::Client *client = SceShellSvc_B31E7F1C();
	return telClientInvokeCheckDownload(client, header, serviceType);
}

/* 0x8126E252 */
int telClientGetDownloadSizeLimit(int serviceType, SceInt64 *outLimit)
{
	if (outLimit == NULL)
		return kErrInvalidPointer;

	SceUInt8 header[8];
	sce_paf_memset(header, 0, sizeof(header));
	SceInt64 limitVal = 0;
	IPMI::Client *client = SceShellSvc_B31E7F1C();
	int err = telClientInvokeGetDownloadLimit(client, header, serviceType, &limitVal);
	*outLimit = limitVal;
	return err;
}

/* 0x8126E2AE */
inline __attribute__((always_inline)) int telClientCheckRoamingDownloadAllowed(int serviceType)
{
	SceUInt8 header[8];
	sce_paf_memset(header, 0, sizeof(header));
	IPMI::Client *client = SceShellSvc_B31E7F1C();
	return telClientInvokeCheckRoamingDownload(client, header, serviceType);
}

int Bgdl_8126E1AE(char *outUrlBuf)
{
	return telClientGetUpdateListUrl(outUrlBuf);
}

int Bgdl_8126E252(int serviceType, SceUInt64 *outLimit)
{
	return telClientGetDownloadSizeLimit(serviceType, reinterpret_cast<SceInt64 *>(outLimit));
}

int Bgdl_8126E2AE(int serviceType)
{
	return telClientCheckRoamingDownloadAllowed(serviceType);
}
