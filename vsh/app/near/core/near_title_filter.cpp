/*
 * NearTitleFilter: caches recently played title IDs (from getRecentApps) and
 * private title IDs (from tbl_title_mine WHERE private_flag = 1).
 * Reimplemented from NPXS10025 0x8101cf74..0x8101d32c.
 */
#include "near_core_internal.h"

#include <allocator/heap_allocator.h>
#include <std/stdio.h>
#include <std/string.h>
#include <vsh/app/common/src/dbutil/connection.h>
#include <vsh/app/common/src/dbutil/record.h>
#include <vsh/app/common/src/dbutil/result.h>
#include <vsh/app/common/src/dbutil/rowid_result.h>
#include "../near_common/near_common.h"
#include "../near_common/near_db_manager.h"

using namespace near_common;

static const SceSize kMaxCachedTitles = 100;
static const SceSize kTitleEntryStride = 17;
static const SceSize kRecentBufSize = 0x800;
static const SceSize kPrivateBufSize = 0x1800;

NearTitleFilter *NearTitleFilter::s_instance = NULL;

/* 0x8101cfd8 */
NearTitleFilter *NearTitleFilter::GetInstance()
{
	if (s_instance == NULL)
		s_instance = new NearTitleFilter();
	return s_instance;
}

NearTitleFilter::NearTitleFilter()
	: m_heap(NULL)
	, m_playedOnly(false)
	, m_recentTitles(NULL)
	, m_recentCount(0)
	, m_privateTitles(NULL)
	, m_privateCount(0)
{
}

/* 0x8101cfbc */
NearTitleFilter::~NearTitleFilter()
{
	Finalize();
	m_heap = NULL;
	s_instance = NULL;
}

/* 0x8101cf74 */
void NearTitleFilter::Finalize()
{
	if (s_instance == NULL)
		return;
	if (m_recentTitles != NULL && m_heap != NULL)
		m_heap->sce_paf_free(m_recentTitles);
	m_recentTitles = NULL;
	m_playedOnly = false;
	m_recentCount = 0;

	if (s_instance == NULL)
		return;
	if (m_privateTitles != NULL && m_heap != NULL)
		m_heap->sce_paf_free(m_privateTitles);
	m_privateTitles = NULL;
	m_privateCount = 0;
}

/* 0x8101d00e */
int NearTitleFilter::Initialize(paf::memory::HeapAllocator *heap)
{
	if (m_heap != NULL)
		Finalize();
	if (heap != NULL) {
		m_heap = heap;
		return 0;
	}
	m_heap = static_cast<paf::memory::HeapAllocator *>(GetGlobalHeapAllocator());
	if (m_heap == NULL)
		return NEAR_CORE_ERR_FAILED;
	return 0;
}

/* 0x8101d03a */
void NearTitleFilter::SetPlayedOnly(bool enabled)
{
	m_playedOnly = enabled;
}

/* 0x8101d040 */
bool NearTitleFilter::IsTitleAllowed(const char *titleId) const
{
	if (m_heap == NULL || m_recentTitles == NULL || titleId == NULL)
		return false;
	if (!m_playedOnly)
		return true;
	for (SceUInt32 i = 0; i < m_recentCount; ++i) {
		if (sce_paf_strncmp(titleId, m_recentTitles + i * kTitleEntryStride, kTitleEntryStride) == 0)
			return true;
	}
	return false;
}

/* 0x8101d098 */
int NearTitleFilter::LoadRecentTitles()
{
	if (m_heap == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	if (m_recentTitles != NULL) {
		sce_paf_memset(m_recentTitles, 0, kRecentBufSize);
	} else {
		m_recentTitles = (char *)m_heap->sce_paf_malloc(kRecentBufSize);
		if (m_recentTitles == NULL)
			return NEAR_CORE_ERR_OUT_OF_MEMORY;
	}

	m_recentCount = kMaxCachedTitles;
	int ret = getRecentApps(&m_recentCount, 0, (PlaylogTitleId *)m_recentTitles);
	if (ret != 0) {
		bool saved = m_playedOnly;
		if (s_instance != NULL) {
			if (m_recentTitles != NULL && m_heap != NULL)
				m_heap->sce_paf_free(m_recentTitles);
			m_recentTitles = NULL;
			m_recentCount = 0;
		}
		m_playedOnly = saved;
	}
	return ret;
}

/* 0x8101d10e */
bool NearTitleFilter::IsTitlePrivate(const char *titleId) const
{
	if (m_heap == NULL || m_privateTitles == NULL || titleId == NULL)
		return false;
	for (SceUInt32 i = 0; i < m_privateCount; ++i) {
		if (sce_paf_strncmp(titleId, m_privateTitles + i * kTitleEntryStride, kTitleEntryStride) == 0)
			return true;
	}
	return false;
}

/* 0x8101d158 */
int NearTitleFilter::LoadPrivateTitles()
{
	if (m_heap == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	if (m_privateTitles != NULL) {
		sce_paf_memset(m_privateTitles, 0, kPrivateBufSize);
	} else {
		m_privateTitles = (char *)m_heap->sce_paf_malloc(kPrivateBufSize);
		if (m_privateTitles == NULL)
			return NEAR_CORE_ERR_OUT_OF_MEMORY;
	}

	dbutil::Connection *conn = NearDbManager::GetInstance()->GetConnection(14);
	if (conn == NULL)
		return NEAR_CORE_ERR_NOT_READY;

	paf::string sql("SELECT rowid FROM tbl_title_mine WHERE private_flag = 1;");
	dbutil::RowidResult res;
	logSql(sql);

	int ret = conn->Execute(sql, 0, NULL, &res, NULL, NULL);
	if (ret != 0)
		return ret;

	m_privateCount = res.m_rowids.size();
	if (m_privateCount > kMaxCachedTitles)
		m_privateCount = kMaxCachedTitles;

	for (SceUInt32 i = 0; i < m_privateCount; ++i) {
		dbutil::RefPtr<dbutil::Record> rec;
		ret = res.OpenRecord((int)i, paf::string("id"), &rec);
		if (ret == 0) {
			paf::string id;
			ret = getRecordString(rec, "id", &id);
			sce_paf_snprintf(m_privateTitles + i * kTitleEntryStride, kTitleEntryStride, "%s", id.c_str());
		}
		if (ret != 0) {
			m_privateCount = i;
			break;
		}
	}
	return ret;
}

/* 0x8101d318 */
int NearTitleFilter::Reload()
{
	LoadRecentTitles();
	LoadPrivateTitles();
	return 0;
}
