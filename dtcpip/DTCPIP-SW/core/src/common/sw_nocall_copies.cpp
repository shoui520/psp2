/*
 * Per-TU out-of-line copies of small inline helpers: byte-flag
 * setters, linked-list cursor operations, and small field updates.
 */

#include <stdint.h>
#include <string.h>
#include <stdlib.h>

#include "../ake/sw_ake_packet.h"
#include "../dep/sw_dep_internal.h"
#include "../engine/sw_engine.h"

extern "C" {

void *swIdentityCopy(void *self);
void swNoopVoid0Copy2(void);
int swReturnZero0Copy1(void);



/* a 16-bit truncation through a local */
unsigned short swShortTruncateCopy(unsigned int value)
{
	unsigned short local = (unsigned short)value;

	return local;
}

/* identity through a local, preserving the call boundary */
void *swIdentityTailCopy(void *self)
{
	void *local = self;

	return swIdentityCopy(local);
}

/* unlink an intrusive link from a doubly-linked list */
SwListNode *swListNodeUnlinkCopy(void *node)
{
	SwListLink *entry = (SwListLink *)node;
	SwListLink *next = entry->next;
	SwListLink *prev = entry->prev;

	prev->next = next;
	next->prev = prev;
	return (SwListNode *)prev;
}



int swWord30StoreCopy(void *self)
{
	((SwDepAesEndReq *)self)->markFirst = 1;
	return 1;
}

/* two-argument no-op with a discarded byte argument */
#define SW_BYTE_ARG2_NOOP_COPY(n)					\
	void swByteArg2NoopCopy##n(void *self, unsigned char value)	\
	{								\
		unsigned char local = value;				\
									\
		(void)self;						\
		(void)local;						\
	}

SW_BYTE_ARG2_NOOP_COPY(1)

/* three-argument no-op with a discarded byte argument (three copies) */
#define SW_BYTE_ARG3_NOOP_COPY(n)					\
	void swByteArg3NoopCopy##n(void *a, void *b,			\
				  unsigned char value)			\
	{								\
		unsigned char local = value;				\
									\
		(void)a;						\
		(void)b;						\
		(void)local;						\
	}

SW_BYTE_ARG3_NOOP_COPY(1)
SW_BYTE_ARG3_NOOP_COPY(2)
SW_BYTE_ARG3_NOOP_COPY(3)

/* four-argument no-op with a discarded byte argument (two copies) */
#define SW_BYTE_ARG4_NOOP_COPY(n)					\
	void swByteArg4NoopCopy##n(void *a, void *b, void *c,		\
				  unsigned char value)			\
	{								\
		unsigned char local = value;				\
									\
		(void)a;						\
		(void)b;						\
		(void)c;						\
		(void)local;						\
	}

SW_BYTE_ARG4_NOOP_COPY(1)
SW_BYTE_ARG4_NOOP_COPY(2)

/* identity and constant returns */
void *swIdentityCopy(void *self)
{
	return self;
}

int swWord30CCheckCopy(void *self)
{
	SwDepAesReqRing *ring = (SwDepAesReqRing *)self;

	if (ring->count != 0)
		return (int)(uintptr_t)ring->head;
	return 0;
}

int swWord30CEq10Copy(void *self)
{
	SwDepAesReqRing *ring = (SwDepAesReqRing *)self;

	if (ring->count == 0x10)
		return 0;
	return (int)(uintptr_t)ring->tail;
}


/* clear the two flag bytes at +0xdc / +0xdd */
int swClearDcDdCopy(void *self)
{
	SwSinkAuthThread *thread = (SwSinkAuthThread *)self;

	thread->m_moveCompleteLabel = 0;
	thread->m_hasMoveCompleteLabel = 0;
	return 0;
}

/* +0xdc gate that latches a byte at +0xdd */
void swByteDcLatchCopy(void *self, unsigned char value)
{
	unsigned char local = value;
	SwSinkAuthThread *thread = (SwSinkAuthThread *)self;

	if (thread->m_hasMoveCompleteLabel == 0) {
		thread->m_moveCompleteLabel = local;
		thread->m_hasMoveCompleteLabel = 1;
	}
}

/* four-argument byte stub returning a zero local */
int swFourArgByteStubCopy(void *self, unsigned char first,
			  unsigned char second, unsigned char third)
{
	unsigned char localFirst = first;
	unsigned char localSecond = second;
	unsigned char localThird = third;
	unsigned char result = 0;

	(void)self;
	(void)localFirst;
	(void)localSecond;
	(void)localThird;
	return result;
}

void swInit30Copy(void *self)
{
	SwDepAesEndReq *end = (SwDepAesEndReq *)self;

	end->srcMsg = NULL;
	end->srcLen = 0;
	end->dstMsg = NULL;
	end->dst = NULL;
	end->dstLen = 0;
	end->totalOut = 0;
	end->req = NULL;
	end->reqDst = NULL;
	end->reqLen = 0;
	end->reqPadding = 0;
	end->toTmpDst = 0;
	end->markFirst = 1;
}

void swTransferAccountCopy(void *self, unsigned int amount)
{
	SwDepAesAddReq *add = (SwDepAesAddReq *)self;
	SwDepAesReq *req = add->curReq;

	req->src = add->src;
	req->dst = add->dst;
	req->len = amount;
	add->chunkLen += amount;
	add->src += amount;
	add->srcLen -= amount;
	add->dst += amount;
	add->dstLen -= amount;
}

void swRingHeadRetreatCopy(void *self)
{
	SwDepAesReqRing *ring = (SwDepAesReqRing *)self;

	ring->count -= 1;
	ring->head += 1;
	if (ring->head == ring->end)
		ring->head = ring->items;
}

void swRingTailAdvanceCopy(void *self)
{
	SwDepAesReqRing *ring = (SwDepAesReqRing *)self;

	ring->count += 1;
	ring->tail += 1;
	if (ring->tail == ring->end)
		ring->tail = ring->items;
}


unsigned char g_swAkeStatusGateRelaxed;

extern int _ZNK11SwAkePacket18isVersionSupportedEv(void *self);

int *swReturnZeroFlagCopy(int *out)
{
	*out = 1;
	if (swReturnZero0Copy1() != 0)
		*out = 0;
	return out;
}

void swInitAesReqCopy(void *dst, void *src)
{
	SwDepAesAddReq *add = (SwDepAesAddReq *)dst;
	const unsigned char *cfg = (const unsigned char *)src;

	add->cci = cfg[8];
	add->isEos = 0;
	add->isEosMsg = 0;
	add->isHdrActive = 0;
	add->hdrSrc = NULL;
	add->hdrSrcLen = 0;
	add->curReq = NULL;
	add->srcMsg = NULL;
	add->src = NULL;
	add->srcLen = 0;
	add->dstMsg = NULL;
	add->dst = NULL;
	add->dstLen = 0;
	add->nextDstMsg = NULL;
	add->tmpSrc = NULL;
	add->tmpSrcLen = 0;
	add->tmpDst = NULL;
	add->tmpDstLen = 0;
	add->maxLen = 0;
	add->srcLimit = 0;
	add->dstLimit = 0;
	add->chunkLen = 0;
}

void swAesRingFill70Copy(void *self)
{
	SwDepAesAddReq *add = (SwDepAesAddReq *)self;
	SwDepAesReq *slot = add->curReq;
	unsigned int count = 0x10;
	unsigned int n;

	slot->src = slot->tmpSrcBuf;
	slot->dst = add->dst;
	slot->len = count;
	if (slot->padding != 0) {
		n = count - slot->padding;
	} else {
		n = count;
		if (add->chunkLen + n > add->maxLen)
			n = add->maxLen - add->chunkLen;
		slot->padding = (unsigned char)(count - n);
	}
	add->chunkLen += n;
	add->dst += n;
	add->dstLen -= n;
	add->tmpSrcLen = 0;
}

void swAesRingFillSlotCopy(void *self)
{
	SwDepAesAddReq *add = (SwDepAesAddReq *)self;
	SwDepAesReq *slot = add->curReq;
	unsigned int count = 0x10;
	unsigned int n;

	slot->src = slot->tmpSrcBuf;
	slot->dst = slot->tmpDstBuf;
	slot->len = count;
	if (slot->padding != 0) {
		n = count - slot->padding;
	} else {
		n = count;
		if (add->chunkLen + n > add->maxLen) {
			n = add->maxLen - add->chunkLen;
			slot->padding = (unsigned char)(count - n);
		}
	}
	add->chunkLen += n;
	add->tmpSrcLen = 0;
	add->tmpDstLen = n;
}

void swAesRingAdvance64Copy(void *self)
{
	SwDepAesAddReq *add = (SwDepAesAddReq *)self;
	SwDepAesReq *slot = add->curReq;
	unsigned int count = 0x10;
	unsigned int n = count;

	slot->src = add->src;
	slot->dst = slot->tmpDstBuf;
	slot->len = count;
	add->src += count;
	add->srcLen -= count;
	if (add->chunkLen + n > add->maxLen) {
		n = add->maxLen - add->chunkLen;
		slot->padding = (unsigned char)(count - n);
	}
	add->chunkLen += n;
	add->tmpDstLen = n;
}

int swStoreInlinePayloadCopy(void *self, const void *source, unsigned int length)
{
	SwDepAesAddReq *add = (SwDepAesAddReq *)self;

	memcpy(add->hdrBuf, source, length);
	add->hdrSrc = add->hdrBuf;
	add->hdrSrcLen = length;
	add->isHdrActive = 1;
	return 1;
}

/* flush the remaining bytes of the current 16-byte AES block */
int swAesFlushCopy(void *self)
{
	SwDepAesAddReq *add = (SwDepAesAddReq *)self;
	SwDepAesReq *slot = add->curReq;
	unsigned int amount = 16 - add->tmpSrcLen;

	memset(add->tmpSrc, 0, amount);
	add->tmpSrc += amount;
	add->tmpSrcLen += amount;
	slot->padding = (unsigned char)amount;
	return (int)amount;
}

int swClearB0FieldsCopy(void *self)
{
	SwSinkAuthThread *thread = (SwSinkAuthThread *)self;

	thread->m_moveMsg.label = 0;
	memset(thread->m_moveMsg.key, 0, 8);
	memset(thread->m_moveMsg.first, 0, 10);
	memset(thread->m_moveMsg.second, 0, 10);
	thread->m_hasMoveMsg = 0;
	return 0;
}

int swCopyIntoB0Copy(void *self, void *source)
{
	SwSinkAuthThread *thread = (SwSinkAuthThread *)self;
	const struct SwMwMoveMessage *src =
		(const struct SwMwMoveMessage *)source;
	int result = thread->m_hasMoveMsg;

	if (result == 0) {
		thread->m_moveMsg.label = src->label;
		memcpy(thread->m_moveMsg.key, src->key, 8);
		memcpy(thread->m_moveMsg.first, src->first, 10);
		memcpy(thread->m_moveMsg.second, src->second, 10);
		thread->m_hasMoveMsg = 1;
		return 1;
	}
	return result;
}

/* copy the next block of AES input into the current 16-byte slot */
unsigned int swAesRingCopyInCopy(void *self, unsigned int amount)
{
	SwDepAesAddReq *add = (SwDepAesAddReq *)self;
	unsigned int space = 16 - add->tmpSrcLen;
	unsigned int n = amount;
	unsigned int result;

	if (space < amount)
		n = space;
	memcpy(add->tmpSrc, add->src, n);
	add->src += n;
	add->srcLen -= n;
	add->tmpSrc += n;
	result = add->tmpSrcLen + n;
	add->tmpSrcLen = result;
	return result;
}

char *swStrStrCopy(const char *haystack, const char *needle)
{
	return strstr(haystack, needle);
}

void *swMallocArg3Copy(int unused1, int unused2, size_t size)
{
	(void)unused1;
	(void)unused2;
	return malloc(size);
}

struct SwPtrValueView {
	void *value;
};

void *swConditionalNoopCopy(void *self)
{
	struct SwPtrValueView *view = (struct SwPtrValueView *)self;

	if (view->value != 0)
		swNoopVoid0Copy2();
	return self;
}

/* per-TU free wrappers */
void swFreeSelfCopy(void *self, void *unused)
{
	(void)unused;
	free(self);
}

void swFreeIgnoredArgCopy(void *unused, void *self)
{
	(void)unused;
	free(self);
}


/* 64-bit packet type-mask predicates at +0x18 */
extern const unsigned long long g_swAkeStatusCommandMask;

extern const unsigned long long g_swAkeStatusResponseMask;

extern const unsigned long long g_swAkeRejectResponseMask;

extern const unsigned long long g_swAkeMoveTypeMask;

uint32_t *swAkeEmptyWordAddressCopy(void)
{
	static uint32_t emptyWord;

	return &emptyWord;
}

int swCallbackInvokeCopy(void *self, int value)
{
	SwDepAesHw *hw = (SwDepAesHw *)self;

	return hw->notify(hw, value, hw->notifyCtx);
}


int swSdiDeviceStartCopy(void *self, int value)
{
	SwMwTransferBase *transfer = (SwMwTransferBase *)self;

	return transfer->setMediaFormat((SceUInt32)value) == 0;
}

int swSdiDeviceConfigureCopy(void *self, void *arg, void *flags)
{
	SwAkeSessionUnitAux *aux = (SwAkeSessionUnitAux *)self;

	if (arg == NULL)
		return 5;
	return aux->channel()->recvRaw(arg, (unsigned int *)flags, 1000);
}

/* session/thread state helpers used by the sink AKE thread's per-TU copies */
int swTrackerMaskPredCopy02(void *self);
int swTrackerMaskPredCopy03(void *self);
int swReturnLocalZeroCopy3(void *arg);



extern const unsigned char g_swDeviceIdXorKey;

unsigned int swDeviceIdXorCopy(const unsigned char *src, unsigned char *dst)
{
	unsigned int i;

	for (i = 0; i < 5; ++i)
		dst[i] = src[i] ^ g_swDeviceIdXorKey;
	return i;
}

int swSessionSendPacketForwardCopy(void *self, void *pkt);

/* verify the packet through slot 3, then hand it to the session owner */
int swSessionCheckAndSendCopy(void *unused, void *packet, void *owner)
{
	int err = ((SwAkePacket *)packet)->build();

	(void)unused;
	if (err == 0)
		return swSessionSendPacketForwardCopy(owner, packet);
	return err;
}

int swSessionCheckAndSendAltCopy(void *unused, void *packet, void *owner)
{
	int err = ((SwAkePacket *)packet)->build();

	(void)unused;
	if (err == 0)
		return swSessionSendPacketForwardCopy(owner, packet);
	return err;
}

} /* extern "C" */
