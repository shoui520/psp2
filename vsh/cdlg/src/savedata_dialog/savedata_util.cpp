/*
 * SceSaveDataDialogPlugin: slot conversion, path rewriting, PSP SFO/stat I/O,
 * date/time comparison & formatting, and SDK version level helpers.
 */
#include <scetypes.h>
#include <rtc.h>
#include <kernel/iofilemgr.h>
#include <libkernel/libkernel.h>
#include <appmgr/appmgr.h>
#include <appmgr/appmgr_savedata.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>

namespace paf {
template<>
inline __attribute__((noinline))
wstring::size_type wstring::find(const wchar_t *str, size_type pos, size_type len) const
{
	if (len == 0 && pos <= count)
		return pos;

	size_type left = count - pos;

	if (pos < count && len <= left) {
		const wchar_t *at = ptr + pos;

		while (left != 0) {
			const wchar_t *found = char_traits<wchar_t>::find(at, *str);

			if (found == NULL)
				break;
			if (char_traits<wchar_t>::compare(found, str, len) == 0)
				return found - ptr;
			left -= found - at + 1;
			at = found + 1;
		}
	}
	return npos;
}
}
#include <plugin.h>
#include <common/char_encoding.h>
#include <common/encoded_string.h>
#include <datetime/datetime.h>
#include <versatileparam/idparam.h>
#include "savedata_dialog_plugin.h"
#include "savedata_job.h"

using namespace paf;

extern "C" {
int sceAppMgrPspSaveDataGetParams(void *paramBuf);
SceUInt32 sceKernelGetAllowedSdkVersionOnSystem(void);
}

namespace {

/* String resource hash for empty slot default title ("New Saved Data") */
static const SceUInt32 kEmptySlotDefaultTitleHash = 0xB2B0E85Fu;

/* AppMgr PSP PARAM.SFO query parameter buffer (1348 bytes = 0x544) */
struct AppmgrPspSaveDataQueryParam {
	char dirName[64];
	char title[128];
	char subTitle[128];
	char detail[1024];
	SceUInt8 parentalLev;
	SceUInt8 reserved[3];
};

static SceUInt32 s_callerSdkVersion = 0;
static SceUInt32 s_allowedSdkVersion = 0;
static SceInt32 s_sdkVersionLevel = 0;

} /* anonymous namespace */

void DumpSaveDataSlotDisplayInfo(const SaveDataSlotDisplayInfo *info)
{
	(void)info;
}

void DumpSaveDataVitaSlotEntry(const SaveDataVitaSlotEntry *entry)
{
	(void)entry;
}

SceInt32 ConvertVitaSlotEntryToDisplayInfo(const SaveDataVitaSlotEntry *entry,
	SaveDataSlotDisplayInfo *outInfo)
{
	outInfo->slotId = 0;
	outInfo->title.assign(L"", 0);
	outInfo->subTitle.assign(L"", 0);
	outInfo->detail.assign(L"", 0);
	outInfo->dirName.assign(L"", 0);
	outInfo->iconPath = "";
	outInfo->iconBuf = NULL;
	outInfo->iconBufSize = 0;
	outInfo->status = 0;
	outInfo->userParam = 0;
	sce_paf_memset(&outInfo->modifiedTime, 0, sizeof(outInfo->modifiedTime));
	outInfo->slotId = entry->slotId;
	outInfo->sizeKiB = 0;
	outInfo->existState = entry->existState;

	if (entry->existState == 1) {
		common::EncodedString enc;
		ScePafMisc_C11CB5E4(&enc, (const char *)entry->slotParam.title,
			common::EncodedString::Encoding_Utf8);
		const wchar_t *ws = ScePafMisc_53948F03(&enc);
		outInfo->title.assign(ws, ws != NULL ? sce_paf_wcslen(ws) : 0);
		ScePafMisc_B45A7521(&enc);

		ScePafMisc_C11CB5E4(&enc, (const char *)entry->slotParam.subTitle,
			common::EncodedString::Encoding_Utf8);
		ws = ScePafMisc_53948F03(&enc);
		outInfo->subTitle.assign(ws, ws != NULL ? sce_paf_wcslen(ws) : 0);
		ScePafMisc_B45A7521(&enc);

		ScePafMisc_C11CB5E4(&enc, (const char *)entry->slotParam.detail,
			common::EncodedString::Encoding_Utf8);
		ws = ScePafMisc_53948F03(&enc);
		outInfo->detail.assign(ws, ws != NULL ? sce_paf_wcslen(ws) : 0);
		ScePafMisc_B45A7521(&enc);

		ScePafMisc_C11CB5E4(&enc, (const char *)entry->slotParam.iconPath,
			common::EncodedString::Encoding_Utf8);
		const char *s = ScePafMisc_A7C6AF5C(&enc);
		outInfo->iconPath.assign(s, s != NULL ? sce_paf_strlen(s) : 0);
		ScePafMisc_B45A7521(&enc);

		outInfo->status = entry->slotParam.status;
		outInfo->userParam = entry->slotParam.userParam;
		outInfo->sizeKiB = entry->slotParam.sizeKiB;
		outInfo->modifiedTime = entry->slotParam.modifiedTime;
	} else if (entry->existState == 2) {
		if (entry->emptyParam.title != NULL) {
			common::EncodedString enc;
			ScePafMisc_C11CB5E4(&enc, (const char *)entry->emptyParam.title,
				common::EncodedString::Encoding_Utf8);
			const wchar_t *ws = ScePafMisc_53948F03(&enc);
			outInfo->title.assign(ws, ws != NULL ? sce_paf_wcslen(ws) : 0);
			ScePafMisc_B45A7521(&enc);
		} else {
			IDParam titleId(kEmptySlotDefaultTitleHash);
			const wchar_t *res = g_saveDataDialogPlugin->GetString(titleId);
			outInfo->title.assign(res, res != NULL ? sce_paf_wcslen(res) : 0);
		}

		if (entry->emptyParam.iconPath != NULL) {
			common::EncodedString enc;
			ScePafMisc_C11CB5E4(&enc, (const char *)entry->emptyParam.iconPath,
				common::EncodedString::Encoding_Utf8);
			const char *s = ScePafMisc_A7C6AF5C(&enc);
			outInfo->iconPath.assign(s, s != NULL ? sce_paf_strlen(s) : 0);
			ScePafMisc_B45A7521(&enc);
		} else {
			outInfo->iconPath = "";
		}
		outInfo->iconBuf = entry->emptyParam.iconBuf;
		outInfo->iconBufSize = entry->emptyParam.iconBufSize;
	}

	return SCE_OK;
}

const char *GetVitaSlotTitlePtr(const SaveDataVitaSlotEntry *entry)
{
	if (entry->existState == 1)
		return (const char *)entry->slotParam.title;
	if (entry->existState == 2)
		return (const char *)entry->emptyParam.title;
	return NULL;
}

void FormatModifiedTimeAndSize(paf::wstring *outText, const SceDateTime *dateTime,
	SceUInt32 sizeKiB)
{
	datetime::DateTime dt(0, 0, 0, 0, 0, 0, 0);
	dt.m_year = dateTime->year;
	dt.m_month = dateTime->month;
	dt.m_day = dateTime->day;
	dt.m_hour = dateTime->hour;
	dt.m_minute = dateTime->minute;
	dt.m_second = dateTime->second;
	dt.m_microsecond = dateTime->microsecond;

	wchar_t formatted[36];
	dt.Format(formatted, 36, L"%c", false);
	outText->assign(formatted, sce_paf_wcslen(formatted));

	if (sizeKiB != 0) {
		wstring sizeStr(L"");
		SaveDataFormatBytes64(&sizeStr, (SceUInt64)sizeKiB * 1024ULL);
		outText->append(L"  ", sce_paf_wcslen(L"  "));
		outText->append(sizeStr.c_str(), sizeStr.size());
	}
}

SceInt32 CompareSaveDataDateTime(const SceDateTime *lhs, const SceDateTime *rhs)
{
	if (lhs->year > rhs->year)
		return 1;
	if (lhs->year < rhs->year)
		return -1;
	if (lhs->month > rhs->month)
		return 1;
	if (lhs->month < rhs->month)
		return -1;
	if (lhs->day > rhs->day)
		return 1;
	if (lhs->day < rhs->day)
		return -1;
	if (lhs->hour > rhs->hour)
		return 1;
	if (lhs->hour < rhs->hour)
		return -1;
	if (lhs->minute > rhs->minute)
		return 1;
	if (lhs->minute < rhs->minute)
		return -1;
	if (lhs->second > rhs->second)
		return 1;
	if (lhs->second < rhs->second)
		return -1;
	if (lhs->microsecond > rhs->microsecond)
		return 1;
	if (lhs->microsecond < rhs->microsecond)
		return -1;
	return 0;
}

bool IsMemoryCardMediaType(const char *drive)
{
	SceInt32 mediaType = 0;
	if (sceAppMgrGetMediaTypeFromDrive(drive, &mediaType) < 0)
		return true;
	return (mediaType == 4 || mediaType == 1);
}

SceInt32 GetVitaSlotParamFromAppMgr(SceAppUtilSaveDataSlotId slotId,
	SceAppUtilSaveDataSlotParam *outParam, SceInt32 mountPointId)
{
	SceAppMgrSaveDataSlot req;
	sce_paf_memset(&req, 0, sizeof(req));
	req.size = sizeof(req);
	req.slotId = (SceUInt32)slotId;
	if (mountPointId == 1)
		sce_paf_strncpy((char *)req.mountPoint.data, "savedata1:", 15);
	else
		sce_paf_strncpy((char *)req.mountPoint.data, "savedata0:", 15);

	SceInt32 ret = sceAppMgrSaveDataSlotGetParam(&req);
	if (ret == SCE_OK) {
		sce_paf_memcpy(outParam, &req.slotParam, sizeof(SceAppUtilSaveDataSlotParam));
		return SCE_OK;
	}
	return ret;
}

void ParseMountPointConfig(const SceSaveDataDialogSlotConfigParam *config,
	SceInt32 *outMountPointId)
{
	if (outMountPointId == NULL)
		return;

	if (config != NULL && config->mountPoint != NULL) {
		if (sceClibStrncmp((const char *)config->mountPoint->data, "savedata1:", 11) == 0) {
			*outMountPointId = 1;
			return;
		}
	}
	*outMountPointId = 0;
}

void ParseSubDirConfig(const SceSaveDataDialogSlotConfigParam *config,
	paf::string *outSrcSubDir, paf::string *outDstSubDir)
{
	if (config != NULL && config->appSubDir != NULL) {
		*outSrcSubDir = "app0:";
		*outSrcSubDir += (const char *)config->appSubDir->srcDir;
		if (!outSrcSubDir->empty() && (*outSrcSubDir)[outSrcSubDir->size() - 1] == '/')
			outSrcSubDir->erase(outSrcSubDir->size() - 1, 1);

		*outDstSubDir = "app0:";
		*outDstSubDir += (const char *)config->appSubDir->dstDir;
		if (!outDstSubDir->empty() && (*outDstSubDir)[outDstSubDir->size() - 1] == '/')
			outDstSubDir->erase(outDstSubDir->size() - 1, 1);
	} else {
		*outSrcSubDir = "";
		*outDstSubDir = "";
	}
}

void RewriteSaveDataIconPath(const paf::string *srcSubDir, const paf::string *dstSubDir,
	SceInt32 mountPointId, const char *iconPath, paf::string *outPath)
{
	if (iconPath == NULL)
		return;

	if (iconPath[0] == 's') {
		*outPath = iconPath;
		if (mountPointId != 0 && sceClibStrncmp(iconPath, "savedata0:", 10) == 0)
			outPath->replace(8, 1, "1");
		return;
	}

	if (srcSubDir->empty() && dstSubDir->empty()) {
		*outPath = iconPath;
		return;
	}

	string normalizedIcon(iconPath);
	for (;;) {
		size_t colonPos = normalizedIcon.find(':');
		size_t slashPos = (colonPos != string::npos) ? (colonPos + 1) : 0;
		if (slashPos >= normalizedIcon.size() || normalizedIcon[slashPos] != '/')
			break;
		normalizedIcon.erase(slashPos, 1);
	}

	string normalizedSrc(srcSubDir->c_str());
	for (;;) {
		size_t colonPos = normalizedSrc.find(':');
		size_t slashPos = (colonPos != string::npos) ? (colonPos + 1) : 0;
		if (slashPos >= normalizedSrc.size() || normalizedSrc[slashPos] != '/')
			break;
		normalizedSrc.erase(slashPos, 1);
	}

	if (sceClibStrncmp(normalizedIcon.c_str(), normalizedSrc.c_str(), normalizedSrc.size()) == 0) {
		*outPath = *dstSubDir;
		if (!outPath->empty() && (*outPath)[outPath->size() - 1] != '/')
			*outPath += "/";
		*outPath += (normalizedIcon.c_str() + normalizedSrc.size());
	} else {
		*outPath = normalizedIcon;
	}
}

SceInt32 ConvertPspSlotEntryToDisplayInfo(const SaveDataPspSlotEntry *entry,
	SaveDataSlotDisplayInfo *outInfo)
{
	outInfo->slotId = 0;
	outInfo->title.assign(L"", 0);
	outInfo->subTitle.assign(L"", 0);
	outInfo->detail.assign(L"", 0);
	outInfo->dirName.assign(L"", 0);
	outInfo->iconPath = "";
	outInfo->iconBuf = NULL;
	outInfo->iconBufSize = 0;
	outInfo->status = 0;
	outInfo->userParam = 0;
	sce_paf_memset(&outInfo->modifiedTime, 0, sizeof(outInfo->modifiedTime));
	outInfo->slotId = (SceAppUtilSaveDataSlotId)entry->index;
	outInfo->sizeKiB = 0;
	outInfo->existState = entry->existState;

	if (entry->existState == 1) {
		string utf8Str;
		wstring utf16Str;

		utf8Str = entry->meta.title;
		common::Utf8ToUtf16(utf8Str, &utf16Str, 8);
		outInfo->title = utf16Str;

		utf8Str = entry->meta.subTitle;
		common::Utf8ToUtf16(utf8Str, &utf16Str, 8);
		outInfo->subTitle = utf16Str;

		utf8Str = entry->meta.dirName;
		common::Utf8ToUtf16(utf8Str, &utf16Str, 8);
		outInfo->dirName = utf16Str;

		outInfo->iconPath = entry->meta.iconPath;
		outInfo->userParam = entry->meta.parentalLev;
		outInfo->status = 0;
		outInfo->sizeKiB = entry->meta.sizeKiB;
		outInfo->modifiedTime = entry->meta.modifiedTime;
	} else if (GetSaveDataSdkVersionLevel() >= 4) {
		string utf8Dir(entry->meta.dirName);
		wstring utf16Dir;
		common::Utf8ToUtf16(utf8Dir, &utf16Dir, 8);
		outInfo->dirName = utf16Dir;
	}

	return SCE_OK;
}

SceInt32 BuildPspMetadata(const SceAppUtilPspSaveDataParamSfo *paramSfo,
	const SaveDataPspStatInfo *statInfo, SaveDataPspMetadata *outMeta)
{
	outMeta->existFlag = statInfo->existFlag;
	sceClibStrncpy(outMeta->title, (const char *)paramSfo->title, 127);
	sceClibStrncpy(outMeta->subTitle, (const char *)paramSfo->saveDataTitle, 127);
	sceClibStrncpy(outMeta->dirName, (const char *)paramSfo->saveDataDirectory, 31);
	outMeta->parentalLev = (SceInt32)paramSfo->parentalLev;
	outMeta->sizeKiB = statInfo->sizeKiB;
	sceClibMemcpy_safe(&outMeta->modifiedTime, &statInfo->modifiedTime, sizeof(SceDateTime));
	sceClibStrncpy(outMeta->iconPath, statInfo->iconPath, 127);
	return SCE_OK;
}

SceInt32 ReadPspSaveDataParamSfo(const char *dirName, const char *mountRoot,
	SceAppUtilPspSaveDataParamSfo *outSfo, SceInt32 queryFlags)
{
	(void)mountRoot;
	if (dirName == NULL)
		return SAVEDATA_DIALOG_ERROR_INTERNAL;

	SceUInt8 flags = (queryFlags == 0) ? 0xFFu : (SceUInt8)queryFlags;
	if ((flags & 0x8Fu) == 0)
		return SCE_OK;

	AppmgrPspSaveDataQueryParam query;
	sceClibMemset(&query, 0, sizeof(query));
	sceClibStrncpy(query.dirName, dirName, 63);

	SceInt32 ret = sceAppMgrPspSaveDataGetParams(&query);
	if (ret != SCE_OK)
		return ret;

	if ((flags & 0x01u) != 0)
		sceClibStrncpy((char *)outSfo->title, query.title, 127);
	if ((flags & 0x02u) != 0)
		sceClibStrncpy((char *)outSfo->saveDataTitle, query.subTitle, 127);
	if ((flags & 0x04u) != 0)
		sceClibStrncpy((char *)outSfo->detail, query.detail, 1023);
	if ((flags & 0x08u) != 0)
		sceClibStrncpy((char *)outSfo->saveDataDirectory, query.dirName, 31);
	if ((flags & 0x80u) != 0)
		outSfo->parentalLev = query.parentalLev;

	return SCE_OK;
}

SceInt32 ReadPspSaveDataStatInfo(const char *dirName, const char *mountRoot,
	SaveDataPspStatInfo *outStat, SceInt32 queryFlags)
{
	if (dirName == NULL)
		return SAVEDATA_DIALOG_ERROR_INTERNAL;

	SceUInt8 flags = (queryFlags == 0) ? 0xFFu : (SceUInt8)queryFlags;
	sce_paf_memset(outStat, 0, sizeof(*outStat));

	string filePath;
	char pathBuf[256];
	const char *root = (mountRoot != NULL) ? mountRoot : NULL;

	sceClibMemset(pathBuf, 0, sizeof(pathBuf));
	sceClibSnprintf(pathBuf, sizeof(pathBuf), "%s/PSP/SAVEDATA/%s/%s", root, dirName, "PARAM.SFO");
	filePath = pathBuf;

	if ((flags & 0x10u) != 0) {
		SceIoStat ioStat;
		if (sceIoGetstat(filePath.c_str(), &ioStat) == SCE_OK) {
			SceRtcTick ctimeTick;
			SceRtcTick mtimeTick;
			sceRtcGetTick(&ioStat.st_ctime, &ctimeTick);
			sceRtcGetTick(&ioStat.st_mtime, &mtimeTick);
			if (sceRtcCompareTick(&ctimeTick, &mtimeTick) > 0)
				sceClibMemcpy_safe(&outStat->modifiedTime, &ioStat.st_ctime, sizeof(SceDateTime));
			else
				sceClibMemcpy_safe(&outStat->modifiedTime, &ioStat.st_mtime, sizeof(SceDateTime));
		}
	}

	if ((flags & 0x40u) != 0) {
		sceClibMemset(pathBuf, 0, sizeof(pathBuf));
		sceClibSnprintf(pathBuf, sizeof(pathBuf), "%s/PSP/SAVEDATA/%s/%s", root, dirName, "ICON0.PNG");
		filePath = pathBuf;
		sceClibStrncpy(outStat->iconPath, filePath.c_str(), 63);
	}

	if ((flags & 0x20u) != 0) {
		sceClibMemset(pathBuf, 0, sizeof(pathBuf));
		sceClibSnprintf(pathBuf, sizeof(pathBuf), "%s/PSP/SAVEDATA/%s/%s", root, dirName, "");
		filePath = pathBuf;
		SceUID dfd = sceIoDopen(filePath.c_str());
		if (dfd >= 0) {
			SceIoDirent dirent;
			SceUInt32 totalBytes = 0;
			while (sceIoDread(dfd, &dirent) > 0)
				totalBytes += (SceUInt32)dirent.d_stat.st_size;
			sceIoDclose(dfd);
			outStat->sizeKiB = totalBytes >> 10;
		}
	}

	return SCE_OK;
}

void ReplaceNewlinesWithSpaces(paf::wstring *text)
{
	for (;;) {
		size_t pos = text->find(L"\n", 0, sce_paf_wcslen(L"\n"));
		if (pos == wstring::npos)
			break;
		text->replace(pos, 1, L" ");
	}
}

SceInt32 CheckSaveDataSdkVersion(SceUInt32 sdkVersion)
{
	if (s_callerSdkVersion == 0) {
		s_callerSdkVersion = SceLibKernel_9F793F84();
		if (s_callerSdkVersion == 0)
			return SAVEDATA_DIALOG_ERROR_NO_MEMORY_CARD;
	}

	if (s_allowedSdkVersion == 0) {
		s_allowedSdkVersion = sceKernelGetAllowedSdkVersionOnSystem();
		if (s_allowedSdkVersion == 0)
			return SAVEDATA_DIALOG_ERROR_NO_ALLOWED_SDK;
	}

	if (s_allowedSdkVersion < sdkVersion)
		return SAVEDATA_DIALOG_ERROR_INVALID_SDK_VER;

	SceInt32 level = 0;
	if (sdkVersion >= 0x01500000u) {
		level = 1;
		if (sdkVersion >= 0x01800000u) {
			level = 2;
			if (sdkVersion >= 0x02000000u) {
				level = 3;
				if (sdkVersion >= 0x02100000u) {
					level = 5;
					if (sdkVersion < 0x03300000u)
						level = 4;
				}
			}
		}
	}

	s_sdkVersionLevel = level;
	return SCE_OK;
}

SceInt32 GetSaveDataSdkVersionLevel(void)
{
	return s_sdkVersionLevel;
}
