/*
 * SceVideoImportDialogPlugin: Multilingual index-bar controller (0x810127C8 /
 * 0x81012F84) and multistage DB window prefetch engine (0x8101398C..0x8101524C).
 */
#ifndef VIDEOIMPORT_VIDEO_INDEX_BAR_H
#define VIDEOIMPORT_VIDEO_INDEX_BAR_H

#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <thread/thread.h>
#include <widget/core/widget.h>
#include <dbutil/collator.h>
#include "video_db.h"
#include "video_index_cache.h"

struct VideoIndexBarSlot {
	SceInt32 indexCode;
	SceInt32 sortOrder;
	SceInt32 firstRowIndex;
	SceInt32 rowCount;
	paf::wstring displayGlyph;
};

struct VideoPrefetchWindowEntry {
	SceInt32 rowIndex;
	SceInt64 mrid;
	SceUInt32 accessTick;
	VideoRecordInfo record;
};

class VideoIndexBarController {
public:
	VideoIndexBarController();
	~VideoIndexBarController();

	SceInt32 ConfigureLanguage(SceInt32 systemLanguage);
	SceInt32 RebuildSlots(const paf::vector<VideoRecordInfo> &records);
	SceInt32 MapTouchYToSlot(float touchY, float barTopY, float barHeight) const;
	SceInt32 GetTargetRowForSlot(SceInt32 slotIndex) const;
	paf::wstring GetSlotGlyph(SceInt32 slotIndex) const;
	void UpdateBubbleWidget(paf::ui::Widget *bubbleWidget, SceInt32 slotIndex,
				bool active) const;
	SceInt32 GetSlotCount() const { return (SceInt32)m_slots.size(); }
	SceInt32 GetActiveSlot() const { return m_activeSlot; }
	void SetActiveSlot(SceInt32 slotIndex) { m_activeSlot = slotIndex; }
	void Clear();

	static paf::wstring GlyphForIndexCode(SceInt32 language, SceInt32 indexCode);

private:
	void SortSlotsByLanguageOrder();

	Collator *m_collator;
	SceInt32 m_language;
	SceInt32 m_activeSlot;
	paf::vector<VideoIndexBarSlot> m_slots;
};

class VideoMultistageQueryEngine {
public:
	VideoMultistageQueryEngine(VideoDBManager *dbManager, SceUInt32 windowCapacity);
	~VideoMultistageQueryEngine();

	SceInt32 LoadMridList(const paf::string &selectSql);
	SceInt32 PrefetchWindow(SceInt32 firstVisibleRow, SceInt32 visibleCount);
	bool GetCachedRow(SceInt32 rowIndex, VideoRecordInfo &outRecord);
	SceInt64 GetMridAt(SceInt32 rowIndex) const;
	SceInt32 GetTotalRowCount() const { return (SceInt32)m_mrids.size(); }
	void InvalidateCache();
	void ClearAll();

private:
	void EvictOldestEntryLocked();

	VideoDBManager *m_dbManager;
	paf::thread::RMutex m_mutex;
	paf::vector<SceInt64> m_mrids;
	paf::vector<VideoPrefetchWindowEntry> m_windowCache;
	SceUInt32 m_capacity;
	SceUInt32 m_tickCounter;
};

#endif
