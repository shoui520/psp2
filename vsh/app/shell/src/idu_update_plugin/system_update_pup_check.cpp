/*
 * system_update_pup_check.cpp: PUP applicability, differential base-version
 * verification, and PupChecker file/version helpers for idu_update_plugin.
 */
#include "idu_update_jobs.h"

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/string.h>
#include <std/stdlib.h>
#include <file/localfile.h>
#include <updater_core/updater_core.h>
#include <kernel/update_mgr.h>
#include <vshbridge.h>
#include <index_dat.h>

using namespace paf;

/* 0x8100A744 (CEX) / 0x8100A644 (TOOL) */
__attribute__((noinline)) int systemUpdateCheckPupVersionStub(void)
{
#ifdef FW_TYPE_TOOL
	if (sceSblUsPowerControl(8, 0) == (int)0x800F0233)
		return (int)0x80182802;
#endif
	return 0;
}

/* 0x81009BA0 */
int systemUpdateCheckPupApplicable(const char *pupPath, bool *outApplicable,
				   SystemUpdateResult *outResult)
{
	int ret = systemUpdateCheckPupVersionStub();
	if (ret != 0)
		return ret;

	*outApplicable = false;
	ret = sceUpdaterIsApplicablePup(pupPath);
	if (ret != 0)
		return ret;

	SceUpdaterDeviceInfo devInfo;
	int isCex = vshSblAimgrIsCEX();
	bool allowSame = false;
	if (isCex < 0) {
		outResult->error = SYSTEM_UPDATE_ERROR;
		outResult->detail = isCex;
		return 0;
	}

	if (isCex == 1) {
		isCex = sceUpdaterGetDeviceInfo(&devInfo);
		allowSame = false;
		if (isCex == 0)
			allowSame = (devInfo.m_qaf != 1);
	} else {
		allowSame = true;
	}

	if (isCex < 0) {
		outResult->error = SYSTEM_UPDATE_ERROR;
		outResult->detail = isCex;
		return 0;
	}

	if (allowSame) {
		*outApplicable = true;
		return 0;
	}

	SceUpdaterPupInformation pupInfo;
	int infoRet = sceUpdaterGetPupInformation(pupPath, &pupInfo);
	if (infoRet != 0) {
		outResult->error = SYSTEM_UPDATE_ERROR;
		outResult->detail = infoRet;
		return 0;
	}

	*outApplicable = (pupInfo.version != devInfo.m_version);
	return 0;
}

/* 0x8100A05E */
SystemUpdateResult systemUpdateCheckDiffPupBaseVersion(void)
{
	SystemUpdateResult res;
	SceUInt32 sysBuildNo = 0;
	SceUInt32 sysVersion = 0;
	SceUpdaterPupInformation pupInfo;

	int ret = sceUpdaterGetPupInformation(systemUpdateGetPupPath(), &pupInfo);
	bool isDiff = false;
	SceUInt32 baseVersion = 0;
	SceUInt32 baseBuildNo = 0;
	if (ret == 0) {
		baseVersion = pupInfo.baseVersion;
		baseBuildNo = pupInfo.baseBuildNo;
		isDiff = (pupInfo.attribute[0] & 4) != 0;
	}
	if (ret < 0) {
		res.error = SYSTEM_UPDATE_ERROR;
		res.detail = ret;
		return res;
	}

	if (!isDiff) {
		res.error = 0;
		res.detail = 0;
		return res;
	}

	ret = ReadDeviceAndVshBuildNumbers(&sysVersion, &sysBuildNo);
	if (ret < 0) {
		res.error = SYSTEM_UPDATE_ERROR;
		res.detail = ret;
		return res;
	}

	if (sysBuildNo != baseBuildNo) {
		res.error = SYSTEM_UPDATE_ERROR_DIFF_BUILD;
		res.detail = 0;
		return res;
	}

	if (sysVersion != baseVersion) {
		res.error = SYSTEM_UPDATE_ERROR_DIFF_VERSION;
		res.detail = 0;
		return res;
	}

	res.error = 0;
	res.detail = 0;
	return res;
}

/* 0x8100A250 */
SystemUpdateResult PupChecker::CheckPupFile(const char *pupPath, bool checkVersion)
{
	(void)checkVersion;
	SystemUpdateResult res;
	int openErr = 0;

	common::SharedPtr<File> file = LocalFile::Open(pupPath, 1, 0, &openErr);
	if (openErr != 0) {
		res.error = Bgdl_81130840(openErr, pupPath);
		res.detail = openErr;
		return res;
	}

	if (file.get() != NULL && file->IsOpened())
		file->Close();

	if (pupPath == NULL) {
		res.error = SYSTEM_UPDATE_ERROR;
		res.detail = 0;
		return res;
	}

	SceUpdaterPupInformation pupInfo;
	int infoRet = sceUpdaterGetPupInformation(pupPath, &pupInfo);
	if (infoRet != 0) {
		res.error = Bgdl_81130840(infoRet, pupPath);
		res.detail = infoRet;
		return res;
	}

	SceInt64 fileSize = LocalFile::GetFileSize(pupPath);
	if (fileSize < 0) {
		res.error = SYSTEM_UPDATE_ERROR_SIZE_MISMATCH;
		res.detail = (int)fileSize;
		return res;
	}

	if (pupInfo.fileSize != (SceUInt64)fileSize) {
		res.error = SYSTEM_UPDATE_ERROR_SIZE_MISMATCH;
		res.detail = 0;
		return res;
	}

	SystemUpdateResult appRes = { 0, 0 };
	bool applicable = false;
	int appRet = systemUpdateCheckPupApplicable(pupPath, &applicable, &appRes);
	if (appRet != 0) {
		appRes.error = Bgdl_81130840(appRet, pupPath);
		appRes.detail = appRet;
	} else if (appRes.error == 0 && !applicable) {
		appRes.error = SYSTEM_UPDATE_ERROR_NOT_APPLICABLE;
	}

	return appRes;
}

/* 0x8100A57E */
SystemUpdateResult PupChecker::ReadPupVersion(const char *pupPath, string *outVersion)
{
	SystemUpdateResult res = { 0, 0 };
	if (pupPath == NULL) {
		res.error = SYSTEM_UPDATE_ERROR;
		res.detail = 0;
		return res;
	}

	SceUInt64 segSize = 0;
	int ret = sceUpdaterVerifyPupSegment(pupPath, 0x100);
	if (ret != 0) {
		res.error = Bgdl_81130840(ret, pupPath);
		res.detail = ret;
		return res;
	}

	ret = sceUpdaterGetSegmentSize(pupPath, 0x100, &segSize);
	if (ret != 0) {
		res.error = Bgdl_81130840(ret, pupPath);
		res.detail = ret;
		return res;
	}

	if (segSize == 0) {
		res.error = SYSTEM_UPDATE_ERROR_EMPTY_VERSION;
		res.detail = 0;
		return res;
	}

	char *buf = new char[(size_t)(segSize + 1)];
	if (buf == NULL) {
		res.error = SYSTEM_UPDATE_ERROR_NO_MEMORY;
		res.detail = 0;
		return res;
	}

	ret = sceUpdaterParse(pupPath, 0x100, buf, segSize, 0);
	if (ret != 0) {
		res.error = Bgdl_81130840(ret, pupPath);
		res.detail = ret;
	} else {
		outVersion->assign(buf, (size_t)segSize);
		size_t nl = outVersion->find("\n");
		if (nl != string::npos)
			outVersion->erase(nl, 1);
	}

	delete[] buf;
	return res;
}
