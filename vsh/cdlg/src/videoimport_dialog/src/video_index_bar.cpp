/*
 * SceVideoImportDialogPlugin: Multilingual index-bar controller (0x810127C8 /
 * 0x81012F84) and multistage DB window prefetch engine (0x8101398C..0x8101524C).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <dbutil/connection.h>
#include <dbutil/statement.h>
#include <dbutil/rowid_result.h>
#include "video_index_bar.h"

using namespace paf;

static const wchar_t kJapaneseKanaGlyphs[10] = {
	0x3042, 0x304B, 0x3055, 0x305F, 0x306A,
	0x306F, 0x307E, 0x3084, 0x3089, 0x308F
};

static const wchar_t kKoreanChoseongGlyphs[14] = {
	0x3131, 0x3134, 0x3137, 0x3139, 0x3141, 0x3142, 0x3145,
	0x3147, 0x3148, 0x314A, 0x314B, 0x314C, 0x314D, 0x314E
};

static const wchar_t kCyrillicGlyphs[32] = {
	0x0410, 0x0411, 0x0412, 0x0413, 0x0414, 0x0415, 0x0416, 0x0417,
	0x0418, 0x0419, 0x041A, 0x041B, 0x041C, 0x041D, 0x041E, 0x041F,
	0x0420, 0x0421, 0x0422, 0x0423, 0x0424, 0x0425, 0x0426, 0x0427,
	0x0428, 0x0429, 0x042A, 0x042B, 0x042C, 0x042D, 0x042E, 0x042F
};

VideoIndexBarController::VideoIndexBarController()
	: m_collator(NULL)
	, m_language(1)
	, m_activeSlot(-1)
	, m_slots()
{
}

VideoIndexBarController::~VideoIndexBarController()
{
	Clear();
}

void VideoIndexBarController::Clear()
{
	m_slots.clear();
	m_activeSlot = -1;
	if (m_collator != NULL) {
		DestroyCollator(m_collator);
		m_collator = NULL;
	}
}

SceInt32 VideoIndexBarController::ConfigureLanguage(SceInt32 systemLanguage)
{
	Clear();
	m_language = systemLanguage;
	m_collator = CreateCollator(systemLanguage);
	if (m_collator != NULL) {
		m_collator->SetAttribute(COLLATOR_ATTR_IGNORE_ARTICLES, true);
		m_collator->SetAttribute(COLLATOR_ATTR_NUMERIC, true);
	}
	return (m_collator != NULL) ? SCE_OK : -1;
}

wstring VideoIndexBarController::GlyphForIndexCode(SceInt32 language, SceInt32 indexCode)
{
	if (indexCode < 0 || indexCode == COLLATOR_INDEX_NONE)
		return wstring(L"#");

	if (language == 0 && indexCode < 10) {
		wstring out;
		out.append(1, kJapaneseKanaGlyphs[indexCode]);
		return out;
	}
	if (language == 9 && indexCode < 14) {
		wstring out;
		out.append(1, kKoreanChoseongGlyphs[indexCode]);
		return out;
	}
	if (language == 8 && indexCode < 32) {
		wstring out;
		out.append(1, kCyrillicGlyphs[indexCode]);
		return out;
	}
	if (indexCode < 26) {
		wstring out;
		out.append(1, (wchar_t)(L'A' + indexCode));
		return out;
	}
	return wstring(L"#");
}

void VideoIndexBarController::SortSlotsByLanguageOrder()
{
	for (size_t i = 1; i < m_slots.size(); ++i) {
		VideoIndexBarSlot key = m_slots[i];
		size_t j = i;
		while (j > 0 && m_slots[j - 1].sortOrder > key.sortOrder) {
			m_slots[j] = m_slots[j - 1];
			--j;
		}
		m_slots[j] = key;
	}
}

SceInt32 VideoIndexBarController::RebuildSlots(const vector<VideoRecordInfo> &records)
{
	m_slots.clear();
	m_activeSlot = -1;
	if (m_collator == NULL)
		m_collator = CreateCollator(m_language);
	if (m_collator == NULL)
		return -1;

	for (size_t i = 0; i < records.size(); ++i) {
		SceInt32 code = m_collator->GetIndex(records[i].title.c_str(),
						     (int)records[i].title.size());
		SceInt32 order = m_collator->GetIndexOrder(code);
		bool found = false;
		for (size_t s = 0; s < m_slots.size(); ++s) {
			if (m_slots[s].indexCode == code) {
				++m_slots[s].rowCount;
				found = true;
				break;
			}
		}
		if (!found) {
			VideoIndexBarSlot slot;
			slot.indexCode = code;
			slot.sortOrder = order;
			slot.firstRowIndex = (SceInt32)i;
			slot.rowCount = 1;
			slot.displayGlyph = GlyphForIndexCode(m_language, code);
			m_slots.push_back(slot);
		}
	}
	SortSlotsByLanguageOrder();
	return SCE_OK;
}

SceInt32 VideoIndexBarController::MapTouchYToSlot(float touchY, float barTopY,
						  float barHeight) const
{
	if (m_slots.empty() || barHeight <= 1.0f)
		return -1;
	float rel = (touchY - barTopY) / barHeight;
	if (rel < 0.0f)
		rel = 0.0f;
	if (rel >= 1.0f)
		rel = 0.9999f;
	SceInt32 idx = (SceInt32)(rel * (float)m_slots.size());
	if (idx < 0)
		idx = 0;
	if (idx >= (SceInt32)m_slots.size())
		idx = (SceInt32)m_slots.size() - 1;
	return idx;
}

SceInt32 VideoIndexBarController::GetTargetRowForSlot(SceInt32 slotIndex) const
{
	if (slotIndex < 0 || (size_t)slotIndex >= m_slots.size())
		return -1;
	return m_slots[slotIndex].firstRowIndex;
}

wstring VideoIndexBarController::GetSlotGlyph(SceInt32 slotIndex) const
{
	if (slotIndex < 0 || (size_t)slotIndex >= m_slots.size())
		return wstring();
	return m_slots[slotIndex].displayGlyph;
}

void VideoIndexBarController::UpdateBubbleWidget(ui::Widget *bubbleWidget,
						 SceInt32 slotIndex,
						 bool active) const
{
	if (bubbleWidget == NULL)
		return;
	if (!active || slotIndex < 0 || (size_t)slotIndex >= m_slots.size()) {
		bubbleWidget->SetMetaAlpha(0.0f);
		return;
	}
	bubbleWidget->SetString(m_slots[slotIndex].displayGlyph);
	bubbleWidget->SetMetaAlpha(1.0f);
}

VideoMultistageQueryEngine::VideoMultistageQueryEngine(VideoDBManager *dbManager,
						       SceUInt32 windowCapacity)
	: m_dbManager(dbManager)
	, m_mutex("SceVideoMultistageMutex", 0)
	, m_mrids()
	, m_windowCache()
	, m_capacity(windowCapacity >= 16 ? windowCapacity : 64)
	, m_tickCounter(0)
{
}

VideoMultistageQueryEngine::~VideoMultistageQueryEngine()
{
	ClearAll();
}

SceInt32 VideoMultistageQueryEngine::LoadMridList(const string &selectSql)
{
	m_mutex.Lock();
	m_mrids.clear();
	m_windowCache.clear();
	if (m_dbManager == NULL || m_dbManager->GetConnection() == NULL) {
		m_mutex.Unlock();
		return -1;
	}
	dbutil::RefPtr<dbutil::Statement> stmt;
	if (m_dbManager->GetConnection()->Prepare(selectSql.c_str(), &stmt) != 0 ||
	    stmt.m_ptr == NULL) {
		m_mutex.Unlock();
		return -1;
	}
	dbutil::RowidResult rids;
	rids.Load(m_dbManager->GetConnection(), stmt);
	m_mrids.reserve(rids.m_rowids.size());
	for (size_t i = 0; i < rids.m_rowids.size(); ++i)
		m_mrids.push_back(rids.GetRowid((SceInt32)i));
	m_mutex.Unlock();
	return SCE_OK;
}

void VideoMultistageQueryEngine::EvictOldestEntryLocked()
{
	if (m_windowCache.empty())
		return;
	size_t oldest = 0;
	SceUInt32 oldestTick = m_windowCache[0].accessTick;
	for (size_t i = 1; i < m_windowCache.size(); ++i) {
		if (m_windowCache[i].accessTick < oldestTick) {
			oldestTick = m_windowCache[i].accessTick;
			oldest = i;
		}
	}
	m_windowCache.erase(m_windowCache.begin() + (ptrdiff_t)oldest);
}

SceInt32 VideoMultistageQueryEngine::PrefetchWindow(SceInt32 firstVisibleRow,
						    SceInt32 visibleCount)
{
	m_mutex.Lock();
	if (m_dbManager == NULL || m_mrids.empty()) {
		m_mutex.Unlock();
		return SCE_OK;
	}
	SceInt32 startRow = firstVisibleRow - 8;
	if (startRow < 0)
		startRow = 0;
	SceInt32 endRow = firstVisibleRow + visibleCount + 16;
	if (endRow > (SceInt32)m_mrids.size())
		endRow = (SceInt32)m_mrids.size();

	for (SceInt32 row = startRow; row < endRow; ++row) {
		bool cached = false;
		for (size_t c = 0; c < m_windowCache.size(); ++c) {
			if (m_windowCache[c].rowIndex == row) {
				m_windowCache[c].accessTick = ++m_tickCounter;
				cached = true;
				break;
			}
		}
		if (cached)
			continue;

		VideoRecordInfo rec;
		if (VideoQueryBuilder::QueryVideoSummaryRow(
			    m_dbManager, m_mrids[row], rec) == SCE_OK) {
			while (m_windowCache.size() >= m_capacity)
				EvictOldestEntryLocked();
			VideoPrefetchWindowEntry entry;
			entry.rowIndex = row;
			entry.mrid = m_mrids[row];
			entry.accessTick = ++m_tickCounter;
			entry.record = rec;
			m_windowCache.push_back(entry);
		}
	}
	m_mutex.Unlock();
	return SCE_OK;
}

bool VideoMultistageQueryEngine::GetCachedRow(SceInt32 rowIndex,
					      VideoRecordInfo &outRecord)
{
	m_mutex.Lock();
	for (size_t i = 0; i < m_windowCache.size(); ++i) {
		if (m_windowCache[i].rowIndex == rowIndex) {
			m_windowCache[i].accessTick = ++m_tickCounter;
			outRecord = m_windowCache[i].record;
			m_mutex.Unlock();
			return true;
		}
	}
	m_mutex.Unlock();
	return false;
}

SceInt64 VideoMultistageQueryEngine::GetMridAt(SceInt32 rowIndex) const
{
	if (rowIndex < 0 || (size_t)rowIndex >= m_mrids.size())
		return 0;
	return m_mrids[rowIndex];
}

void VideoMultistageQueryEngine::InvalidateCache()
{
	m_mutex.Lock();
	m_windowCache.clear();
	m_mutex.Unlock();
}

void VideoMultistageQueryEngine::ClearAll()
{
	m_mutex.Lock();
	m_mrids.clear();
	m_windowCache.clear();
	m_mutex.Unlock();
}
