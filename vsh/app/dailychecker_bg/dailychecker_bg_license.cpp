/*
 * dailychecker_bg_license.cpp: SceUpdateLicenseJob (0x8101882C..0x81019A22).
 * Iterates installed applications and refreshes expired or soon-to-expire
 * Vita/PSP/PS1 licenses using GameLicenseServer and SceNpCommerce2 EPW.
 */
#include "dailychecker_bg.h"

#include <sceerror.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <kernel/appmgr.h>
#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_stat.h>
#include <sbl/npdrm.h>
#include "app_common_net.h"
#include <vsh/app/game/game_plugin/license_updater.h>
#include <vsh/app/shell/src/livespace_db/appinfo_sclient_g.h>

extern "C" {
int sceAppMgrUmount(const char *mountPoint);
int sceAppMgrCheckRifGD(const char *path, void *outInfo);
int sceKernelCheckDipsw(int bit);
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

#define LICENSE_STORE_BUF_SIZE		0x10000u
#define LICENSE_ERROR_ABORT		((SceInt32)0x80558321)

static const char *const kLicenseVitaCats[6] = {
	"gd", "gp", "gdc", "gdd", "gpc", "gpd"
};
static const char *const kLicensePspCats[1] = { "EG" };
static const char *const kLicensePs1Cats[1] = { "ME" };

static GameLicenseServer *s_licenseServer;
static bool s_licIsPsp;
static char s_licRifName[48];
static char s_licContentId[120];
static SceUInt64 s_licStartTime;
static SceUInt64 s_licExpireTime;
static int s_licFlags;
static SceUInt64 s_licAccountId;

struct DcStoreEpw {
	SceUInt8 header[0x64];
	const char *epw;
	SceUInt8 tail[0x08];
};

static inline __attribute__((always_inline)) const char *licGetLsdbStr(const LsdbAppInfoPtr &info, SceUInt32 key)
{
	if (info.get() == NULL)
		return "";
	paf::map<unsigned int, LsdbValue>::iterator it = info->find(key);
	if (it != info->end() && it->second.type == 1 && it->second.text != NULL)
		return it->second.text->c_str();
	return "";
}

static inline __attribute__((always_inline)) bool licCategoryMatches(const char *cat)
{
	for (size_t i = 0; i < 6; ++i) {
		if (sce_paf_strncmp(cat, kLicenseVitaCats[i], 4) == 0)
			return true;
	}
	for (size_t i = 0; i < 1; ++i) {
		if (sce_paf_strncmp(cat, kLicensePspCats[i], 4) == 0)
			return true;
	}
	for (size_t i = 0; i < 1; ++i) {
		if (sce_paf_strncmp(cat, kLicensePs1Cats[i], 4) == 0)
			return true;
	}
	return false;
}

static int licReadPspLicenseInfo(const char *gameDir)
{
	char mountPoint[16];
	sce_paf_memset(mountPoint, 0, sizeof(mountPoint));
	int ret = sceAppMgrWorkDirMount(202, reinterpret_cast<ScePfsRndDriveId *>(mountPoint));
	if (ret != 0)
		return ret;

	char pbpPath[48];
	sce_paf_memset(pbpPath, 0, sizeof(pbpPath));
	sce_paf_snprintf(pbpPath, sizeof(pbpPath), "%s/EBOOT.PBP", gameDir);

	struct PbpHeader {
		char magic[4];
		SceUInt32 version;
		SceUInt32 offsets[8];
	} pbpHdr;
	sce_paf_memset(&pbpHdr, 0, sizeof(pbpHdr));

	int pbpErr = 0;
	SceUInt8 *hdrBuf = static_cast<SceUInt8 *>(sce_paf_malloc(0x200));
	if (hdrBuf == NULL) {
		pbpErr = SCE_ERROR_ERRNO_ENOMEM;
	} else {
		SceUID fd = sceIoOpen(pbpPath, SCE_O_RDONLY, 0);
		if (fd >= 0) {
			SceSSize n = sceIoRead(fd, hdrBuf, 0x200);
			if (n < 0) {
				sce_paf_free(hdrBuf);
				sceIoClose(fd);
				pbpErr = n;
			} else if (hdrBuf[0] != 0 || hdrBuf[1] != 'P' ||
				   hdrBuf[2] != 'B' || hdrBuf[3] != 'P') {
				sce_paf_free(hdrBuf);
				sceIoClose(fd);
				pbpErr = SCE_ERROR_ERRNO_EFORMAT;
			} else {
				sce_paf_memcpy(&pbpHdr, hdrBuf, sizeof(pbpHdr));
				sce_paf_free(hdrBuf);
				sceIoClose(fd);
			}
		} else {
			sce_paf_free(hdrBuf);
		}

		if (pbpErr == 0) {
			fd = sceIoOpen(pbpPath, SCE_O_RDONLY, 0);
			if (fd >= 0) {
				SceOff off = (SceOff)(pbpHdr.offsets[7] + 1376);
				if (sceIoLseek(fd, off, SCE_SEEK_SET) < 0) {
					sceIoClose(fd);
				} else {
					sce_paf_memset(pbpPath, 0, sizeof(pbpPath));
					pbpErr = sceIoRead(fd, pbpPath, sizeof(pbpPath));
					sceIoClose(fd);
					if (pbpErr >= 0) {
						pbpErr = (sce_paf_snprintf(s_licRifName,
									   sizeof(s_licRifName),
									   "%s.rif", pbpPath) <= 48)
							 ? 0 : SCE_ERROR_ERRNO_EFORMAT;
					}
				}
			}
		}
	}

	paf::string rifPath = paf::string("ux0:pspemu/PSP/LICENSE/") + s_licRifName;
	SceUID fd = sceIoOpen(rifPath.c_str(), SCE_O_RDONLY, 0);
	if (fd < 0) {
		sceAppMgrUmount(mountPoint);
		return pbpErr;
	}

	SceIoStat st;
	ret = sceIoGetstat(rifPath.c_str(), &st);
	if (ret < 0) {
		sceIoClose(fd);
		sceAppMgrUmount(mountPoint);
		return ret;
	}

	SceSize rifSize = (SceSize)st.st_size;
	char *rifBuf = new char[512];
	if (rifBuf == NULL) {
		sceIoClose(fd);
		sceAppMgrUmount(mountPoint);
		return SCE_ERROR_ERRNO_ENOMEM;
	}

	SceSSize n = sceIoRead(fd, rifBuf, rifSize);
	sceIoClose(fd);
	if (n < 0) {
		sceAppMgrUmount(mountPoint);
		delete[] rifBuf;
		return n;
	}

	if (rifSize < 4)
		sce_paf_memset(rifBuf + rifSize, 0, 4 - rifSize);

	ret = sceNpDrmGetRifInfo(reinterpret_cast<const SceNpDrmLicense *>(rifBuf), rifSize, 1,
				 s_licContentId, &s_licAccountId,
				 NULL, NULL, &s_licFlags, NULL, &s_licStartTime,
				 &s_licExpireTime, NULL);
	sceAppMgrUmount(mountPoint);
	delete[] rifBuf;
	return ret;
}

static inline __attribute__((always_inline)) void licCloseStoreSession(SceUInt32 *ctxId, SceUInt32 *reqId, void **buf)
{
	SceSize filled = 0;
	SceNpCommerce2_C737A929(*ctxId, reqId);
	if (SceNpCommerce2_2DC2A0F9(*reqId) == 0)
		SceNpCommerce2_7E3C9196(*reqId, *buf, LICENSE_STORE_BUF_SIZE, &filled);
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

static int licRunUpdate(void)
{
	DcStoreEpw epw;
	sce_paf_memset(&epw, 0, sizeof(epw));

	SceUInt32 ctxId = 0;
	SceUInt32 reqId = 0;
	SceSize filled = 0;
	void *buf = sce_paf_malloc(LICENSE_STORE_BUF_SIZE);
	if (buf == NULL)
		return SCE_ERROR_ERRNO_ENOMEM;

	int ret = appCommonNpCommerce2Init();
	if (ret >= 0) {
		ret = SceNpCommerce2_AA090F5E(2, &ctxId);
		if (ret >= 0) {
			SceNpCommerce2_DA5B6779(ctxId, &reqId);
			ret = SceNpCommerce2_6B743513(reqId);
			if (ret == 0)
				SceNpCommerce2_3CA01B22(reqId, buf, LICENSE_STORE_BUF_SIZE, &filled);
			sceNpCommerce2DestroyReq(reqId);
			reqId = 0;
		}
	}
	if (ret != 0) {
		licCloseStoreSession(&ctxId, &reqId, &buf);
		return ret;
	}

	filled = 0;
	SceNpCommerce2_07C16199(ctxId, &reqId);
	ret = SceNpCommerce2_D35F548B(reqId);
	if (ret == 0)
		SceNpCommerce2_B7387C96(reqId, buf, LICENSE_STORE_BUF_SIZE, &filled);
	sceNpCommerce2DestroyReq(reqId);
	reqId = 0;
	if (ret >= 0)
		ret = SceNpCommerce2_5953F48D(&epw, buf, filled);
	if (ret != 0) {
		licCloseStoreSession(&ctxId, &reqId, &buf);
		return ret;
	}

	paf::string epwStr(epw.epw != NULL ? epw.epw : "");
	licCloseStoreSession(&ctxId, &reqId, &buf);

	SceUInt64 accountId = 0;
	ret = sceRegMgrGetKeyBin("/CONFIG/NP", "account_id", &accountId, sizeof(accountId));
	if (ret < 0)
		return ret;

	AppInfoSClientG client;
	ret = client.Initialize();
	if (ret != 0)
		return ret;

	paf::vector<paf::string> titles;
	ret = client.FindTitles(NULL, &titles, 0);
	if (ret != 0)
		return ret;

	ret = s_licenseServer->Init();
	if (ret != 0)
		return ret;

	for (size_t i = 0; i < titles.size(); ++i) {
		LsdbAppInfoPtr appInfo(new paf::map<unsigned int, LsdbValue>);
		if (client.GetAppInfo(&titles[i], &appInfo) != 0)
			continue;

		const char *cat = licGetLsdbStr(appInfo, LSDB_KEY_CATEGORY);
		if (!licCategoryMatches(cat))
			continue;

		const char *orgPath = licGetLsdbStr(appInfo, LSDB_KEY_ORG_PATH);
		const char *titleId = licGetLsdbStr(appInfo, LSDB_KEY_TITLE_ID);
		if (orgPath[0] == '\0' || titleId[0] == '\0')
			continue;

		s_licIsPsp = (sce_paf_strncmp("ux0:pspemu/PSP/GAME", orgPath, 19) == 0);
		if (s_licIsPsp && licReadPspLicenseInfo(orgPath) < 0)
			continue;

		SceUInt8 rifInfo[0x70];
		sce_paf_memset(rifInfo, 0, sizeof(rifInfo));
		int checkRet = 0;
		if (s_licIsPsp) {
			if (s_licAccountId != 0) {
				SceUInt64 now = 0;
				checkRet = dcGetCurrentNetworkTick(&now);
				if (checkRet >= 0) {
					checkRet = APPMGR_ERROR_LICENSE_NOT_STARTED;
					if (now >= s_licStartTime) {
						checkRet = 0;
						if (now > s_licExpireTime)
							checkRet = APPMGR_ERROR_LICENSE_EXPIRED;
					}
				} else if ((s_licFlags & 2u) == 0 &&
					   s_licExpireTime == 0x7FFFFFFFFFFFFFFFull) {
					checkRet = 0;
				}
			}
		} else {
			checkRet = sceAppMgrCheckRifGD(orgPath, rifInfo);
		}

		if (sceKernelCheckDipsw(186) != 0)
			checkRet = APPMGR_ERROR_LICENSE_EXPIRED;

		switch (checkRet) {
		case APPMGR_ERROR_LICENSE_EXPIRED:
		case 1:
			break;
		case APPMGR_ERROR_LICENSE_NOT_FOUND:
		case APPMGR_ERROR_LICENSE_NOT_STARTED:
		case 0:
		default:
			continue;
		}

		if (s_licenseServer == NULL)
			continue;

		char rifName[48];
		char contentId[112];
		char mountPoint[16];
		bool mounted = false;
		int updRet = 0;

		if (s_licIsPsp) {
			sce_paf_memset(mountPoint, 0, sizeof(mountPoint));
			updRet = sceAppMgrWorkDirMount(
				202, reinterpret_cast<ScePfsRndDriveId *>(mountPoint));
			if (updRet != 0)
				continue;
			sce_paf_memcpy(rifName, s_licRifName, sizeof(rifName));
			sce_paf_memcpy(contentId, s_licContentId, sizeof(contentId));
			mounted = true;
		} else {
			int r = sceAppMgrCheckRifGD(orgPath, contentId);
			if (r != APPMGR_ERROR_LICENSE_EXPIRED && r < 0)
				continue;
			SceUInt64 licAcct = 0;
			sce_paf_memcpy(&licAcct, contentId + 48, sizeof(licAcct));
			if (sceNpDrmGetRifName(rifName, licAcct) < 0)
				continue;
		}

		GameLicenseUpdateArgs args;
		args.contentId = contentId;
		args.epw = epwStr.c_str();
		args.titleId = titleId;
		args.rifName = rifName;
		args.isPsp = mounted ? 1 : 0;
		updRet = s_licenseServer->UpdateLicense(&args);
		if (mounted)
			sceAppMgrUmount(mountPoint);
		if (updRet == LICENSE_ERROR_ABORT)
			break;
	}

	return s_licenseServer->Term();
}

__attribute__((noinline)) static void licInitServer(void)
{
	s_licenseServer = new GameLicenseServer;
}

__attribute__((noinline)) static void licTermServer(void)
{
	if (s_licenseServer != NULL) {
		delete s_licenseServer;
		s_licenseServer = NULL;
	}
}

UpdateLicenseJob::UpdateLicenseJob()
	: DailyCheckerJobBase("SceUpdateLicenseJob", NULL)
{
	licInitServer();
}

UpdateLicenseJob::~UpdateLicenseJob()
{
	licTermServer();
}

bool UpdateLicenseJob::ShouldRun(void)
{
	bool result = false;
	if (dcIsPsPlusMember() && dcIsAutoUpdateEnabled())
		result = true;
	return result;
}

bool UpdateLicenseJob::IsCritical(void)
{
	return true;
}

int UpdateLicenseJob::Run(void)
{
	return licRunUpdate();
}

int licFinish(int)
{
	return 0;
}

void UpdateLicenseJob::Finish(int result)
{
	licFinish(result);
}
