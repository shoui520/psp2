#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <livespace_db/lsdb_keys.h>
#include <livespace_db/appinfo_sclient_g.h>

#include "gamedata_plugin.h"
#include "gamedata_jobs.h"

extern "C" {
void *sceClibMemset(void *dst, int ch, SceSize len);
void *sceClibMemcpy_safe(void *dst, const void *src, SceSize len);
char *sceClibStrncpy(char *dst, const char *src, SceSize len);
int sceRegMgrGetKeyInt(const char *category, const char *name, int *value);
int sceMtpHttpWrapperLoadStartModules(int flags);
int sceMtpHttpWrapperStopUnloadModules(void);
int sceMtpSslWrapperInit(uint32_t poolSize);
int sceMtpSslWrapperTerm(void);
int sceMtpHttpWrapperInit(uint32_t poolSize);
int sceMtpHttpWrapperTerm(void);
}

struct PatchHostItemInfo {
	uint8_t header[0x28];
	char contentId[0x30];
	uint8_t padding[0x20];
	int32_t result;
};

struct NpDrmPkgInfo;
int32_t gamedataReadHostPkgInfo(uint32_t objectHandle, NpDrmPkgInfo *outPkgInfo);

bool g_patchFlag = false;

bool gamedataPatchGetFlag(void)
{
	return g_patchFlag;
}

int32_t gamedataPatchHttpInit(void)
{
	int status = 0;
	SceUID modId = sceKernelLoadStartModule("vs0:vsh/common/libmtphttp_wrapper.suprx",
						0, NULL, 0, NULL, &status);
	if (modId < 0)
		return modId;
	if (status < 0)
		return status;

	int32_t res = sceMtpHttpWrapperLoadStartModules(4);
	if (res >= 0) {
		res = sceMtpSslWrapperInit(0x4B000);
		if (res >= 0) {
			res = sceMtpHttpWrapperInit(0x18000);
			if (res >= 0)
				res = modId;
			if (res < 0)
				sceMtpSslWrapperTerm();
		}
		if (res < 0)
			sceMtpHttpWrapperStopUnloadModules();
	}

	if (res < 0) {
		int unloadStatus = 0;
		sceKernelStopUnloadModule(modId, 0, NULL, 0, NULL, &unloadStatus);
	}
	return res;
}

int32_t gamedataPatchHttpTerm(SceUID modId)
{
	if (modId == -1)
		return 0;

	int32_t res = sceMtpHttpWrapperTerm();
	if (res < 0)
		return res;

	res = sceMtpSslWrapperTerm();
	if (res < 0)
		return res;

	res = sceMtpHttpWrapperStopUnloadModules();
	if (res < 0)
		return res;

	int unloadStatus = 0;
	res = sceKernelStopUnloadModule(modId, 0, NULL, 0, NULL, &unloadStatus);
	if (res < 0)
		return res;
	if (unloadStatus < 0)
		return unloadStatus;

	return 0;
}

static int32_t gamedataPatchExtractAppInfo(LsdbAppInfoPtr *appInfo,
					   SceGameUpdateInitParam *outParam)
{
	if (outParam == NULL)
		return static_cast<int32_t>(0x80104800u);

	int32_t found = 0;
	paf::map<uint32_t, LsdbValue> *infoMap = appInfo->get();

	paf::map<uint32_t, LsdbValue>::iterator it = infoMap->find(0xBCD7161Eu);
	if (it != infoMap->end()) {
		found = 1;
		const char *val = (it->second.type == LSDB_VALUE_TEXT && it->second.text != NULL)
					  ? it->second.text->c_str()
					  : "";
		sce_paf_memcpy(outParam->currentAppVer, val, 6);
	}

	it = infoMap->find(0x4D6FEFCAu);
	if (it != infoMap->end()) {
		found = 1;
		const char *val = (it->second.type == LSDB_VALUE_TEXT && it->second.text != NULL)
					  ? it->second.text->c_str()
					  : "";
		sce_paf_memcpy(outParam->contentId, val, 0x30);
	}

	it = infoMap->find(0x924BC88Du);
	if (it != infoMap->end()) {
		const char *val = (it->second.type == LSDB_VALUE_TEXT && it->second.text != NULL)
					  ? it->second.text->c_str()
					  : "";
		sce_paf_memcpy(outParam->patchTitleId, val, 0x0D);
	} else if (found == 0) {
		return static_cast<int32_t>(0x80104807u);
	}

	return 0;
}

int32_t gamedataPatchBuildQueryParam(const PatchCheckTarget *target, int32_t flag,
				     uint32_t swVerHi, uint32_t swVerLo,
				     int32_t pspSwVer, int32_t reservedParam,
				     SceGameUpdateInitParam *outParam)
{
	(void)flag;
	(void)swVerLo;
	(void)reservedParam;

	if (outParam == NULL)
		return 0;

	LsdbAppInfoPtr appInfo(new paf::map<uint32_t, LsdbValue>());
	if (appInfo.get() == NULL)
		return static_cast<int32_t>(0x80104802u);

	AppInfoSClientG client;
	int32_t res = client.Initialize();
	if (res < 0)
		return res;

	int32_t platform = 0;
	switch (target->contentType) {
	case 0:
	case 4:
		platform = 2;
		break;
	case 1:
	case 3:
	case 5:
	case 6:
		platform = 1;
		break;
	default:
		break;
	}

	outParam->allocFunc = sce_paf_malloc;
	outParam->freeFunc = sce_paf_free;
	outParam->targetPlatform = platform;
	outParam->flags = 2;
	outParam->currentPsp2SysVer = swVerHi;
	outParam->currentPspSysVer = pspSwVer;
	sceClibStrncpy(outParam->titleId, target->titleId.c_str(), 12);

	res = client.GetAppInfo(&target->titleId, &appInfo);
	switch (target->category) {
	case 7:
	case 22:
		if (res == 0)
			res = gamedataPatchExtractAppInfo(&appInfo, outParam);
		break;
	case 21:
		if (res == 0) {
			res = gamedataPatchExtractAppInfo(&appInfo, outParam);
		} else if (res == static_cast<int32_t>(0x80101005u)) {
			PatchHostItemInfo hostInfo;
			sceClibMemset(&hostInfo, 0, 0x78);
			res = gamedataReadHostPkgInfo(target->itemId, reinterpret_cast<NpDrmPkgInfo *>(&hostInfo));
			if (res >= 0) {
				sceClibMemcpy_safe(outParam->currentAppVer, "01.00", 6);
				sceClibMemcpy_safe(outParam->contentId, hostInfo.contentId, 0x30);
				res = hostInfo.result;
			}
		}
		break;
	default:
		res = static_cast<int32_t>(0x80104817u);
		break;
	}

	return res;
}

bool gamedataPatchIsCheckDisabled(void)
{
	int32_t val = 0;
	bool disabled = false;
	if (sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "skip_patch_download", &val) == 0)
		disabled = (val != 0);
	return disabled;
}

void gamedataPatchNetInit(void)
{
}

void gamedataPatchNetTerm(void)
{
}

void gamedataPatchNotifyFile(const char *path)
{
	(void)path;
}

void gamedataPatchLicenseCacheInit(void)
{
}

struct GameUpdateCacheEntry {
	SceUInt64 networkTick;
	SceInt32 status;
	SceUInt32 flags;
};

struct ShellSvcIpmiData {
	const void *ptr;
	uint32_t size;
};

struct ShellSvcIpmiClient {
	struct Vtbl {
		void *slots[5];
		int32_t (*invokeSyncMethod)(ShellSvcIpmiClient *self, uint32_t method,
					    const ShellSvcIpmiData *inBufs, uint32_t inCount,
					    int32_t *outRes, void *outBufs, uint32_t outCount);
	};
	const Vtbl *vtbl;
};

extern "C" ShellSvcIpmiClient *SceShellSvc_B31E7F1C(void);

static __attribute__((noinline)) int32_t sendGameUpdateCacheWriteIpmi(ShellSvcIpmiClient *client, const char *titleId,
					    const GameUpdateCacheEntry *entry, int32_t flags)
{
	int32_t retCode = 0;
	int32_t flagCopy = flags;
	uint32_t len = 0;
	const char *p = titleId;
	if (*p != '\0') {
		do {
			++p;
			++len;
		} while (*p != '\0');
	}
	ShellSvcIpmiData bufs[3];
	bufs[0].ptr = &flagCopy;
	bufs[0].size = sizeof(flagCopy);
	bufs[1].ptr = titleId;
	bufs[1].size = len + 1;
	bufs[2].ptr = entry;
	bufs[2].size = sizeof(*entry);
	int32_t res = client->vtbl->invokeSyncMethod(client, 0x00190002u, bufs, 3, &retCode, NULL, 0);
	if (res == 0)
		res = retCode;
	return res;
}

int shellGameUpdateEnqueueCacheWrite(const char *titleId, const GameUpdateCacheEntry *entry,
				     int flags)
{
	ShellSvcIpmiClient *client = SceShellSvc_B31E7F1C();
	return sendGameUpdateCacheWriteIpmi(client, titleId, entry, flags);
}
