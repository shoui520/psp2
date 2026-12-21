/*
 * musiccore_rejlist.h: intrusive arena-backed linked list used by
 * musiccore_plugin (3.650.011-CEX: 0x811F3468..0x811F35D9).
 */
#ifndef MUSICCORE_REJLIST_H
#define MUSICCORE_REJLIST_H

#include <stddef.h>
#include <stdint.h>

class MusicCoreRejNode {
public:
	__attribute__((noinline)) virtual ~MusicCoreRejNode() {}
	virtual uint32_t GetSize() const = 0;

	uint32_t m_nodeId;		/* +0x04 */
	MusicCoreRejNode *m_prev;	/* +0x08 */
	MusicCoreRejNode *m_next;	/* +0x0C */
};

class MusicCoreRejList {
public:
	MusicCoreRejList(uint32_t minItemSize, uint32_t bufSize);
	virtual ~MusicCoreRejList();

	void *AllocSlot(uint32_t size);
	void PushBack(MusicCoreRejNode *node);
	MusicCoreRejNode *GetAt(uint32_t index) const;

	uint8_t *m_base;		/* +0x04 */
	MusicCoreRejNode *m_head;	/* +0x08 */
	MusicCoreRejNode *m_tail;	/* +0x0C */
	uint32_t m_freeBytes;		/* +0x10 */
	uint32_t m_count;		/* +0x14 */
	int32_t m_id;			/* +0x18 */
	uint32_t m_reserved;		/* +0x1C */
};

#endif /* MUSICCORE_REJLIST_H */
