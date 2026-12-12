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

int swStoreInlinePayloadCopy(void *self, const void *source, unsigned int length)
{
	SwDepAesAddReq *add = (SwDepAesAddReq *)self;

	memcpy(add->hdrBuf, source, length);
	add->hdrSrc = add->hdrBuf;
	add->hdrSrcLen = length;
	add->isHdrActive = 1;
	return 1;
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
