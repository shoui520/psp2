/*
 * dailychecker_bg_aclicense.cpp: SceUpdateAddContLicenseJob
 * (0x8101878C..0x8101882C, 0x8101ACE8..0x8101C4F4).
 * Refreshes additional content licenses on grw0: and ux0: (Vita and PSP).
 */
#include "dailychecker_bg.h"

#include <sceerror.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <dir/dir.h>
#include <file/localfile.h>
#include <kernel/appmgr.h>
#include <rtc.h>
#include "app_common_net.h"
#include <vsh/app/game/game_plugin/license_updater.h>
#include <vsh/app/shell/src/livespace_db/appinfo_sclient_g.h>

extern "C" {
int sceAppMgrUmount(const char *mountPoint);
int sceRegMgrGetKeyBin(const char *category, const char *name, void *buf, SceSize size);
int sceNpDrmGetRifName(char *rifName, SceUInt64 accountId);
int SceNpCommerce2_AA090F5E(SceUInt32 version, SceUInt32 *outCtxId);
int SceNpCommerce2_1EC16D19(SceUInt32 ctxId);
int SceNpCommerce2_DA5B6779(SceUInt32 ctxId, SceUInt32 *outReqId);
int SceNpCommerce2_6B743513(SceUInt32 reqId);
int SceNpCommerce2_3CA01B22(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int SceNpCommerce2_C737A929(SceUInt32 ctxId, SceUInt32 *outReqId);
int SceNpCommerce2_2DC2A0F9(SceUInt32 reqId);
int SceNpCommerce2_7E3C9196(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int SceNpCommerce2_07C16199(SceUInt32 ctxId, SceUInt32 *outReqId);
int SceNpCommerce2_D35F548B(SceUInt32 reqId);
int SceNpCommerce2_B7387C96(SceUInt32 reqId, void *buf, SceSize bufSize, SceSize *outSize);
int SceNpCommerce2_5953F48D(void *outEpw, const void *buf, SceSize size);
int sceNpCommerce2DestroyReq(SceUInt32 reqId);
int dcGetCurrentNetworkTick(SceUInt64 *outTick);
}

#define ACLIC_STORE_BUF_SIZE		0x10000u
#define ACLIC_ERROR_ABORT		((SceInt32)0x80558321)
#define ACLIC_ERROR_EXPIRED_RETRY	((SceInt32)0x80558322)

static GameLicenseServer *s_acLicenseServer;
static bool s_acIsPsp;

struct DcAcStoreEpw {
	SceUInt8 header[0x64];
	const char *epw;
	SceUInt8 tail[0x08];
};

struct DcAcUpdatedEntry {
	char contentId[48];
	SceUInt64 startTime;
	SceUInt64 expireTime;
};
PAF_VECTOR_INLINE_DTOR(DcAcUpdatedEntry)

static bool acLicenseContentExists(bool isPsp, const paf::string &drive,
				   const paf::string &contentId)
{
	paf::string titleId = contentId.substr(7, 9);
	paf::string checkPath;
	if (isPsp) {
		checkPath = drive + "pspemu/PSP/GAME/" + titleId + "/PARAM.PBP";
	} else {
		paf::string addcontId = contentId.substr(20, 16);
		checkPath = drive + "addcont/" + titleId + "/" + addcontId + "/" + paf::string("sce_sys/param.sfo");
	}
	return paf::LocalFile::Exists(checkPath.c_str());
}

static int acUpdateSingleLicense(const paf::string &drive, const paf::string &contentId,
				 const paf::string &epw, SceUInt64 *outStart, SceUInt64 *outExpire)
{
	if (s_acLicenseServer == NULL)
		return 0;

	paf::string titleId = contentId.substr(7, 9);
	paf::string addcontId = contentId.substr(20, 16);
	paf::string rifName;
	char mountPoint[16];
	bool mounted = false;

	if (s_acIsPsp) {
		sce_paf_memset(mountPoint, 0, sizeof(mountPoint));
		int ret = sceAppMgrWorkDirMount(
			202, reinterpret_cast<ScePfsRndDriveId *>(mountPoint));
		if (ret != 0)
			return ret;
		rifName = contentId + ".rif";
		mounted = true;
	} else {
		SceUInt64 accountId = 0;
		int ret = sceRegMgrGetKeyBin("/CONFIG/NP", "account_id", &accountId,
					     sizeof(accountId));
		if (ret < 0)
			return ret;
		char rifBuf[48];
		sce_paf_memset(rifBuf, 0, sizeof(rifBuf));
		ret = sceNpDrmGetRifName(rifBuf, accountId);
		if (ret < 0)
			return ret;
		rifName.assign(rifBuf, sce_paf_strlen(rifBuf));
	}

	GameAddcontLicenseUpdateArgs args;
	sce_paf_memset(&args, 0, sizeof(args));
	args.contentId = contentId.c_str();
	args.epw = epw.c_str();
	args.titleId = titleId.c_str();
	args.rifName = rifName.c_str();
	args.isPsp = mounted ? 1 : 0;
	args.drive = drive.c_str();
	args.addcontId = addcontId.c_str();

	int ret = s_acLicenseServer->UpdateAddcontLicense(&args);
	*outStart = args.startTime;
	*outExpire = args.expireTime;
	if (mounted)
		sceAppMgrUmount(mountPoint);
	return ret;
}

static inline __attribute__((always_inline)) void acCloseStoreSession(SceUInt32 *ctxId, SceUInt32 *reqId, void **buf)
{
	SceSize filled = 0;
	SceNpCommerce2_C737A929(*ctxId, reqId);
	if (SceNpCommerce2_2DC2A0F9(*reqId) == 0)
		SceNpCommerce2_7E3C9196(*reqId, *buf, ACLIC_STORE_BUF_SIZE, &filled);
	sceNpCommerce2DestroyReq(*reqId);
	*reqId = 0;
	if (*ctxId != 0) {
		SceNpCommerce2_1EC16D19(*ctxId);
		*ctxId = 0;
	}
	appCommonNpCommerce2Term();
	if (*buf != NULL) {
		sce_paf_free(*buf);
		*buf = NULL;
	}
}

static int acUpdateDrive(const char *driveStr, bool isPsp)
{
	paf::string drive(driveStr != NULL ? driveStr : "");
	paf::string infoPath = drive + "addcont/info";

	DcAcStoreEpw epw;
	sce_paf_memset(&epw, 0, sizeof(epw));
	SceUInt32 ctxId = 0;
	SceUInt32 reqId = 0;
	SceSize filled = 0;
	void *buf = sce_paf_malloc(ACLIC_STORE_BUF_SIZE);
	if (buf == NULL)
		return SCE_ERROR_ERRNO_ENOMEM;

	int ret = appCommonNpCommerce2Init();
	if (ret >= 0) {
		ret = SceNpCommerce2_AA090F5E(2, &ctxId);
		if (ret >= 0) {
			SceNpCommerce2_DA5B6779(ctxId, &reqId);
			ret = SceNpCommerce2_6B743513(reqId);
			if (ret == 0)
				SceNpCommerce2_3CA01B22(reqId, buf, ACLIC_STORE_BUF_SIZE, &filled);
			sceNpCommerce2DestroyReq(reqId);
			reqId = 0;
		}
	}
	if (ret < 0) {
		acCloseStoreSession(&ctxId, &reqId, &buf);
		return ret;
	}

	filled = 0;
	SceNpCommerce2_07C16199(ctxId, &reqId);
	ret = SceNpCommerce2_D35F548B(reqId);
	if (ret == 0)
		SceNpCommerce2_B7387C96(reqId, buf, ACLIC_STORE_BUF_SIZE, &filled);
	sceNpCommerce2DestroyReq(reqId);
	reqId = 0;
	if (ret >= 0)
		ret = SceNpCommerce2_5953F48D(&epw, buf, filled);
	if (ret < 0) {
		acCloseStoreSession(&ctxId, &reqId, &buf);
		return ret;
	}

	paf::string epwStr(epw.epw != NULL ? epw.epw : "");
	acCloseStoreSession(&ctxId, &reqId, &buf);

	AppInfoSClientG client;
	ret = client.Initialize();
	if (ret < 0)
		return ret;

	paf::vector<paf::string> titles;
	ret = client.FindTitles(NULL, &titles, 0);
	if (ret < 0)
		return ret;

	ret = s_acLicenseServer->Init();
	if (ret < 0)
		return ret;

	int count = 0;
	if (isPsp)
		ret = gamePspAddcontInfoCount(infoPath.c_str(), &count);
	else
		ret = gameAddcontInfoCount(infoPath.c_str(), &count);
	if (ret < 0) {
		s_acLicenseServer->Term();
		return ret;
	}

	paf::vector<paf::string> toRemove;
	paf::vector<DcAcUpdatedEntry> toUpdate;
	for (int i = 0; i < count; ++i) {
		GameAddcontLicenseInfo info;
		sce_paf_memset(&info, 0, sizeof(info));
		if (isPsp)
			ret = gamePspAddcontInfoReadAt(infoPath.c_str(), i, &info);
		else
			ret = gameAddcontInfoReadAt(infoPath.c_str(), i, &info);
		if (ret < 0)
			break;

		SceUInt64 now = 0;
		ret = dcGetCurrentNetworkTick(&now);
		if (ret < 0) {
			ret = 0;
			break;
		}
		if (info.expireTime > now)
			continue;

		SceRtcTick graceTick;
		SceRtcTick expireTick;
		expireTick.tick = info.expireTime;
		ret = sceRtcTickAddHours(&graceTick, &expireTick, 24);
		if (ret < 0) {
			ret = 0;
			break;
		}
		bool pastGrace = (graceTick.tick < now);
		paf::string contentId(info.contentId);
		if (!acLicenseContentExists(isPsp, drive, contentId)) {
			toRemove.push_back(contentId);
			continue;
		}

		s_acIsPsp = isPsp;
		SceUInt64 newStart = 0;
		SceUInt64 newExpire = 0;
		ret = acUpdateSingleLicense(drive, contentId, epwStr, &newStart, &newExpire);
		if (ret == 0) {
			if (newExpire == 0xFFFFFFFFFFFFFFFFull) {
				toRemove.push_back(contentId);
			} else {
				DcAcUpdatedEntry entry;
				sce_paf_memset(&entry, 0, sizeof(entry));
				sce_paf_memcpy(entry.contentId, contentId.c_str(),
					       sizeof(entry.contentId));
				entry.startTime = newStart;
				entry.expireTime = newExpire;
				toUpdate.push_back(entry);
			}
		} else if (ret == GAME_LICENSE_SERVER_ERROR_NO_LICENSE) {
			toRemove.push_back(contentId);
		} else if (ret == ACLIC_ERROR_EXPIRED_RETRY) {
			if (pastGrace)
				toRemove.push_back(contentId);
		} else if (ret == ACLIC_ERROR_ABORT) {
			break;
		}
	}

	int termRet = s_acLicenseServer->Term();
	if (termRet < 0)
		return termRet;

	for (size_t i = 0; i < toUpdate.size(); ++i) {
		GameAddcontLicenseInfo info;
		sce_paf_memset(&info, 0, sizeof(info));
		sce_paf_memcpy(info.contentId, toUpdate[i].contentId, sizeof(info.contentId));
		info.startTime = toUpdate[i].startTime;
		info.expireTime = toUpdate[i].expireTime;
		if (isPsp)
			ret = gamePspAddcontInfoWrite(infoPath.c_str(), &info);
		else
			ret = gameAddcontInfoWrite(infoPath.c_str(), &info);
	}
	for (size_t i = 0; i < toRemove.size(); ++i) {
		if (isPsp)
			ret = gamePspAddcontInfoRemove(infoPath.c_str(), toRemove[i].c_str());
		else
			ret = gameAddcontInfoRemove(infoPath.c_str(), toRemove[i].c_str());
	}
	return ret;
}

__attribute__((noinline)) static void acLicInitServer(void)
{
	s_acLicenseServer = new GameLicenseServer;
}

__attribute__((noinline)) static void acLicTermServer(void)
{
	if (s_acLicenseServer != NULL) {
		delete s_acLicenseServer;
		s_acLicenseServer = NULL;
	}
}

UpdateAddContLicenseJob::UpdateAddContLicenseJob()
	: DailyCheckerJobBase("SceUpdateAddContLicenseJob", NULL)
{
	acLicInitServer();
}

UpdateAddContLicenseJob::~UpdateAddContLicenseJob()
{
	acLicTermServer();
}

bool UpdateAddContLicenseJob::ShouldRun(void)
{
	bool result = false;
	if (dcIsPsPlusMember() && dcIsAutoUpdateEnabled())
		result = true;
	return result;
}

bool UpdateAddContLicenseJob::IsCritical(void)
{
	return true;
}

static int acUpdateAllDrives(void)
{
	if (paf::LocalFile::Exists("grw0:temp/plus"))
		paf::Dir::RemoveRecursive("grw0:temp/plus");
	if (paf::LocalFile::Exists("ux0:temp/plus"))
		paf::Dir::RemoveRecursive("ux0:temp/plus");

	SceUInt64 now = 0;
	if (dcGetCurrentNetworkTick(&now) >= 0) {
		if (acUpdateDrive("grw0:", false) == ACLIC_ERROR_ABORT)
			return ACLIC_ERROR_ABORT;
		if (acUpdateDrive("ux0:", false) == ACLIC_ERROR_ABORT)
			return ACLIC_ERROR_ABORT;
		if (acUpdateDrive("ux0:", true) == ACLIC_ERROR_ABORT)
			return ACLIC_ERROR_ABORT;
	}
	return 0;
}

int UpdateAddContLicenseJob::Run(void)
{
	return acUpdateAllDrives();
}

int acLicFinish(int)
{
	return 0;
}

void UpdateAddContLicenseJob::Finish(int result)
{
	acLicFinish(result);
}
