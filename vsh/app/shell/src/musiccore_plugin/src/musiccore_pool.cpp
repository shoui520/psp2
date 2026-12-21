/*
 * musiccore_pool.cpp: fixed-block object pool used by musiccore_plugin
 * (3.650.011-CEX: 0x811F3744..0x811F3AB7).
 */
#include "musiccore_pool.h"
#include <std/new>

static inline __attribute__((always_inline)) void *poolPlacementNew(size_t, void *ptr) { return ptr; }

static inline uint32_t alignUp8(uint32_t value)
{
	return ((value - 1u) & ~7u) + 8u;
}

/* 0x811F3744 */
__attribute__((noinline)) MusicCorePoolEntry::MusicCorePoolEntry(uint32_t payloadSize, uint32_t slotSize, uint32_t headerSize)
	: m_inUse(0),
	  m_active(0),
	  m_payloadSize(payloadSize),
	  m_payload(0)
{
	uint32_t alignedHdr = alignUp8(headerSize);
	if (alignedHdr <= slotSize && ((payloadSize - 1u) & ~7u) + alignedHdr + 8u <= slotSize)
		m_payload = reinterpret_cast<uint8_t *>(this) + alignedHdr;
}

/* 0x811F3780 */
MusicCorePoolEntry::~MusicCorePoolEntry()
{
	m_inUse = 0;
	m_active = 0;
	m_payload = 0;
	m_payloadSize = 0;
}

/* 0x811F391A */
uint32_t MusicCorePool::CalcSlotsSize(uint32_t payloadSize, uint32_t count)
{
	return (count << 3) + ((payloadSize - 1u) & ~7u) * count + (count << 4);
}

/* 0x811F392C */
__attribute__((noinline)) uint32_t MusicCorePool::CalcTotalSize(uint32_t payloadSize, uint32_t count)
{
	return (count << 3) + ((payloadSize - 1u) & ~7u) * count + (count << 4) + 0x10u;
}

/* 0x811F37BA */
MusicCorePool::MusicCorePool(uint32_t payloadSize, uint32_t count,
			     uint32_t bufSize, uint32_t headerSize)
	: m_entries(0),
	  m_count(count),
	  m_stride(((payloadSize - 1u) & ~7u) + 0x18u)
{
	uint32_t alignedHdr = alignUp8(headerSize);
	if (alignedHdr > bufSize)
		return;
	uint32_t needed = (count << 3) + ((((payloadSize - 1u) & ~7u) + 23u) & ~7u) * count + alignedHdr;
	if (needed > bufSize)
		return;
	uint8_t *cursor = reinterpret_cast<uint8_t *>(this) + alignedHdr;
	m_entries = reinterpret_cast<MusicCorePoolEntry *>(cursor);
	for (uint32_t idx = 0; idx < m_count; ++idx) {
		if (cursor == 0)
			continue;
		MusicCorePoolEntry *entry = new (cursor) MusicCorePoolEntry(payloadSize, m_stride, 0x10u);
		if (entry == 0) {
			MusicCorePoolEntry *cur = m_entries;
			for (uint32_t j = 0; j < idx; ++j) {
				if (cur != 0)
					cur->~MusicCorePoolEntry();
				cur = reinterpret_cast<MusicCorePoolEntry *>(
					reinterpret_cast<uint8_t *>(cur) + cur->GetStride());
			}
			m_entries = 0;
			return;
		}
		cursor = reinterpret_cast<uint8_t *>(entry) + entry->GetStride();
	}
}

/* 0x811F387E */
MusicCorePoolEntry *MusicCorePool::GetEntryAt(uint32_t index) const
{
	if (index + 1u > m_count)
		return 0;
	MusicCorePoolEntry *cur = m_entries;
	if (cur == 0)
		return 0;
	for (uint32_t i = 0; i < index && cur != 0; ++i) {
		cur = reinterpret_cast<MusicCorePoolEntry *>(
			reinterpret_cast<uint8_t *>(cur) + cur->GetStride());
	}
	return cur;
}

/* 0x811F38B0 */
__attribute__((noinline)) MusicCorePool::~MusicCorePool()
{
	MusicCorePoolEntry *cur = (m_count != 0) ? m_entries : 0;
	if (cur != 0) {
		for (uint32_t idx = 0; idx < m_count; ++idx) {
			uint32_t step = cur->GetStride();
			cur->~MusicCorePoolEntry();
			cur = reinterpret_cast<MusicCorePoolEntry *>(
				reinterpret_cast<uint8_t *>(cur) + step);
		}
	}
	m_entries = 0;
}

/* 0x811F3940 */
uint32_t MusicCorePool::GetFirstPayloadSize() const
{
	if (m_entries == 0)
		return 0;
	return m_entries->m_payloadSize;
}

/* 0x811F394A */
void *MusicCorePool::Alloc()
{
	for (uint32_t idx = 0; idx < m_count; ++idx) {
		MusicCorePoolEntry *entry = GetEntryAt(idx);
		if (entry != 0 && entry->m_inUse == 0) {
			entry->m_inUse = 1;
			if (entry->m_payload != 0)
				return entry->m_payload;
		}
	}
	return 0;
}

/* 0x811F39A6 */
void MusicCorePool::Free(void *payload)
{
	MusicCorePoolEntry *cur = m_entries;
	if (cur == 0)
		return;
	uint32_t idx = 0;
	if (m_count != 0) {
		do {
			if (cur->m_payload == payload)
				break;
			cur = reinterpret_cast<MusicCorePoolEntry *>(
				reinterpret_cast<uint8_t *>(cur) + cur->GetStride());
			++idx;
		} while (idx < m_count);
	}
	if (idx < m_count && cur != 0 && cur->m_active == 0 && cur->m_inUse == 1)
		cur->m_inUse = 0;
}

/* 0x811F39FC */
void *MusicCorePool::GetPayloadAt(uint32_t index) const
{
	if (index + 1u > m_count)
		return 0;
	MusicCorePoolEntry *cur = m_entries;
	if (cur == 0)
		return 0;
	for (uint32_t i = 0; i < index && cur != 0; ++i) {
		cur = reinterpret_cast<MusicCorePoolEntry *>(
			reinterpret_cast<uint8_t *>(cur) + cur->GetStride());
	}
	return (cur != 0) ? cur->m_payload : 0;
}

/* 0x811F3A32 */
void MusicCorePool::SetActive(void *payload, uint8_t active)
{
	MusicCorePoolEntry *cur = m_entries;
	if (cur == 0)
		return;
	uint32_t idx = 0;
	if (m_count != 0) {
		do {
			if (cur->m_payload == payload)
				break;
			cur = reinterpret_cast<MusicCorePoolEntry *>(
				reinterpret_cast<uint8_t *>(cur) + cur->GetStride());
			++idx;
		} while (idx < m_count);
	}
	if (idx < m_count && cur != 0)
		cur->m_active = active;
}

/* 0x811F3A7A */
uint8_t MusicCorePool::IsActive(void *payload) const
{
	MusicCorePoolEntry *cur = m_entries;
	if (cur == 0)
		return 0;
	uint32_t idx = 0;
	if (m_count != 0) {
		do {
			if (cur->m_payload == payload)
				break;
			cur = reinterpret_cast<MusicCorePoolEntry *>(
				reinterpret_cast<uint8_t *>(cur) + cur->GetStride());
			++idx;
		} while (idx < m_count);
	}
	if (idx < m_count && cur != 0)
		return cur->m_active;
	return 0;
}
