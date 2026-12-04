/*
 * SceVideoImportDialogPlugin: System registry settings reader (date/time format,
 * language, parental level), locale date/time formatter (%m/%Y, %Y/%m, %x %X),
 * and video import eligibility / constraint validator.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <file/localfile.h>
#include <common/char_encoding.h>
#include <versatileparam/idparam.h>
#include "video_registry_prefs.h"

extern "C" int sceRegMgrSystemParamGetInt(int id, int *buf);

using namespace paf;

static wstring LookupLocaleMsg(Plugin *plugin, const char *key, const char *fallback)
{
	if (plugin != NULL && key != NULL) {
		const wchar_t *res = plugin->GetString(IDParam(key));
		if (res != NULL && res[0] != 0)
			return wstring(res, sce_paf_wcslen(res));
	}
	wstring out;
	if (fallback != NULL)
		common::Utf8ToUtf16(string(fallback), &out, 8);
	return out;
}

void VideoLocaleDateFormatter::BreakDownLocalTime(SceInt64 unixSeconds,
						  SceInt32 tzOffsetMinutes,
						  SceInt32 &outYear, SceInt32 &outMonth,
						  SceInt32 &outDay, SceInt32 &outHour,
						  SceInt32 &outMinute,
						  SceInt32 &outSecond)
{
	SceInt64 adj = unixSeconds + (SceInt64)tzOffsetMinutes * 60;
	if (adj < 0)
		adj = 0;
	SceUInt32 sec32 = (SceUInt32)adj;
	SceUInt32 days = sec32 / 86400u;
	SceUInt32 rem = sec32 % 86400u;
	outHour = (SceInt32)(rem / 3600u);
	rem %= 3600u;
	outMinute = (SceInt32)(rem / 60u);
	outSecond = (SceInt32)(rem % 60u);

	SceInt32 year = 1970;
	while (true) {
		bool leap = ((year % 4) == 0 && ((year % 100) != 0 || (year % 400) == 0));
		SceUInt32 yearDays = leap ? 366u : 365u;
		if (days < yearDays)
			break;
		days -= yearDays;
		++year;
	}
	static const SceUInt8 kMonthLen[12] = {
		31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
	};
	bool isLeap = ((year % 4) == 0 && ((year % 100) != 0 || (year % 400) == 0));
	SceInt32 month = 1;
	for (SceInt32 m = 0; m < 12; ++m) {
		SceUInt32 md = kMonthLen[m] + ((m == 1 && isLeap) ? 1u : 0u);
		if (days < md) {
			month = m + 1;
			break;
		}
		days -= md;
	}
	outYear = year;
	outMonth = month;
	outDay = (SceInt32)(days + 1u);
}

void VideoLocaleDateFormatter::LoadDefaultsForLanguage(SceInt32 language,
						       VideoSystemLocalePrefs &outPrefs)
{
	outPrefs = VideoSystemLocalePrefs();
	outPrefs.systemLanguage = language;
	if (language == 0 || language == 9 || language == 10 || language == 11) {
		outPrefs.dateFormat = VIDEO_DATE_FMT_YMD;
		outPrefs.timeFormat = VIDEO_TIME_FMT_24H;
	} else if (language == 1) {
		outPrefs.dateFormat = VIDEO_DATE_FMT_MDY;
		outPrefs.timeFormat = VIDEO_TIME_FMT_12H;
	} else {
		outPrefs.dateFormat = VIDEO_DATE_FMT_DMY;
		outPrefs.timeFormat = VIDEO_TIME_FMT_24H;
	}
}

wstring VideoLocaleDateFormatter::FormatYearMonth(SceInt64 unixSeconds,
						  const VideoSystemLocalePrefs &prefs)
{
	SceInt32 y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0;
	BreakDownLocalTime(unixSeconds, prefs.tzOffsetMinutes, y, mo, d, h, mi, s);
	char buf[32];
	if (prefs.dateFormat == VIDEO_DATE_FMT_YMD)
		sce_paf_snprintf(buf, sizeof(buf), "%04d/%02d", (int)y, (int)mo);
	else
		sce_paf_snprintf(buf, sizeof(buf), "%02d/%04d", (int)mo, (int)y);
	wstring out;
	common::Utf8ToUtf16(string(buf), &out, 8);
	return out;
}

wstring VideoLocaleDateFormatter::FormatShortDate(SceInt64 unixSeconds,
						  const VideoSystemLocalePrefs &prefs)
{
	SceInt32 y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0;
	BreakDownLocalTime(unixSeconds, prefs.tzOffsetMinutes, y, mo, d, h, mi, s);
	char buf[32];
	if (prefs.dateFormat == VIDEO_DATE_FMT_MDY)
		sce_paf_snprintf(buf, sizeof(buf), "%02d/%02d/%04d", (int)mo, (int)d, (int)y);
	else if (prefs.dateFormat == VIDEO_DATE_FMT_DMY)
		sce_paf_snprintf(buf, sizeof(buf), "%02d/%02d/%04d", (int)d, (int)mo, (int)y);
	else
		sce_paf_snprintf(buf, sizeof(buf), "%04d/%02d/%02d", (int)y, (int)mo, (int)d);
	wstring out;
	common::Utf8ToUtf16(string(buf), &out, 8);
	return out;
}

wstring VideoLocaleDateFormatter::FormatClockTime(SceInt32 hour24, SceInt32 minute,
						  VideoTimeFormatKind timeFormat)
{
	char buf[32];
	if (timeFormat == VIDEO_TIME_FMT_12H) {
		const char *suffix = (hour24 >= 12) ? "PM" : "AM";
		SceInt32 hour12 = hour24 % 12;
		if (hour12 == 0)
			hour12 = 12;
		sce_paf_snprintf(buf, sizeof(buf), "%d:%02d %s",
				 (int)hour12, (int)minute, suffix);
	} else {
		sce_paf_snprintf(buf, sizeof(buf), "%02d:%02d", (int)hour24, (int)minute);
	}
	wstring out;
	common::Utf8ToUtf16(string(buf), &out, 8);
	return out;
}

wstring VideoLocaleDateFormatter::FormatFullDateTime(SceInt64 unixSeconds,
						     const VideoSystemLocalePrefs &prefs)
{
	SceInt32 y = 0, mo = 0, d = 0, h = 0, mi = 0, s = 0;
	BreakDownLocalTime(unixSeconds, prefs.tzOffsetMinutes, y, mo, d, h, mi, s);
	wstring out = FormatShortDate(unixSeconds, prefs);
	out.append(L" ");
	out.append(FormatClockTime(h, mi, prefs.timeFormat));
	return out;
}

string VideoImportValidator::ExtractFileExtensionLower(const string &path)
{
	const char *str = path.c_str();
	size_t len = path.size();
	size_t dotPos = len;
	for (size_t i = len; i > 0; --i) {
		char ch = str[i - 1];
		if (ch == '/' || ch == '\\' || ch == ':')
			break;
		if (ch == '.') {
			dotPos = i;
			break;
		}
	}
	if (dotPos >= len)
		return string();
	string ext;
	for (size_t i = dotPos; i < len; ++i) {
		char ch = str[i];
		if (ch >= 'A' && ch <= 'Z')
			ch = (char)(ch - 'A' + 'a');
		ext.append(1, ch);
	}
	return ext;
}

bool VideoImportValidator::HasSupportedExtension(const string &path, bool allowMgv)
{
	string ext = ExtractFileExtensionLower(path);
	if (ext.empty())
		return false;
	if (sce_paf_strcmp(ext.c_str(), "mp4") == 0 ||
	    sce_paf_strcmp(ext.c_str(), "m4v") == 0) {
		return true;
	}
	if (allowMgv && sce_paf_strcmp(ext.c_str(), "mgv") == 0)
		return true;
	return false;
}

VideoValidationIssue VideoImportValidator::ValidateExtendedRecord(
	const VideoExtendedRecord &record,
	const VideoImportConstraints &constraints,
	SceInt32 systemParentalLevel, SceInt64 nowTimeSec)
{
	if (record.mrid <= 0 || record.contentPath.empty())
		return VIDEO_VALID_ERR_NOT_FOUND;
	if (record.status != 0)
		return VIDEO_VALID_ERR_CORRUPT_STATUS;
	if (!constraints.allowDrmContent && !record.drmString.empty())
		return VIDEO_VALID_ERR_DRM_PROTECTED;
	if (constraints.enforceParentalControl && systemParentalLevel > 0 &&
	    record.parentalLevel > systemParentalLevel) {
		return VIDEO_VALID_ERR_PARENTAL_LOCKED;
	}
	if (record.expireTime > 0 && nowTimeSec > 0 && record.expireTime <= nowTimeSec)
		return VIDEO_VALID_ERR_RENTAL_EXPIRED;
	if (!HasSupportedExtension(record.contentPath, constraints.allowMgvContainer))
		return VIDEO_VALID_ERR_UNSUPPORTED_EXT;
	if (constraints.maxFileSizeBytes > 0 &&
	    record.fileSize > constraints.maxFileSizeBytes) {
		return VIDEO_VALID_ERR_OVERSIZED_FILE;
	}
	if ((constraints.maxWidth > 0 && record.width > constraints.maxWidth) ||
	    (constraints.maxHeight > 0 && record.height > constraints.maxHeight)) {
		return VIDEO_VALID_ERR_INVALID_RESOLUTION;
	}
	return VIDEO_VALID_OK;
}

wstring VideoImportValidator::DescribeValidationIssue(Plugin *plugin,
						      VideoValidationIssue issue)
{
	switch (issue) {
	case VIDEO_VALID_ERR_NOT_FOUND:
		return LookupLocaleMsg(plugin, "msg_video_not_found",
				       "The video file could not be found.");
	case VIDEO_VALID_ERR_CORRUPT_STATUS:
		return LookupLocaleMsg(plugin, "msg_video_corrupt",
				       "This video file is corrupted.");
	case VIDEO_VALID_ERR_DRM_PROTECTED:
		return LookupLocaleMsg(plugin, "msg_video_drm",
				       "Protected videos cannot be imported.");
	case VIDEO_VALID_ERR_PARENTAL_LOCKED:
		return LookupLocaleMsg(plugin, "msg_parental_locked",
				       "Restricted by Parental Controls.");
	case VIDEO_VALID_ERR_RENTAL_EXPIRED:
		return LookupLocaleMsg(plugin, "msg_expired",
				       "This rental video has expired.");
	case VIDEO_VALID_ERR_UNSUPPORTED_EXT:
		return LookupLocaleMsg(plugin, "msg_unsupported_format",
				       "Unsupported video format.");
	case VIDEO_VALID_ERR_OVERSIZED_FILE:
		return LookupLocaleMsg(plugin, "msg_file_too_large",
				       "This video file is too large.");
	case VIDEO_VALID_ERR_INVALID_RESOLUTION:
		return LookupLocaleMsg(plugin, "msg_resolution_unsupported",
				       "This video resolution is not supported.");
	default:
		return wstring();
	}
}

SceInt32 VideoImportValidator::MapIssueToErrorCode(VideoValidationIssue issue)
{
	switch (issue) {
	case VIDEO_VALID_OK:
		return SCE_OK;
	case VIDEO_VALID_ERR_NOT_FOUND:
		return -2146396510;
	case VIDEO_VALID_ERR_CORRUPT_STATUS:
		return -2146396507;
	case VIDEO_VALID_ERR_DRM_PROTECTED:
	case VIDEO_VALID_ERR_PARENTAL_LOCKED:
	case VIDEO_VALID_ERR_RENTAL_EXPIRED:
		return -2146396506;
	default:
		return -2146396505;
	}
}

SceUInt32 VideoCodecProfileClassifier::EstimateBitrateKbps(SceUInt64 fileSizeBytes,
							   SceUInt32 durationSeconds)
{
	if (durationSeconds == 0 || fileSizeBytes == 0)
		return 0;
	/* Scale bytes down to kilobits using shift to avoid 64-bit software division */
	SceUInt64 kb = fileSizeBytes >> 7;
	if (kb > 0xFFFFFFFFULL)
		kb = 0xFFFFFFFFULL;
	return (SceUInt32)kb / durationSeconds;
}

const char *VideoCodecProfileClassifier::ClassifyResolutionTier(SceUInt32 width,
								SceUInt32 height)
{
	if (width >= 1920 || height >= 1080)
		return "1080p HD";
	if (width >= 1280 || height >= 720)
		return "720p HD";
	if (width >= 960 || height >= 544)
		return "544p Vita";
	if (width >= 720 || height >= 480)
		return "480p SD";
	if (width >= 480 || height >= 272)
		return "272p Portable";
	return "SD";
}

void VideoCodecProfileClassifier::ClassifyRecord(const VideoExtendedRecord &record,
						 VideoStreamProfileSummary &outSummary)
{
	outSummary.approxBitrateKbps = EstimateBitrateKbps(record.fileSize,
							   record.duration);
	outSummary.resolutionTierLabel = ClassifyResolutionTier(record.width,
								record.height);
	string ext = VideoImportValidator::ExtractFileExtensionLower(record.contentPath);
	if (sce_paf_strcmp(ext.c_str(), "mgv") == 0)
		outSummary.containerLabel = "MGV";
	else if (sce_paf_strcmp(ext.c_str(), "m4v") == 0)
		outSummary.containerLabel = "M4V";
	else
		outSummary.containerLabel = "MP4";
	outSummary.isHighDefinition = (record.width >= 1280 || record.height >= 720);
	outSummary.isVitaNativeResolution = (record.width == 960 && record.height == 544);
}

wstring VideoCodecProfileClassifier::FormatBitrateLabel(SceUInt32 kbps)
{
	char buf[48];
	if (kbps >= 1000u) {
		SceUInt32 mbpsInt = kbps / 1000u;
		SceUInt32 mbpsFrac = (kbps % 1000u) / 100u;
		sce_paf_snprintf(buf, sizeof(buf), "%u.%u Mbps",
				 (unsigned int)mbpsInt, (unsigned int)mbpsFrac);
	} else {
		sce_paf_snprintf(buf, sizeof(buf), "%u kbps", (unsigned int)kbps);
	}
	wstring out;
	common::Utf8ToUtf16(string(buf), &out, 8);
	return out;
}

wstring VideoCodecProfileClassifier::FormatProfileSummaryLine(
	const VideoExtendedRecord &record)
{
	VideoStreamProfileSummary prof;
	ClassifyRecord(record, prof);
	char buf[128];
	sce_paf_snprintf(buf, sizeof(buf), "%s | %s (%ux%u)",
			 prof.containerLabel, prof.resolutionTierLabel,
			 (unsigned int)record.width, (unsigned int)record.height);
	wstring out;
	common::Utf8ToUtf16(string(buf), &out, 8);
	if (prof.approxBitrateKbps > 0) {
		out.append(L" - ");
		out.append(FormatBitrateLabel(prof.approxBitrateKbps));
	}
	return out;
}

SceInt32 VideoSystemParamReader::ReadSystemLanguage(SceInt32 fallbackLanguage)
{
	int val = fallbackLanguage;
	if (sceRegMgrSystemParamGetInt(1, &val) == SCE_OK && val >= 0 && val <= 19)
		return (SceInt32)val;
	return fallbackLanguage;
}

SceInt32 VideoSystemParamReader::ReadParentalControlLevel()
{
	int val = 0;
	if (sceRegMgrSystemParamGetInt(10, &val) == SCE_OK && val >= 0 && val <= 11)
		return (SceInt32)val;
	return 0;
}

VideoDateFormatKind VideoSystemParamReader::ReadDateFormat(SceInt32 language)
{
	int val = -1;
	if (sceRegMgrSystemParamGetInt(4, &val) == SCE_OK) {
		if (val == 0)
			return VIDEO_DATE_FMT_YMD;
		if (val == 1)
			return VIDEO_DATE_FMT_MDY;
		if (val == 2)
			return VIDEO_DATE_FMT_DMY;
	}
	VideoSystemLocalePrefs def;
	VideoLocaleDateFormatter::LoadDefaultsForLanguage(language, def);
	return def.dateFormat;
}

VideoTimeFormatKind VideoSystemParamReader::ReadTimeFormat(SceInt32 language)
{
	int val = -1;
	if (sceRegMgrSystemParamGetInt(5, &val) == SCE_OK) {
		if (val == 0)
			return VIDEO_TIME_FMT_12H;
		if (val == 1)
			return VIDEO_TIME_FMT_24H;
	}
	VideoSystemLocalePrefs def;
	VideoLocaleDateFormatter::LoadDefaultsForLanguage(language, def);
	return def.timeFormat;
}

bool VideoSystemParamReader::IsCircleEnterButton()
{
	int val = 1;
	if (sceRegMgrSystemParamGetInt(1000, &val) == SCE_OK)
		return (val == 0);
	return false;
}

SceInt32 VideoSystemParamReader::ReadAllSystemPrefs(VideoSystemLocalePrefs &outPrefs)
{
	SceInt32 lang = ReadSystemLanguage(1);
	VideoLocaleDateFormatter::LoadDefaultsForLanguage(lang, outPrefs);
	outPrefs.dateFormat = ReadDateFormat(lang);
	outPrefs.timeFormat = ReadTimeFormat(lang);
	outPrefs.parentalLevel = ReadParentalControlLevel();
	return SCE_OK;
}

wstring VideoSystemParamReader::FormatSelectionBanner(
	Plugin *plugin, const VideoExtendedRecord &record,
	const VideoSystemLocalePrefs &prefs)
{
	wstring out;
	if (!record.title.empty()) {
		common::Utf8ToUtf16(record.title, &out, 8);
	} else {
		out = LookupLocaleMsg(plugin, "title", "Video");
	}
	out.append(L" (");
	out.append(VideoContentDetailLoader::FormatCompactDuration(record.duration));
	if (record.lastUpdatedTime > 0) {
		out.append(L", ");
		out.append(VideoLocaleDateFormatter::FormatShortDate(
			record.lastUpdatedTime, prefs));
	}
	out.append(L")");
	return out;
}

static const VideoErrorDescriptor kVideoErrorTable[] = {
	{ -2146396512, "msg_err_no_work_mem", "Could not allocate dialog memory.", false, true },
	{ -2146396511, "msg_err_api_name", "Invalid dialog API state.", false, true },
	{ -2146396510, "msg_no_video", "There are no videos.", false, false },
	{ -2146396507, "msg_db_corrupt", "The video database is corrupted.", true, false },
	{ -2146396506, "msg_video_restricted", "This video cannot be imported.", false, false },
	{ -2146396505, "msg_unsupported_format", "Unsupported video file format.", false, false },
	{ -2147418111, "msg_err_generic", "An error has occurred.", false, true }
};

SceUInt32 VideoDialogErrorCatalog::GetErrorTableCount()
{
	return (SceUInt32)(sizeof(kVideoErrorTable) / sizeof(kVideoErrorTable[0]));
}

const VideoErrorDescriptor *VideoDialogErrorCatalog::FindError(SceInt32 errorCode)
{
	SceUInt32 n = GetErrorTableCount();
	for (SceUInt32 i = 0; i < n; ++i) {
		if (kVideoErrorTable[i].errorCode == errorCode)
			return &kVideoErrorTable[i];
	}
	return &kVideoErrorTable[n - 1];
}

wstring VideoDialogErrorCatalog::ResolveErrorMessage(Plugin *plugin, SceInt32 errorCode)
{
	const VideoErrorDescriptor *desc = FindError(errorCode);
	if (desc == NULL)
		return LookupLocaleMsg(plugin, "msg_err_generic", "An error has occurred.");
	return LookupLocaleMsg(plugin, desc->resourceKey, desc->fallbackMessage);
}

bool VideoDialogErrorCatalog::RequiresDatabaseRecovery(SceInt32 errorCode)
{
	const VideoErrorDescriptor *desc = FindError(errorCode);
	return (desc != NULL) && desc->triggersDbRecovery;
}

bool VideoDialogErrorCatalog::IsFatalDialogError(SceInt32 errorCode)
{
	const VideoErrorDescriptor *desc = FindError(errorCode);
	return (desc != NULL) && desc->isFatalToDialog;
}

static SceUInt32 ReadBE32(const SceUInt8 *p)
{
	return ((SceUInt32)p[0] << 24) | ((SceUInt32)p[1] << 16) |
	       ((SceUInt32)p[2] << 8) | (SceUInt32)p[3];
}

bool VideoDatabaseIntegrityProbe::InspectSqliteHeader(const char *dbPath,
						      VideoDbHeaderInfo &outInfo)
{
	sce_paf_memset(&outInfo, 0, sizeof(outInfo));
	if (dbPath == NULL || dbPath[0] == '\0')
		return false;
	SceInt32 openErr = 0;
	common::SharedPtr<File> fp = LocalFile::Open(dbPath, 1, 0, &openErr);
	if (fp.get() == NULL || openErr < 0)
		return false;
	SceUInt8 hdr[64];
	if (fp->Read(hdr, sizeof(hdr)) < 48)
		return false;
	static const char kSqliteMagic[16] = "SQLite format 3";
	if (sce_paf_memcmp(hdr, kSqliteMagic, 16) != 0)
		return false;
	outInfo.validSqliteMagic = true;
	SceUInt32 rawPage = ((SceUInt32)hdr[16] << 8) | (SceUInt32)hdr[17];
	outInfo.pageSize = (rawPage == 1u) ? 65536u : rawPage;
	outInfo.changeCounter = ReadBE32(hdr + 24);
	outInfo.schemaCookie = ReadBE32(hdr + 40);
	return (outInfo.pageSize >= 512u && outInfo.pageSize <= 65536u);
}

bool VideoDatabaseIntegrityProbe::VerifyMountAndDatabase(const char *mountPoint,
							 const char *dbPath,
							 VideoDbHeaderInfo &outInfo)
{
	if (InspectSqliteHeader(dbPath, outInfo))
		return true;
	if (mountPoint != NULL && mountPoint[0] != '\0') {
		string altPath(mountPoint);
		altPath += "/AVContent.db";
		return InspectSqliteHeader(altPath.c_str(), outInfo);
	}
	return false;
}
