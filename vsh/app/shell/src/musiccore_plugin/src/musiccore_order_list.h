/*
 * musiccore_order_list.h: fixed-size order list pool factory used by
 * musiccore_plugin (3.650.011-CEX: 0x811F29E2..0x811F2C17).
 */
#ifndef MUSICCORE_ORDER_LIST_H
#define MUSICCORE_ORDER_LIST_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <thread/thread.h>

class MusicCoreOrderListOwner {
public:
	virtual ~MusicCoreOrderListOwner() {}
	virtual uint32_t GetHeaderSize() const { return 0; }
	virtual void OnOrderReset() {}
	virtual int GetOrderTag() = 0;
};

struct MusicCoreOrderListSlot {
	uint8_t inUse;		/* +0x00 */
	uint8_t flags[7];	/* +0x01 */
	int tag;		/* +0x08 */
	uint32_t reserved;	/* +0x0C */
};

class MusicCoreOrderListFactory {
public:
	static uint32_t CalcBufferSize(uint32_t unitCount, uint32_t slotCount,
				       uint32_t elemSize, uint32_t headerSize);

	MusicCoreOrderListFactory(uint32_t unitCount, uint32_t slotCount,
				  uint32_t elemSize, uint32_t bufSize,
				  uint32_t headerSize);
	virtual ~MusicCoreOrderListFactory();
	virtual void *Acquire(MusicCoreOrderListOwner *owner, int *outPrevTag,
			      SceUInt *timeout);
	virtual void Release(void *payload, uint8_t resetTag);
	virtual void *GetBase() const {
		return m_base;
	}

private:
	uint8_t *m_base;		/* +0x04 */
	uint32_t m_unitCount;		/* +0x08 */
	uint32_t m_slotCount;		/* +0x0C */
	uint32_t m_elemSize;		/* +0x10 */
	SceUID m_semaId;		/* +0x14 */
	paf::thread::Mutex m_mutex;	/* +0x18 */
};

#endif /* MUSICCORE_ORDER_LIST_H */
