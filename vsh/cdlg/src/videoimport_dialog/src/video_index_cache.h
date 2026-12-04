/*
 * SceVideoImportDialogPlugin: SceVideoListIndxCache (Collator + libces backed
 * alphabetical index cache), UpdateItemCountJob, VideoQueryBuilder, and
 * CreateThumbnailJob / MgvThumbnailJob / BasicImageJob.
 */
#ifndef VIDEOIMPORT_VIDEO_INDEX_CACHE_H
#define VIDEOIMPORT_VIDEO_INDEX_CACHE_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <thread/thread.h>
#include <common/job_slots.h>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>
#include <dbutil/collator.h>
#include "video_db.h"

enum VideoCategoryKind {
	VIDEO_CATEGORY_ALL = 0,
	VIDEO_CATEGORY_RENTAL,
	VIDEO_CATEGORY_PLAYLIST,
	VIDEO_CATEGORY_ALBUM,
	VIDEO_CATEGORY_MGV
};

struct VideoIndexBucket {
	SceInt32 indexCode;
	SceInt32 firstRowOffset;
	SceInt32 itemCount;
	paf::wstring label;
};

struct VideoAlbumEntry {
	SceInt64 listId;
	paf::string listType;
	paf::string title;
	SceInt32 itemCount;
	SceInt64 coverMrid;
};

typedef void (*VideoItemCountCallback)(SceInt32 categoryKind, SceInt32 count,
				       void *userData);
typedef void (*VideoThumbLoadedCallback)(SceInt64 mrid,
					 paf::intrusive_ptr<paf::graph::Surface> surface,
					 SceInt32 status, void *userData);

class SceVideoListIndxCache {
public:
	SceVideoListIndxCache();
	~SceVideoListIndxCache();

	SceInt32 InitializeForLanguage(SceInt32 systemLanguage);
	void Clear();
	SceInt32 BuildFromRecords(const paf::vector<VideoRecordInfo> &records);
	SceInt32 CompareTitles(const paf::string &left, const paf::string &right);
	SceInt32 ComputeTitleIndex(const paf::string &title);
	SceInt32 ComputeSortKey(const paf::string &title,
				paf::vector<SceUInt8> &outKey);
	SceInt32 FindFirstRowForIndex(SceInt32 indexCode);
	SceUInt32 GetBucketCount();
	bool GetBucket(SceUInt32 idx, VideoIndexBucket &outBucket);
	SceInt32 GetLanguage() const { return m_language; }

private:
	paf::thread::RMutex m_mutex;
	Collator *m_collator;
	SceInt32 m_language;
	paf::vector<VideoIndexBucket> m_buckets;
};

class UpdateItemCountJob : public paf::common::SlotJobItem {
public:
	UpdateItemCountJob(VideoDBManager *dbManager, VideoCategoryKind categoryKind,
			   SceInt64 listId, const paf::string &typeKey,
			   VideoItemCountCallback callback, void *userData);
	virtual ~UpdateItemCountJob();

	virtual SceInt32 Run();
	virtual void Finish(SceInt32 result);

private:
	VideoDBManager *m_dbManager;
	VideoCategoryKind m_categoryKind;
	SceInt64 m_listId;
	paf::string m_typeKey;
	SceInt32 m_resultCount;
	VideoItemCountCallback m_callback;
	void *m_userData;
};

class CreateThumbnailJob : public paf::common::SlotJobItem {
public:
	CreateThumbnailJob(VideoDBManager *dbManager, SceInt64 mrid,
			   const paf::string &iconPath, SceInt32 iconOffset,
			   SceInt32 iconSize, bool isMgv,
			   VideoThumbLoadedCallback callback, void *userData);
	virtual ~CreateThumbnailJob();

	virtual SceInt32 Run();
	virtual void Finish(SceInt32 result);

	void CancelJob() { m_canceled = true; }

private:
	VideoDBManager *m_dbManager;
	SceInt64 m_mrid;
	paf::string m_iconPath;
	SceInt32 m_iconOffset;
	SceInt32 m_iconSize;
	bool m_isMgv;
	bool m_canceled;
	SceInt32 m_status;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
	VideoThumbLoadedCallback m_callback;
	void *m_userData;
};

class VideoQueryBuilder {
public:
	static paf::string BuildDrmFreeListQuery(const paf::string &contentType,
						 const paf::string &appliTitleId,
						 VideoSortOrder sortOrder,
						 SceInt32 limit);
	static paf::string BuildAlbumItemsQuery(SceInt64 listId, bool drmFreeOnly,
						VideoSortOrder sortOrder,
						SceInt32 limit);
	static paf::string BuildAlbumsWithDrmFreeItemsQuery(const paf::string &listType);
	static paf::string BuildMgvVideoQuery(const paf::string &contentType);
	static paf::string BuildRentalVideoQuery();
	static paf::string BuildVideoContentInfoQuery(SceInt64 mrid,
						      const paf::string &contentType);
	static paf::string BuildVideoRowMetadataQuery(SceInt64 mrid, SceInt32 titleLen);
	static paf::string ResolveVideoMountPath(const paf::string &rawPath,
						 const char *mountPoint);
	static SceInt32 QueryVideoSummaryRow(VideoDBManager *dbManager, SceInt64 mrid,
					     VideoRecordInfo &outInfo);
	static SceInt32 QueryNonEmptyAlbums(VideoDBManager *dbManager,
					    const paf::string &listType,
					    paf::vector<VideoAlbumEntry> &outAlbums);
	static SceInt32 QueryRentalCount(VideoDBManager *dbManager, SceInt32 &outCount);
	static SceInt32 QueryListCountByType(VideoDBManager *dbManager,
					     const paf::string &listType,
					     SceInt32 &outCount);
};

#endif
