/*
 * musiccore_pool.h: fixed-block object pool used by musiccore_plugin
 * (3.650.011-CEX: 0x811F3744..0x811F3AB7).
 */
#ifndef MUSICCORE_POOL_H
#define MUSICCORE_POOL_H

#include <stddef.h>
#include <stdint.h>

class MusicCorePoolEntry {
public:
	MusicCorePoolEntry(uint32_t payloadSize, uint32_t slotSize, uint32_t headerSize);
	virtual ~MusicCorePoolEntry();
	virtual uint32_t GetStride() const {
		return ((m_payloadSize - 1u) & ~7u) + 0x18u;
	}

	uint8_t m_inUse;		/* +0x04 */
	uint8_t m_active;		/* +0x05 */
	uint8_t m_pad[2];		/* +0x06 */
	uint32_t m_payloadSize;		/* +0x08 */
	void *m_payload;		/* +0x0C */
};

class MusicCorePool {
public:
	static uint32_t CalcSlotsSize(uint32_t payloadSize, uint32_t count);
	static uint32_t CalcTotalSize(uint32_t payloadSize, uint32_t count);

	MusicCorePool(uint32_t payloadSize, uint32_t count,
		      uint32_t bufSize, uint32_t headerSize);
	virtual ~MusicCorePool();
	virtual uint32_t GetTotalSize() const {
		return m_count * m_stride;
	}

	uint32_t GetFirstPayloadSize() const;
	void *Alloc();
	void Free(void *payload);
	void *GetPayloadAt(uint32_t index) const;
	MusicCorePoolEntry *GetEntryAt(uint32_t index) const;
	void SetActive(void *payload, uint8_t active);
	uint8_t IsActive(void *payload) const;

private:
	MusicCorePoolEntry *m_entries;	/* +0x04 */
	uint32_t m_count;		/* +0x08 */
	uint32_t m_stride;		/* +0x0C */
};

#endif /* MUSICCORE_POOL_H */
