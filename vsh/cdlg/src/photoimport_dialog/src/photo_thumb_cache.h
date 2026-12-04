/*
 * ScePhotoImportDialogPlugin: Async ScePhotoThumbJob, LRU thumbnail surface
 * cache, ScePhotoImportPhotoGetResultJob (0x8101CFFC), and localized
 * PhotoRecordFormatter (0x81016482).
 */
#ifndef PHOTOIMPORT_PHOTO_THUMB_CACHE_H
#define PHOTOIMPORT_PHOTO_THUMB_CACHE_H

#include <scetypes.h>
#include <common_dialog.h>
#include <photoimport_dialog.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <thread/thread.h>
#include <common/job_slots.h>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>
#include "photo_db.h"

typedef void (*PhotoThumbReadyCallback)(SceInt64 mrid, SceInt32 codecType,
					paf::intrusive_ptr<paf::graph::Surface> surface,
					float aspectRatio, SceInt32 status, void *userData);

typedef void (*PhotoImportResultCallback)(SceInt32 errorCode,
					  const ScePhotoImportDialogResult &result,
					  const PhotoRecordInfo &record,
					  void *userData);

struct PhotoThumbCacheEntry {
	SceInt64 mrid;
	SceInt32 codecType;
	SceInt32 status;
	float aspectRatio;
	SceUInt32 lastAccessTick;
	paf::intrusive_ptr<paf::graph::Surface> surface;
};

class PhotoThumbCache;

class PhotoThumbLoadJob : public paf::common::SlotJobItem {
public:
	PhotoThumbLoadJob(PhotoThumbCache *cache, PhotoDBManager *dbManager,
			  paf::graph::SurfacePool *pool, SceInt64 mrid,
			  SceInt32 codecType, bool checkStatus,
			  PhotoThumbReadyCallback callback, void *userData);
	virtual ~PhotoThumbLoadJob();

	virtual SceInt32 Run();
	virtual void Finish(SceInt32 result);

	void CancelJob() { m_canceled = true; }
	SceInt64 GetMrid() const { return m_mrid; }
	SceInt32 GetCodecType() const { return m_codecType; }

private:
	PhotoThumbCache *m_cache;
	PhotoDBManager *m_dbManager;
	paf::graph::SurfacePool *m_pool;
	SceInt64 m_mrid;
	SceInt32 m_codecType;
	bool m_checkStatus;
	bool m_canceled;
	SceInt32 m_resultStatus;
	float m_aspectRatio;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
	PhotoThumbReadyCallback m_callback;
	void *m_userData;
};

class PhotoImportResultResolveJob : public paf::common::SlotJobItem {
public:
	PhotoImportResultResolveJob(PhotoDBManager *dbManager,
				    const char *mountPoint,
				    SceInt64 selectedMrid,
				    SceUInt32 allowedCodecMask,
				    PhotoImportResultCallback callback,
				    void *userData);
	virtual ~PhotoImportResultResolveJob();

	virtual SceInt32 Run();
	virtual void Finish(SceInt32 result);

	void CancelJob() { m_canceled = true; }
	SceInt32 GetResultCode() const { return m_errorCode; }

private:
	PhotoDBManager *m_dbManager;
	paf::string m_mountPoint;
	SceInt64 m_selectedMrid;
	SceUInt32 m_allowedCodecMask;
	bool m_canceled;
	SceInt32 m_errorCode;
	ScePhotoImportDialogResult m_result;
	PhotoRecordInfo m_record;
	PhotoImportResultCallback m_callback;
	void *m_userData;
};

class PhotoThumbCache {
public:
	PhotoThumbCache(paf::Plugin *plugin, PhotoDBManager *dbManager,
			paf::common::JobSlots *jobSlots, SceUInt32 maxEntries);
	~PhotoThumbCache();

	bool Lookup(SceInt64 mrid, SceInt32 codecType,
		    paf::intrusive_ptr<paf::graph::Surface> &outSurface,
		    float &outAspectRatio, SceInt32 &outStatus);
	void Store(SceInt64 mrid, SceInt32 codecType,
		   const paf::intrusive_ptr<paf::graph::Surface> &surface,
		   float aspectRatio, SceInt32 status);
	SceInt32 RequestThumbnail(SceInt64 mrid, SceInt32 codecType, bool checkStatus,
				  PhotoThumbReadyCallback callback, void *userData);
	SceInt32 RequestPlaylistCover(SceInt64 listId, SceInt32 codecType,
				      PhotoThumbReadyCallback callback, void *userData);
	void CancelPendingJobs();
	void EvictAll();
	void EvictToLimit(SceUInt32 limit);
	SceUInt32 GetCachedCount();
	paf::intrusive_ptr<paf::graph::Surface> GetFallbackTexture(SceInt32 status);
	void ApplyOrientationAndAspect(paf::ui::Widget *iconWidget,
				       SceInt32 orientationType,
				       float aspectRatio,
				       float boxWidth, float boxHeight);

private:
	void EvictOldestLocked();

	paf::Plugin *m_plugin;
	PhotoDBManager *m_dbManager;
	paf::common::JobSlots *m_jobSlots;
	paf::thread::RMutex m_mutex;
	paf::vector<PhotoThumbCacheEntry> m_entries;
	paf::vector<PhotoThumbLoadJob *> m_pendingJobs;
	SceUInt32 m_maxEntries;
	SceUInt32 m_accessCounter;
};

class PhotoRecordFormatter {
public:
	static paf::wstring FormatYearLabel(paf::Plugin *plugin, SceInt32 year);
	static paf::wstring FormatMonthLabel(paf::Plugin *plugin, SceInt32 year,
					     SceInt32 month);
	static paf::wstring FormatDurationLabel(SceInt32 durationSeconds);
	static paf::wstring FormatAppliTitle(paf::Plugin *plugin,
					     const paf::string &appliTitle);
	static paf::wstring FormatCountLabel(SceInt32 itemCount);
	static paf::wstring FormatPhotoSubtitle(paf::Plugin *plugin,
						const PhotoRecordInfo &record);
	static paf::string FormatUtcTimestamp(const paf::string &localIsoPrefix);
	static bool ParseYearMonthDay(const paf::string &isoTime,
				      SceInt32 &outYear, SceInt32 &outMonth,
				      SceInt32 &outDay);
	static float ComputeOrientationAngleRad(SceInt32 orientationType);
	static bool IsPortraitOrientation(SceInt32 orientationType);
};

#endif
