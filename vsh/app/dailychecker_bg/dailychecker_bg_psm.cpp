/*
 * dailychecker_bg_psm.cpp: ScePsmJob (0x81008EA4..0x8100A0D8).
 * Checks installed PlayStation Mobile (mb/mba) titles for newer runtime/app
 * versions and writes System/update.sys and System/updateinfo.xml.
 */
#include "dailychecker_bg.h"

#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <kernel/appmgr.h>
#include <kernel/iofilemgr.h>
#include <kernel/sysmodule.h>
#include <kernel/sysmodule_ids.h>
#include <libhmac.h>
#include <vsh/app/shell/src/livespace_db/appinfo_sclient_g.h>
#include "psm_update.h"

extern "C" {
int sceAppMgrUmount(const char *mountPoint);
int scePsmDrmKdcInit(SceSize size, void *work, const char *dir);
int SceDrmPsmKdc_7EE0F1BC(void);
int SceDrmPsmKdc_FAFA8C6A(SceUInt32 lo, SceUInt32 hi, void *outInfo);
int SceDrmPsmKdc_BEDD3A8B(void *ticket, SceSize ticketSize, void *outA, void *outB);
int SceNpManager_8D7981D4(void);
int SceNpManager_7CE94530(int ctxId, void *buf, SceSize *size);
int SceNpManager_80036A44(int ctxId);
int sceRegMgrGetKeyBin(const char *category, const char *name, void *buf, SceSize size);
}

#define PSM_KDC_WORK_SIZE		0x8000u
#define PSM_ERROR_NP_NOT_READY		((SceInt32)0x80AF0080)

static void *s_psmKdcWork;

static int psmCheckAllTitles(void)
{
	AppInfoSClientG client;
	int ret = client.Initialize();
	if (ret != 0)
		return ret;

	static const char *kPsmCats[2] = { "mb", "mba" };
	paf::vector<paf::string> titles;
	ret = client.GetTitlesByCategory(kPsmCats, 2, 100, &titles);
	if (ret != 0)
		return ret;

	for (size_t i = 0; i < titles.size(); ++i) {
		paf::string titleId = titles[i];
		char mountPoint[16];
		if (sceAppMgrAppDataMountById(0x6A, titleId.c_str(),
					      reinterpret_cast<ScePfsRndDriveId *>(mountPoint)) != 0)
			continue;

		paf::string appInfoPath = paf::string(mountPoint) + "/Application/app.info";
		paf::string latestVer = psmFetchLatestVersion(titleId.c_str());
		if (latestVer.empty()) {
			sceAppMgrUmount(mountPoint);
			continue;
		}

		paf::string currentVer = psmReadCurrentVersion(appInfoPath);
		if (currentVer.empty()) {
			sceAppMgrUmount(mountPoint);
			continue;
		}
		sceAppMgrUmount(mountPoint);

		float curF = static_cast<float>(sce_paf_atof(currentVer.c_str()));
		float latF = static_cast<float>(sce_paf_atof(latestVer.c_str()));
		if (curF >= latF)
			continue;

		char verBuf[0x40];
		sce_paf_memset(verBuf, 0, sizeof(verBuf));
		sce_paf_memcpy(verBuf, latestVer.c_str(), latestVer.size());
		paf::string pkgUrl = psmBuildPackageUrl(titleId.c_str(), verBuf);
		if (pkgUrl.empty())
			continue;

		char rwMount[16];
		if (sceAppMgrAppDataMountById(0x6B, titleId.c_str(),
					      reinterpret_cast<ScePfsRndDriveId *>(rwMount)) != 0)
			continue;

		paf::string sysPath = paf::string(rwMount) + "/System/update.sys";
		if (psmWriteTextFile(pkgUrl, sysPath) >= 0) {
			paf::string infoUrl;
			SceUInt32 flags;
			if (psmGetUpdateInfoUrl(&infoUrl, verBuf, &flags) >= 0) {
				paf::string xmlPath = paf::string(rwMount) +
						      "/System/updateinfo.xml";
				psmFetchUpdateInfo(infoUrl.c_str(), xmlPath.c_str());
			}
		}
		sceAppMgrUmount(rwMount);
	}
	return 0;
}

static int psmInitKdcAndCheck(void)
{
	int err = 0;
	if (sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_DRM_PSM_KDC) < 0)
		return DAILYCHECKER_ERROR_PSM_INIT;

	s_psmKdcWork = sce_paf_malloc(PSM_KDC_WORK_SIZE);
	if (s_psmKdcWork == NULL) {
		sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DRM_PSM_KDC);
		return DAILYCHECKER_ERROR_PSM_INIT;
	}

	if (scePsmDrmKdcInit(PSM_KDC_WORK_SIZE, s_psmKdcWork, "ux0:psm") < 0) {
		sce_paf_free(s_psmKdcWork);
		sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DRM_PSM_KDC);
		return DAILYCHECKER_ERROR_PSM_INIT;
	}

	int npCtx = SceNpManager_8D7981D4();
	if (npCtx == -1) {
		SceDrmPsmKdc_7EE0F1BC();
		sce_paf_free(s_psmKdcWork);
		s_psmKdcWork = NULL;
		sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DRM_PSM_KDC);
		err = PSM_ERROR_NP_NOT_READY;
	} else {
		SceSize ticketSize = 0;
		SceUInt8 *ticket = NULL;
		if (SceNpManager_7CE94530(npCtx, NULL, &ticketSize) == 0) {
			ticket = new SceUInt8[ticketSize];
			SceNpManager_7CE94530(npCtx, ticket, &ticketSize);
		}
		SceNpManager_80036A44(npCtx);

		SceUInt32 accountId[2] = { 0, 0 };
		int keyRet = sceRegMgrGetKeyBin("/CONFIG/NP", "account_id", accountId,
						sizeof(accountId));
		if (keyRet == 0) {
			SceUInt8 kdcInfo[0x10];
			if (SceDrmPsmKdc_FAFA8C6A(accountId[0], accountId[1], kdcInfo) == 1) {
				SceUInt8 outA[4];
				SceUInt8 outB[4];
				keyRet = SceDrmPsmKdc_BEDD3A8B(ticket, ticketSize, outA, outB);
			}
		}
		delete[] ticket;
		if (keyRet != 0) {
			SceDrmPsmKdc_7EE0F1BC();
			sce_paf_free(s_psmKdcWork);
			s_psmKdcWork = NULL;
			sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DRM_PSM_KDC);
			err = keyRet;
		}
	}

	if (err == DAILYCHECKER_ERROR_PSM_INIT)
		return DAILYCHECKER_ERROR_PSM_INIT;

	psmCheckAllTitles();
	if (err == 0) {
		SceDrmPsmKdc_7EE0F1BC();
		sce_paf_free(s_psmKdcWork);
		s_psmKdcWork = NULL;
		sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DRM_PSM_KDC);
	}
	return 0;
}

int psmInit(void)
{
	return 0;
}

int psmTerm(void)
{
	return 0;
}

PsmJob::PsmJob()
	: DailyCheckerJobBase("ScePsmJob", NULL)
{
	psmInit();
}

PsmJob::~PsmJob()
{
	psmTerm();
}

int PsmJob::Run(void)
{
	return psmInitKdcAndCheck();
}

int psmFinish(int)
{
	return 0;
}

void PsmJob::Finish(int result)
{
	psmFinish(result);
}
