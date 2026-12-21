/*
 * musiccore_slot_pool.h: typed player slot pool used by MusicCoreEngine
 * (3.650.011-CEX: 0x811D4E5C..0x811D515F).
 */
#ifndef MUSICCORE_SLOT_POOL_H
#define MUSICCORE_SLOT_POOL_H

#include <stdint.h>
#include "musiccore_pool.h"

class MusicCoreSlotBase {
public:
	virtual ~MusicCoreSlotBase() {}
};

class MusicCoreSlotPool : public MusicCorePool {
public:
	static uint32_t CalcBufferSize(int8_t type, uint8_t count, int maxCap);

	MusicCoreSlotPool(void *owner, int8_t type, uint8_t count, int maxCap,
			  uint32_t bufSize, uint32_t headerSize);
	virtual ~MusicCoreSlotPool();
	virtual uint32_t GetTotalSize() const;

	void *GetActiveSlot(uint8_t index) const;

	int8_t m_type;		/* +0x10 */
	uint8_t m_count;	/* +0x11 */
	uint8_t m_pad[2];	/* +0x12 */
	int m_maxCap;		/* +0x14 */
};

#endif /* MUSICCORE_SLOT_POOL_H */
