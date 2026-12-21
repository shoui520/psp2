/*
 * musiccore_order_list.cpp: fixed-size order list pool factory used by
 * musiccore_plugin (3.650.011-CEX: 0x811F29E2..0x811F2C17).
 */
#include "musiccore_order_list.h"
#include <kernel/threadmgr.h>

static inline uint32_t alignUp8(uint32_t value)
{
	return ((value - 1u) & ~7u) + 8u;
}

static inline uint32_t calcSlotStride(uint32_t unitCount, uint32_t elemSize)
{
	return ((elemSize * unitCount + 15u) & ~7u) + 8u;
}

/* 0x811F29E2 */
__attribute__((noinline)) uint32_t MusicCoreOrderListFactory::CalcBufferSize(
	uint32_t unitCount, uint32_t slotCount, uint32_t elemSize, uint32_t headerSize)
{
	uint32_t payloadStride = (elemSize * unitCount + 15u) & ~7u;
	return ((headerSize - 1u) & ~7u) + 8u * slotCount + payloadStride * slotCount + 8u;
}

/* 0x811F29FE */
MusicCoreOrderListFactory::MusicCoreOrderListFactory(uint32_t unitCount,
						     uint32_t slotCount,
						     uint32_t elemSize,
						     uint32_t bufSize,
						     uint32_t headerSize)
	: m_base(NULL),
	  m_unitCount(unitCount),
	  m_slotCount(slotCount),
	  m_elemSize(elemSize),
	  m_semaId(-1),
	  m_mutex("SceShellMusicCoreOrderListFactory", 0)
{
	SceUID semaId = sceKernelCreateSema("SceShellMusicCoreOrderListFactory",
					    0x2000u,
					    static_cast<int>(m_slotCount),
					    static_cast<int>(m_slotCount),
					    NULL);
	if (semaId <= 0)
		return;
	m_semaId = semaId;

	if (bufSize < CalcBufferSize(m_unitCount, m_slotCount, m_elemSize, 0x38u))
		return;

	uint32_t alignedHdr = alignUp8(headerSize);
	if (alignedHdr > bufSize)
		return;

	uint32_t payloadStride = (m_elemSize * m_unitCount + 15u) & ~7u;
	uint32_t slotsBytes = alignUp8(8u * m_slotCount + payloadStride * m_slotCount);
	if (slotsBytes + alignedHdr > bufSize)
		return;

	uint8_t *base = reinterpret_cast<uint8_t *>(this) + alignedHdr;
	m_base = base;
	uint32_t stride = payloadStride + 8u;
	if (m_slotCount != 0) {
		uint8_t *ptr = base;
		uint32_t i = 0;
		do {
			MusicCoreOrderListSlot *slot =
				reinterpret_cast<MusicCoreOrderListSlot *>(ptr);
			slot->inUse = 0;
			slot->tag = -1;
			++i;
			ptr += stride;
		} while (i < m_slotCount);
	}
}

/* 0x811F2ABE / 0x811F2AEC */
MusicCoreOrderListFactory::~MusicCoreOrderListFactory()
{
	if (m_semaId != -1) {
		sceKernelDeleteSema(m_semaId);
		m_semaId = -1;
	}
}

/* 0x811F2B24 */
void *MusicCoreOrderListFactory::Acquire(MusicCoreOrderListOwner *owner,
					 int *outPrevTag,
					 SceUInt *timeout)
{
	if (sceKernelWaitSema(m_semaId, 1, timeout) != 0)
		return NULL;

	m_mutex.Lock();

	int tag = 0;
	if (owner != NULL)
		tag = owner->GetOrderTag();

	uint32_t stride = calcSlotStride(m_unitCount, m_elemSize);
	MusicCoreOrderListSlot *chosen = NULL;
	int *chosenTag = NULL;
	void *result = NULL;
	if (m_slotCount != 0) {
		uint8_t *ptr = m_base;
		uint32_t i = 0;
		do {
			MusicCoreOrderListSlot *slot =
				reinterpret_cast<MusicCoreOrderListSlot *>(ptr);
			if (slot->inUse == 0) {
				chosen = slot;
				chosenTag = &slot->tag;
				result = slot + 1;
				if (slot->tag == tag)
					break;
			}
			++i;
			ptr += stride;
		} while (i < m_slotCount);

		if (result != NULL) {
			*outPrevTag = *chosenTag;
			*chosenTag = tag;
			chosen->inUse = 1;
		}
	}

	m_mutex.Unlock();
	return result;
}

/* 0x811F2BC4 */
void MusicCoreOrderListFactory::Release(void *payload, uint8_t resetTag)
{
	if (payload == NULL)
		return;

	uint8_t needSignal = 0;
	m_mutex.Lock();
	MusicCoreOrderListSlot *slot =
		static_cast<MusicCoreOrderListSlot *>(payload) - 1;
	if (slot->inUse == 1) {
		needSignal = 1;
		slot->inUse = 0;
	}
	if (resetTag == 1)
		slot->tag = -1;
	m_mutex.Unlock();

	if (needSignal == 1)
		sceKernelSignalSema(m_semaId, 1);
}
