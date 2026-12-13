/*
 * SceMsvPromoter: SceVideoProfiler / libFflMp4 parsing, DRM/crypto,
 * titles, icons/thumbnails, GPS, and camera metadata extraction.
 */

#include "msv_promoter.h"

#include <libhmac.h>
#include <libaes.h>

namespace metagen {

static inline void SwapUtf16BeToLe(void *buf, uint32_t byteLen)
{
	uint8_t *bytes = (uint8_t *)buf;
	for (uint32_t i = 0; i < byteLen; i += 2) {
		uint8_t hi = bytes[i];
		bytes[i] = bytes[i + 1];
		bytes[i + 1] = hi;
	}
}

static inline uint32_t ReadBe32(const uint32_t *ptr)
{
	uint32_t raw = *ptr;
	return ((raw & 0x000000FFU) << 24) |
	       ((raw & 0x0000FF00U) << 8)  |
	       ((raw & 0x00FF0000U) >> 8)  |
	       ((raw & 0xFF000000U) >> 24);
}

/* 0x81009fe8 */
int MsvPromoter::OpenVideoProfiler(const char *filePath)
{
	int ret = SceVideoProfiler_4DBB7596(&m_profiler, filePath, &m_content, true);
	if (m_content == NULL || ret != 0)
		return SCE_MSV_ERROR_FAILED;

	ret = m_content->GetMovie(&m_movie);
	if (m_movie == NULL || ret != 0)
		return SCE_MSV_ERROR_FAILED;

	ret = m_movie->GetInfo(&m_movieInfo);
	if (m_movieInfo == NULL || ret != 0)
		return SCE_MSV_ERROR_FAILED;

	m_content->GetMedia(&m_media);
	return 0;
}

/* 0x8100a05a */
int MsvPromoter::ParseAudioTrack()
{
	VideoProfilerTrackFormat *trackInfo = NULL;

	m_audioCodecType = 0;
	m_audioPlayable = 0;
	m_audioMaxBitrate = 0;
	m_audioAvgBitrate = 0;
	m_audioSampleRate = 0;
	m_audioExtSamplingFrequencyIndex = 0;
	m_audioExtSamplingFrequency = 0;

	m_movie->GetAudioTrack(0, &trackInfo);
	if (trackInfo == NULL)
		return SCE_MSV_ERROR_FAILED;

	VideoProfilerAacInfo *detail = trackInfo->aac;
	if (trackInfo->track->codecType == VIDEO_PROFILER_CODEC_AAC) {
		m_audioCodecType = 13;
		m_audioMaxBitrate = detail->maxBitrate / 1000U;
		m_audioAvgBitrate = detail->averageBitrate / 1000U;
		m_audioSampleRate = detail->sampleRate;
		m_audioExtSamplingFrequencyIndex = detail->extensionSamplingFrequencyIndex;
		m_audioExtSamplingFrequency = detail->extensionSamplingFrequency;
		m_audioPlayable = m_movieInfo->playable;
	} else {
		m_audioCodecType = 0;
	}

	switch (detail->channelCount) {
	case 2:
		m_audioChannelType = (detail->profileFlag != 0) ? 3 : 2;
		break;
	case 6:
		m_audioChannelType = 9;
		break;
	default:
		m_audioChannelType = 0;
		break;
	}
	return 0;
}

/* 0x8100a148 */
int MsvPromoter::ParseRotationMatrix(const SceInt32 *matrix)
{
	if (matrix[0] == 0x10000 && matrix[1] == 0 && matrix[2] == 0 &&
	    matrix[3] == 0 && matrix[4] == 0x10000 && matrix[5] == 0 &&
	    matrix[6] == 0 && matrix[7] == 0 && matrix[8] == 0x40000000) {
		return 0;
	}
	if (matrix[0] == 0 && matrix[1] == 0x10000 && matrix[2] == 0 &&
	    matrix[3] == -0x10000 && matrix[4] == 0 && matrix[5] == 0 &&
	    matrix[6] == (int32_t)(m_height << 16) && matrix[7] == 0 &&
	    matrix[8] == 0x40000000) {
		return 90;
	}
	if (matrix[0] == -0x10000 && matrix[1] == 0 && matrix[2] == 0 &&
	    matrix[3] == 0 && matrix[4] == -0x10000 && matrix[5] == 0 &&
	    matrix[6] == (int32_t)(m_width << 16) &&
	    matrix[7] == (int32_t)(m_height << 16) &&
	    matrix[8] == 0x40000000) {
		return 180;
	}
	if (matrix[0] == 0 && matrix[1] == -0x10000 && matrix[2] == 0 &&
	    matrix[3] == 0x10000 && matrix[4] == 0 && matrix[5] == 0 &&
	    matrix[6] == 0 && matrix[7] == (int32_t)(m_width << 16) &&
	    matrix[8] == 0x40000000) {
		return 270;
	}
	return -1;
}

/* 0x8100a23a */
int MsvPromoter::ParseVideoTrack()
{
	struct ProfilePair {
		SceUInt32 dbProfile;
		int profilerProfile;
	};
	ProfilePair profileMap[7] = {
		{ 1, 0 }, { 2, 1 }, { 3, 2 }, { 4, 3 },
		{ 5, 4 }, { 6, 5 }, { 0, 6 }
	};

	VideoProfilerTrackFormat *trackInfo = NULL;

	m_videoPlayable = 0;
	m_videoAvgFrameRate = 0;
	m_width = 0;
	m_height = 0;
	m_aspectRatio = 0.0f;
	m_profileLevel = 0;
	m_videoMaxBitrate = 0;
	m_videoAvgBitrate = 0;
	m_videoMaxFrameRate = 0;
	m_videoCodecType = 0;
	m_profileType = 0;
	m_rotationDeg = 0;
	m_orientationType = 0;

	if (m_movie->GetVideoTrack(0, &trackInfo) != 0 || trackInfo == NULL)
		return SCE_MSV_ERROR_NO_VIDEO_TRACK;

	m_hasVideoTrack = 1;
	m_videoPlayable = m_movieInfo->playable;

	switch (trackInfo->track->codecType) {
	case VIDEO_PROFILER_CODEC_MPEG4: {
		m_videoCodecType = 2;
		VideoProfilerMpeg4Info *detail = trackInfo->mpeg4;
		for (uint32_t i = 0; i < 7; ++i) {
			if (profileMap[i].profilerProfile == detail->profile) {
				m_profileType = profileMap[i].dbProfile;
				break;
			}
		}
		m_width = detail->width;
		m_height = detail->height;
		m_videoMaxBitrate = detail->maxBitrate / 1000U;
		m_videoAvgBitrate = detail->averageBitrate / 1000U;
		m_videoMaxFrameRate = detail->profileValues[2];
		m_videoAvgFrameRate = detail->profileValues[0];
		m_aspectRatio = (float)detail->profileValues[4] / (float)detail->profileValues[5];
		m_profileLevel = (uint32_t)detail->level * 10U + detail->levelMinor;
		break;
	}
	case VIDEO_PROFILER_CODEC_AVC: {
		m_videoCodecType = 3;
		VideoProfilerAvcInfo *detail = trackInfo->avc;
		for (uint32_t i = 0; i < 7; ++i) {
			if (profileMap[i].profilerProfile == detail->profile) {
				m_profileType = profileMap[i].dbProfile;
				break;
			}
		}
		m_width = detail->width;
		m_height = detail->height;
		m_videoMaxBitrate = detail->maxBitrate / 1000U;
		m_videoAvgBitrate = detail->averageBitrate / 1000U;
		m_videoMaxFrameRate = detail->profileValues[2];
		m_videoAvgFrameRate = detail->profileValues[0];
		m_aspectRatio = (float)detail->profileValues[4] / (float)detail->profileValues[5];
		m_profileLevel = (uint32_t)detail->levelMajor * 10U + detail->levelMinor;
		break;
	}
	}

	m_rotationDeg = ParseRotationMatrix(trackInfo->track->matrix);
	switch (m_rotationDeg) {
	case 0:
		m_orientationType = 1;
		break;
	case 90:
		m_orientationType = 6;
		break;
	case 180:
		m_orientationType = 3;
		break;
	case 270:
		m_orientationType = 8;
		break;
	default:
		m_rotationDeg = 0;
		break;
	}
	return 0;
}

/* 0x8100a47c */
void MsvPromoter::FormatHexString(const uint8_t *bytes, uint32_t len, paf::string *out)
{
	char hexDigits[16] = {
		'0', '1', '2', '3', '4', '5', '6', '7',
		'8', '9', 'A', 'B', 'C', 'D', 'E', 'F'
	};
	paf::string result;
	for (uint32_t i = 0; i < len; ++i) {
		char pair[4];
		pair[0] = hexDigits[bytes[i] >> 4];
		pair[1] = hexDigits[bytes[i] & 0x0F];
		pair[2] = '\0';
		paf::string piece;
		piece += pair;
		result = result + piece;
	}
	*out = result;
}

/* 0x8100a622 */
bool MsvPromoter::IsDrmVideoExt()
{
	if (m_contentPathExt.length() == 0)
		return false;
	return sce_paf_strcasecmp(m_contentPathExt.c_str(), "MGV") == 0 ||
	       sce_paf_strcasecmp(m_contentPathExt.c_str(), "MNV") == 0 ||
	       sce_paf_strcasecmp(m_contentPathExt.c_str(), "ETS") == 0;
}

/* 0x8100a674 */
int MsvPromoter::ParseDrmInfo()
{
	if (m_movie == NULL || !m_movie->IsProtected())
		return 0;

	m_content->GetDrm(&m_drm, VIDEO_PROFILER_DRM_MODE_CLOSED);

	VideoProfilerDrmLicenseInfo period;
	VideoProfilerDrmLicenseFlags cci;
	int drmType = 0;

	if (m_drm == NULL ||
	    m_drm->GetLicenseInfo(&period) != 0 ||
	    m_drm->GetLicenseFlags(&cci) != 0 ||
	    m_drm->IsSecureTickRequired(&drmType) != 0) {
		if (IsDrmVideoExt())
			m_drmStatus = 3;
		return SCE_MSV_ERROR_FAILED;
	}

	if (period.status == 0 || period.status == 3 || period.status == 4 ||
	    period.status == 8 || period.status == 9) {
		m_drmStatus = 1;
	} else {
		m_drmStatus = 2;
	}

	if (period.hasStartTime == 1) {
		m_hasStartTime = 1;
		m_startTime.m_year = period.startTime.year;
		m_startTime.m_month = period.startTime.month;
		m_startTime.m_day = period.startTime.day;
		m_startTime.m_hour = period.startTime.hour;
		m_startTime.m_minute = period.startTime.minute;
		m_startTime.m_second = period.startTime.second;
	}
	if (period.hasEndTime == 1) {
		m_hasExpireTime = 1;
		m_expireTime.m_year = period.endTime.year;
		m_expireTime.m_month = period.endTime.month;
		m_expireTime.m_day = period.endTime.day;
		m_expireTime.m_hour = period.endTime.hour;
		m_expireTime.m_minute = period.endTime.minute;
		m_expireTime.m_second = period.endTime.second;
	}

	m_licenceType = (period.hasPlayCount == 1) ? 1 : 2;

	if (cci.copyControl == 0) {
		m_cciString = "See EPN";
		m_cci = 0;
	} else if (cci.copyControl == 1) {
		m_cciString = "Not Asserted";
		m_cci = 1;
	} else if (cci.copyControl == 2) {
		m_cciString = "No More Coipes";
		m_cci = 2;
	}

	if (drmType == 1)
		m_drmString = "MARLINBB";
	else if (drmType == 0)
		m_drmString = "MGRSVR";

	uint8_t digest[20] = { 0 };
	uint8_t hmacKey[20] = {
		0x73, 0x88, 0x17, 0x84, 0xB0, 0x45, 0x43, 0xD2,
		0xBC, 0x8B, 0x43, 0x1A, 0x17, 0xF2, 0x3B, 0x61,
		0xA2, 0x41, 0x19, 0x92
	};
	uint8_t encAccount[20] = { 0 };

	SceKernelOpenPsId openPsId;
	sceKernelGetOpenPsId(&openPsId);
	sceHmacSha1Digest(hmacKey, sizeof(hmacKey), &openPsId, sizeof(openPsId), digest);
	FormatHexString(digest, sizeof(digest), &m_deviceId);

	if (drmType == 1) {
		uint64_t accountId = 0;
		sceRegMgrSystemParamGetBin(4525874, &accountId, sizeof(accountId));
		if (accountId != 0) {
			uint8_t aesKey[16] = {
				0x73, 0x88, 0x17, 0x84, 0xB0, 0x45, 0x43, 0xD2,
				0xBC, 0x8B, 0x43, 0x1A, 0x17, 0xF2, 0x3B, 0x61
			};
			uint8_t plain[16];
			SceAesContext aesCtx;
			sce_paf_memset(plain, 0, sizeof(plain));
			sce_paf_memcpy(plain, &accountId, sizeof(accountId));
			sceAesScheduleKey(&aesCtx, 128, 128, aesKey);
			sceAesEncrypt(&aesCtx, plain, encAccount);
			FormatHexString(encAccount, 16, &m_accountId);
		}
	}
	return 0;
}

/* 0x8100a9e2 */
int MsvPromoter::ParseTitles(const char *filePath)
{
	(void)filePath;

	int ret = 0;
	TitleEntry entry;
	int idx = 0;

	while (m_media != NULL) {
		VideoProfilerMetaData tag;
		tag.data = g_msvHeapOps.malloc_fn(256);
		if (tag.data == NULL) {
			ret = SCE_MSV_ERROR_NO_MEMORY;
			break;
		}
		int tagRet = m_media->GetMetaData(1, idx, 256, &tag);
		if (tagRet == 0) {
			if (tag.encoding == 1) {
				SwapUtf16BeToLe(tag.data, tag.size);
				wchar_t wbuf[129];
				uint32_t copyLen = tag.size;
				if (copyLen > 256)
					copyLen = 256;
				sce_paf_memset(wbuf, 0, sizeof(wbuf));
				sce_paf_memcpy(wbuf, tag.data, copyLen);

				paf::string utf8;
				paf::common::Utf16ToUtf8(wbuf, &utf8);
				if (utf8.length() != 0 && utf8.c_str()[0] != '\0') {
					entry.title = utf8.c_str();
					entry.langType = LookupLangId((int32_t)tag.language);
					char iso[4];
					uint32_t bits = tag.languageCode;
					iso[2] = (char)((bits & 0x1F) + 0x60);
					iso[1] = (char)(((bits >> 5) & 0x1F) + 0x60);
					iso[0] = (char)(((bits >> 10) & 0x1F) + 0x60);
					iso[3] = '\0';
					entry.langExt = paf::string(iso);
					m_titles.push_back(entry);
				}
			} else if (tag.encoding == 2 && tag.size != 0) {
				const char *str = (const char *)tag.data;
				if (str[0] != '\0') {
					entry.title = paf::string(str);
					entry.langType = LookupLangId((int32_t)tag.language);
					char iso[4];
					uint32_t bits = tag.languageCode;
					iso[2] = (char)((bits & 0x1F) + 0x60);
					iso[1] = (char)(((bits >> 5) & 0x1F) + 0x60);
					iso[0] = (char)(((bits >> 10) & 0x1F) + 0x60);
					iso[3] = '\0';
					entry.langExt = paf::string(iso);
					m_titles.push_back(entry);
				}
			}
		}
		++idx;
		g_msvHeapOps.free_fn(tag.data);
		if (tagRet != 0)
			break;
	}

	entry.title = m_fileStem.c_str();
	entry.langType = 0;
	entry.langExt = "DEFAULT";
	m_titles.push_back(entry);

	uint32_t totalFields = m_titleCount * (uint32_t)m_titles.size();
	paf::memory::HeapAllocator *allocator = g_msvHeapOps.get_allocator_fn();
	m_titleFields = MsvAllocArray<DbField>(allocator, totalFields);
	if (m_titleFields == NULL)
		return SCE_MSV_ERROR_NO_MEMORY;

	for (uint32_t row = 0; row < (uint32_t)m_titles.size(); ++row) {
		for (uint32_t col = 0; col < m_titleCount; ++col) {
			InitEmptyField(m_titleSpecs[col],
				       &m_titleFields[row * m_titleCount + col]);
		}
	}
	return ret;
}

/* 0x8100af58 */
paf::string MsvPromoter::GetIsoLangCode(uint32_t profilerLangId)
{
	struct IsoLangEntry {
		paf::string code;
		uint32_t id;
	};
	IsoLangEntry table[20] = {
		{ "deu", 5 },  { "eng", 2 },  { "spa", 4 },  { "fra", 3 },
		{ "ita", 6 },  { "nld", 7 },  { "por", 8 },  { "rus", 14 },
		{ "jpn", 1 },  { "kor", 15 }, { "zho", 16 }, { "fin", 11 },
		{ "swe", 10 }, { "dan", 9 },  { "nor", 12 }, { "pol", 13 },
		{ "tru", 17 }, { "", 19 },    { "", 0 },     { "", 18 }
	};

	paf::string out("");
	for (int i = 0; i < 20; ++i) {
		if (table[i].id == profilerLangId) {
			out = table[i].code;
			break;
		}
	}
	return out;
}

/* 0x8100b218 */
int MsvPromoter::AddIconEntry(VideoProfilerImageInfo info, bool isDefault)
{
	IconEntry entry;
	entry.width = info.width;
	entry.height = info.height;
	entry.langType = LookupLangId((int32_t)info.language);
	entry.protect = info.isProtected;
	entry.size = info.size;
	entry.path = info.path;
	entry.offset = (uint32_t)info.offset;

	if (isDefault) {
		entry.langExt = "DEFAULT";
		entry.codecType = 0;
		m_icons.push_back(entry);
		return 0;
	}

	entry.langExt = GetIsoLangCode(info.language);

	paf::common::SharedPtr<paf::image::Image> img;
	if (m_media != NULL) {
		if (entry.protect == 1) {
			entry.codecType = 0;
			m_icons.push_back(entry);
			return 0;
		}
		img = paf::image::Image::Open(info.path,
					      g_msvHeapOps.get_allocator_fn(),
					      paf::image::ImageFormat_None,
					      info.offset, info.size);
	} else {
		img = paf::image::Image::Open(entry.path.c_str(),
					      g_msvHeapOps.get_allocator_fn(),
					      paf::image::ImageFormat_None,
					      0, 0);
	}

	if (img.get() != NULL) {
		paf::image::ImageFormat fmt = img->GetFormat();
		paf::image::ImageExtent ext = img->GetOriginalExtent();
		if (fmt == paf::image::ImageFormat_Jpg)
			entry.codecType = 17;
		else if (fmt == paf::image::ImageFormat_Png)
			entry.codecType = 18;
		else
			entry.codecType = 0;

		entry.width = (uint32_t)ext.w;
		entry.height = (uint32_t)ext.h;
		if ((uint32_t)ext.w <= 432U && (uint32_t)ext.h <= 240U)
			m_icons.push_back(entry);
	}
	return 0;
}

/* 0x8100b546 */
int MsvPromoter::LoadSidecarThumbnail(const char *filePath)
{
	paf::string exts[4] = { ".jpg", ".JPG", ".thm", ".THM" };
	paf::string pathStr(filePath != NULL ? filePath : "");
	size_t dotPos = pathStr.rfind(".", paf::string::npos, 1);

	for (int i = 0; i < 4; ++i) {
		paf::string candidate = pathStr.substr(0, dotPos) + exts[i];
		if (paf::LocalFile::Exists(candidate.c_str())) {
			paf::LocalFileStat st;
			paf::LocalFile::Getstat(candidate.c_str(), &st);

			VideoProfilerImageInfo info;
			sce_paf_memset(&info, 0, sizeof(info));
			info.language = 19;
			info.size = (uint32_t)st.st_size;
			info.width = 0;
			info.height = 0;
			info.isProtected = 0;
			info.offset = 0;
			sce_paf_strncpy(info.path, candidate.c_str(), sizeof(info.path) - 1);

			AddIconEntry(info, false);
			return 0;
		}
	}
	return SCE_MSV_ERROR_NOT_FOUND;
}

/* 0x8100bb1a */
int MsvPromoter::ParseIcons(const char *filePath)
{
	int ret = 0;
	VideoProfilerImageInfo info;

	if (m_media != NULL) {
		int idx = 0;
		int getRet;
		do {
			getRet = m_media->GetThumbnailInfo(idx, &info);
			if (getRet == 0) {
				ret = AddIconEntry(info, false);
				if (ret != 0)
					break;
			}
			++idx;
		} while (getRet == 0);
	} else {
		ret = LoadSidecarThumbnail(filePath);
	}

	info.language = 19;
	info.size = 0;
	info.width = 0;
	info.height = 0;
	info.isProtected = 0;
	info.offset = 0;
	sce_paf_memset(info.path, 0, sizeof(info.path));
	AddIconEntry(info, true);
	return ret;
}

/* 0x8100c0c8 */
int MsvPromoter::ParseAppliTitleId()
{
	int ret = 0;
	SceSize tagSize = 0;
	VideoProfilerMetaData tag;
	tag.data = NULL;

	if (m_media == NULL)
		return 0;

	if (m_media->GetMetaDataSize(4, 0, &tagSize) != 0 || tagSize == 0)
		return SCE_MSV_ERROR_FAILED;

	tag.data = g_msvHeapOps.malloc_fn(tagSize);
	if (tag.data == NULL)
		return SCE_MSV_ERROR_NO_MEMORY;

	if (m_media->GetMetaData(4, 0, tagSize, &tag) == 0 && tag.size != 0) {
		paf::string titleId;
		bool decoded = true;
		if (tag.encoding == 1) {
			SwapUtf16BeToLe(tag.data, tag.size);
			wchar_t *wbuf = (wchar_t *)g_msvHeapOps.calloc_fn(1, tag.size + 2);
			if (wbuf != NULL) {
				sce_paf_memcpy(wbuf, tag.data, tag.size);
				paf::common::Utf16ToUtf8(wbuf, &titleId);
				g_msvHeapOps.free_fn(wbuf);
			}
		} else if (tag.encoding == 2) {
			titleId = paf::string((const char *)tag.data);
		} else {
			ret = SCE_MSV_ERROR_INVALID_PARAM;
			decoded = false;
		}

		if (decoded && sce_paf_strlen(titleId.c_str()) == 9) {
			bool valid = true;
			for (uint32_t i = 0; i < 4; ++i) {
				char ch = titleId[i];
				if (ch < 'A' || ch > 'Z') {
					valid = false;
					break;
				}
			}
			if (valid) {
				for (uint32_t i = 4; i < 9; ++i) {
					char ch = titleId[i];
					if (ch < '0' || ch > '9') {
						valid = false;
						break;
					}
				}
			}
			if (valid)
				m_appliTitleId = paf::string() + titleId;
		}
	}

	if (tag.data != NULL)
		g_msvHeapOps.free_fn(tag.data);
	return ret;
}

/* 0x8100c492 */
int MsvPromoter::ParseDuration()
{
	double totalTicks = (double)(SceUInt32)(m_movieInfo->duration >> 32) * 4294967296.0 +
			    (double)(SceUInt32)m_movieInfo->duration;
	float ticksF = (float)totalTicks;
	m_duration = (uint32_t)((ticksF / (float)m_movieInfo->timescale) * 1000.0f);
	return 0;
}

/* 0x8100c4f2 */
int MsvPromoter::ParseParentalLevel()
{
	uint32_t parentalTable[100] = {
		 0,  1,  1,  2,  2,  2,  3,  3,  3,  3,
		 4,  4,  5,  6,  6,  7,  8,  9, 10, 10,
		11, 11, 11, 11, 11, 11, 11, 11, 11, 11,
		11, 11, 11, 11, 11, 11, 11, 11, 11, 11,
		11, 11, 11, 11, 11, 11, 11, 11, 11, 11,
		11, 11, 11, 11, 11, 11, 11, 11, 11, 11,
		11, 11, 11, 11, 11, 11, 11, 11, 11, 11,
		11, 11, 11, 11, 11, 11, 11, 11, 11, 11,
		11, 11, 11, 11, 11, 11, 11, 11, 11, 11,
		11, 11, 11, 11, 11, 11, 11, 11, 11, 11
	};

	int ret = 0;
	SceSize tagSize = 0;
	VideoProfilerMetaData tag;
	tag.data = NULL;
	m_parentalLevel = 0;

	if (m_media == NULL)
		return SCE_MSV_ERROR_NOT_FOUND;

	if (m_media->GetMetaDataSize(2562, 0, &tagSize) != 0 || tagSize == 0)
		return SCE_MSV_ERROR_FAILED;

	tag.data = g_msvHeapOps.malloc_fn(tagSize);
	if (tag.data == NULL)
		return SCE_MSV_ERROR_NO_MEMORY;

	if (m_media->GetMetaData(2562, 0, tagSize, &tag) == 0 && tag.size != 0) {
		if (tag.encoding == 1) {
			SwapUtf16BeToLe(tag.data, tag.size);
			wchar_t *wbuf = (wchar_t *)g_msvHeapOps.calloc_fn(1, tag.size + 2);
			paf::string utf8;
			if (wbuf != NULL) {
				sce_paf_memcpy(wbuf, tag.data, tag.size);
				paf::common::Utf16ToUtf8(wbuf, &utf8);
				g_msvHeapOps.free_fn(wbuf);
			}
			m_parentalLevel = (uint32_t)sce_paf_atoi(utf8.c_str());
		} else if (tag.encoding == 2) {
			m_parentalLevel = (uint32_t)sce_paf_atoi((const char *)tag.data);
		}
		uint32_t idx = m_parentalLevel;
		if (idx >= 100U)
			idx = 99U;
		m_parentalLevel = parentalTable[idx];
	}

	if (tag.data != NULL)
		g_msvHeapOps.free_fn(tag.data);
	return ret;
}

/* 0x8100c69a */
int MsvPromoter::ParseCreatedTime()
{
	int ret = 0;
	SceSize tagSize = 0;
	VideoProfilerMetaData tag;
	tag.data = NULL;

	char fallbackBuf[24];
	sce_paf_snprintf(fallbackBuf, sizeof(fallbackBuf),
			 "%04d-%02d-%02d %02d:%02d:%02d",
			 m_fileStat.st_mtime.m_year,
			 m_fileStat.st_mtime.m_month,
			 m_fileStat.st_mtime.m_day,
			 m_fileStat.st_mtime.m_hour,
			 m_fileStat.st_mtime.m_minute,
			 m_fileStat.st_mtime.m_second);

	m_hasMetaCreatedTime = 0;

	if (m_media != NULL) {
		if (m_media->GetMetaDataSize(3, 0, &tagSize) != 0 || tagSize == 0)
			ret = SCE_MSV_ERROR_FAILED;
		else if ((tag.data = g_msvHeapOps.malloc_fn(tagSize)) == NULL)
			ret = SCE_MSV_ERROR_NO_MEMORY;
		else if (m_media->GetMetaData(3, 0, tagSize, &tag) == 0 && tag.size != 0) {
			paf::string dateStr;
			bool decoded = true;
			if (tag.encoding == 1) {
				SwapUtf16BeToLe(tag.data, tag.size);
				wchar_t *wbuf = (wchar_t *)g_msvHeapOps.calloc_fn(1, tag.size + 2);
				if (wbuf != NULL) {
					sce_paf_memcpy(wbuf, tag.data, tag.size);
					paf::common::Utf16ToUtf8(wbuf, &dateStr);
					g_msvHeapOps.free_fn(wbuf);
				}
			} else if (tag.encoding == 2) {
				dateStr = paf::string((const char *)tag.data);
			} else {
				ret = SCE_MSV_ERROR_INVALID_PARAM;
				decoded = false;
			}

			if (decoded && dateStr.length() == 19) {
				m_hasMetaCreatedTime = 1;
				char *raw = (char *)dateStr.c_str();
				raw[4] = '-';
				raw[7] = '-';

				paf::string createdCopy = dateStr;
				paf::string releasedCopy = dateStr;
				size_t spacePos = createdCopy.find(" ");
				if (spacePos < 10) {
					m_createdTimeStr = createdCopy.substr(0, spacePos - 1);
					m_releasedDateStr = releasedCopy.substr(0, spacePos - 1);
				} else if (createdCopy[11] == ' ') {
					m_createdTimeStr = createdCopy.substr(0, 10);
					m_releasedDateStr = releasedCopy.substr(0, 10);
				} else {
					m_createdTimeStr = createdCopy;
					m_releasedDateStr = releasedCopy;
				}
			} else {
				ret = SCE_MSV_ERROR_INVALID_PARAM;
			}
		}
	}

	if (m_createdTimeStr.length() == 0)
		m_createdTimeStr = fallbackBuf;
	if (tag.data != NULL)
		g_msvHeapOps.free_fn(tag.data);
	return ret;
}

/* 0x8100cb1c */
int MsvPromoter::SelectDefaultIcon()
{
	uint32_t count = (uint32_t)m_icons.size();
	if (count == 1) {
		m_selectedIconIdx = 0;
		return 0;
	}
	if (count != 0) {
		for (uint32_t i = 0; i < count; ++i) {
			if (m_icons[i].langType == m_mappedLang) {
				m_selectedIconIdx = i;
				return 0;
			}
		}
		for (uint32_t i = 0; i < count; ++i) {
			if (m_icons[i].langType == 2) {
				m_selectedIconIdx = i;
				return 0;
			}
		}
	}
	m_selectedIconIdx = 0;
	return 0;
}

/* 0x8100cb76 */
int MsvPromoter::SelectDefaultTitle()
{
	uint32_t count = (uint32_t)m_titles.size();
	if (count == 1) {
		m_selectedTitleIdx = 0;
		return 0;
	}
	if (count != 0) {
		for (uint32_t i = 0; i < count; ++i) {
			if (m_titles[i].langType == m_mappedLang) {
				m_selectedTitleIdx = i;
				return 0;
			}
		}
		for (uint32_t i = 0; i < count; ++i) {
			if (m_titles[i].langType == 2) {
				m_selectedTitleIdx = i;
				return 0;
			}
		}
	}
	m_selectedTitleIdx = 0;
	return 0;
}

/* 0x8100cbd4 */
int MsvPromoter::UpdatePlayableStatus()
{
	m_status = (m_videoPlayable == 1 && m_audioPlayable == 1) ? 2 : 7;
	if (IsDrmVideoExt() && m_drmStatus != 1)
		m_status = 7;
	return 0;
}

/* 0x8100cc46 */
int MsvPromoter::InitIconFields()
{
	uint32_t totalFields = m_iconCount * (uint32_t)m_icons.size();
	paf::memory::HeapAllocator *allocator = g_msvHeapOps.get_allocator_fn();
	m_iconFields = MsvAllocArray<DbField>(allocator, totalFields);
	if (m_iconFields == NULL)
		return SCE_MSV_ERROR_NO_MEMORY;

	for (uint32_t row = 0; row < (uint32_t)m_icons.size(); ++row) {
		for (uint32_t col = 0; col < m_iconCount; ++col) {
			InitEmptyField(m_iconSpecs[col],
				       &m_iconFields[row * m_iconCount + col]);
		}
	}
	return 0;
}

/* 0x8100cd9c */
int MsvPromoter::ParseCameraThumbnails(const char *filePath)
{
	(void)filePath;

	if (m_media == NULL)
		return 0;

	paf::common::SharedPtr<paf::image::Image> image;

	for (int idx = 0; idx < 2; ++idx) {
		IconEntry entry;
		VideoProfilerImageInfo info;

		if (m_media->GetChapterImageInfo(idx, &info) != 0)
			break;
		if (info.isProtected == 1)
			break;

		entry.langType = LookupLangId((int32_t)info.language);
		entry.protect = info.isProtected;

		if (info.width == 160 && info.height == 120) {
			void *ddsBuf = g_msvHeapOps.malloc_fn(8320);
			if (ddsBuf == NULL)
				return SCE_MSV_ERROR_NO_MEMORY;

			image = paf::image::Image::Open(info.path,
							g_msvHeapOps.get_allocator_fn(),
							paf::image::ImageFormat_None,
							info.offset, info.size);
			if (image.get() == NULL)
				break;

			MsvThumbnailConverter converter;
			float aspectRatio = 1.0f;
			int convRet = converter.ConvertImageToDds(image, ddsBuf, 8320,
								  m_orientationType, &aspectRatio);
			if (convRet != 0) {
				g_msvHeapOps.free_fn(ddsBuf);
				break;
			}

			entry.ddsData = ddsBuf;
			entry.dataType = 1;
			entry.aspectRatio = aspectRatio;
			entry.width = 128;
			entry.height = 128;
			entry.size = 8320;
			entry.codecType = 25;
		} else {
			entry.size = info.size;
			entry.offset = (uint32_t)info.offset;
			entry.ddsData = NULL;
			entry.dataType = 3;
			entry.width = info.width;
			entry.height = info.height;
			entry.path = info.path;
			entry.codecType = 18;
		}
		m_icons.push_back(entry);
	}
	return 0;
}

/* 0x8100d248 */
int MsvPromoter::ValidateGpsInfo(const VideoProfilerRecordingInfo *gps)
{
	uint64_t flags = m_gpsFlags;

	if ((flags & 0x08ULL) != 0 && (flags & 0x10ULL) != 0) {
		if ((gps->longitudeRef[0] != 'E' || gps->longitudeRef[1] != '\0') &&
		    (gps->longitudeRef[0] != 'W' || gps->longitudeRef[1] != '\0')) {
			m_hasGps = 0;
		}
		if (m_gpsLongitude > 180.0f || m_gpsLongitude < -180.0f)
			m_hasGps = 0;
	} else {
		m_hasGps = 0;
	}

	if ((flags & 0x02ULL) != 0 && (flags & 0x04ULL) != 0) {
		if ((gps->latitudeRef[0] != 'N' || gps->latitudeRef[1] != '\0') &&
		    (gps->latitudeRef[0] != 'S' || gps->latitudeRef[1] != '\0')) {
			m_hasGps = 0;
		}
		if (m_gpsLatitude > 90.0f || m_gpsLatitude < -90.0f)
			m_hasGps = 0;
	} else {
		m_hasGps = 0;
	}

	if ((flags & 0x10000ULL) != 0 && (flags & 0x8000ULL) != 0) {
		if ((gps->imageDirectionRef[0] != 'T' || gps->imageDirectionRef[1] != '\0') &&
		    (gps->imageDirectionRef[0] != 'M' || gps->imageDirectionRef[1] != '\0')) {
			m_hasGpsImgDir = 0;
			m_hasGpsImgDirRef = 0;
		}
		if (m_gpsImgDir > 360.0f || m_gpsImgDir < 0.0f) {
			m_hasGpsImgDir = 0;
			m_hasGpsImgDirRef = 0;
		}
	} else {
		m_hasGpsImgDir = 0;
		m_hasGpsImgDirRef = 0;
	}

	if ((flags & 0x40ULL) != 0 && (flags & 0x20ULL) != 0) {
		if (gps->altitudeRef >= 2U)
			m_hasGpsAltitude = 0;
		if (m_gpsAltitude < 0.0f)
			m_hasGpsAltitude = 0;
	} else {
		m_hasGpsAltitude = 0;
	}

	if (m_hasGpsAccuracy == 1 && m_gpsAccuracy < 0.0f)
		m_hasGpsAccuracy = 0;

	return 0;
}

/* 0x8100d444 */
double MsvPromoter::ConvertDmsToDegrees(const SceUInt32 (*dms)[2], bool isPositive)
{
	double sign = isPositive ? 1.0 : -1.0;

	if (dms[2][0] == 0) {
		if (dms[0][1] == 0 || dms[1][1] == 0)
			return -9999.0;
		return ((double)dms[0][0] / (double)dms[0][1] +
			(double)dms[1][0] / (double)dms[1][1] / 60.0) * sign;
	}

	if (dms[0][1] == 0 || dms[1][1] == 0 || dms[2][1] == 0)
		return -9999.0;

	return ((double)dms[0][0] / (double)dms[0][1] +
		(double)dms[1][0] / (double)dms[1][1] / 60.0 +
		(double)dms[2][0] / (double)dms[2][1] / 3600.0) * sign;
}

/* 0x8100d558 */
int MsvPromoter::ParseGpsInfo()
{
	VideoProfilerRecordingInfo gps;
	SceSize accSize = 0;

	m_hasGps = 0;
	m_hasGpsAccuracy = 0;

	if (m_media != NULL && m_media->GetRecordingInfo(&gps) == 0) {
		m_hasGps = 1;
		m_gpsFlags = gps.flags;

		if (gps.latitudeRef[0] == 'N' && gps.latitudeRef[1] == '\0')
			m_gpsLatitude = (float)ConvertDmsToDegrees(gps.latitude, true);
		else if (gps.latitudeRef[0] == 'S' && gps.latitudeRef[1] == '\0')
			m_gpsLatitude = (float)ConvertDmsToDegrees(gps.latitude, false);

		if (gps.longitudeRef[0] == 'E' && gps.longitudeRef[1] == '\0')
			m_gpsLongitude = (float)ConvertDmsToDegrees(gps.longitude, true);
		else if (gps.longitudeRef[0] == 'W' && gps.longitudeRef[1] == '\0')
			m_gpsLongitude = (float)ConvertDmsToDegrees(gps.longitude, false);

		if (gps.imageDirection[1] != 0)
			m_gpsImgDir = (float)(gps.imageDirection[0] / gps.imageDirection[1]);
		if (gps.altitude[1] != 0)
			m_gpsAltitude = (float)(gps.altitude[0] / gps.altitude[1]);

		if (gps.imageDirectionRef[0] == 'T' && gps.imageDirectionRef[1] == '\0')
			m_gpsImgDirRef = 1;
		else if (gps.imageDirectionRef[0] == 'M' && gps.imageDirectionRef[1] == '\0')
			m_gpsImgDirRef = 2;
		else
			m_gpsImgDirRef = 0;

		m_gpsMapDatum = paf::string() + gps.mapDatum;

		if (m_media->GetMetaDataSize(587530498U, 0, &accSize) == 0 && accSize == 8) {
			uint32_t accBuf[16];
			VideoProfilerMetaData tag;
			tag.data = accBuf;
			if (m_media->GetMetaData(587530498U, 0, sizeof(accBuf), &tag) == 0) {
				uint32_t num = ReadBe32(&accBuf[0]);
				uint32_t den = ReadBe32(&accBuf[1]);
				if (den != 0) {
					m_hasGpsAccuracy = 1;
					m_gpsAccuracy = (float)num / (float)den;
				}
			}
		}
	}

	if (m_hasGps == 1)
		ValidateGpsInfo(&gps);
	return 0;
}

/* 0x8100d816 */
int MsvPromoter::ParseCameraMetadata()
{
	SceSize tagSize = 0;
	const char ux0Slash[] = "ux0:/picture/";
	const char ux0NoSlash[] = "ux0:picture/";
	const char photo0Slash[] = "photo0:/";
	const char photo0NoSlash[] = "photo0:";
	const char cameraDir[] = "CAMERA/";
	const char screenshotDir[] = "SCREENSHOT/";

	paf::string contentPath(m_contentPath.c_str());

	if (m_media != NULL) {
		uint8_t tagBuf[64];

		if (m_media->GetMetaDataSize(587530497U, 0, &tagSize) == 0 && tagSize != 0) {
			VideoProfilerMetaData tag;
			tag.data = tagBuf;
			m_media->GetMetaData(587530497U, 0, sizeof(tagBuf), &tag);
			paf::string versionStr;
			if (tag.encoding == 1) {
				SwapUtf16BeToLe(tag.data, tag.size);
				wchar_t wbuf[33];
				uint32_t copyLen = tag.size;
				if (copyLen > sizeof(tagBuf))
					copyLen = sizeof(tagBuf);
				sce_paf_memset(wbuf, 0, sizeof(wbuf));
				sce_paf_memcpy(wbuf, tag.data, copyLen);
				paf::common::Utf16ToUtf8(wbuf, &versionStr);
			}
			m_supportedVersion = paf::string() + versionStr;
		}

		if (m_media->GetMetaDataSize(587530499U, 0, &tagSize) == 0 && tagSize != 0) {
			VideoProfilerMetaData tag;
			tag.data = tagBuf;
			m_media->GetMetaData(587530499U, 0, sizeof(tagBuf), &tag);
			paf::string srcStr;
			if (tag.encoding == 1) {
				SwapUtf16BeToLe(tag.data, tag.size);
				wchar_t wbuf[33];
				uint32_t copyLen = tag.size;
				if (copyLen > sizeof(tagBuf))
					copyLen = sizeof(tagBuf);
				sce_paf_memset(wbuf, 0, sizeof(wbuf));
				sce_paf_memcpy(wbuf, tag.data, copyLen);
				paf::common::Utf16ToUtf8(wbuf, &srcStr);
			}
			if (sce_paf_strncmp(srcStr.c_str(), "1", 1) == 0)
				m_imageSourceType = 1;
			else if (sce_paf_strncmp(srcStr.c_str(), "2", 1) == 0)
				m_imageSourceType = 2;
			else
				m_imageSourceType = 0;
		}

		size_t prefixLen = 0;
		if (contentPath.substr(0, sce_paf_strlen(ux0Slash)) == paf::string(ux0Slash))
			prefixLen = sce_paf_strlen(ux0Slash);
		else if (contentPath.substr(0, sce_paf_strlen(ux0NoSlash)) == paf::string(ux0NoSlash))
			prefixLen = sce_paf_strlen(ux0NoSlash);
		else if (contentPath.substr(0, sce_paf_strlen(photo0Slash)) == paf::string(photo0Slash))
			prefixLen = sce_paf_strlen(photo0Slash);
		else if (contentPath.substr(0, sce_paf_strlen(photo0NoSlash)) == paf::string(photo0NoSlash))
			prefixLen = sce_paf_strlen(photo0NoSlash);

		if (prefixLen != 0) {
			if (contentPath.c_str()[prefixLen] == '/')
				++prefixLen;
			if (contentPath.substr(prefixLen, sce_paf_strlen(cameraDir)) ==
			    paf::string(cameraDir)) {
				m_genreType = 1;
			} else if (contentPath.substr(prefixLen, sce_paf_strlen(screenshotDir)) ==
				   paf::string(screenshotDir)) {
				m_genreType = 2;
			} else {
				m_genreType = 0;
			}
		}
	}
	return 0;
}

/* 0x8100e072 */
bool MsvPromoter::ValidateIsoDateTime(const char *str, uint32_t len)
{
	if (len > 19)
		return false;

	char isoBuf[64] = { 0 };

	for (uint32_t i = 0; i < len; ++i) {
		char ch = str[i];
		if ((ch < '0' || ch > '9') && ch != ':' && ch != '-' && ch != 'T')
			return false;
		isoBuf[i] = ch;
	}

	if (len == 4)
		sce_paf_snprintf(isoBuf, sizeof(isoBuf), "%s-01-01T00:00:00", str);
	if (len == 7)
		sce_paf_snprintf(isoBuf, sizeof(isoBuf), "%s-01T00:00:00", str);
	if (len == 10)
		sce_paf_snprintf(isoBuf, sizeof(isoBuf), "%sT00:00:00", str);

	isoBuf[19] = 'Z';
	isoBuf[20] = '\0';

	paf::rtc::Tick utcTick = 0;
	paf::rtc::Tick localTick = 0;
	if (paf::rtc::ParseRFC3339(&utcTick, isoBuf) != 0)
		return false;
	if (paf::rtc::ConvertUtcToLocalTime(&utcTick, &localTick) != 0)
		return false;

	char formatted[64] = { 0 };
	if (paf::rtc::FormatRFC3339(formatted, &localTick, 0) != 0)
		return false;

	return true;
}

} /* namespace metagen */
