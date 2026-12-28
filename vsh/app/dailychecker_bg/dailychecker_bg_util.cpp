/*
 * dailychecker_bg_util.cpp: Registry, network, account, HTTP, and storage
 * utility helpers for SceDailyCheckerBg (0x81001594..0x81001720,
 * 0x81002960..0x81002cb6, 0x81002fec..0x81003080).
 */
#include "dailychecker_bg.h"

#include <std/string.h>
#include <common/char_encoding.h>
#include <resource/resource/resource_obj.h>
#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_stat.h>
#include <file/httpfile.h>
#include <rtc/rtc.h>
#include <thread/thread.h>
#include "app_common_net.h"

#define SCE_RTC_ERROR_NOT_INITIALIZED	((SceInt32)0x80251002)

extern "C" {
int scePowerIsPowerOnline(void);
int sceRegMgrGetKeyInt(const char *category, const char *name, int *buf);
int sceNpDrmCheckActData(SceUInt32 *actType, SceUInt32 *versionFlag, SceUInt64 *accountId,
			 SceUInt64 *startTime, SceUInt64 *endTime);
int SceNpManager_BF8921C8(SceInt32 *outIsMember);
int SceNpManager_8D7981D4(void);
int SceNpManager_5EB63590(int ctxId, int arg, int *outResult);
int SceNpManager_80036A44(int ctxId);
int SceNpManager_A775A452(void);
int SceNpManager_DDF30B0E(void *loginId, void *password, SceUInt64 *outAccountId);
int SceNpManager_27112D01(void);
int SceNpManager_E41932D4(SceInt32 *outReqId, SceInt32 priority);
int SceNpManager_D1D191FB(SceInt32 reqId);
int SceNpManager_96534006(SceInt32 reqId, SceInt32 *outResult);
int SceNpManager_FAEA7A73(int unused);
}

static SceUInt64 s_accountId;

bool dcRegCheckIntOne(const char *category, const char *name)
{
	int val = 0;
	if (sceRegMgrGetKeyInt(category, name, &val) == 0 && val == 1)
		return true;
	return false;
}

bool dcIsAutoUpdateEnabled(void)
{
	return dcRegCheckIntOne("/CONFIG/NP2/AUTOUPDATE", "enable");
}

class CheckCallbackThread : public paf::thread::Thread {
public:
	CheckCallbackThread()
		: paf::thread::Thread(0x10000115, 0x1000, "SceDailyCheckerBgCheckCallback", NULL)
	{
	}

	virtual ~CheckCallbackThread()
	{
	}

	virtual void EntryFunction(void);
};

/* 0x81052b80: polls SceNpManager check callback until canceled */
void CheckCallbackThread::EntryFunction(void)
{
	while (!IsCanceled()) {
		sceKernelDelayThread(16666);
		appCommonNpCheckCallback();
	}
}

static bool dcQueryPsPlusMember(void)
{
	SceInt32 flag = 0;
	if (SceNpManager_BF8921C8(&flag) != 0) {
		CheckCallbackThread th;
		th.Start();
		int ctx = SceNpManager_8D7981D4();
		if (ctx >= 0) {
			int res = 0;
			SceNpManager_5EB63590(ctx, 0, &res);
			SceNpManager_80036A44(ctx);
		}
		th.Cancel();
		th.Join();
		if (SceNpManager_BF8921C8(&flag) != 0)
			return false;
	}
	return flag != 0;
}

bool dcIsPsPlusMember(void)
{
	static bool s_isPlusMember = dcQueryPsPlusMember();
	return s_isPlusMember;
}

bool dcIsActivated(SceUInt32 minType)
{
	SceUInt32 actType = 0;
	SceUInt32 versionFlag = 0;
	SceUInt64 accountId = 0;
	SceUInt64 startTime = 0;
	SceUInt64 endTime = 0;

	if (sceNpDrmCheckActData(&actType, &versionFlag, &accountId, &startTime, &endTime) >= 0 &&
	    actType >= minType)
		return true;
	return false;
}

bool dcIsNpSignedIn(void)
{
	return SceNpManager_A775A452() > 0;
}

bool dcIsPowerOnline(void)
{
	if (scePowerIsPowerOnline() == 1)
		return true;
	return false;
}

bool dcIsUx0Mounted(void)
{
	SceIoStat st;
	return sceIoGetstat("ux0:", &st) >= 0;
}

SceUInt64 dcGetUx0FreeSpace(void)
{
	SceUInt64 devInfo[3];
	sce_paf_memset(devInfo, 0, sizeof(devInfo));
	if (sceIoDevctl("ux0:", 0x3001u, NULL, 0, devInfo, sizeof(devInfo)) == 0)
		return devInfo[1];
	return 0;
}

int dcHttpFetch(const char *url, void *buf, SceSize bufSize, SceInt64 *outSize)
{
	int err = 0;
	paf::common::SharedPtr<paf::File> http = paf::HttpFile::Open(url, &err, 0);
	if (err < 0)
		return err;

	SceInt64 size = http->GetFileSize();
	if (size < 0) {
		if (size != (SceInt64)(SceInt32)0x80AF5051 &&
		    size != (SceInt64)(SceInt32)0x80AF5052)
			return (int)size;
		size = 0;
	}
	*outSize = size;
	if (buf == NULL || bufSize == 0)
		return 0;

	int ret = http->Read(buf, bufSize);
	if (ret < 0)
		return ret;
	return 0;
}

int dcExtractTitleIdFromContentId(const char *contentId, paf::string *outTitleId)
{
	if (contentId == NULL)
		return DAILYCHECKER_ERROR_INVALID_ARG;
	const char *dash = sce_paf_strchr(contentId, '-');
	if (dash == NULL)
		return DAILYCHECKER_ERROR_INVALID_ARG;
	const char *start = dash + 1;
	const char *under = sce_paf_strchr(start, '_');
	if (under == NULL)
		return DAILYCHECKER_ERROR_INVALID_ARG;
	if ((under - start) != 9)
		return DAILYCHECKER_ERROR_INVALID_ARG;
	outTitleId->assign(start, 9);
	return 0;
}

SceUInt64 dcGetAccountId(bool refresh)
{
	if (refresh || s_accountId == 0) {
		if (SceNpManager_DDF30B0E(NULL, NULL, &s_accountId) < 0)
			s_accountId = 0;
	}
	return s_accountId;
}

extern "C" int dcGetCurrentNetworkTick(SceUInt64 *outTick)
{
	int retry = 0;
	for (;;) {
		int ret = paf::rtc::GetCurrentNetworkTick(outTick);
		if (ret != SCE_RTC_ERROR_NOT_INITIALIZED)
			return (ret >= 0) ? 0 : ret;
		ret = SceNpManager_27112D01();
		if (ret >= 0) {
			paf::thread::Priority *prio = paf::thread::GetPriority();
			SceInt32 reqId = 0;
			SceInt32 status = SceNpManager_E41932D4(&reqId, prio->normal);
			SceInt32 termArg = status;
			if (status >= 0) {
				for (;;) {
					status = SceNpManager_D1D191FB(reqId);
					if (status == 2 || status < 0)
						break;
					paf::thread::Sleep(17);
				}
				termArg = SceNpManager_96534006(reqId, &status);
			}
			SceNpManager_FAEA7A73(termArg);
			ret = status;
		}
		if (ret < 0)
			return ret;
		if (++retry >= 2)
			return 0;
	}
}

int dcGetSystemLanguage(void)
{
	int lang = 0;
	if (sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "language", &lang) >= 0)
		return lang;
	return -1;
}

static paf::resource::ResourceObj *s_resource;
static int s_resourceLang = -1;
static paf::resource::ResourceObj::Option s_resourceOpt;

int dcResourceInit(void)
{
	s_resourceLang = -1;
	if (s_resource != NULL)
		return 0;
	s_resource = new paf::resource::ResourceObj("vs0:app/NPXS10079/dailychecker_bg.rco",
						    &s_resourceOpt);
	return (s_resource != NULL) ? 0 : -1;
}

int dcResourceGetString(SceUInt32 id, paf::string *out)
{
	if (s_resource == NULL)
		return -1;

	int lang = 0;
	int ret = sceRegMgrGetKeyInt("/CONFIG/SYSTEM", "language", &lang);
	if (ret < 0)
		return ret;

	if (s_resourceLang != lang) {
		ret = ScePafResource_42E4E566(s_resource, lang, NULL);
		if (ret < 0)
			return ret;
		s_resourceLang = lang;
	}

	const wchar_t *wstr = NULL;
	SceUInt32 len = 0;
	ret = s_resource->GetString(id, &wstr, &len);
	if (ret < 0)
		return ret;

	paf::wstring ws;
	if (wstr != NULL)
		ws.assign(wstr, sce_paf_wcslen(wstr));
	paf::common::Utf16ToUtf8(ws, out);
	return 0;
}
