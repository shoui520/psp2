/*
 * musiccore_msgqueue.h: internal command/response message queue used by
 * musiccore_plugin (3.650.011-CEX: 0x811D3964..0x811D486E).
 */
#ifndef MUSICCORE_MSGQUEUE_H
#define MUSICCORE_MSGQUEUE_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <thread/thread.h>

enum MusicCoreMqErr {
	MUSICCORE_MQ_OK           = 0,
	MUSICCORE_MQ_NOT_INIT     = (int)0x8FFF0002u,
	MUSICCORE_MQ_TIMEOUT      = (int)0x8FFF0003u,
	MUSICCORE_MQ_NO_MEM       = (int)0x8FFF0004u,
	MUSICCORE_MQ_BAD_PARAM    = (int)0x8FFF0005u,
	MUSICCORE_MQ_NO_ENTRY     = (int)0x8FFF000Cu,
	MUSICCORE_MQ_WAIT_TIMEOUT = (int)0x8FFF000Eu
};

struct MusicCoreAckNotifier {
	paf::thread::Cond *cond;
	paf::thread::Mutex *mutex;
	int signaled;

	MusicCoreAckNotifier(paf::thread::Cond *c, paf::thread::Mutex *m)
		: cond(c), mutex(m), signaled(0) {}
	virtual ~MusicCoreAckNotifier() {}
};

class MusicCoreMsgItem {
public:
	MusicCoreMsgItem(uint32_t reqCap, uint32_t resCap, int *outResult,
			 uint32_t slotSize, uint32_t headerAlign);
	virtual uint32_t GetSlotSize() const {
		return ((resCapacity - 1u) & ~7u) + ((reqCapacity - 1u) & ~7u) + 0x50u;
	}
	virtual ~MusicCoreMsgItem();

	uint32_t cmdAlignPad;		/* +0x04 */
	uint32_t cmdHandleId;		/* +0x08 */
	uint8_t cmdChannel;		/* +0x0C */
	uint8_t cmdFlags;		/* +0x0D */
	uint16_t cmdCode;		/* +0x0E */
	void *reqBuf;			/* +0x10 */
	uint32_t reqSize;		/* +0x14 */
	uint32_t reqCapacity;		/* +0x18 */
	void *resBuf;			/* +0x1C */
	uint32_t resSize;		/* +0x20 */
	uint32_t resCapacity;		/* +0x24 */
	uint32_t state;			/* +0x28: 0=free, 1=alloc, 2=queued, 5=dropped */
	void *ackNotifier;		/* +0x2C */
	MusicCoreMsgItem *next;		/* +0x30 */
	MusicCoreMsgItem *prev;		/* +0x34 */
};

class MusicCoreMsgQueue {
public:
	static uint32_t CalcBufferSize(uint32_t reqCap, uint32_t resCap, uint32_t count);
	virtual uint32_t GetTotalSize() const;

	MusicCoreMsgQueue(const char *name, uint32_t reqCap, uint32_t resCap,
			  uint32_t count, int *outResult, uint32_t bufSize);
	virtual ~MusicCoreMsgQueue();

	int AllocItem(MusicCoreMsgItem **outItem, SceUInt *timeout);
	int FreeItem(MusicCoreMsgItem *item, SceUInt *timeout);
	int EnqueueAndWait(MusicCoreMsgItem *item, void *ackNotifier, SceUInt *timeout);
	int EnqueueDeferred(MusicCoreMsgItem *item, SceUInt *timeout);
	int DequeueItem(MusicCoreMsgItem **outItem, SceUInt *timeout);
	int CompleteItem(MusicCoreMsgItem *item);
	int GetItemAt(MusicCoreMsgItem **outItem, uint32_t index);
	int MoveItemTo(MusicCoreMsgItem *item, uint32_t index);
	int RequeueItem(MusicCoreMsgItem *item, uint8_t deferSignal);
	int FlushDeferredSignals(uint32_t maxCount);
	uint32_t GetPendingSignalCount() const;

private:
	bool IsReady() const;
	int Lock(SceUInt *timeout);
	void Unlock();
	void UnlinkItem(MusicCoreMsgItem *item);
	bool MergeTrackStep(uint32_t oldStep, uint32_t *newStep);
	bool CanCoalesce(MusicCoreMsgItem *existingItem, MusicCoreMsgItem *newItem);
	int AppendOrCoalesce(MusicCoreMsgItem *item, uint8_t *outCoalesced);
	__attribute__((noinline)) int InsertBefore(MusicCoreMsgItem *item, uint32_t index);
	__attribute__((noinline)) int FindMatchingId(const MusicCoreMsgItem *item, uint32_t *ioIndex) const;

	MusicCoreMsgItem *m_poolBase;	/* +0x04 */
	MusicCoreMsgItem *m_queueHead;	/* +0x08 */
	MusicCoreMsgItem *m_tailItem;	/* +0x0C */
	uint32_t m_itemCount;		/* +0x10 */
	uint32_t m_capacity;		/* +0x14 */
	uint32_t m_slotStride;		/* +0x18 */
	SceUID m_freeSema;		/* +0x1C */
	SceUID m_usedSema;		/* +0x20 */
	SceUID m_mutex;			/* +0x24 */
	uint32_t m_freeCount;		/* +0x28 */
	uint32_t m_pendingSignal;	/* +0x2C */
};

#endif /* MUSICCORE_MSGQUEUE_H */
