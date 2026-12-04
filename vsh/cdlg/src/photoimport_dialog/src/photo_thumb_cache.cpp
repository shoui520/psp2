/*
 * ScePhotoImportDialogPlugin: Async ScePhotoThumbJob, LRU thumbnail surface
 * cache, ScePhotoImportPhotoGetResultJob (0x8101CFFC), and localized
 * PhotoRecordFormatter (0x81016482).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <file/localfile.h>
#include <common/char_encoding.h>
#include <versatileparam/idparam.h>
#include <graphics/surface/surface.h>
#include <math/ngp/v4.h>
#include "photo_thumb_cache.h"
#include "photo_query_builder.h"

using namespace paf;

static SceInt32 ParseTwoDigits(const char *str)
{
	if (str == NULL)
		return 0;
	if (str[0] < '0' || str[0] > '9' || str[1] < '0' || str[1] > '9')
		return 0;
	return (SceInt32)((str[0] - '0') * 10 + (str[1] - '0'));
}

static SceInt32 ParseFourDigits(const char *str)
{
	if (str == NULL)
		return 0;
	for (SceInt32 i = 0; i < 4; ++i) {
		if (str[i] < '0' || str[i] > '9')
			return 0;
	}
	return (SceInt32)((str[0] - '0') * 1000 + (str[1] - '0') * 100 +
			  (str[2] - '0') * 10 + (str[3] - '0'));
}

static const char *const kMonthResourceKeys[12] = {
	"msg_mmyyyy_jan_variable",
	"msg_mmyyyy_feb_variable",
	"msg_mmyyyy_mar_variable",
	"msg_mmyyyy_apr_variable",
	"msg_mmyyyy_may_variable",
	"msg_mmyyyy_jun_variable",
	"msg_mmyyyy_jul_variable",
	"msg_mmyyyy_aug_variable",
	"msg_mmyyyy_sep_variable",
	"msg_mmyyyy_oct_variable",
	"msg_mmyyyy_nov_variable",
	"msg_mmyyyy_dec_variable"
};

PhotoThumbLoadJob::PhotoThumbLoadJob(PhotoThumbCache *cache, PhotoDBManager *dbManager,
				     graph::SurfacePool *pool, SceInt64 mrid,
				     SceInt32 codecType, bool checkStatus,
				     PhotoThumbReadyCallback callback, void *userData)
	: common::SlotJobItem("ScePhotoThumbJob", NULL)
	, m_cache(cache)
	, m_dbManager(dbManager)
	, m_pool(pool)
	, m_mrid(mrid)
	, m_codecType(codecType)
	, m_checkStatus(checkStatus)
	, m_canceled(false)
	, m_resultStatus(0)
	, m_aspectRatio(1.0f)
	, m_surface()
	, m_callback(callback)
	, m_userData(userData)
{
}

PhotoThumbLoadJob::~PhotoThumbLoadJob()
{
}

SceInt32 PhotoThumbLoadJob::Run()
{
	if (m_canceled || m_dbManager == NULL || m_mrid <= 0)
		return SCE_OK;

	if (m_checkStatus) {
		SceInt32 status = 0;
		if (m_dbManager->QueryPhotoStatus(m_mrid, status) < 0)
			status = 1;
		m_resultStatus = status;
		if (status != 0)
			return SCE_OK;
	}

	vector<SceUInt8> blob;
	float aspect = 1.0f;
	if (m_dbManager->QueryThumbnail(m_mrid, m_codecType, blob, aspect) == SCE_OK &&
	    blob.size() > 0) {
		if (aspect > 0.01f && aspect < 100.0f)
			m_aspectRatio = aspect;
		graph::Surface::LoadOption loadOpt;
		m_surface = graph::Surface::Load(m_pool, &blob[0], (SceInt64)blob.size(),
						 &loadOpt);
		if (m_surface.get() == NULL)
			m_resultStatus = 2;
		return SCE_OK;
	}

	string thumbPath;
	if (m_dbManager->QueryThumbnailPath(m_mrid, m_codecType, thumbPath, blob) == SCE_OK) {
		if (blob.size() > 0) {
			graph::Surface::LoadOption loadOpt;
			m_surface = graph::Surface::Load(m_pool, &blob[0],
							 (SceInt64)blob.size(), &loadOpt);
			if (m_surface.get() == NULL)
				m_resultStatus = 2;
			return SCE_OK;
		}
		if (!thumbPath.empty()) {
			SceInt32 openErr = 0;
			common::SharedPtr<File> file =
				LocalFile::Open(thumbPath.c_str(), 1, 0, &openErr);
			if (file.get() != NULL && openErr >= 0) {
				graph::Surface::LoadOption loadOpt;
				m_surface = graph::Surface::Load(m_pool, file, &loadOpt);
				if (m_surface.get() == NULL)
					m_resultStatus = 2;
				return SCE_OK;
			}
		}
	}

	m_resultStatus = 1;
	return SCE_OK;
}

void PhotoThumbLoadJob::Finish(SceInt32 result)
{
	(void)result;
	if (m_canceled)
		return;
	if (m_cache != NULL) {
		m_cache->Store(m_mrid, m_codecType, m_surface,
			       m_aspectRatio, m_resultStatus);
	}
	if (m_callback != NULL) {
		m_callback(m_mrid, m_codecType, m_surface, m_aspectRatio,
			   m_resultStatus, m_userData);
	}
}

PhotoImportResultResolveJob::PhotoImportResultResolveJob(
	PhotoDBManager *dbManager, const char *mountPoint, SceInt64 selectedMrid,
	SceUInt32 allowedCodecMask, PhotoImportResultCallback callback, void *userData)
	: common::SlotJobItem("ScePhotoImportPhotoGetResultJob", NULL)
	, m_dbManager(dbManager)
	, m_mountPoint(mountPoint != NULL ? mountPoint : "")
	, m_selectedMrid(selectedMrid)
	, m_allowedCodecMask(allowedCodecMask)
	, m_canceled(false)
	, m_errorCode(-1)
	, m_result()
	, m_record()
	, m_callback(callback)
	, m_userData(userData)
{
	sce_paf_memset(&m_result, 0, sizeof(m_result));
	m_result.result = SCE_COMMON_DIALOG_RESULT_USER_CANCELED;
}

PhotoImportResultResolveJob::~PhotoImportResultResolveJob()
{
}

SceInt32 PhotoImportResultResolveJob::Run()
{
	if (m_canceled || m_dbManager == NULL || m_selectedMrid <= 0) {
		m_errorCode = -1;
		return m_errorCode;
	}

	m_errorCode = PhotoQueryBuilder::ValidateAndFillImportResult(
		m_dbManager, m_mountPoint.c_str(), m_selectedMrid,
		m_allowedCodecMask, m_result, m_record);

	if (m_errorCode == SCE_OK && !m_record.contentPath.empty()) {
		SceInt32 openErr = 0;
		common::SharedPtr<File> probe =
			LocalFile::Open(m_record.contentPath.c_str(), 1, 0, &openErr);
		if (probe.get() == NULL || openErr < 0) {
			/* Retry with ux0:/picture mount if photo0: is unmounted */
			string fallbackPath = PhotoDBManager::ResolvePhotoMountPath(
				m_record.contentPath, "ux0:/picture");
			common::SharedPtr<File> fbProbe =
				LocalFile::Open(fallbackPath.c_str(), 1, 0, &openErr);
			if (fbProbe.get() != NULL && openErr >= 0) {
				m_record.contentPath = fallbackPath;
			}
		}
	}
	return m_errorCode;
}

void PhotoImportResultResolveJob::Finish(SceInt32 result)
{
	(void)result;
	if (m_canceled)
		return;
	if (m_callback != NULL)
		m_callback(m_errorCode, m_result, m_record, m_userData);
}

PhotoThumbCache::PhotoThumbCache(Plugin *plugin, PhotoDBManager *dbManager,
				 common::JobSlots *jobSlots, SceUInt32 maxEntries)
	: m_plugin(plugin)
	, m_dbManager(dbManager)
	, m_jobSlots(jobSlots)
	, m_mutex("ScePhotoThumbCacheMutex", 0)
	, m_entries()
	, m_pendingJobs()
	, m_maxEntries(maxEntries > 8 ? maxEntries : 48)
	, m_accessCounter(0)
{
}

PhotoThumbCache::~PhotoThumbCache()
{
	CancelPendingJobs();
	EvictAll();
}

bool PhotoThumbCache::Lookup(SceInt64 mrid, SceInt32 codecType,
			     intrusive_ptr<graph::Surface> &outSurface,
			     float &outAspectRatio, SceInt32 &outStatus)
{
	m_mutex.Lock();
	for (size_t i = 0; i < m_entries.size(); ++i) {
		if (m_entries[i].mrid == mrid && m_entries[i].codecType == codecType) {
			m_entries[i].lastAccessTick = ++m_accessCounter;
			outSurface = m_entries[i].surface;
			outAspectRatio = m_entries[i].aspectRatio;
			outStatus = m_entries[i].status;
			m_mutex.Unlock();
			return true;
		}
	}
	m_mutex.Unlock();
	return false;
}

void PhotoThumbCache::Store(SceInt64 mrid, SceInt32 codecType,
			    const intrusive_ptr<graph::Surface> &surface,
			    float aspectRatio, SceInt32 status)
{
	m_mutex.Lock();
	for (size_t i = 0; i < m_entries.size(); ++i) {
		if (m_entries[i].mrid == mrid && m_entries[i].codecType == codecType) {
			m_entries[i].surface = surface;
			m_entries[i].aspectRatio = aspectRatio;
			m_entries[i].status = status;
			m_entries[i].lastAccessTick = ++m_accessCounter;
			m_mutex.Unlock();
			return;
		}
	}

	while (m_entries.size() >= m_maxEntries)
		EvictOldestLocked();

	PhotoThumbCacheEntry entry;
	entry.mrid = mrid;
	entry.codecType = codecType;
	entry.status = status;
	entry.aspectRatio = aspectRatio;
	entry.lastAccessTick = ++m_accessCounter;
	entry.surface = surface;
	m_entries.push_back(entry);
	m_mutex.Unlock();
}

void PhotoThumbCache::EvictOldestLocked()
{
	if (m_entries.empty())
		return;
	size_t oldestIdx = 0;
	SceUInt32 oldestTick = m_entries[0].lastAccessTick;
	for (size_t i = 1; i < m_entries.size(); ++i) {
		if (m_entries[i].lastAccessTick < oldestTick) {
			oldestTick = m_entries[i].lastAccessTick;
			oldestIdx = i;
		}
	}
	m_entries.erase(m_entries.begin() + (ptrdiff_t)oldestIdx);
}

SceInt32 PhotoThumbCache::RequestThumbnail(SceInt64 mrid, SceInt32 codecType,
					   bool checkStatus,
					   PhotoThumbReadyCallback callback,
					   void *userData)
{
	if (mrid <= 0)
		return -1;

	intrusive_ptr<graph::Surface> cached;
	float aspect = 1.0f;
	SceInt32 status = 0;
	if (Lookup(mrid, codecType, cached, aspect, status)) {
		if (callback != NULL)
			callback(mrid, codecType, cached, aspect, status, userData);
		return SCE_OK;
	}

	if (m_jobSlots == NULL || m_dbManager == NULL)
		return -1;

	PhotoThumbLoadJob *job = new PhotoThumbLoadJob(
		this, m_dbManager, NULL, mrid, codecType, checkStatus,
		callback, userData);
	if (job == NULL)
		return -1;

	m_mutex.Lock();
	m_pendingJobs.push_back(job);
	m_mutex.Unlock();

	common::SharedPtr<job::JobItem> jobRef(job);
	return m_jobSlots->Enqueue(0, job::JobQueue::default_queue, jobRef);
}

SceInt32 PhotoThumbCache::RequestPlaylistCover(SceInt64 listId, SceInt32 codecType,
					       PhotoThumbReadyCallback callback,
					       void *userData)
{
	if (m_dbManager == NULL || listId <= 0)
		return -1;
	vector<SceInt64> itemIds;
	if (m_dbManager->QueryPlaylistItems(listId, 1, itemIds) < 0 || itemIds.empty()) {
		if (callback != NULL) {
			intrusive_ptr<graph::Surface> defTex = GetFallbackTexture(0);
			callback(listId, codecType, defTex, 1.0f, 0, userData);
		}
		return SCE_OK;
	}
	return RequestThumbnail(itemIds[0], codecType, true, callback, userData);
}

void PhotoThumbCache::CancelPendingJobs()
{
	m_mutex.Lock();
	for (size_t i = 0; i < m_pendingJobs.size(); ++i) {
		if (m_pendingJobs[i] != NULL)
			m_pendingJobs[i]->CancelJob();
	}
	m_pendingJobs.clear();
	m_mutex.Unlock();
}

void PhotoThumbCache::EvictAll()
{
	m_mutex.Lock();
	m_entries.clear();
	m_mutex.Unlock();
}

void PhotoThumbCache::EvictToLimit(SceUInt32 limit)
{
	m_mutex.Lock();
	while (m_entries.size() > limit)
		EvictOldestLocked();
	m_mutex.Unlock();
}

SceUInt32 PhotoThumbCache::GetCachedCount()
{
	m_mutex.Lock();
	SceUInt32 count = (SceUInt32)m_entries.size();
	m_mutex.Unlock();
	return count;
}

intrusive_ptr<graph::Surface> PhotoThumbCache::GetFallbackTexture(SceInt32 status)
{
	if (m_plugin == NULL)
		return intrusive_ptr<graph::Surface>();
	const char *texKey = "filelist_texture_photo_default";
	if (status == 2)
		texKey = "filelist_texture_photo_broken";
	else if (status == 1)
		texKey = "filelist_texture_photo_unknown";
	return m_plugin->GetTexture(IDParam(texKey));
}

void PhotoThumbCache::ApplyOrientationAndAspect(ui::Widget *iconWidget,
						SceInt32 orientationType,
						float aspectRatio,
						float boxWidth, float boxHeight)
{
	if (iconWidget == NULL || boxWidth <= 1.0f || boxHeight <= 1.0f)
		return;
	float effectiveAspect = (aspectRatio > 0.05f && aspectRatio < 20.0f)
		? aspectRatio : (boxWidth / boxHeight);
	if (PhotoRecordFormatter::IsPortraitOrientation(orientationType))
		effectiveAspect = 1.0f / effectiveAspect;

	float boxAspect = boxWidth / boxHeight;
	float drawW = boxWidth;
	float drawH = boxHeight;
	if (effectiveAspect > boxAspect)
		drawH = boxWidth / effectiveAspect;
	else
		drawW = boxHeight * effectiveAspect;

	iconWidget->SetSize(math::v4(drawW, drawH, 0.0f, 0.0f));
	float angle = PhotoRecordFormatter::ComputeOrientationAngleRad(orientationType);
	if (angle != 0.0f)
		iconWidget->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f));
}

static wstring ReplacePercentOne(const wchar_t *tmpl, const wstring &value)
{
	wstring out;
	if (tmpl == NULL)
		return value;
	size_t len = sce_paf_wcslen(tmpl);
	bool replaced = false;
	for (size_t i = 0; i < len; ++i) {
		if (tmpl[i] == L'%' && (i + 1) < len && tmpl[i + 1] == L'1') {
			out.append(value);
			replaced = true;
			++i;
		} else {
			out.append(1, tmpl[i]);
		}
	}
	return replaced ? out : value;
}

wstring PhotoRecordFormatter::FormatYearLabel(Plugin *plugin, SceInt32 year)
{
	char numBuf[32];
	sce_paf_snprintf(numBuf, sizeof(numBuf), "%04d", year);
	wstring yearNum;
	common::Utf8ToUtf16(string(numBuf), &yearNum, 8);
	if (plugin == NULL)
		return yearNum;
	const wchar_t *tmpl = plugin->GetString(IDParam("msg_yyyy_variable"));
	if (tmpl == NULL || tmpl[0] == 0)
		return yearNum;
	return ReplacePercentOne(tmpl, yearNum);
}

wstring PhotoRecordFormatter::FormatMonthLabel(Plugin *plugin, SceInt32 year,
					       SceInt32 month)
{
	char yearBuf[32];
	sce_paf_snprintf(yearBuf, sizeof(yearBuf), "%04d", year);
	wstring yearStr;
	common::Utf8ToUtf16(string(yearBuf), &yearStr, 8);

	if (plugin != NULL && month >= 1 && month <= 12) {
		const wchar_t *tmpl = plugin->GetString(IDParam(kMonthResourceKeys[month - 1]));
		if (tmpl != NULL && tmpl[0] != 0)
			return ReplacePercentOne(tmpl, yearStr);
	}

	char fallbackBuf[32];
	sce_paf_snprintf(fallbackBuf, sizeof(fallbackBuf), "%04d/%02d", year, month);
	wstring out;
	common::Utf8ToUtf16(string(fallbackBuf), &out, 8);
	return out;
}

wstring PhotoRecordFormatter::FormatDurationLabel(SceInt32 durationSeconds)
{
	if (durationSeconds < 0)
		durationSeconds = 0;
	SceInt32 hours = durationSeconds / 3600;
	SceInt32 minutes = (durationSeconds % 3600) / 60;
	SceInt32 seconds = durationSeconds % 60;
	char buf[32];
	if (hours > 0) {
		sce_paf_snprintf(buf, sizeof(buf), "%d:%02d:%02d",
				 hours, minutes, seconds);
	} else {
		sce_paf_snprintf(buf, sizeof(buf), "%02d:%02d", minutes, seconds);
	}
	wstring out;
	common::Utf8ToUtf16(string(buf), &out, 8);
	return out;
}

wstring PhotoRecordFormatter::FormatAppliTitle(Plugin *plugin,
					       const string &appliTitle)
{
	if (!appliTitle.empty()) {
		wstring out;
		common::Utf8ToUtf16(appliTitle, &out, 8);
		return out;
	}
	if (plugin != NULL) {
		const wchar_t *otherStr = plugin->GetString(IDParam("msg_other"));
		if (otherStr != NULL && otherStr[0] != 0)
			return wstring(otherStr);
	}
	return wstring(L"Other");
}

wstring PhotoRecordFormatter::FormatCountLabel(SceInt32 itemCount)
{
	if (itemCount < 0)
		itemCount = 0;
	char buf[32];
	sce_paf_snprintf(buf, sizeof(buf), "%d", itemCount);
	wstring out;
	common::Utf8ToUtf16(string(buf), &out, 8);
	return out;
}

wstring PhotoRecordFormatter::FormatPhotoSubtitle(Plugin *plugin,
						  const PhotoRecordInfo &record)
{
	if (record.contentType == 2 && record.duration > 0)
		return FormatDurationLabel(record.duration);
	SceInt32 year = 0, month = 0, day = 0;
	if (ParseYearMonthDay(record.createdTime, year, month, day)) {
		char buf[48];
		sce_paf_snprintf(buf, sizeof(buf), "%04d/%02d/%02d",
				 year, month, day);
		wstring out;
		common::Utf8ToUtf16(string(buf), &out, 8);
		return out;
	}
	return FormatAppliTitle(plugin, record.appliTitle);
}

string PhotoRecordFormatter::FormatUtcTimestamp(const string &localIsoPrefix)
{
	if (localIsoPrefix.empty())
		return string();
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%s:00Z", localIsoPrefix.c_str());
	return string(buf);
}

bool PhotoRecordFormatter::ParseYearMonthDay(const string &isoTime,
					     SceInt32 &outYear, SceInt32 &outMonth,
					     SceInt32 &outDay)
{
	outYear = 0;
	outMonth = 0;
	outDay = 0;
	if (isoTime.size() < 10)
		return false;
	const char *str = isoTime.c_str();
	SceInt32 year = ParseFourDigits(str);
	if (year < 1970 || year > 2100)
		return false;
	SceInt32 month = ParseTwoDigits(str + 5);
	SceInt32 day = ParseTwoDigits(str + 8);
	if (month < 1 || month > 12 || day < 1 || day > 31)
		return false;
	outYear = year;
	outMonth = month;
	outDay = day;
	return true;
}

float PhotoRecordFormatter::ComputeOrientationAngleRad(SceInt32 orientationType)
{
	const float kPi = 3.14159265f;
	switch (orientationType) {
	case 3:
	case 4:
		return kPi;
	case 5:
	case 6:
		return kPi * 0.5f;
	case 7:
	case 8:
		return -kPi * 0.5f;
	default:
		return 0.0f;
	}
}

bool PhotoRecordFormatter::IsPortraitOrientation(SceInt32 orientationType)
{
	return orientationType >= 5 && orientationType <= 8;
}
