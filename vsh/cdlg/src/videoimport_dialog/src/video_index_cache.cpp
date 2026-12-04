/*
 * SceVideoImportDialogPlugin: SceVideoListIndxCache (Collator + libces backed
 * alphabetical index cache), UpdateItemCountJob, VideoQueryBuilder, and
 * CreateThumbnailJob / MgvThumbnailJob / BasicImageJob.
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <file/localfile.h>
#include <common/char_encoding.h>
#include <graphics/surface/surface.h>
#include <dbutil/connection.h>
#include <dbutil/statement.h>
#include <dbutil/rowid_result.h>
#include <dbutil/value.h>
#include "video_index_cache.h"

using namespace paf;

static SceInt64 ReadColInt(const dbutil::Value &v)
{
	if (v.type == SQLITE_INTEGER)
		return v.data.integer;
	return 0;
}

static string ReadColText(const dbutil::Value &v)
{
	if (v.type == SQLITE_TEXT && v.data.text != NULL)
		return string(v.data.text);
	return string();
}

static wstring BucketIndexToLabel(SceInt32 indexCode)
{
	char buf[8];
	if (indexCode >= 0 && indexCode < 26) {
		buf[0] = (char)('A' + indexCode);
		buf[1] = '\0';
	} else {
		buf[0] = '#';
		buf[1] = '\0';
	}
	wstring out;
	common::Utf8ToUtf16(string(buf), &out, 8);
	return out;
}

SceVideoListIndxCache::SceVideoListIndxCache()
	: m_mutex("SceVideoListIndxCache", 0)
	, m_collator(NULL)
	, m_language(1)
	, m_buckets()
{
}

SceVideoListIndxCache::~SceVideoListIndxCache()
{
	Clear();
}

SceInt32 SceVideoListIndxCache::InitializeForLanguage(SceInt32 systemLanguage)
{
	m_mutex.Lock();
	if (m_collator != NULL) {
		DestroyCollator(m_collator);
		m_collator = NULL;
	}
	m_language = systemLanguage;
	m_collator = CreateCollator(systemLanguage);
	if (m_collator != NULL) {
		m_collator->SetAttribute(COLLATOR_ATTR_IGNORE_ARTICLES, true);
		m_collator->SetAttribute(COLLATOR_ATTR_NUMERIC, true);
	}
	m_buckets.clear();
	m_mutex.Unlock();
	return (m_collator != NULL) ? SCE_OK : -1;
}

void SceVideoListIndxCache::Clear()
{
	m_mutex.Lock();
	m_buckets.clear();
	if (m_collator != NULL) {
		DestroyCollator(m_collator);
		m_collator = NULL;
	}
	m_mutex.Unlock();
}

SceInt32 SceVideoListIndxCache::BuildFromRecords(const vector<VideoRecordInfo> &records)
{
	m_mutex.Lock();
	m_buckets.clear();
	if (m_collator == NULL)
		m_collator = CreateCollator(m_language);
	if (m_collator == NULL) {
		m_mutex.Unlock();
		return -1;
	}

	for (size_t i = 0; i < records.size(); ++i) {
		const string &title = records[i].title;
		SceInt32 idxCode = m_collator->GetIndex(title.c_str(),
							(int)title.size());
		bool found = false;
		for (size_t b = 0; b < m_buckets.size(); ++b) {
			if (m_buckets[b].indexCode == idxCode) {
				++m_buckets[b].itemCount;
				found = true;
				break;
			}
		}
		if (!found) {
			VideoIndexBucket bucket;
			bucket.indexCode = idxCode;
			bucket.firstRowOffset = (SceInt32)i;
			bucket.itemCount = 1;
			bucket.label = BucketIndexToLabel(idxCode);
			m_buckets.push_back(bucket);
		}
	}
	m_mutex.Unlock();
	return SCE_OK;
}

SceInt32 SceVideoListIndxCache::CompareTitles(const string &left, const string &right)
{
	m_mutex.Lock();
	if (m_collator == NULL)
		m_collator = CreateCollator(m_language);
	SceInt32 cmp = 0;
	if (m_collator != NULL) {
		cmp = m_collator->Compare(left.c_str(), (int)left.size(),
					  right.c_str(), (int)right.size());
	} else {
		cmp = sce_paf_strcmp(left.c_str(), right.c_str());
	}
	m_mutex.Unlock();
	return cmp;
}

SceInt32 SceVideoListIndxCache::ComputeTitleIndex(const string &title)
{
	m_mutex.Lock();
	if (m_collator == NULL)
		m_collator = CreateCollator(m_language);
	SceInt32 idx = COLLATOR_INDEX_NONE;
	if (m_collator != NULL)
		idx = m_collator->GetIndex(title.c_str(), (int)title.size());
	m_mutex.Unlock();
	return idx;
}

SceInt32 SceVideoListIndxCache::ComputeSortKey(const string &title,
					       vector<SceUInt8> &outKey)
{
	outKey.clear();
	m_mutex.Lock();
	if (m_collator == NULL)
		m_collator = CreateCollator(m_language);
	if (m_collator == NULL) {
		m_mutex.Unlock();
		return -1;
	}
	SceUInt8 keyBuf[256];
	int keyLen = 0;
	int err = m_collator->GetSortKey(title.c_str(), (int)title.size(),
					 keyBuf, (int)sizeof(keyBuf), &keyLen);
	if (err == 0 && keyLen > 0) {
		outKey.resize((size_t)keyLen);
		sce_paf_memcpy(&outKey[0], keyBuf, (size_t)keyLen);
	}
	m_mutex.Unlock();
	return err;
}

SceInt32 SceVideoListIndxCache::FindFirstRowForIndex(SceInt32 indexCode)
{
	m_mutex.Lock();
	SceInt32 row = -1;
	for (size_t i = 0; i < m_buckets.size(); ++i) {
		if (m_buckets[i].indexCode == indexCode) {
			row = m_buckets[i].firstRowOffset;
			break;
		}
	}
	m_mutex.Unlock();
	return row;
}

SceUInt32 SceVideoListIndxCache::GetBucketCount()
{
	m_mutex.Lock();
	SceUInt32 n = (SceUInt32)m_buckets.size();
	m_mutex.Unlock();
	return n;
}

bool SceVideoListIndxCache::GetBucket(SceUInt32 idx, VideoIndexBucket &outBucket)
{
	m_mutex.Lock();
	bool ok = false;
	if (idx < m_buckets.size()) {
		outBucket = m_buckets[idx];
		ok = true;
	}
	m_mutex.Unlock();
	return ok;
}

UpdateItemCountJob::UpdateItemCountJob(VideoDBManager *dbManager,
				       VideoCategoryKind categoryKind,
				       SceInt64 listId, const string &typeKey,
				       VideoItemCountCallback callback,
				       void *userData)
	: common::SlotJobItem("UpdateItemCountJob", NULL)
	, m_dbManager(dbManager)
	, m_categoryKind(categoryKind)
	, m_listId(listId)
	, m_typeKey(typeKey)
	, m_resultCount(0)
	, m_callback(callback)
	, m_userData(userData)
{
}

UpdateItemCountJob::~UpdateItemCountJob()
{
}

SceInt32 UpdateItemCountJob::Run()
{
	m_resultCount = 0;
	if (m_dbManager == NULL)
		return -1;
	if (m_categoryKind == VIDEO_CATEGORY_RENTAL) {
		return VideoQueryBuilder::QueryRentalCount(m_dbManager, m_resultCount);
	}
	if (m_categoryKind == VIDEO_CATEGORY_PLAYLIST ||
	    m_categoryKind == VIDEO_CATEGORY_ALBUM) {
		if (m_listId > 0) {
			vector<SceInt64> ids;
			if (m_dbManager->QueryAlbumItems(m_listId, ids) == SCE_OK)
				m_resultCount = (SceInt32)ids.size();
			return SCE_OK;
		}
		return VideoQueryBuilder::QueryListCountByType(
			m_dbManager, m_typeKey, m_resultCount);
	}
	return m_dbManager->QueryItemCount(m_typeKey.empty() ? string("2") : m_typeKey,
					   m_resultCount);
}

void UpdateItemCountJob::Finish(SceInt32 result)
{
	(void)result;
	if (m_callback != NULL)
		m_callback((SceInt32)m_categoryKind, m_resultCount, m_userData);
}

CreateThumbnailJob::CreateThumbnailJob(VideoDBManager *dbManager, SceInt64 mrid,
				       const string &iconPath, SceInt32 iconOffset,
				       SceInt32 iconSize, bool isMgv,
				       VideoThumbLoadedCallback callback,
				       void *userData)
	: common::SlotJobItem(isMgv ? "MgvThumbnailJob" : "CreateThumbnailJob", NULL)
	, m_dbManager(dbManager)
	, m_mrid(mrid)
	, m_iconPath(iconPath)
	, m_iconOffset(iconOffset)
	, m_iconSize(iconSize)
	, m_isMgv(isMgv)
	, m_canceled(false)
	, m_status(0)
	, m_surface()
	, m_callback(callback)
	, m_userData(userData)
{
}

CreateThumbnailJob::~CreateThumbnailJob()
{
}

SceInt32 CreateThumbnailJob::Run()
{
	if (m_canceled)
		return SCE_OK;

	string resolved = VideoQueryBuilder::ResolveVideoMountPath(m_iconPath, "video0:");
	if (resolved.empty() && m_dbManager != NULL && m_mrid > 0) {
		VideoRecordInfo rec;
		if (VideoQueryBuilder::QueryVideoSummaryRow(m_dbManager, m_mrid, rec) == SCE_OK) {
			resolved = VideoQueryBuilder::ResolveVideoMountPath(rec.iconPath,
									    "video0:");
			if (m_iconSize <= 0) {
				m_iconOffset = rec.iconOffset;
				m_iconSize = rec.iconSize;
			}
			if (rec.status != 0) {
				m_status = rec.status;
				return SCE_OK;
			}
		}
	}

	if (resolved.empty()) {
		m_status = 1;
		return SCE_OK;
	}

	SceInt32 openErr = 0;
	common::SharedPtr<File> fp = LocalFile::Open(resolved.c_str(), 1, 0, &openErr);
	if (fp.get() == NULL || openErr < 0) {
		string fallback = VideoQueryBuilder::ResolveVideoMountPath(
			m_iconPath, "ux0:/video");
		fp = LocalFile::Open(fallback.c_str(), 1, 0, &openErr);
	}
	if (fp.get() == NULL || openErr < 0) {
		m_status = 2;
		return SCE_OK;
	}

	if (m_iconSize > 0 && m_iconSize <= 2 * 1024 * 1024) {
		if (m_iconOffset > 0)
			fp->Seek((int64_t)m_iconOffset, 0);
		vector<SceUInt8> buf;
		buf.resize((size_t)m_iconSize);
		SceInt32 rd = fp->Read(&buf[0], (size_t)m_iconSize);
		if (rd > 0) {
			graph::Surface::LoadOption opt;
			m_surface = graph::Surface::Load(NULL, &buf[0], (SceInt64)rd, &opt);
			if (m_surface.get() == NULL)
				m_status = 2;
		} else {
			m_status = 2;
		}
	} else {
		graph::Surface::LoadOption opt;
		m_surface = graph::Surface::Load(NULL, fp, &opt);
		if (m_surface.get() == NULL)
			m_status = 2;
	}
	return SCE_OK;
}

void CreateThumbnailJob::Finish(SceInt32 result)
{
	(void)result;
	if (m_canceled)
		return;
	if (m_callback != NULL)
		m_callback(m_mrid, m_surface, m_status, m_userData);
}

string VideoQueryBuilder::BuildDrmFreeListQuery(const string &contentType,
						const string &appliTitleId,
						VideoSortOrder sortOrder,
						SceInt32 limit)
{
	string sql = "SELECT mrid FROM tbl_vpcontent WHERE content_type='";
	sql += contentType.empty() ? "2" : contentType.c_str();
	sql += "' AND drm_string IS NULL ";
	if (!appliTitleId.empty()) {
		sql += " AND (appli_title_id ='";
		sql += appliTitleId.c_str();
		sql += "')";
	}
	sql += VideoDBManager::SortOrderClause(sortOrder);
	if (limit > 0) {
		char lbuf[32];
		sce_paf_snprintf(lbuf, sizeof(lbuf), " LIMIT %d", (int)limit);
		sql += lbuf;
	}
	return sql;
}

string VideoQueryBuilder::BuildAlbumItemsQuery(SceInt64 listId, bool drmFreeOnly,
					       VideoSortOrder sortOrder,
					       SceInt32 limit)
{
	char idBuf[32];
	sce_paf_snprintf(idBuf, sizeof(idBuf), "%lld", (long long)listId);
	string sql;
	if (drmFreeOnly) {
		sql = "SELECT mrid FROM tbl_vpcontent WHERE mrid IN "
		      "( SELECT item_id FROM tbl_avcontentitem WHERE list_id=";
		sql += idBuf;
		sql += ") AND drm_string IS NULL ";
		sql += VideoDBManager::SortOrderClause(sortOrder);
	} else {
		sql = "SELECT item_id FROM tbl_avcontentitem INNER JOIN tbl_vpcontent "
		      "ON tbl_avcontentitem.item_id = tbl_vpcontent.mrid "
		      "WHERE tbl_avcontentitem.list_id=";
		sql += idBuf;
		sql += " ORDER BY tbl_vpcontent.title_for_sort ASC";
	}
	if (limit > 0) {
		char lbuf[32];
		sce_paf_snprintf(lbuf, sizeof(lbuf), " LIMIT %d", (int)limit);
		sql += lbuf;
	}
	return sql;
}

string VideoQueryBuilder::BuildAlbumsWithDrmFreeItemsQuery(const string &listType)
{
	if (listType.empty()) {
		return string("SELECT mrid FROM tbl_AVContentList WHERE mrid IN "
			      "(SELECT DISTINCT(list_id) FROM tbl_AVContentItem WHERE item_id IN "
			      "(SELECT mrid FROM tbl_vpContent WHERE drm_string IS NULL)) "
			      "ORDER BY title_for_sort ASC");
	}
	string sql = "SELECT mrid FROM tbl_avcontentlist WHERE type='";
	sql += listType.c_str();
	sql += "' ORDER BY title_for_sort ASC";
	return sql;
}

string VideoQueryBuilder::BuildMgvVideoQuery(const string &contentType)
{
	string sql = "SELECT mrid FROM tbl_vpcontent WHERE content_type='";
	sql += contentType.empty() ? "2" : contentType.c_str();
	sql += "' AND UPPER(content_path_ext)=UPPER('mgv') ORDER BY title_for_sort ASC";
	return sql;
}

string VideoQueryBuilder::BuildRentalVideoQuery()
{
	return string("SELECT mrid FROM tbl_vpcontent WHERE expire_time IS NOT NULL"
		      " ORDER BY title_for_sort ASC");
}

string VideoQueryBuilder::BuildVideoContentInfoQuery(SceInt64 mrid,
						     const string &contentType)
{
	char idBuf[32];
	sce_paf_snprintf(idBuf, sizeof(idBuf), "%lld", (long long)mrid);
	string sql = "SELECT tbl_vpcontent.mrid FROM tbl_vpcontent WHERE content_type='";
	sql += contentType.empty() ? "2" : contentType.c_str();
	sql += "' AND mrid=";
	sql += idBuf;
	return sql;
}

string VideoQueryBuilder::BuildVideoRowMetadataQuery(SceInt64 mrid, SceInt32 titleLen)
{
	char buf[256];
	if (titleLen <= 0)
		titleLen = 128;
	sce_paf_snprintf(buf, sizeof(buf),
			 "SELECT substr(title, 1, %d) substring_title,"
			 "released_date,last_updated_time,size,duration,expire_time,"
			 "parental_level,icon_offset,icon_size,icon_path,icon_protect,status "
			 "FROM tbl_vpcontent WHERE mrid=%lld",
			 (int)titleLen, (long long)mrid);
	return string(buf);
}

string VideoQueryBuilder::ResolveVideoMountPath(const string &rawPath,
						const char *mountPoint)
{
	if (rawPath.empty())
		return string();
	const char *str = rawPath.c_str();
	const char *target = (mountPoint != NULL && mountPoint[0] != '\0')
		? mountPoint : "video0:";
	if (sce_paf_strncmp(str, "ux0:/video", 10) == 0 &&
	    sce_paf_strcmp(target, "ux0:/video") != 0) {
		string out(target);
		out += (str + 10);
		return out;
	}
	if (sce_paf_strncmp(str, "video0:", 7) == 0 &&
	    sce_paf_strcmp(target, "video0:") != 0) {
		string out(target);
		out += (str + 7);
		return out;
	}
	return rawPath;
}

SceInt32 VideoQueryBuilder::QueryVideoSummaryRow(VideoDBManager *dbManager,
						 SceInt64 mrid,
						 VideoRecordInfo &outInfo)
{
	if (dbManager == NULL || dbManager->GetConnection() == NULL || mrid <= 0)
		return -1;
	string sql = BuildVideoRowMetadataQuery(mrid, 128);
	dbutil::RefPtr<dbutil::Statement> stmt;
	if (dbManager->GetConnection()->Prepare(sql.c_str(), &stmt) != 0 ||
	    stmt.m_ptr == NULL) {
		return -1;
	}
	if (stmt->Step(1) != SQLITE_ROW)
		return -1;

	dbutil::Value val;
	outInfo.mrid = mrid;
	if (stmt->GetValue(0, &val) == 0)
		outInfo.title = ReadColText(val);
	if (stmt->GetValue(2, &val) == 0)
		outInfo.lastUpdatedTime = (SceUInt64)ReadColInt(val);
	if (stmt->GetValue(3, &val) == 0)
		outInfo.fileSize = (SceUInt64)ReadColInt(val);
	if (stmt->GetValue(4, &val) == 0)
		outInfo.duration = (SceUInt32)ReadColInt(val);
	if (stmt->GetValue(6, &val) == 0)
		outInfo.parentalLevel = (SceInt32)ReadColInt(val);
	if (stmt->GetValue(7, &val) == 0)
		outInfo.iconOffset = (SceInt32)ReadColInt(val);
	if (stmt->GetValue(8, &val) == 0)
		outInfo.iconSize = (SceInt32)ReadColInt(val);
	if (stmt->GetValue(9, &val) == 0)
		outInfo.iconPath = ReadColText(val);
	if (stmt->GetValue(10, &val) == 0)
		outInfo.iconProtect = (SceInt32)ReadColInt(val);
	if (stmt->GetValue(11, &val) == 0)
		outInfo.status = (SceInt32)ReadColInt(val);
	return SCE_OK;
}

SceInt32 VideoQueryBuilder::QueryNonEmptyAlbums(VideoDBManager *dbManager,
						const string &listType,
						vector<VideoAlbumEntry> &outAlbums)
{
	outAlbums.clear();
	if (dbManager == NULL || dbManager->GetConnection() == NULL)
		return -1;

	vector<SceInt64> ids;
	vector<string> titles;
	if (dbManager->QueryAlbumList(listType, ids, titles) < 0)
		return -1;

	for (size_t i = 0; i < ids.size(); ++i) {
		VideoAlbumEntry entry;
		entry.listId = ids[i];
		entry.listType = listType;
		entry.title = (i < titles.size()) ? titles[i] : string();
		vector<SceInt64> members;
		dbManager->QueryAlbumItems(ids[i], members);
		entry.itemCount = (SceInt32)members.size();
		entry.coverMrid = members.empty() ? 0 : members[0];
		outAlbums.push_back(entry);
	}
	return SCE_OK;
}

SceInt32 VideoQueryBuilder::QueryRentalCount(VideoDBManager *dbManager,
					     SceInt32 &outCount)
{
	outCount = 0;
	if (dbManager == NULL || dbManager->GetConnection() == NULL)
		return -1;
	dbutil::RefPtr<dbutil::Statement> stmt;
	const char *sql = "SELECT count(mrid) FROM tbl_vpcontent WHERE expire_time IS NOT NULL";
	if (dbManager->GetConnection()->Prepare(sql, &stmt) != 0 || stmt.m_ptr == NULL)
		return -1;
	if (stmt->Step(1) == SQLITE_ROW) {
		dbutil::Value val;
		if (stmt->GetValue(0, &val) == 0)
			outCount = (SceInt32)ReadColInt(val);
	}
	return SCE_OK;
}

SceInt32 VideoQueryBuilder::QueryListCountByType(VideoDBManager *dbManager,
						 const string &listType,
						 SceInt32 &outCount)
{
	outCount = 0;
	if (dbManager == NULL || dbManager->GetConnection() == NULL)
		return -1;
	string sql = "SELECT count(mrid) FROM tbl_avcontentlist WHERE type='";
	sql += listType.empty() ? "ALBUM" : listType.c_str();
	sql += "'";
	dbutil::RefPtr<dbutil::Statement> stmt;
	if (dbManager->GetConnection()->Prepare(sql.c_str(), &stmt) != 0 ||
	    stmt.m_ptr == NULL) {
		return -1;
	}
	if (stmt->Step(1) == SQLITE_ROW) {
		dbutil::Value val;
		if (stmt->GetValue(0, &val) == 0)
			outCount = (SceInt32)ReadColInt(val);
	}
	return SCE_OK;
}
