/*
 * SceVideoImportDialogPlugin: System registry settings reader (date/time format,
 * language, parental level), locale date/time formatter (%m/%Y, %Y/%m, %x %X),
 * and video import eligibility / constraint validator.
 */
#ifndef VIDEOIMPORT_VIDEO_REGISTRY_PREFS_H
#define VIDEOIMPORT_VIDEO_REGISTRY_PREFS_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include "video_db.h"
#include "video_content_view.h"

enum VideoDateFormatKind {
	VIDEO_DATE_FMT_YMD = 0,
	VIDEO_DATE_FMT_MDY,
	VIDEO_DATE_FMT_DMY
};

enum VideoTimeFormatKind {
	VIDEO_TIME_FMT_12H = 0,
	VIDEO_TIME_FMT_24H
};

enum VideoValidationIssue {
	VIDEO_VALID_OK = 0,
	VIDEO_VALID_ERR_NOT_FOUND,
	VIDEO_VALID_ERR_CORRUPT_STATUS,
	VIDEO_VALID_ERR_DRM_PROTECTED,
	VIDEO_VALID_ERR_PARENTAL_LOCKED,
	VIDEO_VALID_ERR_RENTAL_EXPIRED,
	VIDEO_VALID_ERR_UNSUPPORTED_EXT,
	VIDEO_VALID_ERR_OVERSIZED_FILE,
	VIDEO_VALID_ERR_INVALID_RESOLUTION
};

struct VideoSystemLocalePrefs {
	VideoSystemLocalePrefs()
		: systemLanguage(1)
		, parentalLevel(0)
		, dateFormat(VIDEO_DATE_FMT_YMD)
		, timeFormat(VIDEO_TIME_FMT_24H)
		, tzOffsetMinutes(0)
	{
	}

	SceInt32 systemLanguage;
	SceInt32 parentalLevel;
	VideoDateFormatKind dateFormat;
	VideoTimeFormatKind timeFormat;
	SceInt32 tzOffsetMinutes;
};

struct VideoImportConstraints {
	VideoImportConstraints()
		: maxFileSizeBytes(0)
		, maxWidth(1920)
		, maxHeight(1080)
		, maxDurationSec(0)
		, allowDrmContent(false)
		, allowMgvContainer(true)
		, enforceParentalControl(true)
	{
	}

	SceUInt64 maxFileSizeBytes;
	SceUInt32 maxWidth;
	SceUInt32 maxHeight;
	SceUInt32 maxDurationSec;
	bool allowDrmContent;
	bool allowMgvContainer;
	bool enforceParentalControl;
};

class VideoLocaleDateFormatter {
public:
	static void BreakDownLocalTime(SceInt64 unixSeconds, SceInt32 tzOffsetMinutes,
				       SceInt32 &outYear, SceInt32 &outMonth,
				       SceInt32 &outDay, SceInt32 &outHour,
				       SceInt32 &outMinute, SceInt32 &outSecond);
	static paf::wstring FormatYearMonth(SceInt64 unixSeconds,
					    const VideoSystemLocalePrefs &prefs);
	static paf::wstring FormatFullDateTime(SceInt64 unixSeconds,
					       const VideoSystemLocalePrefs &prefs);
	static paf::wstring FormatShortDate(SceInt64 unixSeconds,
					    const VideoSystemLocalePrefs &prefs);
	static paf::wstring FormatClockTime(SceInt32 hour24, SceInt32 minute,
					    VideoTimeFormatKind timeFormat);
	static void LoadDefaultsForLanguage(SceInt32 language,
					    VideoSystemLocalePrefs &outPrefs);
};

class VideoImportValidator {
public:
	static VideoValidationIssue ValidateExtendedRecord(
		const VideoExtendedRecord &record,
		const VideoImportConstraints &constraints,
		SceInt32 systemParentalLevel,
		SceInt64 nowTimeSec);
	static bool HasSupportedExtension(const paf::string &path, bool allowMgv);
	static paf::string ExtractFileExtensionLower(const paf::string &path);
	static paf::wstring DescribeValidationIssue(paf::Plugin *plugin,
						    VideoValidationIssue issue);
	static SceInt32 MapIssueToErrorCode(VideoValidationIssue issue);
};

struct VideoStreamProfileSummary {
	SceUInt32 approxBitrateKbps;
	const char *resolutionTierLabel;
	const char *containerLabel;
	bool isHighDefinition;
	bool isVitaNativeResolution;
};

class VideoCodecProfileClassifier {
public:
	static void ClassifyRecord(const VideoExtendedRecord &record,
				   VideoStreamProfileSummary &outSummary);
	static SceUInt32 EstimateBitrateKbps(SceUInt64 fileSizeBytes,
					     SceUInt32 durationSeconds);
	static paf::wstring FormatBitrateLabel(SceUInt32 kbps);
	static paf::wstring FormatProfileSummaryLine(const VideoExtendedRecord &record);
	static const char *ClassifyResolutionTier(SceUInt32 width, SceUInt32 height);
};

class VideoSystemParamReader {
public:
	static SceInt32 ReadAllSystemPrefs(VideoSystemLocalePrefs &outPrefs);
	static SceInt32 ReadSystemLanguage(SceInt32 fallbackLanguage);
	static SceInt32 ReadParentalControlLevel();
	static VideoDateFormatKind ReadDateFormat(SceInt32 language);
	static VideoTimeFormatKind ReadTimeFormat(SceInt32 language);
	static bool IsCircleEnterButton();
	static paf::wstring FormatSelectionBanner(paf::Plugin *plugin,
						  const VideoExtendedRecord &record,
						  const VideoSystemLocalePrefs &prefs);
};

struct VideoErrorDescriptor {
	SceInt32 errorCode;
	const char *resourceKey;
	const char *fallbackMessage;
	bool triggersDbRecovery;
	bool isFatalToDialog;
};

class VideoDialogErrorCatalog {
public:
	static const VideoErrorDescriptor *FindError(SceInt32 errorCode);
	static paf::wstring ResolveErrorMessage(paf::Plugin *plugin, SceInt32 errorCode);
	static bool RequiresDatabaseRecovery(SceInt32 errorCode);
	static bool IsFatalDialogError(SceInt32 errorCode);
	static SceUInt32 GetErrorTableCount();
};

struct VideoDbHeaderInfo {
	bool validSqliteMagic;
	SceUInt32 pageSize;
	SceUInt32 schemaCookie;
	SceUInt32 changeCounter;
};

class VideoDatabaseIntegrityProbe {
public:
	static bool InspectSqliteHeader(const char *dbPath, VideoDbHeaderInfo &outInfo);
	static bool VerifyMountAndDatabase(const char *mountPoint, const char *dbPath,
					   VideoDbHeaderInfo &outInfo);
};

#endif
