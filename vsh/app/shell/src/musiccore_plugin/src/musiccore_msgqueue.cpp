/*
 * musiccore_msgqueue.cpp: bounded command/response message queue for
 * musiccore_plugin (3.650.011-CEX: 0x811D3964..0x811D486E).
 */
#include "musiccore_msgqueue.h"
#include <kernel/error.h>

extern "C" int sceKernelCloseSema(SceUID semaid);
extern "C" int sceKernelCloseMutex(SceUID mutexid);

static inline uint32_t alignUp8(uint32_t value)
{
	return ((value - 1u) & ~7u) + 8u;
}

/* 0x811D3964 */
MusicCoreMsgItem::MusicCoreMsgItem(uint32_t reqCap, uint32_t resCap, int *outResult,
				   uint32_t slotSize, uint32_t headerAlign)
	: cmdAlignPad(0),
	  cmdHandleId(0),
	  cmdChannel(0),
	  cmdCode(0),
	  reqBuf(0),
	  reqSize(0),
	  reqCapacity(reqCap),
	  resBuf(0),
	  resSize(0),
	  resCapacity(resCap),
	  state(0),
	  ackNotifier(0),
	  next(0),
	  prev(0)
{
	uint32_t headerSize = alignUp8(headerAlign);
	if (slotSize < headerSize) {
		*outResult = MUSICCORE_MQ_NO_MEM;
		return;
	}
	*outResult = MUSICCORE_MQ_OK;
	uint32_t reqEnd = headerSize + reqCapacity;
	if (slotSize < reqEnd) {
		*outResult = MUSICCORE_MQ_NO_MEM;
		return;
	}
	uint8_t *base = reinterpret_cast<uint8_t *>(this);
	reqBuf = base + headerSize;
	if (slotSize < reqEnd + resCapacity) {
		*outResult = MUSICCORE_MQ_NO_MEM;
		return;
	}
	resBuf = base + reqEnd;
}

/* 0x811D39D8 */
MusicCoreMsgItem::~MusicCoreMsgItem()
{
	if (reqBuf != 0)
		reqBuf = 0;
	if (resBuf != 0)
		resBuf = 0;
	state = 0;
}

/* 0x811D3A26 */
uint32_t MusicCoreMsgQueue::CalcBufferSize(uint32_t reqCap, uint32_t resCap, uint32_t count)
{
	uint32_t alignedReq = alignUp8(reqCap);
	uint32_t payloadPerSlot = ((resCap - 1u) & ~7u) + alignedReq;
	return (count << 3) + payloadPerSlot * count + (count << 6) + 0x30u;
}

/* 0x811D3A44 */
uint32_t MusicCoreMsgQueue::GetTotalSize() const
{
	return m_slotStride * m_capacity + 0x30u;
}

/* 0x811D3A50 */
MusicCoreMsgQueue::MusicCoreMsgQueue(const char *name, uint32_t reqCap, uint32_t resCap,
				     uint32_t count, int *outResult, uint32_t bufSize)
	: m_poolBase(0),
	  m_queueHead(0),
	  m_tailItem(0),
	  m_itemCount(0),
	  m_capacity(count),
	  m_slotStride(((reqCap - 1u) & ~7u) + ((resCap - 1u) & ~7u) + 0x50u),
	  m_freeSema(-1),
	  m_usedSema(-1),
	  m_mutex(-1),
	  m_freeCount(0),
	  m_pendingSignal(0)
{
	*outResult = MUSICCORE_MQ_OK;
	if (m_capacity == 0 || m_slotStride < 0x40u) {
		*outResult = MUSICCORE_MQ_NOT_INIT;
		return;
	}
	if (bufSize < 0x30u || bufSize < m_slotStride * m_capacity + 0x30u) {
		*outResult = MUSICCORE_MQ_NO_MEM;
		return;
	}
	uint8_t *slotCursor = reinterpret_cast<uint8_t *>(this) + 0x30;
	m_poolBase = reinterpret_cast<MusicCoreMsgItem *>(slotCursor);
	for (uint32_t idx = 0; idx < m_capacity; ++idx) {
		uintptr_t aligned = alignUp8(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(slotCursor)));
		MusicCoreMsgItem *item = reinterpret_cast<MusicCoreMsgItem *>(aligned);
		if (item == 0) {
			*outResult = MUSICCORE_MQ_NO_MEM;
			m_slotStride = idx;
			return;
		}
		new (item) MusicCoreMsgItem(reqCap, resCap, outResult, m_slotStride, 0x40u);
		if (*outResult != MUSICCORE_MQ_OK) {
			item->~MusicCoreMsgItem();
			m_slotStride = idx;
			return;
		}
		slotCursor = reinterpret_cast<uint8_t *>(aligned) + m_slotStride;
	}
	SceUID sema = sceKernelCreateSema(name, 0, static_cast<int>(m_capacity),
					  static_cast<int>(m_capacity), NULL);
	m_freeSema = sema;
	if (sema < 0) {
		*outResult = sema;
		m_freeSema = -1;
		return;
	}
	sema = sceKernelCreateSema(name, 0, 0, static_cast<int>(m_capacity), NULL);
	m_usedSema = sema;
	if (sema < 0) {
		*outResult = sema;
		m_usedSema = -1;
		return;
	}
	SceUID mtx = sceKernelCreateMutex(name, 0, 0, NULL);
	m_mutex = mtx;
	if (mtx < 0) {
		*outResult = mtx;
		m_mutex = -1;
	}
}

/* 0x811D3BFC */
MusicCoreMsgQueue::~MusicCoreMsgQueue()
{
	if (m_poolBase != 0) {
		uint8_t *cursor = reinterpret_cast<uint8_t *>(m_poolBase);
		for (uint32_t idx = 0; idx < m_capacity; ++idx) {
			MusicCoreMsgItem *item = reinterpret_cast<MusicCoreMsgItem *>(cursor);
			item->~MusicCoreMsgItem();
			cursor += m_slotStride;
		}
		m_poolBase = 0;
	}
	if (m_freeSema != -1) {
		sceKernelCloseSema(m_freeSema);
		m_freeSema = -1;
	}
	if (m_usedSema != -1) {
		sceKernelCloseSema(m_usedSema);
		m_usedSema = -1;
	}
	if (m_mutex != -1) {
		sceKernelCloseMutex(m_mutex);
		m_mutex = -1;
	}
}

inline bool MusicCoreMsgQueue::IsReady() const
{
	return m_freeSema != -1 && m_usedSema != -1 && m_poolBase != 0 && m_mutex != -1;
}

inline int MusicCoreMsgQueue::Lock(SceUInt *timeout)
{
	if (!IsReady())
		return MUSICCORE_MQ_NOT_INIT;
	int ret = sceKernelLockMutex(m_mutex, 1, timeout);
	if (ret < 0) {
		if (ret == (int)SCE_KERNEL_ERROR_WAIT_TIMEOUT)
			return MUSICCORE_MQ_TIMEOUT;
		return ret;
	}
	return MUSICCORE_MQ_OK;
}

inline void MusicCoreMsgQueue::Unlock()
{
	if (IsReady())
		sceKernelUnlockMutex(m_mutex, 1);
}

inline void MusicCoreMsgQueue::UnlinkItem(MusicCoreMsgItem *item)
{
	MusicCoreMsgItem *nextItem = item->next;
	MusicCoreMsgItem *prevItem = item->prev;
	if (nextItem != 0)
		nextItem->prev = prevItem;
	if (prevItem != 0)
		prevItem->next = nextItem;
	if (m_queueHead == item)
		m_queueHead = nextItem;
	item->next = 0;
	item->prev = 0;
	item->state = 0;
}

/* 0x811D3C80 */
int MusicCoreMsgQueue::AllocItem(MusicCoreMsgItem **outItem, SceUInt *timeout)
{
	if (outItem == 0)
		return MUSICCORE_MQ_BAD_PARAM;
	if (!IsReady())
		return MUSICCORE_MQ_NOT_INIT;

	bool needBlockingWait = false;
	int waitRet = 0;
	do {
		SceUInt zeroTimeout = 0;
		waitRet = sceKernelWaitSema(m_freeSema, 1, &zeroTimeout);
		if (waitRet != (int)SCE_KERNEL_ERROR_WAIT_TIMEOUT)
			break;
		MusicCoreMsgItem *cursor = m_queueHead;
		while (cursor != 0 && cursor->state != 5)
			cursor = cursor->next;
		if (cursor == 0) {
			needBlockingWait = true;
		} else {
			int lockRet = Lock(timeout);
			if (lockRet != MUSICCORE_MQ_OK)
				return lockRet;
			UnlinkItem(cursor);
			Unlock();
		}
	} while (!needBlockingWait);

	if (needBlockingWait)
		waitRet = sceKernelWaitSema(m_freeSema, 1, timeout);
	if (waitRet < 0)
		return (waitRet == (int)SCE_KERNEL_ERROR_WAIT_TIMEOUT) ? MUSICCORE_MQ_TIMEOUT : waitRet;

	int lockRet = Lock(timeout);
	if (lockRet != MUSICCORE_MQ_OK) {
		sceKernelSignalSema(m_freeSema, 1);
		return lockRet;
	}

	*outItem = 0;
	uint8_t *cursor = reinterpret_cast<uint8_t *>(m_poolBase);
	int result = MUSICCORE_MQ_NOT_INIT;
	for (uint32_t idx = 0; idx < m_capacity; ++idx) {
		MusicCoreMsgItem *item = reinterpret_cast<MusicCoreMsgItem *>(cursor);
		if (item->state == 0) {
			item->state = 1;
			*outItem = item;
			result = MUSICCORE_MQ_OK;
			break;
		}
		cursor += m_slotStride;
	}
	Unlock();
	return result;
}

/* 0x811D3F06 */
int MusicCoreMsgQueue::FreeItem(MusicCoreMsgItem *item, SceUInt *timeout)
{
	if (item == 0 || m_capacity == 0)
		return MUSICCORE_MQ_BAD_PARAM;
	uintptr_t baseAddr = reinterpret_cast<uintptr_t>(m_poolBase);
	uintptr_t maxAddr = baseAddr + static_cast<uintptr_t>(m_slotStride) * (m_capacity - 1u);
	if (reinterpret_cast<uintptr_t>(item) > maxAddr)
		return MUSICCORE_MQ_BAD_PARAM;
	if (!IsReady())
		return MUSICCORE_MQ_NOT_INIT;

	int lockRet = Lock(timeout);
	if (lockRet != MUSICCORE_MQ_OK)
		return lockRet;
	bool released = false;
	if (item->state != 0) {
		UnlinkItem(item);
		released = true;
	}
	Unlock();
	if (released)
		sceKernelSignalSema(m_freeSema, 1);
	return MUSICCORE_MQ_OK;
}

/* Payload layouts for coalescable command requests */
struct MusicCoreStopCmdReq {
	uint8_t header[0xA0];
	uint8_t fadeFlag;
};

struct MusicCoreSkipCmdReq {
	uint8_t header[0xA4];
	uint32_t trackStep;
	uint32_t volumeLevel;
};

struct MusicCoreDbSelectTrackReq {
	uint32_t trackStep;
	uint32_t paddingWord;
	uint32_t durationLo;
	uint32_t durationHi;
	uint32_t positionLo;
	uint32_t positionHi;
	uint32_t sampleRate;
	uint32_t volumeLevel;
	uint32_t hasOffset;
	uint32_t codecMode;
};

/* 0x811D3FF8 */
bool MusicCoreMsgQueue::MergeTrackStep(uint32_t oldStep, uint32_t *newStep)
{
	uint32_t cur = *newStep;
	if (cur <= 0xFFFFFFFBu)
		return true;
	if (cur > 0xFFFFFFFDu) {
		if (oldStep == 0xFFFFFFFCu || oldStep == 0xFFFFFFFDu ||
		    (oldStep >> 16) == 0xFFFDu || (oldStep >> 16) == 0xFFFEu) {
			*newStep = oldStep;
		}
		return true;
	}
	if (oldStep == 0xFFFFFFFCu) {
		if (cur == 0xFFFFFFFCu)
			*newStep = 0xFFFD0002u;
		else if (cur == 0xFFFFFFFDu)
			*newStep = 0xFFFFFFFFu;
		return true;
	}
	if (oldStep == 0xFFFFFFFDu) {
		if (cur == 0xFFFFFFFCu)
			*newStep = 0xFFFFFFFFu;
		else if (cur == 0xFFFFFFFDu)
			*newStep = 0xFFFE0002u;
		return true;
	}
	uint32_t hi = oldStep >> 16;
	if (hi == 0xFFFDu) {
		if (cur == 0xFFFFFFFCu) {
			uint32_t next = oldStep + 1u;
			*newStep = next;
			if ((next & 0xFFFFu) > 0x14u)
				*newStep = 0xFFFD0014u;
		} else if (cur == 0xFFFFFFFDu) {
			uint32_t prev = oldStep - 1u;
			*newStep = prev;
			if (prev == 0xFFFD0001u)
				*newStep = 0xFFFFFFFCu;
		}
		return true;
	}
	if (hi == 0xFFFEu) {
		if (cur == 0xFFFFFFFCu) {
			uint32_t prev = oldStep - 1u;
			*newStep = prev;
			if (prev == 0xFFFE0001u)
				*newStep = 0xFFFFFFFDu;
		} else if (cur == 0xFFFFFFFDu) {
			uint32_t next = oldStep + 1u;
			*newStep = next;
			if ((next & 0xFFFFu) > 0x14u)
				*newStep = 0xFFFE0014u;
		}
		return true;
	}
	return (oldStep == 0xFFFFFFFEu || oldStep == 0xFFFFFFFFu);
}

/* 0x811D40F2 */
bool MusicCoreMsgQueue::CanCoalesce(MusicCoreMsgItem *existingItem, MusicCoreMsgItem *newItem)
{
	if (existingItem == 0 || newItem == 0 || existingItem->state != 2)
		return false;

	uint32_t oldCmd = existingItem->cmdCode;
	uint32_t newCmd = newItem->cmdCode;
	switch (oldCmd) {
	case 0x1103u:
		return newCmd == 0x1103u;
	case 0x1104u:
		return newCmd == 0x1104u;
	case 0x1105u:
	case 0x1106u:
	case 0x1107u:
		if (newCmd == 0x1105u || newCmd == 0x1106u || newCmd == 0x1107u) {
			if (oldCmd == 0x1106u && newCmd == 0x1106u) {
				MusicCoreStopCmdReq *oldReq =
					static_cast<MusicCoreStopCmdReq *>(existingItem->reqBuf);
				if (oldReq->fadeFlag == 1) {
					MusicCoreStopCmdReq *newReq =
						static_cast<MusicCoreStopCmdReq *>(newItem->reqBuf);
					newReq->fadeFlag = 1;
				}
			}
			return true;
		}
		return false;
	case 0x1108u:
		return newCmd == 0x1108u;
	case 0x1109u:
		return newCmd == 0x1109u;
	case 0x110Bu:
		if (newCmd == 0x110Bu) {
			MusicCoreSkipCmdReq *oldReq =
				static_cast<MusicCoreSkipCmdReq *>(existingItem->reqBuf);
			MusicCoreSkipCmdReq *newReq =
				static_cast<MusicCoreSkipCmdReq *>(newItem->reqBuf);
			uint32_t oldVol = oldReq->volumeLevel;
			bool merged = MergeTrackStep(oldReq->trackStep, &newReq->trackStep);
			if (newReq->volumeLevel == 0x80000000u && oldVol != 0x80000000u)
				newReq->volumeLevel = oldVol;
			return merged;
		}
		return false;
	case 0x110Cu:
		return newCmd == 0x110Cu;
	case 0x110Du:
		return newCmd == 0x110Du;
	case 0x110Eu:
		return newCmd == 0x110Eu;
	case 0x1112u:
		return newCmd == 0x1112u;
	case 0x2102u: {
		MusicCoreDbSelectTrackReq *oldReq =
			static_cast<MusicCoreDbSelectTrackReq *>(existingItem->reqBuf);
		MusicCoreDbSelectTrackReq *newReq =
			static_cast<MusicCoreDbSelectTrackReq *>(newItem->reqBuf);
		if (oldReq->codecMode == 0 || newReq->codecMode != oldReq->codecMode)
			return false;
		if (newCmd != 0x2102u)
			return false;
		if ((oldReq->trackStep >> 16) == 0xFFFCu)
			return false;
		bool merged = MergeTrackStep(oldReq->trackStep, &newReq->trackStep);
		if (newReq->volumeLevel == 0x80000000u && oldReq->volumeLevel != 0x80000000u)
			newReq->volumeLevel = oldReq->volumeLevel;
		return merged;
	}
	case 0x2105u:
		return newCmd == 0x2105u;
	case 0x21A1u:
		return newCmd == 0x21A1u;
	case 0x21A2u:
		return newCmd == 0x21A2u;
	case 0x21A3u:
		return newCmd == 0x21A3u;
	case 0x21A4u:
		return newCmd == 0x21A4u;
	case 0x21A5u:
		return newCmd == 0x21A5u;
	default:
		return false;
	}
}

/* 0x811D449A */
int MusicCoreMsgQueue::AppendOrCoalesce(MusicCoreMsgItem *item, uint8_t *outCoalesced)
{
	MusicCoreMsgItem *tail = m_queueHead;
	if (tail == 0) {
		item->next = 0;
		item->prev = 0;
		m_queueHead = item;
		item->state = 2;
		return MUSICCORE_MQ_OK;
	}
	uint32_t count = 1;
	while (tail->next != 0) {
		tail = tail->next;
		++count;
	}
	if (count >= m_capacity)
		return MUSICCORE_MQ_NOT_INIT;

	uint8_t coalesced = 0;
	int ret = MUSICCORE_MQ_OK;
	if (CanCoalesce(tail, item)) {
		item->prev = tail;
		item->next = tail->next;
		tail->next = item;
		item->state = 2;
		UnlinkItem(tail);
		int sigRet = sceKernelSignalSema(m_freeSema, 1);
		if (sigRet < 0)
			ret = sigRet;
		else
			coalesced = 1;
	}
	if (ret == MUSICCORE_MQ_OK) {
		if (!coalesced) {
			item->prev = tail;
			item->next = tail->next;
			tail->next = item;
			item->state = 2;
		}
		*outCoalesced = coalesced;
	}
	return ret;
}

/* 0x811D458E */
int MusicCoreMsgQueue::InsertBefore(MusicCoreMsgItem *item, uint32_t index)
{
	if (index >= m_capacity)
		return MUSICCORE_MQ_BAD_PARAM;
	MusicCoreMsgItem *head = m_queueHead;
	if (head != 0) {
		MusicCoreMsgItem *prev = head->prev;
		if (prev != 0) {
			prev->next = item;
			item->prev = prev;
		}
		head->prev = item;
	} else {
		item->prev = 0;
	}
	item->next = head;
	m_queueHead = item;
	return MUSICCORE_MQ_OK;
}

/* 0x811D45C6 */
int MusicCoreMsgQueue::FindMatchingId(const MusicCoreMsgItem *item, uint32_t *ioIndex) const
{
	if (item == 0 || m_queueHead == 0)
		return MUSICCORE_MQ_BAD_PARAM;
	uint32_t idx = 0;
	MusicCoreMsgItem *cursor = m_queueHead;
	while (idx != *ioIndex) {
		cursor = cursor->next;
		++idx;
		if (cursor == 0)
			return MUSICCORE_MQ_BAD_PARAM;
	}
	uint16_t targetId = item->cmdCode;
	while (cursor->cmdCode != targetId) {
		cursor = cursor->next;
		++idx;
		if (cursor == 0)
			return MUSICCORE_MQ_BAD_PARAM;
	}
	*ioIndex = idx;
	return MUSICCORE_MQ_OK;
}

/* 0x811D4626 */
int MusicCoreMsgQueue::EnqueueAndWait(MusicCoreMsgItem *item, void *ackNotifier, SceUInt *timeout)
{
	if (item == 0 || m_capacity == 0)
		return MUSICCORE_MQ_BAD_PARAM;
	uintptr_t baseAddr = reinterpret_cast<uintptr_t>(m_poolBase);
	uintptr_t maxAddr = baseAddr + static_cast<uintptr_t>(m_slotStride) * (m_capacity - 1u);
	if (reinterpret_cast<uintptr_t>(item) > maxAddr)
		return MUSICCORE_MQ_BAD_PARAM;
	if (!IsReady())
		return MUSICCORE_MQ_NOT_INIT;

	uint8_t coalesced = 0;
	bool replaced = false;
	bool queued = false;
	uint32_t pendingSig = 0;
	int ret = Lock(timeout);
	if (ret != MUSICCORE_MQ_OK)
		return ret;

	if (item->state == 1) {
		uint32_t searchIdx = 0;
		for (;;) {
			int findRet = FindMatchingId(item, &searchIdx);
			if (findRet == MUSICCORE_MQ_OK) {
				MusicCoreMsgItem *cur = m_queueHead;
				uint32_t step = 0;
				while (cur != 0 && step != searchIdx) {
					cur = cur->next;
					++step;
				}
				if (cur != 0 && cur->state == 5) {
					UnlinkItem(cur);
					replaced = true;
					if (searchIdx == 0) {
						pendingSig = m_pendingSignal;
						m_pendingSignal = 0;
					}
					ret = InsertBefore(item, searchIdx);
					if (ret == MUSICCORE_MQ_OK) {
						item->state = 2;
						item->ackNotifier = ackNotifier;
						queued = true;
					}
					break;
				}
			}
			++searchIdx;
			if (findRet != MUSICCORE_MQ_OK) {
				ret = AppendOrCoalesce(item, &coalesced);
				if (ret == MUSICCORE_MQ_OK) {
					item->ackNotifier = ackNotifier;
					queued = true;
				}
				break;
			}
		}
	} else {
		ret = MUSICCORE_MQ_BAD_PARAM;
	}
	Unlock();

	if (coalesced == 0) {
		if (replaced) {
			int sigRet = sceKernelSignalSema(m_freeSema, 1);
			if (sigRet < 0)
				ret = sigRet;
		}
		if (pendingSig != 0) {
			int sigRet = sceKernelSignalSema(m_usedSema, static_cast<int>(pendingSig));
			if (sigRet < 0)
				return sigRet;
		}
		if (queued) {
			if (!replaced) {
				int sigRet = sceKernelSignalSema(m_usedSema, 1);
				if (sigRet < 0)
					return sigRet;
			}
			MusicCoreAckNotifier *notifier =
				static_cast<MusicCoreAckNotifier *>(item->ackNotifier);
			if (notifier != 0) {
				paf::thread::Mutex *mtx = notifier->mutex;
				mtx->Lock();
				if (notifier->signaled != 0) {
					--notifier->signaled;
				} else {
					notifier->cond->Wait(0);
					if (notifier->signaled != 0)
						--notifier->signaled;
				}
				mtx->Unlock();
			}
		}
	}
	return ret;
}

/* 0x811D486E */
int MusicCoreMsgQueue::EnqueueDeferred(MusicCoreMsgItem *item, SceUInt *timeout)
{
	if (item == 0 || m_capacity == 0)
		return MUSICCORE_MQ_BAD_PARAM;
	uintptr_t baseAddr = reinterpret_cast<uintptr_t>(m_poolBase);
	uintptr_t maxAddr = baseAddr + static_cast<uintptr_t>(m_slotStride) * (m_capacity - 1u);
	if (reinterpret_cast<uintptr_t>(item) > maxAddr)
		return MUSICCORE_MQ_BAD_PARAM;
	if (!IsReady())
		return MUSICCORE_MQ_NOT_INIT;

	int ret = Lock(timeout);
	if (ret != MUSICCORE_MQ_OK)
		return ret;

	bool queued = false;
	if (item->state == 1) {
		if (m_queueHead == 0) {
			item->next = 0;
			item->prev = 0;
			m_queueHead = item;
			item->state = 2;
		} else {
			MusicCoreMsgItem *tail = m_queueHead;
			uint32_t count = 1;
			while (tail->next != 0) {
				tail = tail->next;
				++count;
			}
			if (count >= m_capacity) {
				ret = MUSICCORE_MQ_NOT_INIT;
			} else {
				item->prev = tail;
				item->next = tail->next;
				tail->next = item;
				item->state = 2;
			}
		}
		if (ret == MUSICCORE_MQ_OK) {
			item->ackNotifier = 0;
			item->state = 5;
			queued = true;
		}
	} else {
		ret = MUSICCORE_MQ_BAD_PARAM;
	}
	Unlock();
	if (queued) {
		int sigRet = sceKernelSignalSema(m_usedSema, 1);
		if (sigRet < 0)
			return sigRet;
	}
	return ret;
}

/* 0x811D499E */
int MusicCoreMsgQueue::DequeueItem(MusicCoreMsgItem **outItem, SceUInt *timeout)
{
	if (outItem == 0)
		return MUSICCORE_MQ_BAD_PARAM;
	if (!IsReady())
		return MUSICCORE_MQ_NOT_INIT;

	int waitRet = sceKernelWaitSema(m_usedSema, 1, timeout);
	if (waitRet < 0) {
		if (waitRet == (int)SCE_KERNEL_ERROR_WAIT_TIMEOUT)
			return MUSICCORE_MQ_WAIT_TIMEOUT;
		return waitRet;
	}

	int ret = Lock(timeout);
	if (ret != MUSICCORE_MQ_OK)
		return ret;

	bool found = false;
	MusicCoreMsgItem *cursor = m_queueHead;
	while (cursor != 0) {
		if (cursor->state == 5) {
			ret = MUSICCORE_MQ_TIMEOUT;
			++m_pendingSignal;
			found = true;
			break;
		}
		if (cursor->state == 2) {
			cursor->state = 3;
			found = true;
			*outItem = cursor;
			break;
		}
		cursor = cursor->next;
	}
	Unlock();
	if (!found)
		return MUSICCORE_MQ_NOT_INIT;
	return ret;
}

/* 0x811D4AAA */
int MusicCoreMsgQueue::CompleteItem(MusicCoreMsgItem *item)
{
	if (item == 0 || m_capacity == 0)
		return MUSICCORE_MQ_BAD_PARAM;
	uintptr_t baseAddr = reinterpret_cast<uintptr_t>(m_poolBase);
	uintptr_t maxAddr = baseAddr + static_cast<uintptr_t>(m_slotStride) * (m_capacity - 1u);
	if (reinterpret_cast<uintptr_t>(item) > maxAddr)
		return MUSICCORE_MQ_BAD_PARAM;
	if (!IsReady())
		return MUSICCORE_MQ_NOT_INIT;

	sceKernelLockMutex(m_mutex, 1, NULL);
	int ret = MUSICCORE_MQ_OK;
	bool released = false;
	if (item->state == 3) {
		MusicCoreAckNotifier *notifier = static_cast<MusicCoreAckNotifier *>(item->ackNotifier);
		item->state = 4;
		if (notifier != 0) {
			paf::thread::Mutex *mtx = notifier->mutex;
			mtx->Lock();
			sceKernelDelayThread(200);
			++notifier->signaled;
			notifier->cond->Notify();
			mtx->Unlock();
		} else {
			UnlinkItem(item);
			released = true;
		}
	} else {
		ret = MUSICCORE_MQ_BAD_PARAM;
	}
	Unlock();
	if (released) {
		int sigRet = sceKernelSignalSema(m_freeSema, 1);
		if (sigRet < 0)
			return sigRet;
	}
	return ret;
}

/* 0x811D4BC2 */
int MusicCoreMsgQueue::GetItemAt(MusicCoreMsgItem **outItem, uint32_t index)
{
	if (outItem == 0)
		return MUSICCORE_MQ_BAD_PARAM;
	if (!IsReady())
		return MUSICCORE_MQ_NOT_INIT;

	sceKernelLockMutex(m_mutex, 1, NULL);
	bool found = false;
	MusicCoreMsgItem *cursor = m_queueHead;
	uint32_t step = 0;
	while (cursor != 0) {
		if (step == index) {
			found = true;
			*outItem = cursor;
			break;
		}
		cursor = cursor->next;
		++step;
	}
	Unlock();
	if (!found)
		return MUSICCORE_MQ_NO_ENTRY;
	return MUSICCORE_MQ_OK;
}

/* 0x811D4C78 */
int MusicCoreMsgQueue::MoveItemTo(MusicCoreMsgItem *item, uint32_t index)
{
	if (item == 0 || m_capacity == 0)
		return MUSICCORE_MQ_BAD_PARAM;
	uintptr_t baseAddr = reinterpret_cast<uintptr_t>(m_poolBase);
	uintptr_t maxAddr = baseAddr + static_cast<uintptr_t>(m_slotStride) * (m_capacity - 1u);
	if (reinterpret_cast<uintptr_t>(item) > maxAddr)
		return MUSICCORE_MQ_BAD_PARAM;
	if (!IsReady())
		return MUSICCORE_MQ_NOT_INIT;

	sceKernelLockMutex(m_mutex, 1, NULL);
	MusicCoreMsgItem *nextItem = item->next;
	MusicCoreMsgItem *prevItem = item->prev;
	if (nextItem != 0)
		nextItem->prev = prevItem;
	if (prevItem != 0)
		prevItem->next = nextItem;
	if (m_queueHead == item)
		m_queueHead = nextItem;
	item->next = 0;
	item->prev = 0;
	int ret = InsertBefore(item, index);
	if (ret == MUSICCORE_MQ_OK)
		Unlock();
	return ret;
}

/* 0x811D4D3A */
int MusicCoreMsgQueue::RequeueItem(MusicCoreMsgItem *item, uint8_t deferSignal)
{
	if (item == 0 || m_capacity == 0)
		return MUSICCORE_MQ_BAD_PARAM;
	uintptr_t baseAddr = reinterpret_cast<uintptr_t>(m_poolBase);
	uintptr_t maxAddr = baseAddr + static_cast<uintptr_t>(m_slotStride) * (m_capacity - 1u);
	if (reinterpret_cast<uintptr_t>(item) > maxAddr)
		return MUSICCORE_MQ_BAD_PARAM;
	if (!IsReady())
		return MUSICCORE_MQ_NOT_INIT;

	sceKernelLockMutex(m_mutex, 1, NULL);
	if (item->state != 3)
		return MUSICCORE_MQ_NOT_INIT;
	item->state = 2;
	Unlock();
	if (deferSignal == 1) {
		++m_freeCount;
	} else {
		int sigRet = sceKernelSignalSema(m_usedSema, 1);
		if (sigRet < 0)
			return sigRet;
	}
	return MUSICCORE_MQ_OK;
}

/* 0x811D4E02 */
int MusicCoreMsgQueue::FlushDeferredSignals(uint32_t maxCount)
{
	if (!IsReady())
		return MUSICCORE_MQ_NOT_INIT;
	while (m_freeCount != 0 && maxCount != 0) {
		int sigRet = sceKernelSignalSema(m_usedSema, 1);
		if (sigRet < 0)
			return sigRet;
		--maxCount;
		--m_freeCount;
	}
	return MUSICCORE_MQ_OK;
}

/* 0x811D4E58 */
uint32_t MusicCoreMsgQueue::GetPendingSignalCount() const
{
	return m_freeCount;
}
