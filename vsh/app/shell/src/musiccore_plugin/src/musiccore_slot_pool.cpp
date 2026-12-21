/*
 * musiccore_slot_pool.cpp: typed player slot pool used by MusicCoreEngine
 * (3.650.011-CEX: 0x811D4E5C..0x811D515F, COMDAT: 0x814261EC).
 */
#include <std/new>
#include "musiccore_slot_pool.h"
#include "musiccore_player_types.h"

#define MUSICCORE_ERR_PARAM	((int)0x8FFF0005)

static uint32_t calcRawSlotSize(int8_t type, int maxCap)
{
	switch (type) {
	case 0:
		return musicCorePlayerType0CalcSize(maxCap);
	case 1:
		return musicCorePlayerType1CalcSize(maxCap);
	case 2:
		return musicCorePlayerType2CalcSize(maxCap);
	default:
		return 0;
	}
}

/* 0x811D4E5C */
uint32_t MusicCoreSlotPool::CalcBufferSize(int8_t type, uint8_t count, int maxCap)
{
	uint32_t slotSize = 0;

	switch (type) {
	case 0:
		slotSize = ((musicCorePlayerType0CalcSize(maxCap) - 1u) & ~7u) + 8u;
		break;
	case 1:
		slotSize = ((musicCorePlayerType1CalcSize(maxCap) - 1u) & ~7u) + 8u;
		break;
	case 2:
		slotSize = ((musicCorePlayerType2CalcSize(maxCap) - 1u) & ~7u) + 8u;
		break;
	default:
		slotSize = 0;
		break;
	}
	return MusicCorePool::CalcSlotsSize(slotSize, count);
}

/* 0x811D4EB0 */
MusicCoreSlotPool::MusicCoreSlotPool(void *owner, int8_t type, uint8_t count, int maxCap,
				     uint32_t bufSize, uint32_t headerSize)
	: MusicCorePool(calcRawSlotSize(type, maxCap), count, bufSize, headerSize),
	  m_type(type),
	  m_count(count),
	  m_maxCap(maxCap)
{
	if (owner == NULL)
		return;
	if (type < 0 || type > 2)
		return;
	if (bufSize < CalcBufferSize(type, count, maxCap) + 0x18u || bufSize < 0x18u)
		return;

	uint32_t rawSize = calcRawSlotSize(m_type, m_maxCap);
	if (MusicCorePool::CalcSlotsSize(rawSize, m_count) + 0x18u > bufSize)
		return;

	MusicCoreSlotBase *slot = NULL;
	int err = 0;
	for (uint32_t i = 0; i < m_count; ++i) {
		void *mem = Alloc();
		if (mem == NULL)
			continue;

		switch (m_type) {
		case 0:
			slot = new (mem) MusicCoreBgmPlayer(
				static_cast<MusicCoreEnginePool *>(owner), m_maxCap,
				&err, GetFirstPayloadSize(), 472u);
			break;
		case 1:
			slot = new (mem) MusicCoreAppPlayer(
				static_cast<MusicCoreEnginePool *>(owner), m_maxCap,
				&err, GetFirstPayloadSize(), 6648u);
			break;
		case 2:
			slot = new (mem) MusicCoreExclusivePlayer(
				static_cast<MusicCoreEnginePool *>(owner), m_maxCap,
				&err, GetFirstPayloadSize(), 496u);
			break;
		default:
			err = MUSICCORE_ERR_PARAM;
			if (slot != NULL) {
				delete slot;
				slot = NULL;
			}
			Free(mem);
			continue;
		}

		if (err != 0) {
			if (slot != NULL) {
				delete slot;
				slot = NULL;
			}
			Free(mem);
			continue;
		}
		if (slot == NULL) {
			Free(mem);
			continue;
		}
		SetActive(mem, 1);
	}
}

/* 0x811D50C8 / 0x811D5104 */
__attribute__((noinline)) MusicCoreSlotPool::~MusicCoreSlotPool()
{
	for (uint32_t i = 0; i < m_count; ++i) {
		MusicCoreSlotBase *slot =
			static_cast<MusicCoreSlotBase *>(GetPayloadAt(i));
		if (slot != NULL)
			delete slot;
	}
}

/* 0x814261EC */
uint32_t MusicCoreSlotPool::GetTotalSize() const
{
	return CalcBufferSize(m_type, m_count, m_maxCap) + 0x18u;
}

/* 0x811D5144 */
void *MusicCoreSlotPool::GetActiveSlot(uint8_t index) const
{
	MusicCorePoolEntry *entry = GetEntryAt(index);
	if (entry != NULL && entry->m_active == 1)
		return entry->m_payload;
	return NULL;
}
